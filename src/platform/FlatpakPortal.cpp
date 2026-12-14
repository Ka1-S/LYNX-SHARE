#include "platform/FlatpakPortal.h"

#include <juce_events/juce_events.h>

#if JUCE_LINUX

 #include <algorithm>
 #include <chrono>
 #include <cstdlib>
 #include <dlfcn.h>
 #include <gio/gio.h>
 #include <mutex>
 #include <optional>
 #include <string_view>
 #include <thread>

namespace lynx::flatpak
{
namespace
{
// Round 190ys: GIO is opened when a monitor starts, not linked: the app loaded libgio, libgobject, libgmodule, libmount,
// libblkid, libselinux and libffi at every start (+1.3 MB resident, and GObject's type system set up) for a monitor that
// runs only inside Flatpak. The same functions, looked up once in libgio-2.0.so.0 (and the libraries it needs); without it
// the monitor is unavailable, as without a portal. (G_VARIANT_TYPE would call g_variant_type_checked_: the type strings
// below are constants, cast as G_VARIANT_TYPE does when its checks are off.)
#define LYNX_GIO_FUNCTIONS \
    X (g_variant_unref) \
    X (g_error_free) \
    X (g_variant_is_of_type) \
    X (g_variant_lookup) \
    X (g_cancellable_cancel) \
    X (g_main_context_wakeup) \
    X (g_main_context_new) \
    X (g_main_context_push_thread_default) \
    X (g_cancellable_new) \
    X (g_dbus_connection_new_for_address_sync) \
    X (g_dbus_connection_set_exit_on_close) \
    X (g_signal_connect_data) \
    X (g_dbus_connection_signal_subscribe) \
    X (g_variant_new) \
    X (g_main_context_iteration) \
    X (g_dbus_connection_call_sync) \
    X (g_dbus_connection_signal_unsubscribe) \
    X (g_signal_handler_disconnect) \
    X (g_dbus_connection_close) \
    X (g_object_unref) \
    X (g_main_context_pop_thread_default) \
    X (g_main_context_unref) \
    X (g_dbus_connection_call) \
    X (g_dbus_connection_call_finish) \
    X (g_variant_get) \
    X (g_dbus_connection_get_unique_name) \
    X (g_variant_new_array) \
    X (g_variant_get_child_value)

struct Gio
{
#define X(name) decltype (&::name) name = nullptr;
    LYNX_GIO_FUNCTIONS
#undef X
    bool ok = false;
};

const Gio& gio()
{
    static const Gio api = [] {
        Gio g;
        auto* lib = dlopen ("libgio-2.0.so.0", RTLD_NOW | RTLD_LOCAL); // (never closed: GLib keeps threads of its own)
        if (lib == nullptr)
            return g;
        auto all = true;
#define X(name) all = (g.name = reinterpret_cast<decltype (g.name)> (dlsym (lib, #name))) != nullptr && all;
        LYNX_GIO_FUNCTIONS
#undef X
        g.ok = all;
        return g;
    }();
    return api;
}

constexpr int defaultTimeout = -1; // GDBus's own, 25 s

struct VariantUnref
{
    void operator() (GVariant* v) const { gio().g_variant_unref (v); }
};
struct ErrorFree
{
    void operator() (GError* e) const { gio().g_error_free (e); }
};
using Variant = std::unique_ptr<GVariant, VariantUnref>;
using Error = std::unique_ptr<GError, ErrorFree>;

// g_variant_get on a value of another type reads garbage: everything from the bus is checked first
bool hasType (GVariant* value, const gchar* type)
{
    return value != nullptr && gio().g_variant_is_of_type (value, reinterpret_cast<const GVariantType*> (type));
}

std::string lookupString (GVariant* dict, const char* key)
{
    const char* s = nullptr;
    return gio().g_variant_lookup (dict, key, "&s", &s) && s != nullptr ? std::string (s) : std::string();
}

bool lookupUInt (GVariant* dict, const char* key, unsigned int& value)
{
    return gio().g_variant_lookup (dict, key, "u", &value);
}

// --- the portal (flatpak@7f83d9ed: data/org.freedesktop.portal.Flatpak.xml, portal/flatpak-portal.c) ---------------
constexpr const char* portalName = "org.freedesktop.portal.Flatpak";
constexpr const char* portalPath = "/org/freedesktop/portal/Flatpak";
constexpr const char* portalIface = "org.freedesktop.portal.Flatpak";
constexpr const char* monitorIface = "org.freedesktop.portal.Flatpak.UpdateMonitor";
constexpr const char* busName = "org.freedesktop.DBus";
constexpr const char* busPath = "/org/freedesktop/DBus";
// Each monitor has its own connection, so its unique name already makes the monitor's path unique
constexpr const char* handleToken = "lynx_update";
constexpr unsigned int statusRunning = 0, statusEmpty = 1, statusDone = 2, statusFailed = 3;

constexpr int closeTimeoutMs = 500;
constexpr auto drainTime = std::chrono::milliseconds (200);

// `op` counts from 0 and `progress` is that operation's own 0-100
int overallPercent (bool known, unsigned int op, unsigned int ops, unsigned int progress)
{
    if (! known || ops == 0)
        return -1;
    const auto doneSoFar = std::min (op, ops - 1) * 100ull + std::min (progress, 100u);
    return (int) (doneSoFar / ops);
}
} // namespace

struct UpdateMonitor::Impl
{
    explicit Impl (std::function<void (Event)> onEvent)
        : callback (std::make_shared<std::function<void (Event)>> (std::move (onEvent))), target (callback)
    {
        thread = std::thread ([this] { run(); });
    }

    ~Impl()
    {
        callback.reset(); // events still queued for the message thread find nothing from here on
        {
            const std::scoped_lock hold (lock);
            stopping = true;
            if (cancelHandle != nullptr)
                gio().g_cancellable_cancel (cancelHandle); // interrupts a connection still being set up
            if (wakeHandle != nullptr)
                gio().g_main_context_wakeup (wakeHandle);
        }
        thread.join();
    }

    // Message thread
    void request (std::string parentWindow)
    {
        {
            const std::scoped_lock hold (lock);
            if (! finished)
            {
                if (! requested.has_value())
                {
                    requested = std::move (parentWindow);
                    if (wakeHandle != nullptr)
                        gio().g_main_context_wakeup (wakeHandle);
                }
                return;
            }
        }
        post ({ Event::Kind::unavailable });
    }

    // Any thread
    void post (Event event) const
    {
        juce::MessageManager::callAsync ([target = target, event = std::move (event)] () mutable {
            // (the lock keeps the callback alive should it destroy the monitor)
            if (const auto onEvent = target.lock())
                (*onEvent) (std::move (event));
        });
    }

    bool isStopping()
    {
        const std::scoped_lock hold (lock);
        return stopping;
    }

    // --- the worker thread; GLib calls back only here, from g_main_context_iteration() ----------------------------
    enum class State
    {
        starting, // creating the monitor
        ready,    // the monitor exists
        dead,     // the monitor can do nothing more; the worker is ending
        closing   // tearing down: replies and signals are dropped
    };

    void run()
    {
        if (start())
            loop();
        finish();
    }

    bool start()
    {
        if (! gio().ok)
        {
            die();
            return false;
        }
        context = gio().g_main_context_new();
        gio().g_main_context_push_thread_default (context); // the connection, its signals and its replies all run on this thread
        cancellable = gio().g_cancellable_new();
        {
            const std::scoped_lock hold (lock);
            wakeHandle = context;
            cancelHandle = cancellable;
            if (stopping)
                return false;
        }

        // Flatpak sets the address (its D-Bus proxy). "autolaunch:" would make GLib run dbus-launch: never here.
        const auto* env = std::getenv ("DBUS_SESSION_BUS_ADDRESS");
        const std::string address = env != nullptr ? env : "";
        if (address.empty() || address.find ("autolaunch:") != std::string::npos)
        {
            die();
            return false;
        }
        GError* raw = nullptr;
        const auto flags = static_cast<GDBusConnectionFlags> (G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT
                                                              | G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION);
        connection = gio().g_dbus_connection_new_for_address_sync (address.c_str(), flags, nullptr, cancellable, &raw);
        const Error error { raw };
        if (connection == nullptr)
        {
            die();
            return false;
        }
        gio().g_dbus_connection_set_exit_on_close (connection, FALSE);
        closedHandler = gio().g_signal_connect_data (connection, "closed", G_CALLBACK (&Impl::onClosed), this, nullptr, (GConnectFlags) 0);
        ownerWatch = gio().g_dbus_connection_signal_subscribe (connection, busName, busName, "NameOwnerChanged", busPath, portalName,
                                                         G_DBUS_SIGNAL_FLAGS_NONE, &Impl::onOwnerChanged, this, nullptr);
        // Signals are checked against the portal's unique name, so the portal must run before the monitor is asked for
        call (busName, busPath, busName, "StartServiceByName", gio().g_variant_new ("(su)", portalName, 0u), G_DBUS_CALL_FLAGS_NONE,
              &Impl::replied<&Impl::onStarted>);
        return true;
    }

    void loop()
    {
        while (state == State::starting || state == State::ready)
        {
            std::optional<std::string> window;
            {
                const std::scoped_lock hold (lock);
                if (stopping)
                    return;
                window.swap (requested);
            }
            if (window.has_value())
                install (std::move (*window));
            else
                gio().g_main_context_iteration (context, TRUE); // (a wakeup() since the check above returns at once)
        }
    }

    void finish()
    {
        if (connection != nullptr)
        {
            const auto closeMonitor = monitorOpen && ! connectionClosed;
            state = State::closing;
            if (closeMonitor)
            {
                // Ends the monitor and cancels an install still running; a portal that does not answer costs the timeout
                GError* raw = nullptr;
                const Variant reply { gio().g_dbus_connection_call_sync (connection, owner.c_str(), monitorPath.c_str(), monitorIface,
                                                                   "Close", nullptr, nullptr, G_DBUS_CALL_FLAGS_NO_AUTO_START,
                                                                   closeTimeoutMs, nullptr, &raw) };
                const Error error { raw };
            }
            // Cancelled calls complete through this context; replied() drops them while closing
            gio().g_cancellable_cancel (cancellable);
            const auto deadline = std::chrono::steady_clock::now() + drainTime;
            while (pendingCalls > 0 && std::chrono::steady_clock::now() < deadline)
                if (! gio().g_main_context_iteration (context, FALSE))
                    std::this_thread::sleep_for (std::chrono::milliseconds (1));
            // (a call still pending after that keeps only GLib's own references: this context is never run again)
            if (monitorWatch != 0)
                gio().g_dbus_connection_signal_unsubscribe (connection, monitorWatch);
            if (ownerWatch != 0)
                gio().g_dbus_connection_signal_unsubscribe (connection, ownerWatch);
            gio().g_signal_handler_disconnect (connection, closedHandler);
            // The portal drops whatever this connection still had. Closing is asynchronous: GDBus's own thread closes
            // the socket, and its pending close holds the connection until then, so a stuck bus cannot hold this thread.
            // (No callback: the completion would land on this context, which is never run again.)
            if (! connectionClosed)
                gio().g_dbus_connection_close (connection, nullptr, nullptr, nullptr);
            gio().g_object_unref (connection);
            connection = nullptr;
        }

        auto answer = false;
        {
            const std::scoped_lock hold (lock);
            finished = true;
            wakeHandle = nullptr;
            cancelHandle = nullptr;
            answer = requested.has_value() && ! stopping;
            requested.reset();
        }
        if (answer)
            post ({ Event::Kind::unavailable });

        if (context != nullptr)
        {
            gio().g_object_unref (cancellable);
            gio().g_main_context_pop_thread_default (context);
            gio().g_main_context_unref (context);
        }
    }

    // The monitor can do nothing more: say so once, then the loop ends
    void die()
    {
        if (state == State::dead || state == State::closing)
            return;
        state = State::dead;
        monitorOpen = false;
        installPending = false;
        deferredWindow.reset();
        if (! isStopping())
            post ({ Event::Kind::unavailable });
    }

    void call (const char* dest, const char* path, const char* iface, const char* method, GVariant* args, GDBusCallFlags flags,
               GAsyncReadyCallback done)
    {
        ++pendingCalls;
        gio().g_dbus_connection_call (connection, dest, path, iface, method, args, nullptr, flags, defaultTimeout, cancellable, done, this);
    }

    // `reply` is null when the call failed
    template <void (Impl::*handler) (GVariant* reply)>
    static void replied (GObject*, GAsyncResult* result, gpointer user)
    {
        auto& self = *static_cast<Impl*> (user);
        GError* raw = nullptr;
        const Variant reply { gio().g_dbus_connection_call_finish (self.connection, result, &raw) };
        const Error error { raw };
        --self.pendingCalls;
        if (self.state == State::starting || self.state == State::ready)
            (self.*handler) (reply.get());
    }

    void onStarted (GVariant* reply)
    {
        if (! hasType (reply, "(u)"))
        {
            die(); // no portal to start, or the sandbox may not reach it
            return;
        }
        call (busName, busPath, busName, "GetNameOwner", gio().g_variant_new ("(s)", portalName), G_DBUS_CALL_FLAGS_NONE,
              &Impl::replied<&Impl::onOwner>);
    }

    void onOwner (GVariant* reply)
    {
        const char* name = nullptr;
        if (hasType (reply, "(s)"))
            gio().g_variant_get (reply, "(&s)", &name);
        const auto* self = gio().g_dbus_connection_get_unique_name (connection);
        if (name == nullptr || *name == '\0' || self == nullptr || *self != ':')
        {
            die();
            return;
        }
        owner = name;
        // The portal names the monitor <portal path>/update_monitor/<our unique name without ':', '.' as '_'>/<token>.
        // Watching that path before asking for the monitor means its first signal cannot be missed.
        std::string escaped (self + 1);
        std::replace (escaped.begin(), escaped.end(), '.', '_');
        watchMonitor (std::string (portalPath) + "/update_monitor/" + escaped + "/" + handleToken);
        GVariant* token = gio().g_variant_new ("{sv}", "handle_token", gio().g_variant_new ("s", handleToken));
        call (owner.c_str(), portalPath, portalIface, "CreateUpdateMonitor",
              gio().g_variant_new ("(@a{sv})", gio().g_variant_new_array (reinterpret_cast<const GVariantType*> ("{sv}"), &token, 1)),
              G_DBUS_CALL_FLAGS_NO_AUTO_START, &Impl::replied<&Impl::onCreated>);
    }

    void watchMonitor (std::string path)
    {
        if (monitorWatch != 0)
            gio().g_dbus_connection_signal_unsubscribe (connection, monitorWatch);
        monitorPath = std::move (path);
        monitorWatch = gio().g_dbus_connection_signal_subscribe (connection, owner.c_str(), monitorIface, nullptr, monitorPath.c_str(),
                                                           nullptr, G_DBUS_SIGNAL_FLAGS_NONE, &Impl::onMonitorSignal, this, nullptr);
    }

    void onCreated (GVariant* reply)
    {
        const char* path = nullptr;
        if (hasType (reply, "(o)"))
            gio().g_variant_get (reply, "(&o)", &path);
        if (path == nullptr)
        {
            die();
            return;
        }
        if (monitorPath != path)
            watchMonitor (path); // a portal that ignored the token (it signals nothing before its first poll)
        monitorOpen = true;
        state = State::ready;
        if (deferredWindow.has_value())
        {
            sendUpdate (*deferredWindow);
            deferredWindow.reset();
        }
    }

    void install (std::string window)
    {
        if (installPending)
            return; // one at a time (the portal would answer "Already installing")
        installPending = true;
        if (state == State::ready)
            sendUpdate (window);
        else
            deferredWindow = std::move (window); // the monitor is still being created
    }

    void sendUpdate (const std::string& window)
    {
        call (owner.c_str(), monitorPath.c_str(), monitorIface, "Update",
              gio().g_variant_new ("(s@a{sv})", window.c_str(), gio().g_variant_new_array (reinterpret_cast<const GVariantType*> ("{sv}"), nullptr, 0)),
              G_DBUS_CALL_FLAGS_NO_AUTO_START, &Impl::replied<&Impl::onUpdateReply>);
    }

    // The reply only says whether the portal started the install; the outcome comes as Progress, possibly before it
    void onUpdateReply (GVariant* reply)
    {
        if (reply != nullptr || ! installPending)
            return;
        installPending = false;
        post ({ Event::Kind::failed });
    }

    void settle (Event::Kind kind)
    {
        installPending = false;
        post ({ kind });
    }

    void onUpdateAvailable (GVariant* info)
    {
        Event e { Event::Kind::commits };
        e.runningCommit = lookupString (info, "running-commit");
        e.localCommit = lookupString (info, "local-commit");
        e.remoteCommit = lookupString (info, "remote-commit");
        post (std::move (e));
    }

    void onProgress (GVariant* info)
    {
        unsigned int status = 0;
        if (! installPending || ! lookupUInt (info, "status", status))
            return; // only the install this monitor asked for
        switch (status)
        {
            case statusRunning:
            {
                unsigned int op = 0, ops = 0, progress = 0;
                const auto known = lookupUInt (info, "op", op) && lookupUInt (info, "n_ops", ops) && lookupUInt (info, "progress", progress);
                Event e { Event::Kind::progress };
                e.percent = overallPercent (known, op, ops, progress);
                post (std::move (e));
                return;
            }
            case statusEmpty:  settle (Event::Kind::empty); return;
            case statusDone:   settle (Event::Kind::done); return;
            case statusFailed: settle (Event::Kind::failed); return;
            default:           return; // a status newer than this code: the install is still pending
        }
    }

    static void onMonitorSignal (GDBusConnection*, const gchar* sender, const gchar* path, const gchar*, const gchar* member,
                                 GVariant* args, gpointer user)
    {
        auto& self = *static_cast<Impl*> (user);
        // A unicast signal reaches this connection whatever the match rule: only the portal's own monitor counts
        if ((self.state != State::starting && self.state != State::ready) || sender == nullptr || path == nullptr
            || member == nullptr || self.owner != sender || self.monitorPath != path || ! hasType (args, "(a{sv})"))
            return;
        const Variant info { gio().g_variant_get_child_value (args, 0) };
        if (std::string_view (member) == "UpdateAvailable")
            self.onUpdateAvailable (info.get());
        else if (std::string_view (member) == "Progress")
            self.onProgress (info.get());
    }

    static void onOwnerChanged (GDBusConnection*, const gchar* sender, const gchar*, const gchar*, const gchar*, GVariant* args,
                                gpointer user)
    {
        auto& self = *static_cast<Impl*> (user);
        if (self.owner.empty() || sender == nullptr || std::string_view (sender) != busName || ! hasType (args, "(sss)"))
            return;
        const char *name = nullptr, *from = nullptr, *to = nullptr;
        gio().g_variant_get (args, "(&s&s&s)", &name, &from, &to);
        // The monitor lived in the old owner; a portal started again knows nothing of it
        if (std::string_view (name) == portalName && self.owner == from && self.owner != to)
            self.die();
    }

    static void onClosed (GDBusConnection*, gboolean, GError*, gpointer user)
    {
        auto& self = *static_cast<Impl*> (user);
        self.connectionClosed = true;
        self.die();
    }

    // Owned by the message thread; the worker reaches it only through `target`
    std::shared_ptr<std::function<void (Event)>> callback;
    const std::weak_ptr<std::function<void (Event)>> target;

    // Shared between the threads, under `lock`
    std::mutex lock;
    bool stopping = false, finished = false;
    std::optional<std::string> requested;
    GMainContext* wakeHandle = nullptr;
    GCancellable* cancelHandle = nullptr;

    // Worker thread only
    GMainContext* context = nullptr;
    GCancellable* cancellable = nullptr;
    GDBusConnection* connection = nullptr;
    gulong closedHandler = 0;
    guint ownerWatch = 0, monitorWatch = 0;
    int pendingCalls = 0;
    State state = State::starting;
    bool monitorOpen = false, connectionClosed = false, installPending = false;
    std::string owner, monitorPath;
    std::optional<std::string> deferredWindow;

    std::thread thread; // last: it starts once everything above exists
};

UpdateMonitor::UpdateMonitor (std::function<void (Event)> onEvent) : impl (std::make_unique<Impl> (std::move (onEvent))) {}

UpdateMonitor::~UpdateMonitor() = default;

void UpdateMonitor::install (std::string parentWindow)
{
    impl->request (std::move (parentWindow));
}
} // namespace lynx::flatpak

#endif

#include "ui/NsmClient.h"
#include "engine/SafeText.h"

#include "core/NsmProtocol.h"
#include "platform/CrashGuard.h"
#include "ui/MainComponent.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <memory>

#if ! JUCE_WINDOWS
 #include <unistd.h>
#endif

namespace lynx
{
namespace
{
class Client final : private juce::Thread,
                     private juce::Timer
{
public:
    Client (MainComponent& u, nsm::Url where) : juce::Thread ("NSM client"), ui (u), url (std::move (where)) {}

    bool start()
    {
        if (! socket.bindToPort (0))
            return false;
        startThread();
        juce::String exe = juce::SystemStats::getEnvironmentVariable ("APPIMAGE", {});
        exe = exe.isNotEmpty() ? juce::File (exe).getFileName() : juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFileName();
       #if JUCE_WINDOWS
        const auto pid = 0;
       #else
        const auto pid = (std::int32_t) ::getpid();
       #endif
        send (nsm::announce (exe.toStdString(), pid));
        crashguard::note ("NSM: announced to " + url.host + ":" + std::to_string (url.port));
        return true;
    }

    ~Client() override
    {
        stopTimer();
        alive->store (false);
        signalThreadShouldExit();
        socket.shutdown();
        stopThread (2000);
    }

private:
    void send (const nsm::Message& m)
    {
        const auto bytes = nsm::encode (m);
        socket.write (lynx::utf8text::toJuce (url.host), url.port, bytes.data(), (int) bytes.size());
    }

    void run() override
    {
        std::vector<std::uint8_t> buffer (nsm::maxPacket);
        while (! threadShouldExit())
        {
            if (socket.waitUntilReady (true, 200) != 1)
                continue;
            const auto n = socket.read (buffer.data(), (int) buffer.size(), false);
            if (n <= 0)
                continue;
            const auto message = nsm::decode (buffer.data(), (std::size_t) n);
            if (! message)
                continue;
            const auto event = nsm::read (*message);
            if (event.kind == nsm::Event::Kind::none)
                continue;
            juce::MessageManager::callAsync ([this, flag = alive, event] {
                if (flag->load())
                    handle (event);
            });
        }
    }

    // message thread
    void handle (const nsm::Event& e)
    {
        using K = nsm::Event::Kind;
        auto flag = alive;
        switch (e.kind)
        {
            case K::announced:
                crashguard::note ("NSM: " + e.text + " accepted LYNX SHARE");
                break;
            case K::refused:
                crashguard::note ("NSM: refused: " + e.text);
                break;
            case K::open:
            {
                const juce::File file (lynx::utf8text::toJuce (nsm::projectFile (e.path)));
                crashguard::note ("NSM: open " + file.getFullPathName().toStdString());
                ui.nsmOpen (file, [this, flag] (bool ok, juce::String words) {
                    if (! flag->load())
                        return;
                    send (ok ? nsm::reply ("/nsm/client/open", words.toStdString()) : nsm::error ("/nsm/client/open", nsm::errBadProject, words.toStdString()));
                    lastDirty = -1; // (say it again after the open)
                    startTimer (500);
                });
                break;
            }
            case K::save:
                ui.nsmSave ([this, flag] (bool ok, juce::String words) {
                    if (! flag->load())
                        return;
                    send (ok ? nsm::reply ("/nsm/client/save", words.toStdString()) : nsm::error ("/nsm/client/save", nsm::errSaveFailed, words.toStdString()));
                    timerCallback();
                });
                break;
            case K::loaded:
            case K::none:
                break;
        }
    }

    // unsaved changes, as they come and go
    void timerCallback() override
    {
        const int now = ui.nsmDirty() ? 1 : 0;
        if (now == lastDirty)
            return;
        lastDirty = now;
        send (nsm::dirty (now == 1));
    }

    MainComponent& ui;
    nsm::Url url;
    juce::DatagramSocket socket { false };
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    int lastDirty = -1;
};

std::unique_ptr<Client>& client()
{
    static std::unique_ptr<Client> c;
    return c;
}
} // namespace

bool startNsmClient (MainComponent& ui)
{
    const auto value = juce::SystemStats::getEnvironmentVariable ("NSM_URL", {});
    if (value.isEmpty() || client() != nullptr)
        return false;
    const auto url = nsm::parseUrl (value.toStdString());
    if (! url)
        return false;
    auto c = std::make_unique<Client> (ui, *url);
    if (! c->start())
        return false;
    client() = std::move (c);
    return true;
}

void stopNsmClient() { client().reset(); }

bool nsmActive() { return client() != nullptr; }
} // namespace lynx

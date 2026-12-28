#include "engine/LiveLink.h"
#include "core/Offline.h"
#include "core/Utf8Text.h"
#include "core/WsFrames.h"
#include "platform/CvWait.h"

#include <chrono>
#include <cstring>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <optional>
#include <random>
#include <utility>

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <winhttp.h>
#else
 #include <dlfcn.h>
 #include <poll.h>
#endif

namespace lynx::livelink
{
namespace
{
constexpr int invalidTextCode = 1007; // RFC 6455: invalid frame payload data
constexpr const char* invalidTextReason = "the relay sent a text message that is not UTF-8";

bool textIsUtf8 (const std::vector<std::uint8_t>& message)
{
    return utf8text::valid (std::string_view (reinterpret_cast<const char*> (message.data()), message.size()));
}
} // namespace

void Connection::push (Event e)
{
    const std::lock_guard<std::mutex> g (lock);
    incoming.push_back (std::move (e));
}

bool Connection::next (std::pair<bool, std::vector<std::uint8_t>>& out, int waitMs)
{
    std::unique_lock<std::mutex> g (lock);
    if (outgoing.empty() && waitMs > 0)
        cvwait::waitFor (wake, g, std::chrono::milliseconds (waitMs), [this] { return ! outgoing.empty() || stopping.load(); }); // (round 190la: platform/CvWait.h)
    if (outgoing.empty())
        return false;
    out = std::move (outgoing.front());
    outgoing.pop_front();
    outgoingBytes -= out.second.size();
    return true;
}

void Connection::send (std::vector<std::uint8_t> message)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        outgoingBytes += message.size();
        outgoing.push_back ({ true, std::move (message) });
    }
    wake.notify_all();
}

void Connection::sendText (const std::string& text)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        outgoingBytes += text.size();
        outgoing.push_back ({ false, std::vector<std::uint8_t> (text.begin(), text.end()) });
    }
    wake.notify_all();
}

std::size_t Connection::queuedBytes() const
{
    const std::lock_guard<std::mutex> g (lock);
    return outgoingBytes;
}

std::vector<Event> Connection::events()
{
    const std::lock_guard<std::mutex> g (lock);
    std::vector<Event> out;
    out.swap (incoming);
    return out;
}

void Connection::open (const std::string& url, const std::string& token, const std::string& userAgent)
{
    close();
    {
        // what the previous connection still had to say (its own "closed" above all) is not about this one: a session
        // started right after another one ended would otherwise end at once with "connection lost" (round 190ah)
        const std::lock_guard<std::mutex> g (lock);
        incoming.clear();
    }
    if (offline::enabled()) // (the callers check available() first: this is the last line)
    {
        state = 3;
        return;
    }
    stopping = false;
    state = 1;
    reader = std::thread ([this, url, token, userAgent] { run (url, token, userAgent); });
}

#if defined(_WIN32)
// ---------------------------------------------------------------------------------------------------------------------
// WinHTTP (Windows 8 and later): the system's TLS, proxy settings and certificate store

struct Connection::Impl
{
    HINTERNET session = nullptr, connection = nullptr, socket = nullptr;
    std::mutex handles;
    std::atomic<bool> readerDone { false };
};

namespace
{
std::wstring widen (const std::string& s)
{
    if (s.empty())
        return {};
    const int n = MultiByteToWideChar (CP_UTF8, 0, s.data(), (int) s.size(), nullptr, 0);
    std::wstring w ((std::size_t) n, L'\0');
    MultiByteToWideChar (CP_UTF8, 0, s.data(), (int) s.size(), w.data(), n);
    return w;
}
} // namespace

Connection::Connection() : impl (std::make_unique<Impl>()) {}

bool Connection::available (std::string* why)
{
    if (offline::enabled()) // no connection at all (round 190nx)
    {
        if (why != nullptr)
            *why = offline::whyShort;
        return false;
    }
    return true;
}

void Connection::run (std::string url, std::string token, std::string userAgent)
{
    auto fail = [this] (int code, const std::string& why) {
        state = 3;
        Event e;
        e.type = Event::Type::closed;
        e.code = code;
        e.text = why;
        push (std::move (e));
        impl->readerDone = true;
    };
    bool secure = url.rfind ("wss://", 0) == 0;
    if (url.rfind ("wss://", 0) == 0)
        url = "https://" + url.substr (6);
    else if (url.rfind ("ws://", 0) == 0)
        url = "http://" + url.substr (5);
    auto wurl = widen (url);
    URL_COMPONENTS parts {};
    parts.dwStructSize = sizeof parts;
    wchar_t host[256] = {}, path[2048] = {};
    parts.lpszHostName = host;
    parts.dwHostNameLength = 256;
    parts.lpszUrlPath = path;
    parts.dwUrlPathLength = 2048;
    if (! WinHttpCrackUrl (wurl.c_str(), 0, 0, &parts))
        return fail (0, "bad relay address");

    auto ua = widen (userAgent);
    HINTERNET session = WinHttpOpen (ua.c_str(), 4 /* WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY (8.1+) */, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session == nullptr)
        session = WinHttpOpen (ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session == nullptr)
        return fail (0, "WinHTTP is not available");
    WinHttpSetTimeouts (session, 10000, 15000, 30000, 0); // (receive: no limit, the relay pings every 25 s)
    HINTERNET connection = WinHttpConnect (session, host, parts.nPort, 0);
    HINTERNET request = connection == nullptr ? nullptr
                                              : WinHttpOpenRequest (connection, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                                    secure ? WINHTTP_FLAG_SECURE : 0);
    auto cleanup = [&] {
        if (request != nullptr)
            WinHttpCloseHandle (request);
        if (connection != nullptr)
            WinHttpCloseHandle (connection);
        WinHttpCloseHandle (session);
    };
    if (request == nullptr || ! WinHttpSetOption (request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0))
    {
        cleanup();
        return fail (0, "could not open the connection");
    }
    const auto headers = widen ("Authorization: Bearer " + token + "\r\nSec-WebSocket-Protocol: lynx-relay.v1\r\n");
    if (! WinHttpSendRequest (request, headers.c_str(), (DWORD) -1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || ! WinHttpReceiveResponse (request, nullptr))
    {
        const auto err = GetLastError();
        cleanup();
        return fail (0, "no connection to the relay (" + std::to_string (err) + ")");
    }
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders (request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    if (status != 101)
    {
        cleanup();
        return fail ((int) status, "the relay refused the connection");
    }
    HINTERNET socket = WinHttpWebSocketCompleteUpgrade (request, 0);
    WinHttpCloseHandle (request);
    request = nullptr;
    if (socket == nullptr)
    {
        cleanup();
        return fail (0, "the WebSocket upgrade failed");
    }
    {
        const std::lock_guard<std::mutex> g (impl->handles);
        impl->session = session;
        impl->connection = connection;
        impl->socket = socket;
    }
    state = 2;
    push ({ Event::Type::opened, {}, {}, 0 });

    writer = std::thread ([this, socket] {
        std::pair<bool, std::vector<std::uint8_t>> m;
        while (! stopping.load())
            if (next (m, 200))
            {
                const auto type = m.first ? WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE : WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE;
                if (WinHttpWebSocketSend (socket, type, m.second.empty() ? nullptr : m.second.data(), (DWORD) m.second.size()) != NO_ERROR)
                    break;
            }
    });

    std::vector<std::uint8_t> message, buffer (65536);
    Event closed;
    closed.type = Event::Type::closed;
    for (;;)
    {
        DWORD read = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE type {};
        const auto err = WinHttpWebSocketReceive (socket, buffer.data(), (DWORD) buffer.size(), &read, &type);
        if (err != NO_ERROR)
        {
            closed.text = stopping ? "closed" : "connection lost (" + std::to_string (err) + ")";
            break;
        }
        if (message.size() + read > (4u << 20)) // (round 195o: at most 4 MiB a message, as on Linux and macOS)
        {
            WinHttpWebSocketShutdown (socket, 1009, nullptr, 0);
            closed.code = 1009;
            closed.text = "message too big";
            break;
        }
        message.insert (message.end(), buffer.begin(), buffer.begin() + read);
        if (type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE)
        {
            push ({ Event::Type::binary, std::move (message), {}, 0 });
            message.clear();
        }
        else if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE)
        {
            if (! textIsUtf8 (message))
            {
                // round 190wx (W6-I-2): a text frame that is not UTF-8 ends the link (RFC 6455 §8.1: close 1007)
                WinHttpWebSocketShutdown (socket, invalidTextCode, nullptr, 0);
                closed.code = invalidTextCode;
                closed.text = invalidTextReason;
                break;
            }
            push ({ Event::Type::text, {}, std::string (message.begin(), message.end()), 0 });
            message.clear();
        }
        else if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)
        {
            USHORT code = 0;
            char reason[128] = {};
            DWORD length = 0;
            WinHttpWebSocketQueryCloseStatus (socket, &code, reason, sizeof reason, &length);
            closed.code = code;
            closed.text.assign (reason, length);
            break;
        }
        // (fragments: keep reading)
    }
    state = 3;
    stopping = true;
    wake.notify_all();
    if (writer.joinable())
        writer.join();
    push (std::move (closed));
    impl->readerDone = true;
}

void Connection::close()
{
    if (! reader.joinable())
        return;
    stopping = true;
    wake.notify_all();
    {
        const std::lock_guard<std::mutex> g (impl->handles);
        if (impl->socket != nullptr)
            WinHttpWebSocketShutdown (impl->socket, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0);
    }
    // the relay answers the close at once; if it does not, closing the handle ends the pending receive
    for (int i = 0; i < 40 && ! impl->readerDone.load(); ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (50));
    {
        const std::lock_guard<std::mutex> g (impl->handles);
        if (impl->socket != nullptr)
            WinHttpCloseHandle (impl->socket);
        impl->socket = nullptr;
    }
    reader.join();
    const std::lock_guard<std::mutex> g (impl->handles);
    if (impl->connection != nullptr)
        WinHttpCloseHandle (impl->connection);
    if (impl->session != nullptr)
        WinHttpCloseHandle (impl->session);
    impl->connection = impl->session = nullptr;
    impl->readerDone = false;
    state = 0;
}

#else
// ---------------------------------------------------------------------------------------------------------------------
// libcurl's WebSocket API (7.86+, on by default since 8.11), loaded at run time: the distribution's TLS and CA store,
// and LYNX SHARE still starts on a system without it (the Session menu then says why).

namespace
{
struct CurlWsFrame
{
    int age, flags;
    long long offset, bytesleft;
    std::size_t len;
};
constexpr int wsText = 1 << 0, wsBinary = 1 << 1, wsCont = 1 << 2, wsClose = 1 << 3;
constexpr int optUrl = 10002, optUserAgent = 10018, optHttpHeader = 10023, optConnectTimeout = 78, optNoSignal = 99, optConnectOnly = 141;
constexpr int optWriteData = 10001, optWriteFunction = 20011, optPostFields = 10015, optPostFieldSize = 60, optCustomRequest = 10036, optTimeout = 13;
constexpr int infoResponseCode = 0x200000 + 2, infoActiveSocket = 0x500000 + 44;
constexpr int curlOk = 0, curlAgain = 81;
constexpr int optHttpVersion = 84, httpVersion11 = 2; // (round 195o: the own WebSocket speaks HTTP/1.1 on the TLS stream)

// the start of curl_version_info_data (curl/curl.h: the same since age 0): what the own WebSocket needs to know
struct CurlVersionInfo
{
    int age;
    const char* version;
    unsigned int versionNum;
    const char* host;
    int features;
    const char* sslVersion;
    long sslVersionNum;
    const char* libzVersion;
    const char* const* protocols;
};

struct Curl
{
    void* lib = nullptr;
    void* (*easyInit)() = nullptr;
    int (*setopt) (void*, int, ...) = nullptr;
    int (*perform) (void*) = nullptr;
    void (*cleanup) (void*) = nullptr;
    int (*getinfo) (void*, int, ...) = nullptr;
    void* (*slistAppend) (void*, const char*) = nullptr;
    void (*slistFree) (void*) = nullptr;
    int (*wsRecv) (void*, void*, std::size_t, std::size_t*, const CurlWsFrame**) = nullptr;
    int (*wsSend) (void*, const void*, std::size_t, std::size_t*, long long, unsigned int) = nullptr;
    const char* (*strerror) (int) = nullptr;
    int (*easySend) (void*, const void*, std::size_t, std::size_t*) = nullptr;
    int (*easyRecv) (void*, void*, std::size_t, std::size_t*) = nullptr;
    const CurlVersionInfo* (*versionInfo) (int) = nullptr;
    std::string why;
    // round 195o: this libcurl has no WebSockets (Ubuntu 24.04's 8.5, Debian 12, Ubuntu 22.04): LYNX's own WebSocket runs
    // over curl's TLS connection instead (core/WsFrames.h). Its symbols curl_ws_recv / curl_ws_send are there all the same,
    // so only the list of protocols tells
    bool own = false;

    Curl()
    {
        for (const char* name : { "libcurl.so.4", "libcurl.so", "libcurl-gnutls.so.4", "libcurl.4.dylib", "/usr/lib/libcurl.4.dylib" })
            if ((lib = dlopen (name, RTLD_NOW | RTLD_LOCAL)) != nullptr)
                break;
        if (lib == nullptr)
        {
            why = "libcurl is not installed";
            return;
        }
        auto sym = [this] (auto& f, const char* name) { f = reinterpret_cast<std::remove_reference_t<decltype (f)>> (dlsym (lib, name)); };
        sym (easyInit, "curl_easy_init");
        sym (setopt, "curl_easy_setopt");
        sym (perform, "curl_easy_perform");
        sym (cleanup, "curl_easy_cleanup");
        sym (getinfo, "curl_easy_getinfo");
        sym (slistAppend, "curl_slist_append");
        sym (slistFree, "curl_slist_free_all");
        sym (wsRecv, "curl_ws_recv");
        sym (wsSend, "curl_ws_send");
        sym (strerror, "curl_easy_strerror");
        sym (easySend, "curl_easy_send");
        sym (easyRecv, "curl_easy_recv");
        sym (versionInfo, "curl_version_info");
        bool wss = false;
        if (versionInfo != nullptr)
            if (const auto* v = versionInfo (0); v != nullptr && v->protocols != nullptr)
                for (auto* p = v->protocols; *p != nullptr; ++p)
                    wss = wss || std::strcmp (*p, "wss") == 0;
        // round 195o: the own WebSocket is used wherever curl can carry it (curl_easy_send / curl_easy_recv, curl 7.18.2 on),
        // also where curl has WebSockets of its own: curl's queues every pong it owes without a bound (a relay that pings
        // without a pause grew LYNX by 1.0 GB on 0.1.35.1 and 1.5 GB on curl 8.18, run 52294411109), and one implementation
        // is one set of limits (4 MiB a message, one pong due, the heartbeat answered under an upload). Test switch, with
        // LYNX_TEST_MODE=1 only: LYNX_WS_CURL=1 uses curl's WebSockets where there are any (the comparison rows)
        const auto* curlWs = std::getenv ("LYNX_WS_CURL");
        const auto* test = std::getenv ("LYNX_TEST_MODE");
        const bool curlForced = curlWs != nullptr && std::strcmp (curlWs, "1") == 0 && test != nullptr && std::strcmp (test, "1") == 0;
        const bool canOwn = easySend != nullptr && easyRecv != nullptr;
        const bool canCurl = wss && wsRecv != nullptr && wsSend != nullptr;
        own = canOwn && ! (curlForced && canCurl);
        if (! canOwn && ! canCurl)
            why = "this system's libcurl is too old for live sessions (7.18.2 or later is needed)";
    }
    bool ok() const
    {
        return lib != nullptr && easyInit != nullptr && setopt != nullptr && perform != nullptr && getinfo != nullptr
            && (own ? easySend != nullptr && easyRecv != nullptr : wsRecv != nullptr && wsSend != nullptr);
    }
};

Curl& curl()
{
    static Curl c;
    return c;
}
} // namespace

struct Connection::Impl
{
};

Connection::Connection() : impl (std::make_unique<Impl>()) {}

bool Connection::available (std::string* why)
{
    if (offline::enabled()) // no connection at all (round 190nx)
    {
        if (why != nullptr)
            *why = offline::whyShort;
        return false;
    }
    if (why != nullptr)
        *why = curl().why;
    return curl().ok();
}

void Connection::run (std::string url, std::string token, std::string userAgent)
{
    auto& c = curl();
    auto closedEvent = [this] (int code, const std::string& why) {
        state = 3;
        Event e;
        e.type = Event::Type::closed;
        e.code = code;
        e.text = why;
        push (std::move (e));
    };
    if (! c.ok())
        return closedEvent (0, c.why);
    if (c.own)
        return runOwn (std::move (url), std::move (token), std::move (userAgent));
    void* h = c.easyInit();
    if (h == nullptr)
        return closedEvent (0, "curl_easy_init failed");
    void* headers = nullptr;
    headers = c.slistAppend (headers, ("Authorization: Bearer " + token).c_str());
    headers = c.slistAppend (headers, "Sec-WebSocket-Protocol: lynx-relay.v1");
    c.setopt (h, optUrl, url.c_str());
    c.setopt (h, optUserAgent, userAgent.c_str());
    c.setopt (h, optHttpHeader, headers);
    c.setopt (h, optConnectTimeout, 15L);
    c.setopt (h, optNoSignal, 1L);
    c.setopt (h, optConnectOnly, 2L); // (2 = WebSocket: the upgrade, then curl_ws_recv / curl_ws_send)
    const auto rc = c.perform (h);
    if (rc != curlOk)
    {
        long status = 0;
        c.getinfo (h, infoResponseCode, &status);
        const std::string why = c.strerror != nullptr ? c.strerror (rc) : "error " + std::to_string (rc);
        c.cleanup (h);
        c.slistFree (headers);
        return closedEvent (status > 0 && status != 101 ? (int) status : 0, why);
    }
    int fd = -1;
    c.getinfo (h, infoActiveSocket, &fd);
    state = 2;
    push ({ Event::Type::opened, {}, {}, 0 });

    std::vector<std::uint8_t> message, buffer (65536);
    int messageFlags = 0;
    Event closed;
    closed.type = Event::Type::closed;
    bool done = false;
    while (! done && ! stopping.load())
    {
        // writes first (everything queued), then whatever arrived
        std::pair<bool, std::vector<std::uint8_t>> m;
        while (! done && next (m, 0))
        {
            std::size_t off = 0;
            const unsigned flags = m.first ? wsBinary : wsText;
            while ((off < m.second.size() || (m.second.empty() && off == 0)) && ! stopping.load())
            {
                std::size_t sent = 0;
                const auto r = c.wsSend (h, m.second.data() + off, m.second.size() - off, &sent, 0, flags);
                off += sent;
                if (r == curlAgain)
                {
                    pollfd p { fd, POLLOUT, 0 };
                    ::poll (&p, 1, 50);
                    continue;
                }
                if (r != curlOk)
                {
                    closed.text = "send failed";
                    done = true;
                    break;
                }
                // round 190oh: a frame curl took only part of (the socket's buffer is full: a message over ~64 KiB over
                // TLS to a far relay) goes on with the rest, the same frame and flags. Leaving it half-sent made the
                // next message fail (curl error 43), the link closed and a guest's upload started again from its
                // first piece, for ever (seen from this PC on relay.lynx-share.com; never from a relay close by)
                if (off >= m.second.size())
                    break;
                pollfd p { fd, POLLOUT, 0 };
                ::poll (&p, 1, 50);
            }
        }
        pollfd p { fd, POLLIN, 0 };
        // (the poll is only the wait: curl is asked every time, because what arrived together with the upgrade's answer
        // or inside an already-read TLS record sits in curl's buffer and never makes the socket readable — the relay's
        // "welcome" was lost that way when the relay was near, round 190ah)
        ::poll (&p, 1, 10);
        for (;;)
        {
            std::size_t got = 0;
            const CurlWsFrame* meta = nullptr;
            const auto r = c.wsRecv (h, buffer.data(), buffer.size(), &got, &meta);
            if (r == curlAgain)
                break;
            if (r != curlOk || meta == nullptr)
            {
                closed.text = "connection lost";
                done = true;
                break;
            }
            if ((meta->flags & wsClose) != 0)
            {
                closed.code = got >= 2 ? (buffer[0] << 8 | buffer[1]) : 1000;
                if (got > 2)
                    closed.text.assign ((const char*) buffer.data() + 2, got - 2);
                done = true;
                break;
            }
            if ((meta->flags & (wsText | wsBinary)) == 0)
                continue; // (pings: curl answers them)
            messageFlags = meta->flags;
            // round 195o: one message holds at most 4 MiB (the relay passes 1 MiB frames, LYNX sends 512 KiB parts): a
            // server that sends more is closed with 1009 before memory grows with it (0.1.35.1 kept appending)
            if (message.size() + got > (4u << 20))
            {
                std::size_t sent = 0;
                const std::uint8_t code[2] = { 0x03, 0xF1 }; // 1009
                c.wsSend (h, code, 2, &sent, 0, wsClose);
                closed.code = 1009;
                closed.text = "message too big";
                done = true;
                break;
            }
            message.insert (message.end(), buffer.begin(), buffer.begin() + (long) got);
            if (meta->bytesleft == 0 && (meta->flags & wsCont) == 0)
            {
                if ((messageFlags & wsBinary) != 0)
                    push ({ Event::Type::binary, std::move (message), {}, 0 });
                else if (! textIsUtf8 (message))
                {
                    // round 190wx (W6-I-2): a text frame that is not UTF-8 ends the link (RFC 6455 §8.1: close 1007)
                    std::size_t sent = 0;
                    const std::uint8_t code[2] = { (std::uint8_t) (invalidTextCode >> 8), (std::uint8_t) (invalidTextCode & 0xff) };
                    c.wsSend (h, code, 2, &sent, 0, wsClose);
                    closed.code = invalidTextCode;
                    closed.text = invalidTextReason;
                    done = true;
                    break;
                }
                else
                    push ({ Event::Type::text, {}, std::string (message.begin(), message.end()), 0 });
                message.clear();
            }
        }
    }
    if (stopping.load())
    {
        std::size_t sent = 0;
        const std::uint8_t normal[2] = { 0x03, 0xE8 }; // 1000
        c.wsSend (h, normal, 2, &sent, 0, wsClose);
        closed.text = "closed";
    }
    c.cleanup (h);
    c.slistFree (headers);
    state = 3;
    push (std::move (closed));
}

// Round 195o: the same link where libcurl has no WebSockets: curl opens the connection (TLS, the system's certificates,
// proxies) and stops there (CONNECT_ONLY = 1); the upgrade and the frames are core/WsFrames.h over curl_easy_send /
// curl_easy_recv. What the session sees is the same as with curl's WebSockets: opened, text, binary, closed (with the
// relay's close code, or the HTTP status of a refused upgrade).
void Connection::runOwn (std::string url, std::string token, std::string userAgent)
{
    auto& c = curl();
    auto closedEvent = [this] (int code, const std::string& why) {
        state = 3;
        Event e;
        e.type = Event::Type::closed;
        e.code = code;
        e.text = why;
        push (std::move (e));
    };
    const auto parsed = wsframes::parseUrl (url);
    if (! parsed)
        return closedEvent (0, "not a WebSocket address");
    void* h = c.easyInit();
    if (h == nullptr)
        return closedEvent (0, "curl_easy_init failed");
    const auto connectUrl = parsed->scheme + "://" + parsed->host + parsed->target;
    c.setopt (h, optUrl, connectUrl.c_str());
    c.setopt (h, optConnectTimeout, 15L);
    c.setopt (h, optNoSignal, 1L);
    c.setopt (h, optHttpVersion, (long) httpVersion11); // (no HTTP/2 by ALPN: the upgrade is an HTTP/1.1 request)
    c.setopt (h, optConnectOnly, 1L);
    if (const auto rc = c.perform (h); rc != curlOk)
    {
        const std::string why = c.strerror != nullptr ? c.strerror (rc) : "error " + std::to_string (rc);
        c.cleanup (h);
        return closedEvent (0, why);
    }
    int fd = -1;
    c.getinfo (h, infoActiveSocket, &fd);

    // everything written goes through one queue of whole frames, sent in order. A frame half on its way stays where it is
    // (OpenSSL wants a write that could not finish retried with the same buffer) and nothing is put in front of it
    std::deque<std::vector<std::uint8_t>> out;
    std::size_t outAt = 0; // (bytes of out.front() already sent)
    // round 195o: the answer to a ping waits here, one at a time: a server that pings without a pause replaces it (only
    // its last ping is answered, as RFC 6455 §5.5.3 allows), so the queue cannot grow with the pings
    std::optional<std::vector<std::uint8_t>> pongDue;
    std::random_device seed;
    std::mt19937 random (seed() ^ (std::uint32_t) std::chrono::steady_clock::now().time_since_epoch().count());
    auto mask = [&random] {
        std::array<std::uint8_t, 4> m {};
        const auto v = random();
        for (int i = 0; i < 4; ++i)
            m[(std::size_t) i] = (std::uint8_t) (v >> (8 * i));
        return m;
    };
    auto queueFrame = [&] (wsframes::Opcode op, const std::uint8_t* data, std::size_t size) {
        out.push_back (wsframes::clientFrame (op, data, size, mask()));
    };
    auto halfSent = [&] { return outAt > 0; };
    // one try at the front frame: 1 sent something, 0 the socket is full, -1 the connection broke. A pong due goes right
    // after the frame on its way, ahead of the whole frames that wait (control frames may go between frames, RFC 6455
    // §5.4): the relay's heartbeat (aiohttp, 25 s, closes after 12.5 s without the pong) stays on time under a media burst
    auto sendSome = [&] {
        if (pongDue && outAt == 0)
        {
            out.push_front (wsframes::clientFrame (wsframes::pong, pongDue->data(), pongDue->size(), mask()));
            pongDue.reset();
        }
        if (out.empty())
            return 1;
        auto& f = out.front();
        std::size_t sent = 0;
        const auto r = c.easySend (h, f.data() + outAt, f.size() - outAt, &sent);
        outAt += sent;
        if (outAt == f.size())
            out.pop_front(), outAt = 0;
        if (r == curlAgain || (r == curlOk && sent == 0))
            return 0;
        return r == curlOk ? 1 : -1;
    };
    // writes what is queued; false when the connection broke. While the socket is full it waits (50 ms at a time) and
    // reads what arrives meanwhile, so a ping is seen and answered during a long upload (receiveWhileWaiting: below)
    std::function<void()> receiveWhileWaiting;
    bool flushing = false, done = false; // (done: the link is over, a close went out or came in: nothing more is written)
    auto flush = [&] (bool wait) {
        const bool outer = ! std::exchange (flushing, true);
        while ((! out.empty() || pongDue) && ! stopping.load() && ! done)
        {
            const auto r = sendSome();
            if (r < 0)
            {
                flushing = ! outer;
                return false;
            }
            if (r == 0)
            {
                if (! wait)
                    break;
                pollfd p { fd, (short) (POLLOUT | POLLIN), 0 };
                ::poll (&p, 1, 50);
                if ((p.revents & POLLIN) != 0 && outer && receiveWhileWaiting)
                    receiveWhileWaiting();
            }
        }
        flushing = ! outer;
        return true;
    };
    // the same until a moment (also while stopping); true when everything went
    auto flushUntil = [&] (std::chrono::steady_clock::time_point until) {
        while (! out.empty() && std::chrono::steady_clock::now() < until)
        {
            const auto r = sendSome();
            if (r < 0)
                return false;
            if (r == 0)
            {
                pollfd p { fd, POLLOUT, 0 };
                ::poll (&p, 1, 20);
            }
        }
        return out.empty();
    };

    // the upgrade
    std::uint8_t nonce[16];
    for (auto& b : nonce)
        b = (std::uint8_t) random();
    const auto key = wsframes::base64 (nonce, sizeof (nonce));
    const auto request = wsframes::upgradeRequest (*parsed, key, { "Authorization: Bearer " + token, "Sec-WebSocket-Protocol: lynx-relay.v1" }, userAgent);
    out.emplace_back (request.begin(), request.end());
    std::string answerBytes;
    std::optional<wsframes::UpgradeAnswer> answer;
    std::vector<std::uint8_t> buffer (65536);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds (20);
    bool broken = ! flush (true);
    while (! broken && ! answer && ! stopping.load() && std::chrono::steady_clock::now() < deadline)
    {
        pollfd p { fd, POLLIN, 0 };
        ::poll (&p, 1, 10);
        std::size_t got = 0;
        const auto r = c.easyRecv (h, buffer.data(), buffer.size(), &got);
        if (r == curlAgain)
            continue;
        if (r != curlOk || got == 0)
            broken = true;
        else
        {
            answerBytes.append ((const char*) buffer.data(), got);
            answer = wsframes::readUpgradeAnswer (answerBytes, key);
        }
    }
    if (! answer || ! answer->accepted)
    {
        const int status = answer && answer->status != 101 ? answer->status : 0;
        c.cleanup (h);
        return closedEvent (status, answer ? (status != 0 ? "the relay refused the connection" : "the relay's answer is not a WebSocket") : "no answer from the relay");
    }
    // round 195o (192d, coordinator): nothing from the relay may grow memory past one message. The relay passes frames of
    // 1 MiB at most and LYNX splits its messages at 512 KiB; a server that sends more is refused (close 1009) as soon as
    // a frame's header says so, and what waits in the decoder never holds more than one message
    constexpr std::size_t messageLimit = 4u << 20;
    wsframes::Decoder decoder (messageLimit);
    std::vector<std::uint8_t> message;
    bool messageBinary = false, inMessage = false;
    Event closed;
    closed.type = Event::Type::closed;
    bool closeSent = false, closeReceived = false;
    using Clock = std::chrono::steady_clock;
    auto sendClose = [&] (int code, Clock::time_point until) {
        if (closeSent || halfSent())
            return; // (never after a half-sent frame: see the stop below)
        const std::uint8_t body[2] = { (std::uint8_t) (code >> 8), (std::uint8_t) (code & 0xff) };
        queueFrame (wsframes::close, body, 2);
        closeSent = true;
        flushUntil (until);
    };
    auto closeWith = [&] (int code, const char* text) {
        sendClose (code, Clock::now() + std::chrono::seconds (1));
        closed.code = code;
        closed.text = text;
        done = true;
    };
    // every whole frame the decoder holds: messages to the session, pings answered, the relay's close
    auto handleFrames = [&] {
        while (! done)
        {
            auto f = decoder.next();
            if (! f)
            {
                if (decoder.broken())
                    closeWith (decoder.tooBig() ? 1009 : 1002, decoder.tooBig() ? "message too big" : "protocol error");
                return;
            }
            if (f->op == wsframes::ping)
            {
                pongDue = std::move (f->payload); // (only the last one is answered: see pongDue)
                continue;
            }
            if (f->op == wsframes::pong)
                continue;
            if (f->op == wsframes::close)
            {
                closeReceived = true;
                closed.code = f->payload.size() >= 2 ? (f->payload[0] << 8 | f->payload[1]) : 1000;
                if (f->payload.size() > 2)
                    closed.text.assign ((const char*) f->payload.data() + 2, f->payload.size() - 2);
                sendClose (closed.code == 1005 ? 1000 : closed.code, Clock::now() + std::chrono::seconds (1)); // (the answer to it)
                done = true;
                return;
            }
            if ((f->op == wsframes::continuation) != inMessage) // (a continuation with no message, or a new message inside one)
                return closeWith (1002, "protocol error");
            if (f->op != wsframes::continuation)
            {
                messageBinary = f->op == wsframes::binary;
                inMessage = true;
            }
            if (message.size() + f->payload.size() > messageLimit)
                return closeWith (1009, "message too big");
            message.insert (message.end(), f->payload.begin(), f->payload.end());
            if (! f->fin)
                continue;
            inMessage = false;
            if (stopping.load())
                message.clear(); // (while closing: nobody reads it any more)
            else if (messageBinary)
                push ({ Event::Type::binary, std::move (message), {}, 0 });
            else if (! textIsUtf8 (message))
                return closeWith (invalidTextCode, invalidTextReason);
            else
                push ({ Event::Type::text, {}, std::string (message.begin(), message.end()), 0 });
            message.clear();
        }
    };
    // what arrived, read and decoded piece by piece (never all of it first: a flood stays one message deep)
    auto receive = [&] {
        while (! done)
        {
            std::size_t got = 0;
            const auto r = c.easyRecv (h, buffer.data(), buffer.size(), &got);
            if (r == curlAgain)
                return;
            if (r != curlOk || got == 0)
            {
                closed.text = "connection lost";
                done = true;
                return;
            }
            decoder.feed (buffer.data(), got);
            handleFrames();
            if (! done && ! flushing && (! out.empty() || pongDue) && ! stopping.load())
                flush (false); // (the pong goes out as it comes, without waiting for a full socket)
        }
    };
    receiveWhileWaiting = [&] {
        if (! done)
            receive();
    };
    if (answerBytes.size() > answer->headerEnd) // (frames that came with the answer: the relay's welcome)
        decoder.feed ((const std::uint8_t*) answerBytes.data() + answer->headerEnd, answerBytes.size() - answer->headerEnd);
    state = 2;
    push ({ Event::Type::opened, {}, {}, 0 });
    handleFrames();

    while (! done && ! stopping.load())
    {
        // writes first (everything queued), then whatever arrived (as the curl WebSocket loop above)
        std::pair<bool, std::vector<std::uint8_t>> m;
        while (next (m, 0))
            queueFrame (m.first ? wsframes::binary : wsframes::text, m.second.data(), m.second.size());
        if (! flush (true))
        {
            closed.text = "send failed";
            break;
        }
        pollfd p { fd, POLLIN, 0 };
        ::poll (&p, 1, 10);
        receive();
        flush (true); // (pongs)
    }
    if (stopping.load() && ! done)
    {
        // round 195o (192d, coordinator): a stop finishes a frame that is half on its way (at most 1 s; else the connection
        // is dropped without another byte, never a close frame in the middle of one), says 1000 and waits at most the
        // same second for the relay's close
        const auto until = Clock::now() + std::chrono::seconds (1);
        if (flushUntil (until))
        {
            sendClose (1000, until);
            while (closeSent && ! closeReceived && ! done && Clock::now() < until)
            {
                pollfd p { fd, POLLIN, 0 };
                ::poll (&p, 1, 10);
                receive();
            }
        }
        closed = Event {};
        closed.type = Event::Type::closed;
        closed.text = "closed";
    }
    c.cleanup (h);
    state = 3;
    push (std::move (closed));
}

void Connection::close()
{
    if (! reader.joinable())
        return;
    stopping = true;
    wake.notify_all();
    reader.join();
    state = 0;
}
#endif

Connection::~Connection()
{
    close();
}

#if defined(__linux__)
namespace
{
std::size_t collectBody (char* data, std::size_t size, std::size_t count, void* user)
{
    auto& out = *static_cast<std::string*> (user);
    if (out.size() + size * count > (1u << 20))
        return 0; // (the relay's answers are a few hundred bytes)
    out.append (data, size * count);
    return size * count;
}
} // namespace

bool httpAvailable()
{
    const auto& c = curl();
    return c.lib != nullptr && c.easyInit != nullptr && c.setopt != nullptr && c.perform != nullptr && c.getinfo != nullptr && c.slistAppend != nullptr;
}

HttpAnswer http (const std::string& method, const std::string& url, const std::vector<std::string>& headers, const std::string& body,
                 const std::string& userAgent, int timeoutSeconds)
{
    HttpAnswer answer;
    if (offline::enabled() || ! httpAvailable())
        return answer;
    auto& c = curl();
    void* h = c.easyInit();
    if (h == nullptr)
        return answer;
    void* list = nullptr;
    for (const auto& line : headers)
        list = c.slistAppend (list, line.c_str());
    c.setopt (h, optUrl, url.c_str());
    c.setopt (h, optUserAgent, userAgent.c_str());
    c.setopt (h, optCustomRequest, method.c_str());
    if (list != nullptr)
        c.setopt (h, optHttpHeader, list);
    if (! body.empty() || method == "POST")
    {
        c.setopt (h, optPostFields, body.c_str());
        c.setopt (h, optPostFieldSize, (long) body.size());
    }
    c.setopt (h, optConnectTimeout, (long) timeoutSeconds);
    c.setopt (h, optTimeout, (long) timeoutSeconds * 2);
    c.setopt (h, optNoSignal, 1L);
    c.setopt (h, optWriteFunction, &collectBody);
    c.setopt (h, optWriteData, &answer.body);
    if (c.perform (h) == curlOk)
    {
        long status = 0;
        c.getinfo (h, infoResponseCode, &status);
        answer.status = (int) status;
    }
    c.cleanup (h);
    if (list != nullptr)
        c.slistFree (list);
    return answer;
}
#else
bool httpAvailable() { return false; }
HttpAnswer http (const std::string&, const std::string&, const std::vector<std::string>&, const std::string&, const std::string&, int) { return {}; }
#endif
} // namespace lynx::livelink

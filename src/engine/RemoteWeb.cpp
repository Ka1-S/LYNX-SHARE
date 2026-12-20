// Round 190zz-C (audit I-remoteControl:0.8:6ea82d): the phone remote's web server. See engine/RemoteWeb.h and
// core/RemoteWeb.h (the rules). One connection at a time, each limited to 4 KiB of head, 1 KiB of body and 2 s.

#if defined(_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <winsock2.h>
#endif

#include "engine/RemoteWeb.h"

#include <atomic>
#include <mutex>

#include <juce_events/juce_events.h>

#include "core/RemoteWeb.h"
#include "engine/AudioEngine.h"
#include "engine/RemoteFileSecurity.h"
#include "engine/RemoteOsc.h"
#include "ui/I18n.h"

#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
 #include <cerrno>
 #include <fcntl.h>
 #include <sys/socket.h>
 #include <unistd.h>
#endif

namespace lynx
{
namespace
{
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

// a JS string literal of a translated text ("<" escaped too: the text sits inside a <script>)
std::string js (const juce::String& s) { return juce::String (remoteweb::jsonString (s.toStdString())).replace ("<", "\\u003c").toStdString(); }

std::string page()
{
    // LYNX's look: dark, the red accent (ui/Theme.h), big touch targets
    std::string html = R"(<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>LYNX SHARE</title><style>
body{margin:0;background:#16171a;color:#e8e8ea;font:15px system-ui,sans-serif;-webkit-user-select:none;user-select:none}
.w{max-width:640px;margin:0 auto;padding:12px}h1{font-size:20px;margin:8px 0}h2{font-size:13px;color:#9a9ba1;text-transform:uppercase;letter-spacing:.06em;margin:18px 0 6px}
button{background:#2a2b30;color:#e8e8ea;border:1px solid #3a3b41;border-radius:8px;font:inherit;min-height:44px;min-width:44px;padding:0 14px}
button.on{background:#e5243b;border-color:#e5243b;color:#fff}.bar{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.big{flex:1;font-size:17px}#bpm{min-width:84px;text-align:center;font-size:20px;font-variant-numeric:tabular-nums}
.s{background:#1e1f23;border:1px solid #2c2d32;border-radius:10px;padding:8px 10px;margin:6px 0}
.s .n{display:flex;justify-content:space-between;gap:8px;margin-bottom:4px}.s .n b{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.r{display:flex;gap:8px;align-items:center}.r span{width:34px;color:#9a9ba1;font-size:12px}input[type=range]{flex:1;accent-color:#e5243b;height:32px}
input#code{font-size:28px;letter-spacing:.3em;width:8em;text-align:center;background:#1e1f23;color:#fff;border:1px solid #3a3b41;border-radius:8px;padding:6px}
#err,#st{color:#ff6b7a;min-height:1.2em}.dim{color:#9a9ba1}
</style></head><body><div class="w">
<div id="pair"><h1>LYNX SHARE</h1><p class="dim" id="ph"></p><p><input id="code" inputmode="numeric" maxlength="6" autocomplete="off"></p><p><button id="go" class="on"></button></p><p id="err"></p></div>
<div id="main" hidden><div class="bar"><button class="big" id="play"></button><button class="big" id="stop"></button><button class="big" id="rec"></button></div>
<h2 id="th"></h2><div class="bar"><button data-a="/lynx/tempo/down">&minus;</button><span id="bpm"></span><button data-a="/lynx/tempo/up">+</button></div>
<h2 id="sh"></h2><div id="sel" class="s"></div><div class="bar"><button data-a="/lynx/selected/prev">&lsaquo;</button><button data-a="/lynx/selected/next">&rsaquo;</button></div>
<h2 id="mh"></h2><div id="mix"></div><p id="st"></p></div></div>
<script>
)";
    html += "const T={pair:" + js (tr ("Type the code that LYNX SHARE shows in Settings › General › Remote control › OSC and phone remote."))
            + ",go:" + js (tr ("Pair")) + ",wrong:" + js (tr ("Wrong code. Check it in LYNX SHARE and try again."))
            + ",locked:" + js (tr ("Too many wrong codes. Wait a minute and try again.")) + ",play:" + js (tr ("Play"))
            + ",stop:" + js (tr ("Stop")) + ",rec:" + js (tr ("Record")) + ",tempo:" + js (tr ("Tempo"))
            + ",sel:" + js (tr ("Selected channel")) + ",mix:" + js (tr ("Mixer")) + ",vol:" + js (tr ("Vol"))
            + ",pan:" + js (tr ("Pan")) + ",lost:" + js (tr ("Connection to LYNX SHARE lost. Retrying...")) + "};\n";
    html += R"JS(const $=i=>document.getElementById(i);let tok=localStorage.getItem('lynxToken')||'',st=null,held=new Set(),busy=false;
$('ph').textContent=T.pair;$('go').textContent=T.go;$('play').textContent='▶ '+T.play;$('stop').textContent='■ '+T.stop;$('rec').textContent='● '+T.rec;
$('th').textContent=T.tempo;$('sh').textContent=T.sel;$('mh').textContent=T.mix;
function show(p){$('pair').hidden=!p;$('main').hidden=p}
async function pairNow(){const r=await fetch('/pair',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'code='+encodeURIComponent($('code').value)});
 if(r.ok){tok=(await r.json()).token;localStorage.setItem('lynxToken',tok);$('err').textContent='';show(false);poll()}else $('err').textContent=r.status==429?T.locked:T.wrong}
$('go').onclick=pairNow;$('code').onkeydown=e=>{if(e.key==='Enter')pairNow()};
const last={};let queued={},sending=false;
function cmd(a,v){queued[a]=v;if(!sending)flush()}
async function flush(){sending=true;while(Object.keys(queued).length){const q=queued;queued={};for(const a in q){const v=q[a];
 try{const r=await fetch('/cmd',{method:'POST',headers:{'X-Lynx-Token':tok,'Content-Type':'application/x-www-form-urlencoded'},body:'a='+encodeURIComponent(a)+(v===undefined?'':'&v='+v)});if(r.status==401){show(true);break}}catch(e){}}}sending=false}
document.addEventListener('click',e=>{const b=e.target.closest('button[data-a]');if(b)cmd(b.dataset.a,b.dataset.v)});
$('play').onclick=()=>cmd(st&&st.playing?'/lynx/stop':'/lynx/play');$('stop').onclick=()=>cmd('/lynx/stop');$('rec').onclick=()=>cmd('/lynx/record');
function slider(a,v){const i=document.createElement('input');i.type='range';i.min=0;i.max=1;i.step=0.001;i.value=v;i.dataset.a=a;
 i.addEventListener('pointerdown',()=>held.add(a));i.addEventListener('pointerup',()=>held.delete(a));i.addEventListener('pointercancel',()=>held.delete(a));
 i.addEventListener('input',()=>cmd(a,(+i.value).toFixed(4)));return i}
function row(label,el){const d=document.createElement('div');d.className='r';const s=document.createElement('span');s.textContent=label;d.append(s,el);return d}
function btn(t,a){const b=document.createElement('button');b.textContent=t;b.dataset.a=a;return b}
function strip(base,name,solo){const d=document.createElement('div');d.className='s';const n=document.createElement('div');n.className='n';const b=document.createElement('b');b.textContent=name;
 const k=document.createElement('div');k.className='bar';k.append(btn('M',base+'mute'));if(solo)k.append(btn('S',base+'solo'));n.append(b,k);
 d.append(n,row(T.vol,slider(base+'volume',0)),row(T.pan,slider(base+'pan',0.5)));return d}
function setv(root,a,v){const i=root.querySelector('input[data-a="'+a+'"]');if(i&&!held.has(a))i.value=v;const b=root.querySelector('button[data-a="'+a+'"]');if(b)b.classList.toggle('on',!!v)}
function render(s){st=s;$('play').classList.toggle('on',s.playing);$('rec').classList.toggle('on',s.recording);$('bpm').textContent=(+s.bpm).toFixed(2);
 const sel=$('sel');if(sel.dataset.k!==String(s.selected.index)){sel.dataset.k=s.selected.index;sel.replaceChildren(...strip('/lynx/selected/',s.selected.name,false).childNodes)}
 sel.querySelector('b').textContent=s.selected.name;setv(sel,'/lynx/selected/volume',s.selected.volume);setv(sel,'/lynx/selected/pan',s.selected.pan);setv(sel,'/lynx/selected/mute',s.selected.mute);
 const mix=$('mix');if(mix.children.length!==s.mixer.length){mix.replaceChildren(...s.mixer.map(t=>strip('/lynx/mixer/'+t.n+'/',t.name,t.n>0)))}
 s.mixer.forEach((t,i)=>{const d=mix.children[i],b='/lynx/mixer/'+t.n+'/';d.querySelector('b').textContent=t.name;setv(d,b+'volume',t.volume);setv(d,b+'pan',t.pan);setv(d,b+'mute',t.mute);setv(d,b+'solo',t.solo)})}
async function poll(){if(busy)return;busy=true;try{const r=await fetch('/state',{headers:{'X-Lynx-Token':tok}});
 if(r.status==401){busy=false;show(true);return}render(await r.json());$('st').textContent=''}catch(e){$('st').textContent=T.lost}busy=false;setTimeout(poll,400)}
if(tok){show(false);poll()}else show(true);
</script></body></html>)JS";
    return html;
}

struct Response
{
    int status = 200;
    std::string type = "application/json", body;
};
} // namespace

struct RemoteWeb::Impl final : juce::Thread, juce::Timer
{
    struct Shared
    {
        explicit Shared (AudioEngine& e, std::string code) : engine (e), pairing (std::move (code)) {}
        AudioEngine& engine;
        std::atomic<bool> alive { true };
        mutable std::mutex lock;
        remoteweb::Pairing pairing;
        std::string state = "{}";
        double lastPoll = -1.0e9;
        Stats stats;
    };

    Impl (AudioEngine& engine, int p, bool l)
        : juce::Thread ("LYNX phone remote"),
          shared (std::make_shared<Shared> (engine, remoteweb::codeFromHex (remote_files::randomToken().toStdString()))),
          html (page()), port (p), lan (l)
    {
        shared->state = remoteweb::stateJson (RemoteOsc::currentState (engine));
    }

    ~Impl() override
    {
        stopTimer();
        shared->alive = false;
        signalThreadShouldExit();
        stopThread (3000); // (round 191m: the thread polls, so it ends first; a listener closed under a waiting accept
        listener.close();  //  leaves the wake-up connection's descriptor open in JUCE, for every child to inherit)
    }

    bool open (juce::String& error)
    {
        if (! osc::validPort (port) || ! listener.createListener (port, lan ? juce::String() : juce::String ("127.0.0.1")))
        {
            error = "port " + juce::String (port) + " is in use or cannot be opened";
            return false;
        }
#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
        const auto fd = listener.getRawSocketHandle();
        const auto flags = ::fcntl (fd, F_GETFL, 0);
        if (flags < 0 || ::fcntl (fd, F_SETFL, flags | O_NONBLOCK) != 0)
        {
            error = "cannot make the listener nonblocking";
            return false;
        }
#elif JUCE_WINDOWS
        u_long mode = 1;
        if (::ioctlsocket ((SOCKET) listener.getRawSocketHandle(), FIONBIO, &mode) != 0)
        {
            error = "cannot make the listener nonblocking";
            return false;
        }
#endif
        startThread();
        startTimerHz (5);
        return true;
    }

    // the values the page shows, refreshed while a browser polls (nothing runs while nobody looks)
    void timerCallback() override
    {
        {
            const std::lock_guard<std::mutex> g (shared->lock);
            if (nowMs() - shared->lastPoll > 5000.0)
                return;
        }
        auto json = remoteweb::stateJson (RemoteOsc::currentState (shared->engine));
        const std::lock_guard<std::mutex> g (shared->lock);
        shared->state = std::move (json);
    }

    Response handle (const remoteweb::Request& r, const std::string& body)
    {
        if (! remoteweb::hostAllowed (r.host))
            return { 403, "text/plain", "forbidden" };
        if (r.method == "GET" && r.path == "/")
            return { 200, "text/html; charset=utf-8", html };
        if (r.method == "POST" && ! remoteweb::originAllowed (r))
            return { 403, "text/plain", "forbidden" };
        const std::lock_guard<std::mutex> g (shared->lock);
        if (r.method == "POST" && r.path == "/pair")
        {
            const auto typed = body.rfind ("code=", 0) == 0 ? std::string_view (body).substr (5) : std::string_view();
            std::string token;
            const auto result = shared->pairing.pair (typed, nowMs(), remote_files::randomToken().toStdString(), token);
            if (result == remoteweb::Pairing::Result::paired)
            {
                ++shared->stats.paired;
                return { 200, "application/json", "{\"token\":\"" + token + "\"}" };
            }
            ++shared->stats.wrongCodes;
            return { result == remoteweb::Pairing::Result::locked ? 429 : 403, "text/plain", "wrong code" };
        }
        if (! shared->pairing.valid (r.token, nowMs()))
            return { 401, "text/plain", "pair first" };
        if (r.method == "GET" && r.path == "/state")
        {
            shared->lastPoll = nowMs();
            return { 200, "application/json", shared->state };
        }
        if (r.method == "POST" && r.path == "/cmd")
        {
            const auto message = remoteweb::messageFromForm (body);
            const auto command = message ? osc::decode (*message) : std::nullopt;
            if (! command)
                return { 400, "text/plain", "unknown command" };
            ++shared->stats.commands;
            const std::weak_ptr<Shared> weak = shared;
            juce::MessageManager::callAsync ([weak, c = *command] {
                if (const auto s = weak.lock(); s != nullptr && s->alive)
                {
                    RemoteOsc::apply (s->engine, c);
                    // (the next /state shows it at once)
                    auto json = remoteweb::stateJson (RemoteOsc::currentState (s->engine));
                    const std::lock_guard<std::mutex> lg (s->lock);
                    s->state = std::move (json);
                }
            });
            return { 202, "application/json", "{}" };
        }
        return { 404, "text/plain", "not found" };
    }

    bool readRequest (juce::StreamingSocket& socket, remoteweb::Request& r, std::string& body)
    {
        const auto deadline = nowMs() + 2000.0;
        std::string data;
        std::size_t headEnd = std::string::npos;
        while (! threadShouldExit() && nowMs() < deadline)
        {
            if (headEnd == std::string::npos)
            {
                headEnd = data.find ("\r\n\r\n");
                if (headEnd != std::string::npos)
                {
                    if (! remoteweb::parseHead (std::string_view (data).substr (0, headEnd), r))
                        return false;
                }
                else if (data.size() > remoteweb::maxHead)
                    return false;
            }
            if (headEnd != std::string::npos && data.size() >= headEnd + 4 + r.contentLength)
            {
                body = data.substr (headEnd + 4, r.contentLength);
                return true;
            }
            if (socket.waitUntilReady (true, 50) <= 0)
                continue;
            char chunk[2048];
            const auto count = socket.read (chunk, (int) sizeof (chunk), false);
            if (count <= 0)
                return false;
            data.append (chunk, (std::size_t) count);
            if (data.size() > remoteweb::maxHead + remoteweb::maxBody + 4)
                return false;
        }
        return false;
    }

    void write (juce::StreamingSocket& socket, const Response& response)
    {
        const char* reason = response.status == 200 ? "OK" : response.status == 202 ? "Accepted" : response.status == 400 ? "Bad Request"
                           : response.status == 401 ? "Unauthorized" : response.status == 403 ? "Forbidden" : response.status == 404 ? "Not Found"
                           : response.status == 429 ? "Too Many Requests" : "Error";
        std::string out = "HTTP/1.1 " + std::to_string (response.status) + " " + reason + "\r\nContent-Type: " + response.type
                          + "\r\nContent-Length: " + std::to_string (response.body.size())
                          + "\r\nCache-Control: no-store\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n";
        if (response.type.rfind ("text/html", 0) == 0)
            out += "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; "
                   "frame-ancestors 'none'\r\nX-Frame-Options: DENY\r\n";
        out += "\r\n" + response.body;
        const auto deadline = nowMs() + 2000.0;
        std::size_t sent = 0;
        while (sent < out.size() && ! threadShouldExit() && nowMs() < deadline)
        {
            if (socket.waitUntilReady (false, 50) <= 0)
                continue;
            const auto amount = (int) std::min<std::size_t> (16384, out.size() - sent);
#if JUCE_LINUX
            const auto count = ::send (socket.getRawSocketHandle(), out.data() + sent, (std::size_t) amount, MSG_NOSIGNAL);
#else
            const auto count = socket.write (out.data() + sent, amount);
#endif
            if (count <= 0)
                return;
            sent += (std::size_t) count;
        }
    }

    void connection (juce::StreamingSocket& socket)
    {
#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
        const auto fd = socket.getRawSocketHandle();
        const auto flags = ::fcntl (fd, F_GETFL, 0);
        if (flags < 0 || ::fcntl (fd, F_SETFL, flags | O_NONBLOCK) != 0)
            return;
 #if JUCE_MAC || JUCE_BSD
        const int noSigPipe = 1;
        if (::setsockopt (fd, SOL_SOCKET, SO_NOSIGPIPE, &noSigPipe, sizeof (noSigPipe)) != 0)
            return;
 #endif
#elif JUCE_WINDOWS
        u_long mode = 1;
        if (::ioctlsocket ((SOCKET) socket.getRawSocketHandle(), FIONBIO, &mode) != 0)
            return;
#endif
        remoteweb::Request r;
        std::string body;
        const bool ok = readRequest (socket, r, body);
        {
            const std::lock_guard<std::mutex> g (shared->lock);
            ++shared->stats.requests;
        }
        Response response = ok ? handle (r, body) : Response { 400, "text/plain", "bad request" };
        if (response.status >= 400)
        {
            const std::lock_guard<std::mutex> g (shared->lock);
            ++shared->stats.refused;
        }
        write (socket, response);
    }

    void run() override
    {
        while (shared->alive && ! threadShouldExit())
        {
            if (listener.waitUntilReady (true, 100) <= 0)
                continue;
            std::unique_ptr<juce::StreamingSocket> socket (listener.waitForNextConnection());
            if (socket != nullptr)
                try { connection (*socket); }
                catch (...) { /* a malformed request must not stop the DAW */ }
        }
    }

    std::shared_ptr<Shared> shared;
    const std::string html;
    const int port;
    const bool lan;
    juce::StreamingSocket listener;
};

RemoteWeb::RemoteWeb (std::unique_ptr<Impl> i) : impl (std::move (i)) {}
RemoteWeb::~RemoteWeb() = default;

std::unique_ptr<RemoteWeb> RemoteWeb::create (AudioEngine& engine, int port, bool lan, juce::String& error)
{
    try
    {
        auto impl = std::make_unique<Impl> (engine, port, lan);
        if (! impl->open (error))
            return {};
        return std::unique_ptr<RemoteWeb> (new RemoteWeb (std::move (impl)));
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return {};
    }
}

int RemoteWeb::port() const noexcept { return impl->port; }

juce::String RemoteWeb::pairingCode() const
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    return impl->shared->pairing.code();
}

int RemoteWeb::pairedBrowsers() const
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    return (int) impl->shared->pairing.pairedCount();
}

juce::StringArray RemoteWeb::urls() const
{
    juce::StringArray out;
    if (impl->lan)
        for (const auto& a : juce::IPAddress::getAllAddresses (false))
            if (! a.isNull() && a != juce::IPAddress::local())
                out.addIfNotAlreadyThere ("http://" + a.toString() + ":" + juce::String (impl->port) + "/");
    if (out.isEmpty())
        out.add ("http://127.0.0.1:" + juce::String (impl->port) + "/");
    return out;
}

RemoteWeb::Stats RemoteWeb::stats() const
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    return impl->shared->stats;
}
} // namespace lynx

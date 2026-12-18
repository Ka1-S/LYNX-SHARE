// Round 190zz-C (audit I-remoteControl:1.0:fc6f76): the OSC endpoint. See engine/RemoteOsc.h and core/RemoteOsc.h.

#include "engine/RemoteOsc.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <set>

#include <juce_events/juce_events.h>

#include "engine/AudioEngine.h"

namespace lynx
{
namespace
{
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

juce::String text (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

std::string trackName (const Song& s, std::size_t t)
{
    const auto& name = s.mixer[t].name;
    if (! name.empty())
        return name;
    return t == 0 ? std::string ("Master") : "Insert " + std::to_string (t);
}
} // namespace

bool RemoteOsc::apply (AudioEngine& engine, const osc::Command& c)
{
    using osc::Op;
    const auto& s = engine.getSong();
    auto& transport = engine.getTransport();
    // a project is opening behind the progress panel: an edit would go to the project it replaces
    if (engine.isOpeningProject() && c.op != Op::stop)
        return false;
    const auto validTrack = c.index >= 0 && c.index < (int) s.mixer.size();
    const auto selected = engine.getSelectedChannel();
    const auto channel = (c.op == Op::selectedVolume || c.op == Op::selectedPan || c.op == Op::selectedMute || c.op == Op::selectedParam) ? selected : c.index;
    const auto validChannel = channel >= 0 && channel < (int) s.channels.size();
    const auto set = [&engine] (AutomationTargetKind kind, int index, int param, double v) {
        AutomationTarget t;
        t.kind = kind;
        t.index = index;
        t.param = param;
        engine.applyTargetValues ({ { t, (float) std::clamp (v, 0.0, 1.0) } });
        return true;
    };
    switch (c.op)
    {
        case Op::play:
            if (! transport.playing.load())
                engine.startPlayback();
            return true;
        case Op::stop:
            engine.stop();
            return true;
        case Op::playPause:
            if (transport.playing.load())
                engine.stop();
            else
                engine.startPlayback();
            return true;
        case Op::record:
            // as the Record button with "ask what to record" off (no question can be answered from a remote)
            if (engine.isRecording())
                engine.setRecording (false);
            else
            {
                engine.setRecording (true);
                if (engine.getRecordOptions().startsPlayback && ! transport.playing.load())
                    engine.startPlayback();
            }
            return true;
        case Op::tempo:
        case Op::tempoUp:
        case Op::tempoDown:
        {
            const auto bpm = std::clamp (c.op == Op::tempo ? c.value : s.bpm + (c.op == Op::tempoUp ? 1.0 : -1.0), minTempo, maxTempo);
            if (bpm != s.bpm)
                engine.editSong ([bpm] (Song& song) { song.bpm = bpm; }, false);
            return true;
        }
        case Op::mixerVolume: return validTrack && set (AutomationTargetKind::mixerVolume, c.index, 0, c.value);
        case Op::mixerPan: return validTrack && set (AutomationTargetKind::mixerPan, c.index, 0, c.value);
        case Op::mixerMute:
        case Op::mixerSolo:
        {
            if (! validTrack)
                return false;
            const auto& track = s.mixer[(std::size_t) c.index];
            const bool solo = c.op == Op::mixerSolo;
            const bool on = c.toggle ? ! (solo ? track.solo : track.muted) : c.value >= 0.5;
            if (on != (solo ? track.solo : track.muted))
                engine.editSong ([index = c.index, solo, on] (Song& song) {
                    auto& t = song.mixer[(std::size_t) index];
                    (solo ? t.solo : t.muted) = on;
                }, false);
            return true;
        }
        case Op::channelVolume:
        case Op::selectedVolume: return validChannel && set (AutomationTargetKind::channelVolume, channel, 0, c.value);
        case Op::channelPan:
        case Op::selectedPan: return validChannel && set (AutomationTargetKind::channelPan, channel, 0, c.value);
        case Op::channelMute:
        case Op::selectedMute:
        {
            if (! validChannel)
                return false;
            const bool on = c.toggle ? ! s.channels[(std::size_t) channel].muted : c.value >= 0.5;
            if (on != s.channels[(std::size_t) channel].muted)
                engine.editSong ([channel, on] (Song& song) { song.channels[(std::size_t) channel].muted = on; }, false);
            return true;
        }
        case Op::selectedParam:
            return validChannel && set (AutomationTargetKind::channelParam, channel, c.index, c.value);
        case Op::selectNext:
        case Op::selectPrev:
        {
            if (s.channels.empty())
                return false;
            const auto next = std::clamp (selected + (c.op == Op::selectNext ? 1 : -1), 0, (int) s.channels.size() - 1);
            if (next != selected)
                engine.setSelectedChannel (next);
            return true;
        }
        case Op::sync:
            return true;
    }
    return false;
}

osc::State RemoteOsc::currentState (const AudioEngine& engine)
{
    const auto& s = engine.getSong();
    osc::State st;
    st.playing = engine.getTransport().playing.load();
    st.recording = engine.isRecording();
    st.bpm = s.bpm;
    for (std::size_t t = 0; t < s.mixer.size() && t < (std::size_t) osc::feedbackTracks; ++t)
    {
        const auto& m = s.mixer[t];
        st.mixer.push_back ({ m.volume, (m.pan + 1.0f) * 0.5f, m.muted, m.solo, trackName (s, t) });
    }
    const auto sel = engine.getSelectedChannel();
    if (sel >= 0 && sel < (int) s.channels.size())
    {
        const auto& c = s.channels[(std::size_t) sel];
        st.selected = sel;
        st.selectedName = c.name;
        st.selectedVolume = c.volume;
        st.selectedPan = (c.pan + 1.0f) * 0.5f;
        st.selectedMute = c.muted;
    }
    return st;
}

struct RemoteOsc::Impl final : juce::Thread, juce::Timer
{
    struct Shared
    {
        explicit Shared (AudioEngine& e) : engine (e) {}
        AudioEngine& engine;
        std::atomic<bool> alive { true };
        mutable std::mutex lock;
        osc::Gate gate;
        std::deque<std::pair<std::string, osc::Command>> pending;
        bool scheduled = false;
        Stats stats;
        std::map<std::string, std::optional<osc::State>> heard; // allowed devices that sent something: what they were told
        std::function<void()> devicesChanged;
    };

    Impl (AudioEngine& engine, const osc::Settings& s)
        : juce::Thread ("LYNX OSC"), shared (std::make_shared<Shared> (engine)), settings (s)
    {
        for (const auto& a : s.allowed)
            shared->gate.allow (a);
    }

    ~Impl() override
    {
        stopTimer();
        shared->alive = false;
        signalThreadShouldExit();
        socket.shutdown();
        stopThread (2000);
    }

    bool open (juce::String& error)
    {
        if (! osc::validPort (settings.port))
        {
            error = "port " + juce::String (settings.port) + " is outside 1024-65535";
            return false;
        }
        if (! socket.bindToPort (settings.port, settings.lan ? juce::String() : juce::String ("127.0.0.1")))
        {
            error = "port " + juce::String (settings.port) + " is in use or cannot be opened";
            return false;
        }
        startThread();
        startTimerHz (10);
        return true;
    }

    void run() override
    {
        // (room for any UDP datagram, 64 KiB: Windows' recvfrom refuses a datagram larger than the buffer (WSAEMSGSIZE, read
        // returns -1) where Linux truncates it, so a smaller buffer left an oversized packet uncounted on Windows; the size
        // check in receive() drops it the same way on both, round 190zz, Windows CI round190zzC)
        std::vector<std::uint8_t> buffer (65536);
        while (! threadShouldExit() && shared->alive)
        {
            if (socket.waitUntilReady (true, 100) <= 0)
                continue;
            juce::String sender;
            int senderPort = 0;
            const auto n = socket.read (buffer.data(), (int) buffer.size(), false, sender, senderPort);
            if (n <= 0)
                continue;
            try { receive (buffer.data(), (std::size_t) n, sender.toStdString()); }
            catch (...) { /* a malformed datagram must not stop the DAW */ }
        }
    }

    void receive (const std::uint8_t* data, std::size_t size, const std::string& sender)
    {
        std::vector<osc::Message> messages;
        bool schedule = false, waitingNew = false;
        {
            const std::lock_guard<std::mutex> g (shared->lock);
            ++shared->stats.packets;
            if (size > osc::maxPacket)
            {
                ++shared->stats.oversized;
                return;
            }
            if (! osc::parsePacket (data, size, messages))
            {
                ++shared->stats.malformed;
                return;
            }
            const auto before = shared->gate.waitingDevices (nowMs()).size();
            const auto verdict = shared->gate.admit (sender, nowMs(), messages.size());
            if (verdict == osc::Gate::Verdict::waiting)
            {
                ++shared->stats.waiting;
                waitingNew = shared->gate.waitingDevices (nowMs()).size() != before;
            }
            else if (verdict == osc::Gate::Verdict::limited)
                ++shared->stats.limited;
            else
            {
                if (shared->heard.count (sender) == 0)
                    shared->heard[sender] = std::nullopt;
                for (const auto& m : messages)
                    if (const auto c = osc::decode (m))
                    {
                        ++shared->stats.commands;
                        if (c->op == osc::Op::sync)
                            shared->heard[sender] = std::nullopt; // (everything again at the next feedback)
                        else
                            shared->pending.push_back ({ sender, *c });
                    }
                while (shared->pending.size() > 1024)
                    shared->pending.pop_front();
                schedule = ! shared->pending.empty() && ! shared->scheduled;
                if (schedule)
                    shared->scheduled = true;
            }
        }
        const std::weak_ptr<Shared> weak = shared;
        if (schedule)
            juce::MessageManager::callAsync ([weak] { drain (weak); });
        if (waitingNew)
            juce::MessageManager::callAsync ([weak] {
                if (const auto s = weak.lock(); s != nullptr && s->alive && s->devicesChanged)
                    s->devicesChanged();
            });
    }

    static void drain (const std::weak_ptr<Shared>& weak)
    {
        const auto s = weak.lock();
        if (s == nullptr || ! s->alive)
            return;
        std::vector<osc::Command> commands;
        {
            const std::lock_guard<std::mutex> g (s->lock);
            for (const auto& [sender, c] : s->pending)
                commands.push_back (c);
            s->pending.clear();
            s->scheduled = false;
        }
        int applied = 0;
        for (const auto& c : osc::coalesce (commands))
            if (apply (s->engine, c))
                ++applied;
        const std::lock_guard<std::mutex> g (s->lock);
        s->stats.applied += applied;
    }

    void timerCallback() override { feedback(); }

    void feedback()
    {
        if (! settings.feedback)
            return;
        const auto now = currentState (shared->engine);
        std::vector<std::pair<std::string, std::vector<osc::Message>>> out;
        {
            const std::lock_guard<std::mutex> g (shared->lock);
            for (auto& [device, told] : shared->heard)
            {
                auto messages = osc::feedback (told ? &*told : nullptr, now);
                if (messages.size() > 256)
                    messages.resize (256);
                told = now;
                if (! messages.empty())
                    out.push_back ({ device, std::move (messages) });
            }
        }
        int sent = 0;
        for (const auto& [device, messages] : out)
            for (const auto& m : messages)
            {
                const auto bytes = osc::writeMessage (m);
                if (socket.write (text (device), settings.replyPort, bytes.data(), (int) bytes.size()) > 0)
                    ++sent;
            }
        const std::lock_guard<std::mutex> g (shared->lock);
        shared->stats.feedbackSent += sent;
    }

    std::shared_ptr<Shared> shared;
    osc::Settings settings;
    juce::DatagramSocket socket;
};

RemoteOsc::RemoteOsc (std::unique_ptr<Impl> i) : impl (std::move (i)) {}
RemoteOsc::~RemoteOsc() = default;

std::unique_ptr<RemoteOsc> RemoteOsc::create (AudioEngine& engine, const osc::Settings& settings, juce::String& error)
{
    auto impl = std::make_unique<Impl> (engine, settings);
    if (! impl->open (error))
        return {};
    auto result = std::unique_ptr<RemoteOsc> (new RemoteOsc (std::move (impl)));
    auto* self = result.get();
    result->impl->shared->devicesChanged = [self] {
        if (self->onDevicesChanged)
            self->onDevicesChanged();
    };
    return result;
}

int RemoteOsc::port() const noexcept { return impl->settings.port; }
bool RemoteOsc::listensOnNetwork() const noexcept { return impl->settings.lan; }

std::vector<osc::Gate::Waiting> RemoteOsc::waitingDevices() const
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    return impl->shared->gate.waitingDevices (nowMs());
}

std::vector<std::string> RemoteOsc::allowedDevices() const
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    const auto& a = impl->shared->gate.allowedDevices();
    return { a.begin(), a.end() };
}

void RemoteOsc::allow (const std::string& address)
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    impl->shared->gate.allow (address);
}

void RemoteOsc::forget (const std::string& address)
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    impl->shared->gate.forget (address);
    impl->shared->heard.erase (address);
}

void RemoteOsc::ignore (const std::string& address)
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    impl->shared->gate.ignore (address);
}

RemoteOsc::Stats RemoteOsc::stats() const
{
    const std::lock_guard<std::mutex> g (impl->shared->lock);
    return impl->shared->stats;
}

void RemoteOsc::sendFeedbackNow() { impl->feedback(); }
} // namespace lynx

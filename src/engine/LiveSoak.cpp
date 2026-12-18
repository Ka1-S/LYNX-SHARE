// Round 190xf (from the audit 0.1.35 W6 lane I harness, round 190wy): headless live-session routes for the soak gate
// (scripts/live-soak-gate.sh) and the live checks. Nothing here runs unless its option is on the command line; routes run
// on the message thread with no window and no message loop (like --livepeer) and pump what they need themselves.
//
//   --livesoak host|guest <dir> --relay URL [--code CODE|@file] [--name N] [--seed S] [--rate edits/min] [--until epochMs |
//              --duration s] [--peers N] [--upload-every s] [--settle s] [--resume] [--crash-at s] [--leave-at s
//              --rejoin-after s] [--legacy]
//       one session client that makes scripted random edits of its own parts (notes, clip moves, mixer volume / pan,
//       effect parameters, a sample upload every --upload-every s) at a set rate until a set time, logs each own edit and
//       when each other client's edit became visible here (<dir>/events.jsonl; with RSS / CPU every 10 s), survives
//       reconnects, then settles and writes <dir>/final.json (digest@revision, canonical-JSON digest, stats, RSS / CPU)
//       and <dir>/song.json. --resume: from the journal in <dir>. --crash-at s: abandon() at s (journal kept), exit 7.
//       --leave-at / --rejoin-after (guest): leave and join again. --legacy: no key exchange (a copy before 0.1.35).
//   --sessionraw <code|@file> <out.txt> --relay URL --send hello-old|hello-v033|deep[:N]|deepsong[:N]|unadmitted
//       a raw peer with the invite code (no LiveSessionManager, never let in): sends crafted sealed messages to everyone
//       in the room and prints what comes back.
//   --liveremotelat <report.txt> --relay URL --plugin <instrument.vst3> [--moves N]   (round 190zz-C)
//       the felt latency of a guest's parameter move on a plugin the host plays for it (see runRemoteLatency)
//   --live190xftest <report.txt> --relay URL
//       the live checks of round 190xf in one process over a real relay: forward-secret channels and a guest before
//       0.1.35 in the same session, chat delivery / order / unread / the 300-line trim / guest -> host -> guest, a chat
//       line typed while reconnecting, frames from a peer not let in dropped before they are read.

#include "engine/LiveSoak.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>

#include "core/LiveCrypto.h"
#include "core/LiveSession.h"
#include "core/ProjectSafety.h"
#include "core/SessionIds.h"
#include "core/Sha256.h"
#include "engine/AudioEngine.h"
#include "engine/LiveLink.h"
#include "engine/LiveSessions.h"
#include "engine/ProjectFile.h"
#include "engine/SafeJson.h"
#include "engine/SafeText.h"
#include "engine/SessionPack.h"
#include "ui/HintBar.h"
#include "ui/LiveSessionUi.h"
#include "ui/Theme.h"

#if JUCE_LINUX || JUCE_MAC
 #include <sys/resource.h>
#endif

namespace lynx::livesoak
{
namespace
{
using S = LiveSessionManager::State;

juce::String u8 (const std::string& s) { return utf8text::toJuce (s); }

double wallMs()
{
    return (double) std::chrono::duration_cast<std::chrono::microseconds> (std::chrono::system_clock::now().time_since_epoch()).count() / 1000.0;
}

juce::String argAfter (const juce::StringArray& args, const char* flag, const juce::String& fallback = {})
{
    const auto i = args.indexOf (flag);
    return i >= 0 && i + 1 < args.size() ? args[i + 1].unquoted() : fallback;
}

juce::String readCode (juce::String code)
{
    if (code.startsWith ("@"))
    {
        const juce::File f (code.substring (1));
        for (int i = 0; i < 600 && ! f.existsAsFile(); ++i) // (the host writes it when its room is open: up to 60 s)
            juce::Thread::sleep (100);
        code = f.loadFileAsString().trim();
    }
    return code;
}

// --- process stats ----------------------------------------------------------------------------------------------------
juce::int64 procStatusKb (const char* key)
{
    const auto text = juce::File ("/proc/self/status").loadFileAsString();
    for (const auto& line : juce::StringArray::fromLines (text))
        if (line.startsWith (key))
            return line.fromFirstOccurrenceOf (":", false, false).trim().getLargeIntValue();
    return -1;
}

double cpuSeconds()
{
#if JUCE_LINUX || JUCE_MAC
    rusage ru {};
    getrusage (RUSAGE_SELF, &ru);
    return (double) ru.ru_utime.tv_sec + (double) ru.ru_utime.tv_usec / 1e6 + (double) ru.ru_stime.tv_sec + (double) ru.ru_stime.tv_usec / 1e6;
#else
    return -1.0;
#endif
}

const char* stateName (S s)
{
    switch (s)
    {
        case S::idle: return "idle";
        case S::starting: return "starting";
        case S::connecting: return "connecting";
        case S::knocking: return "knocking";
        case S::loading: return "loading";
        case S::live: return "live";
        case S::reconnecting: return "reconnecting";
        case S::waitingHost: return "waitingHost";
        case S::ended: return "ended";
    }
    return "?";
}

// --- JSON helpers -----------------------------------------------------------------------------------------------------
struct Obj
{
    juce::var v { new juce::DynamicObject() };
    Obj& operator() (const char* k, const juce::var& x)
    {
        v.getDynamicObject()->setProperty (k, x);
        return *this;
    }
    juce::String line() const { return juce::JSON::toString (v, true); }
};

juce::var sortedVar (const juce::var& v)
{
    if (auto* obj = v.getDynamicObject())
    {
        std::vector<std::pair<juce::String, juce::var>> props;
        for (const auto& p : obj->getProperties())
            props.push_back ({ p.name.toString(), sortedVar (p.value) });
        std::sort (props.begin(), props.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
        auto out = std::make_unique<juce::DynamicObject>();
        for (auto& [name, value] : props)
            out->setProperty (name, value);
        return juce::var (out.release());
    }
    if (auto* arr = v.getArray())
    {
        juce::Array<juce::var> out;
        for (const auto& e : *arr)
            out.add (sortedVar (e));
        return out;
    }
    return v;
}

struct Log
{
    std::unique_ptr<juce::FileOutputStream> out;
    double lastFlush = 0;
    explicit Log (const juce::File& f)
    {
        out = std::make_unique<juce::FileOutputStream> (f);
    }
    void write (Obj o)
    {
        if (out == nullptr || ! out->openedOk())
            return;
        o ("t", wallMs());
        out->writeText (o.line() + "\n", false, false, nullptr);
        if (wallMs() - lastFlush > 1000)
        {
            out->flush();
            lastFlush = wallMs();
        }
    }
    void flush()
    {
        if (out != nullptr)
            out->flush();
    }
};

void writeTone (const juce::File& file, float frequency, int samples, int seed)
{
    file.getParentDirectory().createDirectory();
    juce::WavAudioFormat format;
    juce::AudioBuffer<float> b (1, samples);
    juce::Random r (seed);
    for (int i = 0; i < samples; ++i)
        b.setSample (0, i, 0.4f * std::sin (frequency * (float) i / 48000.0f * 6.2831853f) * (1.0f - (float) i / (float) samples) + 0.01f * (r.nextFloat() - 0.5f));
    std::unique_ptr<juce::OutputStream> out (file.createOutputStream().release());
    if (out == nullptr)
        return;
    if (auto* w = format.createWriterFor (out.get(), 48000.0, 1, 16, {}, 0))
    {
        out.release();
        std::unique_ptr<juce::AudioFormatWriter> writer (w);
        writer->writeFromAudioSampleBuffer (b, 0, samples);
    }
}

// The session's shared song as every computer should hold it: sample paths as content hashes (as digest() does),
// nobody's "me", only what live::diff shares (no local view); then the --projectjson form (.lynx JSON, keys sorted).
juce::String canonicalJson (LiveSessionManager& live)
{
    auto shared0 = live.sharedSong();
    if (! shared0)
        return {};
    Song song = *shared0;
    std::map<std::string, std::string> tokens;
    for (const auto& path : safety::referencedSamples (song))
    {
        const juce::File f (u8 (path));
        juce::String sha = sessionpack::hashFile (f);
        tokens[path] = ("lynx-media:" + (sha.isNotEmpty() ? sha : juce::String ("missing/") + f.getFileName())).toStdString();
    }
    applyRelocations (song, tokens);
    song.session.me = 0;
    auto patch = live::diff (Song(), song);
    patch.carrier.session.me = 0;
    Song shared;
    live::apply (shared, patch);
    shared.session.me = 0;
    const auto parsed = lynx::safejson::parse (ProjectFile::toJson (shared, false));
    return juce::JSON::toString (sortedVar (parsed), false) + "\n";
}

// --- the soak client --------------------------------------------------------------------------------------------------
int runSoak (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--livesoak");
    const auto role = args[i + 1];
    const juce::File dir (args[i + 2].unquoted());
    dir.createDirectory();
    const bool isHost = role == "host";
    const auto relay = argAfter (args, "--relay", "http://127.0.0.1:8082");
    const auto name = argAfter (args, "--name", isHost ? "H" : "G");
    const int seed = argAfter (args, "--seed", "1").getIntValue();
    const double rate = juce::jmax (0.1, argAfter (args, "--rate", "30").getDoubleValue()); // edits per minute
    const int peersWanted = juce::jlimit (1, 4, argAfter (args, "--peers", "2").getIntValue());
    const double uploadEvery = argAfter (args, "--upload-every", "120").getDoubleValue() * 1000.0;
    const double settleMs = argAfter (args, "--settle", "180").getDoubleValue() * 1000.0;
    const bool resume = args.contains ("--resume");
    const double crashAt = argAfter (args, "--crash-at", "-1").getDoubleValue();
    const double leaveAt = argAfter (args, "--leave-at", "-1").getDoubleValue();
    const double rejoinAfter = argAfter (args, "--rejoin-after", "20").getDoubleValue();
    const double t0 = wallMs();
    double untilMs = argAfter (args, "--until", "0").getDoubleValue();
    if (untilMs <= 0)
        untilMs = t0 + argAfter (args, "--duration", "600").getDoubleValue() * 1000.0;
    Log log (dir.getChildFile (resume ? "events-resume.jsonl" : "events.jsonl"));
    juce::Random random (seed * 7919 + (resume ? 17 : 0));
    const bool legacy = args.contains ("--legacy"); // (behave like a copy before 0.1.35: no key exchange)

    AudioEngine engine (false);
    auto live = std::make_unique<LiveSessionManager> (engine);
    juce::StringArray hints;
    auto hook = [&] (LiveSessionManager& m) {
        m.onHint = [&] (const juce::String& h) {
            hints.add (h);
            log.write (Obj() ("ev", "hint") ("text", h));
        };
        m.onEnded = [&] (const juce::String& why) { log.write (Obj() ("ev", "ended") ("text", why)); };
    };
    hook (*live);
    LiveSessionManager::Options o;
    o.relay = relay;
    o.name = name;
    o.autoAccept = true;
    o.guestsEditEverything = false;
    o.folder = dir.getChildFile ("media");
    o.journal = dir.getChildFile ("host journal.json");
    o.guestJournal = dir.getChildFile ("guest journal.json");
    o.inlineWork = true;
    o.reconnectForMs = 15 * 60 * 1000;
    o.noExchange = legacy;
    juce::String code;

    S lastState = S::idle;
    juce::String lastStatus;
    juce::int64 lastBytesSent = 0, lastBytesRecv = 0;
    double lastStat = 0;
    auto pumpOnce = [&] {
        live->pump();
        // what the message loop does in the app (this mode runs without one): the racks each edit's publish replaced
        // are freed (round 190xf: without this the soak measured them, ~5 MB/min, as the session's own growth)
        engine.freeRetiredRacks();
        if (live->getState() != lastState || live->getStatus() != lastStatus)
        {
            lastState = live->getState();
            lastStatus = live->getStatus();
            log.write (Obj() ("ev", "state") ("state", stateName (lastState)) ("status", lastStatus));
        }
        if (wallMs() - lastStat >= 10000)
        {
            lastStat = wallMs();
            const auto st = live->getStats();
            log.write (Obj() ("ev", "stat") ("rssKb", procStatusKb ("VmRSS")) ("cpuS", cpuSeconds()) ("sent", st.bytesSent) ("recv", st.bytesReceived)
                       ("dSent", st.bytesSent - lastBytesSent) ("dRecv", st.bytesReceived - lastBytesRecv) ("frames", st.sent) ("framesIn", st.received)
                       ("commits", st.commits) ("rejected", st.rejected) ("reconnects", st.reconnects) ("rev", (juce::int64) live->revision())
                       ("pending", live->pendingEdits()) ("state", stateName (live->getState())) ("channels", st.channelsOpened)
                       ("dropped", st.droppedUnadmitted) ("replayN", (juce::int64) live->replayLog().first)
                       ("replayKb", (juce::int64) (live->replayLog().second / 1024)) ("chat", (int) live->getChat().size()));
            lastBytesSent = st.bytesSent;
            lastBytesRecv = st.bytesReceived;
        }
    };
    auto pumpUntil = [&] (const std::function<bool()>& done, double timeoutMs) {
        const auto until = wallMs() + timeoutMs;
        while (wallMs() < until)
        {
            pumpOnce();
            if (done())
                return true;
            juce::Thread::sleep (2);
        }
        return false;
    };

    // start / join / resume
    if (resume)
    {
        const auto journal = isHost ? o.journal : o.guestJournal;
        const bool ok = isHost ? live->resumeHost (journal, o) : live->resumeGuest (journal, o);
        log.write (Obj() ("ev", "resume") ("ok", ok) ("journal", journal.existsAsFile()));
        if (! ok)
            return 3;
    }
    else if (isHost)
    {
        auto song = Song::makeDefault();
        engine.setSong (song);
        live->start (o);
        if (! pumpUntil ([&] { return live->getState() == S::live || ! live->isActive(); }, 30000) || live->getState() != S::live)
        {
            log.write (Obj() ("ev", "fail") ("why", "room not opened: " + live->getStatus()));
            log.flush();
            return 2;
        }
        dir.getChildFile ("code.txt").replaceWithText (live->getInviteCode());
    }
    else
    {
        code = readCode (argAfter (args, "--code"));
        live->join (code, o);
        if (! pumpUntil ([&] { return live->getState() == S::live || ! live->isActive(); }, 120000) || live->getState() != S::live)
        {
            log.write (Obj() ("ev", "fail") ("why", "could not join: " + live->getStatus()));
            log.flush();
            return 2;
        }
    }
    log.write (Obj() ("ev", "joined") ("tag", (int) live->myTag()) ("ms", wallMs() - t0) ("role", role) ("name", name));

    // everyone present before the edits start (bounded)
    pumpUntil ([&] {
        const auto people = live->getPeople();
        int online = 0;
        for (const auto& p : people)
            online += p.online ? 1 : 0;
        return online >= peersWanted;
    }, resume ? 1000 : 120000);
    log.write (Obj() ("ev", "people") ("n", (int) live->getPeople().size()));

    // my own parts: a sampler channel with a sample, a pattern (its name carries the edit counter), a clip, an insert with an EQ
    int seq = 0, generation = 0;
    juce::String prefix;
    int myInsert = -1;
    double nextUpload = wallMs() + uploadEvery;
    auto ownPattern = [&] (const Song& s) {
        for (int p = 0; p < (int) s.patterns.size(); ++p)
            if (u8 (s.patterns[(std::size_t) p].name).startsWith (prefix))
                return p;
        return -1;
    };
    auto ownChannel = [&] (const Song& s) {
        for (int c = 0; c < (int) s.channels.size(); ++c)
            if (u8 (s.channels[(std::size_t) c].name) == "soak " + prefix)
                return c;
        return -1;
    };
    auto setup = [&] {
        prefix = "soak:" + name + (generation > 0 ? "~" + juce::String (generation) : juce::String()) + ":";
        // resumed: the parts are already in the song
        if (ownPattern (engine.getSong()) >= 0 && ownChannel (engine.getSong()) >= 0)
        {
            const auto& s = engine.getSong();
            const auto pname = u8 (s.patterns[(std::size_t) ownPattern (s)].name);
            seq = juce::jmax (seq, pname.fromLastOccurrenceOf (":", false, false).getIntValue());
            myInsert = s.channels[(std::size_t) ownChannel (s)].mixerTrack;
            log.write (Obj() ("ev", "setup") ("reused", true) ("seq", seq) ("insert", myInsert));
            return;
        }
        const auto wav = dir.getChildFile ("own/s" + juce::String (generation) + "-0.wav");
        writeTone (wav, 80.0f + 10.0f * (float) (seed % 20), 48000, seed);
        ++seq;
        const auto mySeq = seq;
        engine.editSong ([&] (Song& s) {
            ChannelDef c;
            c.name = ("soak " + prefix).toStdString();
            c.instrument = InstrumentKind::sampler;
            c.samplePath = wav.getFullPathName().toStdString();
            const int insert = s.claimFreeInsert();
            c.mixerTrack = insert;
            s.channels.push_back (c);
            const int ch = (int) s.channels.size() - 1;
            Pattern p;
            p.name = (prefix + juce::String (mySeq)).toStdString();
            for (int k = 0; k < 8; ++k)
            {
                Note n;
                n.start = k * 96;
                n.channel = ch;
                n.key = 48 + k;
                p.notes.push_back (n);
            }
            s.patterns.push_back (p);
            Clip clip;
            clip.pattern = (int) s.patterns.size() - 1;
            const auto* self = s.session.self();
            clip.track = self != nullptr && self->rowCount > 0 ? self->rowFirst : 0;
            clip.start = 384 * (seed % 8);
            clip.length = 1536;
            s.playlist.push_back (clip);
            if (insert > 0 && insert < (int) s.mixer.size())
            {
                EffectSlot e;
                e.kind = EffectKind::eq;
                s.mixer[(std::size_t) insert].effects.push_back (e);
                myInsert = insert;
            }
        });
        log.write (Obj() ("ev", "edit") ("seq", mySeq) ("kind", "setup") ("insert", myInsert) ("prefix", prefix));
    };
    setup();

    // what the others' edits look like here: "soak:<name>:<seq>" pattern names
    std::map<juce::String, int> seen;
    std::uint64_t seenStamp = 0;
    auto observe = [&] {
        const auto stamp = engine.getSongStamp();
        if (stamp == seenStamp)
            return;
        seenStamp = stamp;
        const auto now = wallMs();
        for (const auto& p : engine.getSong().patterns)
        {
            const auto pname = u8 (p.name);
            if (! pname.startsWith ("soak:") || pname.startsWith (prefix))
                continue;
            const auto who = pname.upToLastOccurrenceOf (":", false, false).substring (5);
            const int s = pname.fromLastOccurrenceOf (":", false, false).getIntValue();
            auto it = seen.find (who);
            const int prev = it == seen.end() ? 0 : it->second;
            if (s > prev)
            {
                seen[who] = s;
                log.write (Obj() ("ev", "seen") ("from", who) ("seq", s) ("prev", prev) ("now", now));
            }
        }
    };

    auto edit = [&] {
        const auto& song = engine.getSong();
        const int pi = ownPattern (song), ci = ownChannel (song);
        if (pi < 0 || ci < 0)
            return;
        ++seq;
        const auto mySeq = seq;
        juce::String kind;
        juce::File upload;
        const auto now = wallMs();
        const int roll = random.nextInt (100);
        if (now >= nextUpload)
        {
            kind = "upload";
            nextUpload = now + uploadEvery;
            upload = dir.getChildFile ("own/s" + juce::String (generation) + "-" + juce::String (mySeq) + ".wav");
            writeTone (upload, 60.0f + (float) random.nextInt (400), 100000, seed + mySeq);
        }
        else if (roll < 40)
            kind = "note";
        else if (roll < 55)
            kind = "clip";
        else if (roll < 77)
            kind = "mixer";
        else
            kind = "param";
        const int r1 = random.nextInt (1 << 20), r2 = random.nextInt (1 << 20);
        const float f1 = random.nextFloat(), f2 = random.nextFloat();
        engine.editSong ([&] (Song& s) {
            auto& pat = s.patterns[(std::size_t) pi];
            pat.name = (prefix + juce::String (mySeq)).toStdString();
            if (kind == "note")
            {
                auto notes = std::vector<Note> (pat.notes.begin(), pat.notes.end());
                std::vector<int> mine;
                for (int k = 0; k < (int) notes.size(); ++k)
                    if (notes[(std::size_t) k].channel == ci)
                        mine.push_back (k);
                const int op = r1 % 4;
                if ((op == 0 && mine.size() < 48) || mine.empty())
                {
                    Note n;
                    n.channel = ci;
                    n.start = (r2 % 64) * 24;
                    n.key = 36 + r2 % 48;
                    n.velocity = 0.2f + 0.8f * f1;
                    notes.push_back (n);
                }
                else if (op == 1 && mine.size() > 8)
                    notes.erase (notes.begin() + mine[(std::size_t) (r2 % (int) mine.size())]);
                else
                {
                    auto& n = notes[(std::size_t) mine[(std::size_t) (r2 % (int) mine.size())]];
                    if (op == 2)
                    {
                        n.start = juce::jmax<std::int64_t> (0, n.start + ((r1 >> 3) % 2 ? 24 : -24));
                        n.key = juce::jlimit (24, 96, n.key + ((r1 >> 4) % 2 ? 1 : -1));
                    }
                    else
                        n.velocity = 0.1f + 0.9f * f2;
                }
                std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
                pat.notes = CowVector<Note> (notes.begin(), notes.end());
            }
            else if (kind == "clip")
            {
                for (auto& c : s.playlist)
                    if (c.pattern == pi && c.kind == ClipKind::pattern)
                    {
                        c.start = (std::int64_t) (r2 % 64) * 96;
                        break;
                    }
            }
            else if (kind == "mixer" && myInsert > 0 && myInsert < (int) s.mixer.size())
            {
                s.mixer[(std::size_t) myInsert].volume = 0.2f + 0.6f * f1;
                s.mixer[(std::size_t) myInsert].pan = f2 * 2.0f - 1.0f;
            }
            else if (kind == "param" && myInsert > 0 && myInsert < (int) s.mixer.size() && ! s.mixer[(std::size_t) myInsert].effects.empty())
            {
                auto fx = s.mixer[(std::size_t) myInsert].effects;
                auto slot = fx[0];
                slot.params[(std::size_t) (r1 % 12)] = f1;
                fx[0] = slot;
                s.mixer[(std::size_t) myInsert].effects = fx;
            }
            else if (kind == "upload" && upload.existsAsFile())
                s.channels[(std::size_t) ci].samplePath = upload.getFullPathName().toStdString();
        });
        log.write (Obj() ("ev", "edit") ("seq", mySeq) ("kind", kind) ("bytes", upload.existsAsFile() ? upload.getSize() : (juce::int64) 0));
    };

    // the edit loop
    const double meanGap = 60000.0 / rate;
    double nextEdit = wallMs() + meanGap * (0.5 + random.nextDouble());
    double leaveDue = leaveAt >= 0 ? t0 + leaveAt * 1000.0 : -1, rejoinDue = -1;
    const double crashDue = crashAt >= 0 ? t0 + crashAt * 1000.0 : -1;
    int endedUnexpectedly = 0;
    while (wallMs() < untilMs)
    {
        pumpOnce();
        observe();
        const auto now = wallMs();
        if (crashDue > 0 && now >= crashDue)
        {
            log.write (Obj() ("ev", "crash") ("seq", seq) ("rev", (juce::int64) live->revision()));
            log.flush();
            live->abandon();
            return 7;
        }
        if (! isHost && leaveDue > 0 && now >= leaveDue)
        {
            leaveDue = -1;
            log.write (Obj() ("ev", "leave") ("seq", seq));
            live->leave();
            rejoinDue = now + rejoinAfter * 1000.0;
        }
        if (rejoinDue > 0 && now >= rejoinDue)
        {
            rejoinDue = -1;
            live = std::make_unique<LiveSessionManager> (engine);
            hook (*live);
            live->join (code, o);
            const bool back = pumpUntil ([&] { return live->getState() == S::live || ! live->isActive(); }, 120000) && live->getState() == S::live;
            ++generation;
            log.write (Obj() ("ev", "rejoined") ("ok", back) ("tag", (int) live->myTag()) ("status", live->getStatus()));
            if (back)
                setup();
        }
        if (! live->isActive() && rejoinDue < 0)
        {
            if (endedUnexpectedly++ == 0)
                log.write (Obj() ("ev", "inactive") ("status", live->getStatus()));
        }
        if (now >= nextEdit)
        {
            if (live->isActive() && rejoinDue < 0)
                edit();
            // exponential gaps (a Poisson stream), at least 50 ms apart
            nextEdit = now + juce::jmax (50.0, -std::log (juce::jmax (1e-6, 1.0 - random.nextDouble())) * meanGap);
        }
        juce::Thread::sleep (2);
    }
    log.write (Obj() ("ev", "stop") ("seq", seq));

    // settle: nothing waiting, everyone said "done", the revision stable for 3 s
    auto doneFrom = [&] (const char* word) {
        std::set<juce::String> who;
        for (const auto& l : live->getChat())
            if (! l.mine && l.text.startsWith (juce::String (word) + " "))
                who.insert (l.text.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false));
        return (int) who.size();
    };
    bool saidDone = false;
    std::uint64_t stableRev = (std::uint64_t) -1;
    double stableSince = wallMs();
    const bool settled = pumpUntil ([&] {
        observe();
        if (! live->isActive())
            return true;
        if (! saidDone && live->getState() == S::live)
        {
            live->sendChat ("done " + name);
            saidDone = true;
        }
        const auto rev = live->revision();
        if (rev != stableRev)
        {
            stableRev = rev;
            stableSince = wallMs();
        }
        return live->getState() == S::live && live->pendingEdits() == 0 && live->mediaDownloading() == 0 && live->waitingChanges() == 0
               && doneFrom ("done") >= peersWanted - 1 && wallMs() - stableSince > 3000;
    }, settleMs);
    const auto digest = live->isActive() ? live->digest() : juce::String();
    const auto json = canonicalJson (*live);
    if (json.isNotEmpty())
        dir.getChildFile ("song.json").replaceWithText (json);
    const auto jsonDigest = json.isNotEmpty() ? u8 (sha256Hex ((const std::uint8_t*) json.toRawUTF8(), json.getNumBytesAsUTF8())).substring (0, 16) : juce::String();
    const auto st = live->getStats();
    Obj fin;
    fin ("name", name) ("role", role) ("settled", settled) ("active", live->isActive()) ("state", stateName (live->getState())) ("status", live->getStatus())
        ("digest", digest) ("rev", (juce::int64) live->revision()) ("jsonDigest", jsonDigest) ("jsonBytes", (int) json.getNumBytesAsUTF8()) ("edits", seq)
        ("rssKb", procStatusKb ("VmRSS")) ("hwmKb", procStatusKb ("VmHWM")) ("cpuS", cpuSeconds()) ("wallS", (wallMs() - t0) / 1000.0)
        ("sent", st.sent) ("received", st.received) ("bytesSent", st.bytesSent) ("bytesReceived", st.bytesReceived) ("commits", st.commits)
        ("rejected", st.rejected) ("reconnects", st.reconnects) ("replayed", st.replayed) ("resumedBySnapshot", st.resumedBySnapshot)
        ("mediaSent", st.mediaSent) ("mediaReceived", st.mediaReceived) ("rejoined", st.rejoined) ("tag", (int) live->myTag())
        ("people", (int) live->getPeople().size()) ("hints", hints.joinIntoString (" | ").substring (0, 2000))
        ("channelsOpened", st.channelsOpened) ("legacyPeers", st.legacyPeers) ("droppedUnadmitted", st.droppedUnadmitted);
    dir.getChildFile ("final.json").replaceWithText (fin.line() + "\n");
    log.write (Obj() ("ev", "final") ("digest", digest) ("jsonDigest", jsonDigest) ("settled", settled));
    if (live->isActive())
        live->sendChat ("final " + name + " " + digest);
    // the host ends the session once every guest has written its result; a guest waits for that end
    if (isHost)
        pumpUntil ([&] { return doneFrom ("final") >= peersWanted - 1 || ! live->isActive(); }, 120000);
    else
        pumpUntil ([&] { return ! live->isActive(); }, 150000);
    if (live->isActive())
        live->leave();
    pumpUntil ([] { return false; }, 300);
    log.write (Obj() ("ev", "exit"));
    log.flush();
    return settled ? 0 : 1;
}

// --- a raw peer (crafted messages) --------------------------------------------------------------------------------------
int runRaw (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--sessionraw");
    const auto code = readCode (args[i + 1].unquoted());
    const juce::File report (args[i + 2].unquoted());
    const auto relay = argAfter (args, "--relay", "http://127.0.0.1:8082").trimCharactersAtEnd ("/");
    const auto what = argAfter (args, "--send", "hello-old");
    juce::String out;
    auto line = [&] (const juce::String& s) {
        out << s << "\n";
        report.replaceWithText (out);
    };
    const auto invite = livecrypto::parseCode (code.toStdString());
    if (! invite)
    {
        line ("result=FAIL not an invite code");
        return 1;
    }
    const auto keys = livecrypto::derive (*invite);
    auto ws = relay.startsWithIgnoreCase ("https://") ? "wss://" + relay.substring (8) : "ws://" + relay.fromFirstOccurrenceOf ("://", false, false);
    ws += "/v1/rooms/" + u8 (invite->room) + "/ws";
    livelink::Connection link;
    link.open (ws.toStdString(), keys.relayToken, "LYNX-SHARE/raw-peer");
    livecrypto::Sealer sealer (keys.key);
    livecrypto::Opener opener (keys.key);
    int myPeer = 0;
    std::set<int> others;
    auto drain = [&] (double ms) {
        const auto until = wallMs() + ms;
        while (wallMs() < until)
        {
            for (auto& e : link.events())
            {
                using T = livelink::Event::Type;
                if (e.type == T::text)
                {
                    const auto ctl = lynx::safejson::parse (u8 (e.text));
                    if (ctl["type"].toString() == "welcome")
                    {
                        myPeer = (int) ctl["peer"];
                        if (auto* a = ctl["peers"].getArray())
                            for (const auto& p : *a)
                                if ((int) p != myPeer)
                                    others.insert ((int) p);
                    }
                    else if (ctl["type"].toString() == "leave")
                        line ("relay: peer " + ctl["peer"].toString() + " left (" + juce::String (wallMs(), 0) + ")");
                    else if (ctl["type"].toString() == "join")
                        others.insert ((int) ctl["peer"]);
                }
                else if (e.type == T::binary && e.bytes.size() > 2 && e.bytes[1] == 1)
                {
                    std::vector<std::uint8_t> sealed (e.bytes.begin() + 2, e.bytes.end());
                    if (auto plain = opener.open (sealed); plain && ! plain->empty() && (*plain)[0] == 'J')
                        line ("from peer " + juce::String ((int) e.bytes[0]) + ": "
                              + utf8text::toJuce (std::string_view ((const char*) plain->data() + 1, plain->size() - 1)).substring (0, 400));
                }
                else if (e.type == T::closed)
                    line ("closed " + juce::String (e.code) + " " + u8 (e.text));
            }
            juce::Thread::sleep (5);
        }
    };
    drain (3000);
    line ("my peer " + juce::String (myPeer) + ", others " + juce::String ((int) others.size()));
    if (myPeer == 0)
    {
        line ("result=FAIL no welcome");
        return 1;
    }
    auto sendPlain = [&] (const std::string& text) {
        std::vector<std::uint8_t> plain;
        plain.push_back ('J');
        plain.insert (plain.end(), text.begin(), text.end());
        const auto sealed = sealer.seal (plain);
        std::vector<std::uint8_t> frame { 0, 1 }; // to everyone, one piece
        frame.insert (frame.end(), sealed.begin(), sealed.end());
        line ("sending " + juce::String ((int) frame.size()) + " bytes (" + what + ")");
        link.send (std::move (frame));
    };
    const auto depth = juce::jmax (1, what.fromFirstOccurrenceOf (":", false, false).getIntValue());
    if (what == "hello-old")
        sendPlain ("{\"t\":\"hello\",\"name\":\"Old copy\",\"version\":\"0.1.29\",\"protocol\":3}");
    else if (what == "hello-v033")
        sendPlain ("{\"t\":\"hello\",\"name\":\"Copy 0.1.33\",\"version\":\"0.1.33\",\"protocol\":" + std::to_string (live::protocolVersion) + "}");
    else if (what.startsWith ("deepsong"))
    {
        // a commit whose patch song is nested deep (the outer message is shallow): reaches ProjectFile::fromJson
        std::string s = "{\"t\":\"commit\",\"rev\":99,\"origin\":1,\"seq\":1,\"patch\":{\"set\":[\"g:0000000000000000\"],\"song\":\"";
        s += std::string ((std::size_t) depth, '[');
        s += "\"}}";
        sendPlain (s);
    }
    else if (what.startsWith ("deep"))
        sendPlain (std::string ((std::size_t) depth, '['));
    else if (what == "unadmitted")
    {
        // round 190xf: what a peer with the code but never let in may not get read (each must be dropped before JSON):
        // a commit, an oversized message, the piece of a big frame and a media chunk
        sendPlain ("{\"t\":\"commit\",\"rev\":99,\"origin\":2,\"seq\":1,\"patch\":{}}");
        sendPlain ("{\"t\":\"hello\",\"name\":\"" + std::string (5000, 'x') + "\"}");
        {
            std::vector<std::uint8_t> plain { 'J', '{', '}' };
            const auto sealed = sealer.seal (plain);
            std::vector<std::uint8_t> frame { 0, 2, 1, 0, 0, 0, 0, 0, 2, 0 }; // (piece 0 of 2)
            frame.insert (frame.end(), sealed.begin(), sealed.end());
            link.send (std::move (frame));
        }
        {
            std::vector<std::uint8_t> plain (64, 0);
            plain[0] = 'M';
            const auto sealed = sealer.seal (plain);
            std::vector<std::uint8_t> frame { 0, 1 };
            frame.insert (frame.end(), sealed.begin(), sealed.end());
            link.send (std::move (frame));
        }
        line ("sent 4 frames a peer not let in may not send");
    }
    drain (8000);
    line ("result=OK");
    link.close();
    return 0;
}

// --- the live checks of round 190xf --------------------------------------------------------------------------------------
int runCheck (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--live190xftest");
    const juce::File report (args[i + 1].unquoted());
    const auto relay = argAfter (args, "--relay", "http://127.0.0.1:8082");
    const auto shots = argAfter (args, "--shots"); // (a folder: the "Reconnecting..." state at 100 % and 150 %)
    juce::String log;
    int failures = 0;
    auto line = [&] (const juce::String& s) {
        log << s << "\n";
        report.replaceWithText (log);
    };
    auto check = [&] (bool good, const juce::String& what) {
        failures += good ? 0 : 1;
        line ((good ? "ok   " : "FAIL ") + what);
        return good;
    };
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-live190xf");
    dir.deleteRecursively();
    struct Peer
    {
        juce::String name;
        std::unique_ptr<AudioEngine> engine;
        std::unique_ptr<LiveSessionManager> live;
        juce::StringArray hints, ended;
    };
    std::vector<std::unique_ptr<Peer>> peers;
    for (const auto* name : { "Host", "Ana", "Lia", "Rui" })
    {
        auto p = std::make_unique<Peer>();
        p->name = name;
        p->engine = std::make_unique<AudioEngine> (false);
        p->live = std::make_unique<LiveSessionManager> (*p->engine);
        auto* raw = p.get();
        p->live->onHint = [raw] (const juce::String& h) { raw->hints.add (h); };
        p->live->onEnded = [raw] (const juce::String& h) { raw->ended.add (h); };
        peers.push_back (std::move (p));
    }
    auto& host = *peers[0];
    auto& ana = *peers[1];
    auto& lia = *peers[2];
    auto& rui = *peers[3];
    auto pumpUntil = [&] (const std::function<bool()>& done, int timeoutMs) {
        const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
        while (juce::Time::getMillisecondCounter() < until)
        {
            for (auto& p : peers)
            {
                p->live->pump();
                p->engine->freeRetiredRacks(); // (the app's message loop does this)
            }
            if (done())
                return true;
            juce::Thread::sleep (3);
        }
        return false;
    };
    auto options = [&] (Peer& p) {
        LiveSessionManager::Options o;
        o.relay = relay;
        o.name = p.name;
        o.autoAccept = true;
        o.inlineWork = true;
        o.folder = dir.getChildFile (p.name + " media");
        o.journal = dir.getChildFile ("host journal.json");
        o.guestJournal = dir.getChildFile (p.name + " guest journal.json");
        o.noExchange = &p == &rui; // (Rui plays a copy before 0.1.35)
        o.chatFolder = dir.getChildFile ("chats " + p.name); // (round 190zz-C)
        return o;
    };
    auto allLive = [&] {
        return std::all_of (peers.begin(), peers.end(), [] (const auto& p) { return p->live->getState() == S::live; });
    };

    host.engine->setSong (Song::makeDefault());
    host.live->start (options (host));
    if (! check (pumpUntil ([&] { return host.live->getState() == S::live || ! host.live->isActive(); }, 30000) && host.live->getState() == S::live,
                 "the host opened a room: " + host.live->getStatus()))
    {
        line ("RESULT FAIL");
        return 1;
    }
    const auto code = host.live->getInviteCode();
    for (auto* p : { &ana, &lia, &rui })
    {
        p->live->join (code, options (*p));
        pumpUntil ([&] { return p->live->getState() == S::live || ! p->live->isActive(); }, 60000);
    }
    check (allLive(), "Ana, Lia and Rui joined");

    // 1. forward secrecy: a channel with each guest of 0.1.35, the session key with the older copy
    {
        const auto hs = host.live->getStats();
        check (hs.channelsOpened == 2 && hs.legacyPeers == 1, "host: 2 forward-secret channels, 1 guest before 0.1.35 (" + juce::String (hs.channelsOpened) + ", "
                                                                 + juce::String (hs.legacyPeers) + ")");
        check (ana.live->hasChannel (ana.live->hostRelayPeer()) && lia.live->hasChannel (lia.live->hostRelayPeer()), "Ana and Lia talk to the host over their channels");
        check (! rui.live->hasChannel (rui.live->hostRelayPeer()) && rui.live->getStats().legacyPeers == 1, "Rui (no exchange) stays on the session key");
        check (host.hints.joinIntoString ("|").contains ("newer encryption"), "the host is told Rui's copy should be updated");
    }

    // 2. edits from everyone arrive everywhere
    for (auto* p : { &host, &ana, &lia, &rui })
        p->engine->editSong ([&] (Song& s) {
            Pattern pat;
            pat.name = ("from " + p->name).toStdString();
            s.patterns.push_back (pat);
        });
    const bool same = pumpUntil ([&] {
        if (! allLive())
            return false;
        const auto d = host.live->digest();
        return d.isNotEmpty() && std::all_of (peers.begin(), peers.end(), [&] (const auto& p) { return p->live->pendingEdits() == 0 && p->live->digest() == d; })
               && host.live->revision() >= 5;
    }, 30000);
    check (same, "edits of all four (two channels and the session key) converge: " + host.live->digest());

    // 3. chat: delivery, one order for everyone, unread counts
    for (auto& p : peers)
        p->live->markChatRead();
    for (int k = 0; k < 5; ++k)
        for (auto& p : peers)
        {
            p->live->sendChat (p->name + " " + juce::String (k));
            pumpUntil ([] { return false; }, 2);
        }
    auto chatOf = [] (Peer& p) {
        juce::StringArray lines;
        for (const auto& l : p.live->getChat())
            lines.add (l.name + ": " + l.text);
        return lines;
    };
    pumpUntil ([&] { return std::all_of (peers.begin(), peers.end(), [&] (const auto& p) { return p->live->getChat().size() >= 20; }); }, 20000);
    {
        const auto order = chatOf (host);
        bool sameOrder = order.size() == 20, perSender = true;
        for (auto& p : peers)
            sameOrder = sameOrder && chatOf (*p) == order;
        for (auto& p : peers)
        {
            int next = 0;
            for (const auto& l : order)
                if (l.startsWith (p->name + ": "))
                    perSender = perSender && l == p->name + ": " + p->name + " " + juce::String (next++);
            perSender = perSender && next == 5;
        }
        check (sameOrder, "chat: all 20 lines reach everyone, in the host's one order (" + juce::String (order.size()) + ")");
        check (perSender, "chat: each person's lines keep the order they were typed in");
        bool unreadOk = true;
        for (auto& p : peers)
            unreadOk = unreadOk && p->live->unreadChat() == 15;
        check (unreadOk, "chat: 15 unread lines each (their own 5 are not unread)");
        lia.live->markChatRead();
        check (lia.live->unreadChat() == 0, "chat: read is read");
        bool guestToGuest = false;
        for (const auto& l : lia.live->getChat())
            guestToGuest = guestToGuest || (l.name == "Ana" && ! l.mine);
        check (guestToGuest, "chat: a guest's line reaches another guest through the host");
    }

    // 4. the 300-line trim
    for (int k = 1; k <= 320; ++k)
    {
        host.live->sendChat ("t " + juce::String (k));
        if (k % 20 == 0)
            pumpUntil ([] { return false; }, 5);
    }
    pumpUntil ([&] { return std::all_of (peers.begin(), peers.end(), [&] (const auto& p) { return ! p->live->getChat().empty() && p->live->getChat().back().text == "t 320"; }); }, 20000);
    {
        bool trimmed = true;
        for (auto& p : peers)
            trimmed = trimmed && p->live->getChat().size() == live::chatKeep && p->live->getChat().front().text == "t 21" && p->live->getChat().back().text == "t 320";
        check (trimmed, "chat: every copy keeps the last 300 lines (t 21 ... t 320)");
        check (lia.live->unreadChat() <= (int) lia.live->getChat().size() && host.live->unreadChat() <= (int) host.live->getChat().size(),
               "chat: the unread count never passes the lines kept (" + juce::String (lia.live->unreadChat()) + ")");
    }

    // 5. a line typed while the connection is down goes out when it is back (the drop as a relay restart: 4004)
    ana.live->dropConnection (true);
    check (ana.live->getState() == S::reconnecting && ana.live->getStatus().contains ("relay is restarting"), "Ana's connection dropped: " + ana.live->getStatus());
    check (ana.hints.size() > 0 && ana.hints[ana.hints.size() - 1].contains ("nothing is lost") && ana.ended.isEmpty(), "a calm hint, nothing ended: " + ana.hints[ana.hints.size() - 1]);
    if (shots.isNotEmpty())
    {
        // the title bar's presence strip and the hint bar as the main window shows them in this state
        for (const float scale : { 1.0f, 1.5f })
        {
            const int w = 760, h = 58;
            juce::Image img (juce::Image::ARGB, (int) (w * scale), (int) (h * scale), true);
            {
                juce::Graphics g (img);
                g.addTransform (juce::AffineTransform::scale (scale));
                g.fillAll (theme::colour::bg1);
                liveui::paintPresence (g, { 8, 2, w - 16, 26 }, *ana.live);
                ui::HintBar bar;
                bar.setBounds (0, 0, w - 16, 24);
                bar.setHint ({ ana.hints[ana.hints.size() - 1], {} });
                g.saveState();
                g.setOrigin (8, 30);
                bar.paintEntireComponent (g, false);
                g.restoreState();
            }
            const auto file = juce::File (shots).getChildFile (juce::String ("reconnecting-") + (scale > 1.0f ? "150" : "100") + ".png");
            file.getParentDirectory().createDirectory();
            juce::FileOutputStream out (file);
            if (out.openedOk())
            {
                out.setPosition (0);
                out.truncate();
                juce::PNGImageFormat().writeImageToStream (img, out);
            }
            line ("shot " + file.getFullPathName());
        }
    }
    ana.live->sendChat ("typed while away");
    const bool back = pumpUntil ([&] { return ana.live->getState() == S::live; }, 30000);
    const bool arrived = back && pumpUntil ([&] {
        for (const auto& l : lia.live->getChat())
            if (l.text == "typed while away")
                return true;
        return false;
    }, 15000);
    check (back && arrived, "chat: the line Ana typed while reconnecting reached Lia");

    // 5b. round 190zz-C (I-liveChat 676e6d / c5fa7c): presence cues and the kept chat
    {
        ana.live->chatTyping();
        check (pumpUntil ([&] { return host.live->typingNames().contains ("Ana") && lia.live->typingNames().contains ("Ana"); }, 8000),
               "cues: Ana is typing -> the host and Lia show it (" + host.live->typingNames().joinIntoString (",") + ")");
        ana.live->sendChat ("cue line");
        const auto pendingFirst = ! ana.live->getChat().empty() && ana.live->getChat().back().text == "cue line" && ana.live->getChat().back().pending;
        auto delivered = [&] () -> const LiveSessionManager::ChatLine* {
            for (const auto& l : ana.live->getChat())
                if (l.text == "cue line" && ! l.pending && l.id > 0)
                    return &l;
            return nullptr;
        };
        const bool got = pumpUntil ([&] { return delivered() != nullptr
                                                 && std::none_of (ana.live->getChat().begin(), ana.live->getChat().end(), [] (const auto& l) { return l.pending; }); }, 15000);
        check (pendingFirst && got, "cues: Ana's line shows as sending, then delivered with the host's number (" + juce::String (got ? (int) delivered()->id : 0) + ")");
        check (pumpUntil ([&] { return ! ana.live->typingNames().contains ("Ana") && ! host.live->typingNames().contains ("Ana"); }, 1000),
               "cues: her line ends \"is typing\" on the host");
        host.live->markChatRead();
        lia.live->markChatRead();
        const bool read = got && pumpUntil ([&] {
            const auto* l = delivered();
            return l != nullptr && ana.live->readBy (*l).contains ("Host") && ana.live->readBy (*l).contains ("Lia");
        }, 15000);
        check (read, "cues: Ana sees her line read by the host and Lia (" + (delivered() != nullptr ? ana.live->readBy (*delivered()).joinIntoString (", ") : juce::String()) + ")");
        check (! ana.live->keepsChat() && LiveSessionManager::savedChats (dir.getChildFile ("chats Ana")).empty(), "kept chat: off by default, nothing written");
        ana.live->setKeepChat (true);
        const auto kept = LiveSessionManager::savedChats (dir.getChildFile ("chats Ana"));
        check (ana.live->keepsChat() && kept.size() == 1 && kept[0].lines >= 1 && kept[0].file.getFileNameWithoutExtension() == ana.live->getRoomId(),
               "kept chat: ticked, the room's lines are on Ana's computer only (" + juce::String (kept.empty() ? 0 : kept[0].lines) + " lines)");
        lia.live->sendChat ("after keeping");
        check (pumpUntil ([&] {
                   const auto lines = LiveSessionManager::readSavedChat (dir.getChildFile ("chats Ana").getChildFile (ana.live->getRoomId() + ".txt"));
                   return ! lines.empty() && lines.back().text == "after keeping";
               }, 15000),
               "kept chat: a new line is added to Ana's file");
        check (LiveSessionManager::savedChats (dir.getChildFile ("chats Lia")).empty(), "kept chat: Lia did not tick it: nothing on her computer");
    }
    check (ana.live->hasChannel (ana.live->hostRelayPeer()) && ana.live->getStats().channelsOpened == 2, "Ana's new connection has a new channel");

    // 6. a peer with the code that was never let in: what it sends is dropped before it is read (Rui leaves first: a
    // room holds 4 connections)
    rui.live->leave();
    check (pumpUntil ([&] { return ! rui.live->isActive(); }, 15000), "Rui left (room for one more connection)");
    pumpUntil ([] { return false; }, 1500); // (the relay frees his place when his socket closes)
    {
        int before[3];
        for (int k = 0; k < 3; ++k)
            before[k] = peers[(std::size_t) k]->live->getStats().droppedUnadmitted;
        const auto rev = host.live->revision();
        const auto invite = livecrypto::parseCode (code.toStdString());
        const auto keys = livecrypto::derive (*invite);
        auto ws = relay.trimCharactersAtEnd ("/");
        ws = ws.startsWithIgnoreCase ("https://") ? "wss://" + ws.substring (8) : "ws://" + ws.fromFirstOccurrenceOf ("://", false, false);
        livelink::Connection link;
        link.open ((ws + "/v1/rooms/" + u8 (invite->room) + "/ws").toStdString(), keys.relayToken, "LYNX-SHARE/raw-peer");
        livecrypto::Sealer sealer (keys.key);
        check (pumpUntil ([&] { return link.isOpen(); }, 10000), "the raw peer is in the room (the relay let it connect with the token)");
        auto sendPlain = [&] (const std::vector<std::uint8_t>& plain, std::uint8_t kind) {
            const auto sealed = sealer.seal (plain);
            std::vector<std::uint8_t> frame { 0, kind };
            if (kind == 2)
                frame.insert (frame.end(), { 1, 0, 0, 0, 0, 0, 2, 0 });
            frame.insert (frame.end(), sealed.begin(), sealed.end());
            link.send (std::move (frame));
        };
        auto json = [] (const std::string& t) {
            std::vector<std::uint8_t> v { 'J' };
            v.insert (v.end(), t.begin(), t.end());
            return v;
        };
        sendPlain (json ("{\"t\":\"commit\",\"rev\":99,\"origin\":2,\"seq\":1,\"patch\":{}}"), 1);
        sendPlain (json ("{\"t\":\"hello\",\"name\":\"" + std::string (5000, 'x') + "\"}"), 1);
        sendPlain (json ("{}"), 2);
        sendPlain (std::vector<std::uint8_t> (64, 'M'), 1);
        sendPlain (json (std::string (20000, '[')), 1);
        pumpUntil ([&] { return host.live->getStats().droppedUnadmitted >= before[0] + 5; }, 10000);
        pumpUntil ([] { return false; }, 500);
        link.close();
        juce::String counts;
        bool all = true;
        for (int k = 0; k < 3; ++k)
        {
            const auto now = peers[(std::size_t) k]->live->getStats().droppedUnadmitted - before[k];
            counts << peers[(std::size_t) k]->name << " " << now << " ";
            all = all && now >= 5;
        }
        check (all, "5 frames from a peer never let in are dropped before JSON on every computer (" + counts.trim() + ")");
        check (host.live->revision() == rev && host.live->getState() == S::live && ana.live->getState() == S::live && lia.live->getState() == S::live,
               "the session goes on unchanged");
    }

    // 7. the host ends: the guests are told the host ended it (the relay's own close says nothing about the host)
    host.live->leave();
    pumpUntil ([&] { return ! ana.live->isActive() && ! lia.live->isActive(); }, 15000);
    check (ana.ended.joinIntoString ("|").contains ("The host ended the live session"), "a guest is told the host ended: " + ana.ended.joinIntoString ("|"));
    {
        const auto kept = LiveSessionManager::savedChats (dir.getChildFile ("chats Ana")); // (round 190zz-C)
        check (kept.size() == 1 && kept[0].lines >= 2, "kept chat: Ana's copy stays after the room closed (" + juce::String (kept.empty() ? 0 : kept[0].lines) + " lines)");
    }
    dir.deleteRecursively();
    line (failures == 0 ? "RESULT OK" : "RESULT FAIL (" + juce::String (failures) + ")");
    return failures == 0 ? 0 : 1;
}

// Round 190zz-C (audit I-remotePlugins:2.0:45bf52): the felt latency of a remote parameter move. LYNX --liveremotelat
// <report.txt> --relay URL --plugin <instrument.vst3> [--moves N]: a host shares the plugin, a guest without it plays a
// riff through it (the host renders the guest's part), then the guest turns the plugin's first parameter N times. For
// each move: when the host has the value (its running plugin plays it: what the host hears) and when the guest has the
// new render (what the guest hears; it includes the live stand-ins' 2 s wait after the last change, standInDelayMs, as
// in the app). scripts/live-remote-latency.sh runs it over a local relay under tc netem profiles.
int runRemoteLatency (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--liveremotelat");
    const juce::File report (args[i + 1].unquoted());
    const auto relay = argAfter (args, "--relay", "http://127.0.0.1:8082");
    const auto pluginFile = argAfter (args, "--plugin");
    const auto moves = juce::jlimit (1, 200, argAfter (args, "--moves", "12").getIntValue());
    juce::String log;
    auto line = [&] (const juce::String& s) {
        log << s << "\n";
        report.replaceWithText (log);
    };
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-liveremotelat-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
    struct Peer
    {
        juce::String name;
        std::unique_ptr<AudioEngine> engine;
        std::unique_ptr<LiveSessionManager> live;
    };
    Peer host, guest;
    for (auto* p : { &host, &guest })
    {
        p->name = p == &host ? "Host" : "Rui";
        p->engine = std::make_unique<AudioEngine> (false);
        p->live = std::make_unique<LiveSessionManager> (*p->engine);
    }
    auto pumpUntil = [&] (const std::function<bool()>& done, int timeoutMs) {
        const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
        while (juce::Time::getMillisecondCounter() < until)
        {
            for (auto* p : { &host, &guest })
            {
                p->live->pump();
                p->engine->freeRetiredRacks();
            }
            if (done())
                return true;
            juce::Thread::sleep (1);
        }
        return false;
    };
    auto options = [&] (Peer& p) {
        LiveSessionManager::Options o;
        o.relay = relay;
        o.name = p.name;
        o.autoAccept = true;
        o.inlineWork = true;
        o.folder = dir.getChildFile (p.name + " media");
        o.journal = dir.getChildFile ("host journal.json");
        o.guestJournal = dir.getChildFile (p.name + " guest journal.json");
        o.chatFolder = dir.getChildFile ("chats");
        return o;
    };
    auto fail = [&] (const juce::String& why) {
        line ("RESULT FAIL " + why);
        dir.deleteRecursively();
        return 1;
    };
    if (! juce::File (pluginFile).exists())
        return fail ("no --plugin <instrument.vst3>");
    host.engine->setSong (Song::makeDefault());
    host.live->start (options (host));
    if (! pumpUntil ([&] { return host.live->getState() == S::live; }, 30000))
        return fail ("the host did not open a room: " + host.live->getStatus());
    guest.live->join (host.live->getInviteCode(), options (guest));
    if (! pumpUntil ([&] { return guest.live->getState() == S::live; }, 60000))
        return fail ("the guest did not join: " + guest.live->getStatus());
    auto& plugins = host.engine->getPluginHost();
    plugins.addPluginFile (juce::File (pluginFile));
    juce::PluginDescription instrument;
    bool found = false;
    for (const auto& type : plugins.getKnownPlugins().getTypes())
        if (type.isInstrument && juce::File (type.fileOrIdentifier).getFileName() == juce::File (pluginFile).getFileName())
            instrument = type, found = true;
    if (! found || ! host.live->sharePlugin (instrument.createIdentifierString().toStdString(), true))
        return fail ("the plugin could not be shared");
    if (! pumpUntil ([&] { return guest.live->sharedPlugins().size() == 1; }, 15000) || guest.live->sharedPlugins().front().params.empty())
        return fail ("the guest did not get the shared plugin (or it has no parameter)");
    // the first real parameter (not one of the MIDI CC stand-ins some plugins list first)
    auto param = guest.live->sharedPlugins().front().params.front();
    for (const auto& p : guest.live->sharedPlugins().front().params)
        if (! juce::String (p.name).startsWithIgnoreCase ("MIDI "))
        {
            param = p;
            break;
        }
    guest.engine->editSong ([&] (Song& s) {
        ChannelDef c;
        c.name = "Remote";
        c.instrument = InstrumentKind::plugin;
        c.plugin = guest.live->sharedPluginRef (guest.live->sharedPlugins().front());
        const auto* me = s.session.find (s.session.me);
        c.mixerTrack = me != nullptr ? me->insertFirst : 0;
        s.channels.push_back (c);
        Pattern pat;
        pat.name = "Remote riff";
        for (int n = 0; n < 4; ++n)
            pat.notes.push_back ({ (std::int64_t) n * ppq, ppq / 2, (int) s.channels.size() - 1, 57 + 2 * n, 0.9f });
        s.patterns.push_back (pat);
    });
    auto place = [] (Peer& p) {
        const auto& song = p.engine->getSong();
        for (std::size_t c = 0; c < song.channels.size(); ++c)
            if (song.channels[c].name == "Remote")
                return remoteplug::Place { { live::Kind::channel, song.channels[c].uid, 0 }, -1 };
        return remoteplug::Place {};
    };
    auto sources = [&] (Peer& p) {
        juce::String all;
        const auto& song = p.engine->getSong();
        for (const auto& c : song.channels)
            if (c.name == "Remote")
                for (const auto& st : c.standIns)
                {
                    if (! juce::File (u8 (st.path)).existsAsFile())
                        return juce::String();
                    all << u8 (st.sourceHash) << ";";
                }
        return all;
    };
    using HS = LiveSessionManager::HostedState;
    const auto t0 = wallMs();
    if (! pumpUntil ([&] { return sources (guest).isNotEmpty() && guest.live->hostedState (place (guest)) == HS::upToDate; }, 120000))
        return fail ("the first render never reached the guest");
    line ("plugin " + instrument.name + ", parameter \"" + u8 (param.name) + "\", first render reached the guest in " + juce::String (wallMs() - t0, 0) + " ms");
    std::vector<double> hostMs, guestMs;
    for (int k = 0; k < moves; ++k)
    {
        const auto before = sources (guest);
        const float value = k % 2 == 0 ? 0.85f : 0.15f;
        const auto start = wallMs();
        guest.engine->editSong ([&] (Song& s) {
            if (auto* r = remoteplug::refAt (s, place (guest)))
                remoteplug::setValue (*r, param.index, value);
        }, false);
        double atHost = -1.0, atGuest = -1.0;
        pumpUntil ([&] {
            if (atHost < 0.0)
                if (const auto* r = remoteplug::refAt (host.engine->getSong(), place (host)); r != nullptr && std::abs (remoteplug::valueOf (*r, param.index, -1.0f) - value) < 0.002f)
                    atHost = wallMs() - start;
            if (atGuest < 0.0)
            {
                const auto now = sources (guest);
                if (now.isNotEmpty() && now != before && guest.live->hostedState (place (guest)) == HS::upToDate)
                    atGuest = wallMs() - start;
            }
            return atHost >= 0.0 && atGuest >= 0.0;
        }, 60000);
        line ("move " + juce::String (k + 1) + ": host has the value in " + juce::String (atHost, 1) + " ms, the guest hears the new render in " + juce::String (atGuest, 1) + " ms");
        if (atHost >= 0.0) hostMs.push_back (atHost);
        if (atGuest >= 0.0) guestMs.push_back (atGuest);
        pumpUntil ([] { return false; }, 300);
    }
    auto stat = [] (std::vector<double> v) {
        if (v.empty())
            return juce::String ("{\"n\":0}");
        std::sort (v.begin(), v.end());
        const auto median = v.size() % 2 == 1 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
        const auto p95 = v[std::min (v.size() - 1, (std::size_t) (0.95 * (double) v.size()))];
        return "{\"n\":" + juce::String ((int) v.size()) + ",\"median_ms\":" + juce::String (median, 1) + ",\"p95_ms\":" + juce::String (p95, 1)
               + ",\"min_ms\":" + juce::String (v.front(), 1) + ",\"max_ms\":" + juce::String (v.back(), 1) + "}";
    };
    line ("JSON {\"moves\":" + juce::String (moves) + ",\"host\":" + stat (hostMs) + ",\"guest\":" + stat (guestMs) + ",\"rendered\":"
          + juce::String (host.live->getStats().hostedRendered) + "}");
    host.live->leave();
    pumpUntil ([&] { return ! guest.live->isActive(); }, 15000);
    dir.deleteRecursively();
    const bool ok = (int) hostMs.size() == moves && (int) guestMs.size() == moves;
    line (ok ? "RESULT OK" : "RESULT FAIL (" + juce::String (moves - (int) guestMs.size()) + " moves never reached the guest)");
    return ok ? 0 : 1;
}
} // namespace

int run (const juce::StringArray& args)
{
    if (args.contains ("--liveremotelat"))
        return runRemoteLatency (args);
    if (args.contains ("--livesoak"))
        return runSoak (args);
    if (args.contains ("--sessionraw"))
        return runRaw (args);
    if (args.contains ("--live190xftest"))
        return runCheck (args);
    return -1;
}
} // namespace lynx::livesoak

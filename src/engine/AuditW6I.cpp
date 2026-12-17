// Round 190wy (audit 0.1.35 Wave 6), lane I: headless measuring routes (see AuditW6.h). Owned by lane I only.
//
//   --livesoak host|guest <dir> --relay URL [--code CODE|@file] [--name N] [--seed S] [--rate edits/min] [--until epochMs |
//              --duration s] [--peers N] [--upload-every s] [--settle s] [--resume] [--crash-at s] [--leave-at s --rejoin-after s]
//       one session client (no window, no message loop) that makes scripted random edits of its own parts (notes, clip moves,
//       mixer volume / pan, effect parameters, a sample upload every --upload-every s) at a set rate until a set time, logs each
//       own edit (id + wall time) and when each other client's edit became visible here (<dir>/events.jsonl: clients on one
//       machine share the wall clock), survives reconnects (LiveSessionManager reconnects by itself), then settles and writes
//       <dir>/final.json (digest@revision, canonical-JSON digest, stats, RSS / CPU) and <dir>/song.json (the session's shared
//       song as canonical JSON, the --projectjson form). --resume: start from the journal in <dir> (host: resumeHost, guest:
//       resumeGuest). --crash-at s: abandon() at s (a crash: journal kept), exit 7. --leave-at / --rejoin-after (guest): leave
//       the session at s and join again with the code after the given seconds.
//   --sessionraw <code|@file> <out.txt> --relay URL --send hello-old|hello-v033|deep[:N]|deepsong[:N]
//       a raw peer with the invite code (no LiveSessionManager): sends one crafted sealed message to everyone in the room and
//       prints what comes back (the version-mismatch answer, the old-guest notice, or nothing when a peer died).
//   --updatecheck <releases.json> <out.json>
//       core/UpdateCheck's offer for each running version x build flavour on a real GitHub release list.
//   --sessionfuzz <seconds> <seed> <out.json> [--deep N]
//       feeds mutated / random session messages straight into the receive path (handleFrame / handleMessage, host and guest
//       side, in-process, no network): the [1] / [2] frame wrapper with lying fragment headers, sealed frames with a valid key
//       so the parser is reached ('J' / 'Z' / 'M' / 'F' / other plain texts), every JSON message kind with mutated fields,
//       media chunk headers with lying counts, and journals (readJournal / readGuestJournal). JSON nesting stays <= 200 deep
//       unless --deep N, which sends ONE message nested N deep (expected to show the parser's missing depth limit).
//
// The fuzz needs the manager's private receive path: this file (an audit tool only) opens the class with `#define private
// public` around its header. No other file sees that; the class layout does not change.

#include "engine/AuditW6.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

#include "core/LiveCrypto.h"
#include "core/LiveSession.h"
#include "core/MissingFiles.h"
#include "core/ProjectSafety.h"
#include "engine/SafeJson.h" // (rollup 190yj: round 190wx's JSON lint)
#include "core/RemotePlugins.h"
#include "core/SessionIds.h"
#include "core/Sha256.h"
#include "core/UpdateCheck.h"
#include "engine/AudioEngine.h"
#include "engine/LiveLink.h"
#include "engine/ProjectFile.h"
#include "engine/SessionPack.h"

#define private public
#include "engine/LiveSessions.h"
#undef private

#if JUCE_LINUX || JUCE_MAC
 #include <sys/resource.h>
#endif

namespace lynx::auditw6
{
namespace
{
using S = LiveSessionManager::State;

// length-bounded fromUTF8: the single-arg (c_str) form heap-overflows in JUCE on invalid UTF-8 (writeAll copies past the
// buffer getBytesRequiredFor sized) — which is what a fuzzer feeds. This is the same shape as LiveSessions.cpp:80 str().
juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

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
    if (! live.replica)
        return {};
    Song song = live.authority ? live.authority->confirmed() : live.replica->confirmed();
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
    juce::String code;

    S lastState = S::idle;
    juce::String lastStatus;
    juce::int64 lastBytesSent = 0, lastBytesRecv = 0;
    double lastStat = 0;
    auto pumpOnce = [&] {
        live->pump();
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
                       ("pending", live->pendingEdits()) ("state", stateName (live->getState())));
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
        ("people", (int) live->getPeople().size()) ("hints", hints.joinIntoString (" | ").substring (0, 2000));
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
    link.open (ws.toStdString(), keys.relayToken, "LYNX-SHARE/audit-raw");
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
                              + juce::String::fromUTF8 ((const char*) plain->data() + 1, (int) plain->size() - 1).substring (0, 400));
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
    drain (8000);
    line ("result=OK");
    link.close();
    return 0;
}

// --- the in-process fuzz ----------------------------------------------------------------------------------------------
struct Fuzz
{
    juce::Random r;
    explicit Fuzz (int seed) : r (seed) {}

    juce::var randomScalar()
    {
        switch (r.nextInt (12))
        {
            case 0: return juce::var();
            case 1: return r.nextBool();
            case 2: return r.nextInt();
            case 3: return (juce::int64) r.nextInt64();
            case 4: return -1;
            case 5: return r.nextDouble() * 1e300;
            case 6: return juce::String (std::string ((std::size_t) r.nextInt (5000), (char) ('a' + r.nextInt (26))));
            case 7: return juce::String ("lynx-media:" + std::string (64, 'a') + "/../../x.wav");
            case 8: return juce::String ("c:" + std::to_string (r.nextInt64()));
            case 9: return 2147483647;
            case 10: return (juce::int64) 9223372036854775807LL;
            default: return juce::String::repeatedString (juce::CharPointer_UTF8 ("\xe2\x82\xac"), r.nextInt (300));
        }
    }
    juce::var randomVar (int depth)
    {
        if (depth > 6 || r.nextInt (3) == 0)
            return randomScalar();
        if (r.nextBool())
        {
            juce::Array<juce::var> a;
            for (int k = r.nextInt (6); --k >= 0;)
                a.add (randomVar (depth + 1));
            return a;
        }
        Obj o;
        static const char* names[] = { "t", "tag", "name", "colour", "token", "song", "sha", "keys", "keepFull", "version", "text", "rev", "reason",
                                       "protocol", "pos", "playing", "perms", "packed", "nonce", "from", "epoch", "editEverything", "settings", "set", "seq",
                                       "rejected", "recording", "patch", "origin", "online", "listener", "host", "del", "at", "yours", "sig", "session",
                                       "resumed", "resume", "quiet", "plugins", "needs", "manifest", "lost", "list", "limit", "hostKey", "code", "chat",
                                       "bpm", "base" };
        for (int k = r.nextInt (6); --k >= 0;)
            o (names[r.nextInt ((int) (sizeof names / sizeof names[0]))], randomVar (depth + 1));
        return o.v;
    }
    // a copy of `v` with one random change somewhere inside
    juce::var mutate (const juce::var& v, int depth = 0)
    {
        if (auto* obj = v.getDynamicObject())
        {
            auto copy = std::make_unique<juce::DynamicObject>();
            const auto& props = obj->getProperties();
            const int pick = props.size() > 0 ? r.nextInt (props.size() + 1) : 0;
            for (int k = 0; k < props.size(); ++k)
            {
                if (k == pick && r.nextInt (5) == 0)
                    continue; // (dropped)
                copy->setProperty (props.getName (k), k == pick ? (r.nextBool() && depth < 8 ? mutate (props.getValueAt (k), depth + 1) : randomVar (depth)) : props.getValueAt (k));
            }
            if (r.nextInt (6) == 0)
                copy->setProperty ("junk" + juce::String (r.nextInt (9)), randomVar (depth));
            return juce::var (copy.release());
        }
        if (auto* arr = v.getArray())
        {
            juce::Array<juce::var> out (*arr);
            if (out.isEmpty() || r.nextInt (4) == 0)
                out.add (randomVar (depth));
            else
            {
                const int k = r.nextInt (out.size());
                out.set (k, depth < 8 ? mutate (out[k], depth + 1) : randomScalar());
            }
            return out;
        }
        if (v.isString() && r.nextBool())
        {
            // a string that may be JSON itself (the songs): mutate its text
            auto s = v.toString().toStdString();
            return juce::String (mutateBytes (s));
        }
        return randomScalar();
    }
    std::string mutateBytes (std::string s)
    {
        const int n = 1 + r.nextInt (8);
        for (int k = 0; k < n; ++k)
        {
            const int op = r.nextInt (6);
            const auto at = s.empty() ? (std::size_t) 0 : (std::size_t) r.nextInt ((int) juce::jmin<std::size_t> (s.size(), 1u << 30));
            if (op == 0 && ! s.empty())
                s[at] = (char) r.nextInt (256);
            else if (op == 1)
                s.insert (at, 1, "{}[]\":,\\0e-9"[r.nextInt (12)]);
            else if (op == 2 && ! s.empty())
                s.erase (at, (std::size_t) r.nextInt (16));
            else if (op == 3)
                s.resize (at);
            else if (op == 4)
                s.insert (at, std::string ((std::size_t) r.nextInt (180), "[{"[r.nextInt (2)])); // (nesting stays <= ~200 deep)
            else if (! s.empty())
                s.insert (at, s.substr (at, (std::size_t) r.nextInt (64)));
        }
        return s;
    }
};

int runFuzz (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--sessionfuzz");
    const double seconds = args[i + 1].getDoubleValue();
    const int seed = args[i + 2].getIntValue();
    const juce::File report (args[i + 3].unquoted());
    const int deep = argAfter (args, "--deep", "0").getIntValue();
    const auto work = report.getParentDirectory().getChildFile (report.getFileNameWithoutExtension() + "-work");
    work.deleteRecursively();
    work.createDirectory();
    Fuzz fz (seed);
    std::map<juce::String, int> counts;
    juce::StringArray exceptions;
    int restarts = 0;
    const double t0 = wallMs();

    AudioEngine hostEngine (false), guestEngine (false);
    std::unique_ptr<LiveSessionManager> host, guest;
    livecrypto::Invite invite { "abcdefghij", livecrypto::newSecret() };
    const auto keys = livecrypto::derive (invite);
    LiveSessionManager::Options o;
    o.relay = "http://127.0.0.1:9"; // (nothing listens: the room request fails at once; nothing here uses the network)
    o.autoAccept = true;
    o.inlineWork = true;
    o.folder = work.getChildFile ("media");
    o.journal = work.getChildFile ("host journal.json");
    o.guestJournal = work.getChildFile ("guest journal.json");

    // the host side, live, with guest peer 2 accepted
    auto makeHost = [&] {
        host.reset();
        auto song = Song::makeDefault();
        ChannelDef c;
        c.name = "Fuzz";
        c.instrument = InstrumentKind::sampler;
        song.channels.push_back (c);
        hostEngine.setSong (song);
        host = std::make_unique<LiveSessionManager> (hostEngine);
        o.name = "Host";
        host->start (o);
        if (host->httpThread.joinable())
            host->httpThread.join();
        host->stopTimer();
        host->roomId = u8 (invite.room);
        host->invite = invite;
        host->keys = keys;
        host->sealer = std::make_unique<livecrypto::Sealer> (keys.key);
        host->opener = std::make_unique<livecrypto::Opener> (keys.key);
        host->openerKey = keys.key;
        host->myPeer = 1;
        host->state = S::live;
        Obj hello;
        hello ("t", "hello") ("name", "Fuzzy") ("version", JUCE_APPLICATION_VERSION_STRING) ("protocol", live::protocolVersion);
        host->onHello (2, hello.v);
        ++restarts;
    };
    // the guest side, knocking, then live from a snapshot of peer 1
    juce::var snapshot;
    auto makeGuest = [&] {
        guest.reset();
        guestEngine.setSong (Song::makeDefault());
        guest = std::make_unique<LiveSessionManager> (guestEngine);
        o.name = "Guest";
        guest->join (u8 (livecrypto::formatCode (invite)), o);
        guest->link.close();
        guest->link.events();
        guest->stopTimer();
        guest->myPeer = 3;
        guest->state = S::knocking;
        ++restarts;
    };
    makeHost();
    {
        // a real snapshot the host would send (its song, tokenized), for the guest's seed corpus
        Song song = host->authority->confirmed();
        host->tokenize (song);
        Obj m;
        m ("t", "snapshot") ("rev", (juce::int64) host->authority->revision()) ("tag", 2) ("keepFull", false) ("editEverything", false)
            ("perms", host->permsToVar ({}, false)) ("song", ProjectFile::toJson (song)) ("manifest", "{}")
            ("hostKey", u8 (livecrypto::toHex (livecrypto::publicKeyOf (host->hostSeed)))) ("resume", "0123456789abcdef0123456789abcdef")
            ("resumed", false) ("epoch", (juce::int64) host->authority->epoch()) ("lost", false) ("needs", juce::Array<juce::var>())
            ("chat", juce::Array<juce::var>());
        snapshot = m.v;
    }
    makeGuest();

    // seed messages: every kind, in a valid form
    std::vector<juce::var> hostSeeds, guestSeeds;
    {
        Song a = hostEngine.getSong(), b = a;
        b.bpm = 141.0;
        b.patterns.emplace_back().name = "fuzz";
        uids::normalize (b);
        const auto patch = LiveSessionManager::patchToVar (live::diff (a, b));
        live::Commit c;
        c.rev = host->authority->revision() + 1;
        c.origin = 1;
        c.seq = 0;
        c.patch = live::diff (a, b);
        auto commit = host->commitToVar (c);
        auto k = [] (std::initializer_list<const char*> l) {
            juce::Array<juce::var> a2;
            for (auto* s : l)
                a2.add (juce::String (s));
            return a2;
        };
        const auto sha = juce::String (std::string (64, 'b'));
        hostSeeds = { Obj() ("t", "hello") ("name", "X") ("version", "0.1.34") ("protocol", 4).v,
                      Obj() ("t", "propose") ("seq", 1) ("base", 0) ("patch", patch).v,
                      Obj() ("t", "presence") ("playing", true) ("recording", false) ("pos", 960.0).v,
                      Obj() ("t", "want") ("sha", sha) ("from", 3) ("packed", true).v,
                      Obj() ("t", "resync").v,
                      Obj() ("t", "chat") ("text", "hi").v,
                      Obj() ("t", "need") ("keys", k ({ "c:0000010000000003", "i:0000000000000004" })).v,
                      Obj() ("t", "seek") ("nonce", "0123456789abcdef0123").v,
                      Obj() ("t", "resume") ("tag", 2) ("token", "x") ("rev", 1) ("epoch", 1) ("protocol", 4).v,
                      Obj() ("t", "bye") ("tag", 2) ("token", "x").v,
                      Obj() ("t", "bye").v };
        guestSeeds = { snapshot,
                       commit,
                       Obj() ("t", "people") ("list", juce::Array<juce::var> { Obj() ("tag", 1) ("name", "H") ("colour", 1) ("host", true) ("online", true).v }).v,
                       Obj() ("t", "chat") ("tag", 1) ("name", "H") ("text", "hey") ("colour", 1) ("at", 1).v,
                       Obj() ("t", "transport") ("playing", true) ("song", false) ("pos", 384.0) ("bpm", 120.0).v,
                       Obj() ("t", "perms") ("editEverything", true) ("listener", false) ("settings", true) ("keepFull", false).v,
                       Obj() ("t", "needs") ("keys", k ({ "c:0000010000000003" })).v,
                       Obj() ("t", "limit") ("sha", sha) ("limit", 100) ("session", true) ("yours", true).v,
                       Obj() ("t", "have").v,
                       Obj() ("t", "want") ("sha", sha).v,
                       Obj() ("t", "shared") ("plugins", juce::Array<juce::var> { Obj() ("id", "VST3-X-1") ("name", "X").v }).v,
                       Obj() ("t", "rbusy") ("keys", k ({ "c:0000010000000003" })).v,
                       Obj() ("t", "rekey") ("code", u8 (livecrypto::formatCode ({ invite.room, livecrypto::newSecret() }))).v,
                       Obj() ("t", "resumed") ("rev", 3).v,
                       Obj() ("t", "host") ("nonce", "n") ("sig", "00").v,
                       Obj() ("t", "back").v,
                       Obj() ("t", "deny") ("reason", "version") ("version", "9.9").v,
                       Obj() ("t", "removed").v,
                       Obj() ("t", "end") ("keepFull", false).v };
    }
    std::map<int, std::unique_ptr<livecrypto::Sealer>> sealers; // one sender per peer number
    auto sealerFor = [&] (int from) -> livecrypto::Sealer& {
        auto& s = sealers[from];
        if (s == nullptr || fz.r.nextInt (500) == 0)
            s = std::make_unique<livecrypto::Sealer> (keys.key);
        return *s;
    };
    auto frameOf = [&] (int from, const std::vector<std::uint8_t>& plain) {
        const auto sealed = sealerFor (from).seal (plain);
        std::vector<std::uint8_t> payload { 1 };
        payload.insert (payload.end(), sealed.begin(), sealed.end());
        return payload;
    };
    auto plainOf = [&] (char type, const std::string& text) {
        std::vector<std::uint8_t> p { (std::uint8_t) type };
        p.insert (p.end(), text.begin(), text.end());
        return p;
    };
    auto gz = [] (const std::string& text) {
        juce::MemoryOutputStream packed;
        {
            juce::GZIPCompressorOutputStream z (packed, 6, juce::GZIPCompressorOutputStream::windowBitsGZIP);
            z.write (text.data(), text.size());
        }
        return std::string ((const char*) packed.getData(), packed.getDataSize());
    };
    auto deliver = [&] (bool toHost, int from, std::vector<std::uint8_t> payload, const juce::String& kind) {
        ++counts[kind];
        try
        {
            auto& m = toHost ? host : guest;
            m->handleFrame (from, std::move (payload));
            if (++counts["_delivered"] % 40 == 0)
                m->pump(); // (the work the timer would do: completions, uploads)
        }
        catch (const std::exception& e)
        {
            ++counts["_exceptions"];
            if (exceptions.size() < 20)
                exceptions.add (kind + ": " + e.what());
        }
        catch (...)
        {
            ++counts["_exceptions"];
            if (exceptions.size() < 20)
                exceptions.add (kind + ": unknown exception");
        }
        if (! host->isActive() || host->peers.count (2) == 0 || ! host->peers[2].accepted)
            makeHost(), ++counts["_hostRestarts"];
        if (! guest->isActive())
            makeGuest(), ++counts["_guestRestarts"];
        if (guest->state != S::live && fz.r.nextInt (3) == 0)
        {
            try
            {
                guest->handleFrame (1, frameOf (1, plainOf ('J', juce::JSON::toString (snapshot, true).toStdString())));
            }
            catch (...)
            {
                ++counts["_exceptions"];
                exceptions.add ("snapshot: exception");
            }
            if (! guest->isActive())
                makeGuest(), ++counts["_guestRestarts"];
        }
    };

    if (deep > 0)
    {
        // ONE message nested `deep` levels (the parser has no depth limit: this shows whether it holds)
        const auto text = std::string ((std::size_t) deep, '[');
        report.replaceWithText ("{\"deep\":" + juce::String (deep) + ",\"result\":\"started\"}\n");
        host->handleFrame (2, frameOf (2, plainOf ('J', text)));
        report.replaceWithText ("{\"deep\":" + juce::String (deep) + ",\"result\":\"survived\"}\n");
        return 0;
    }

    juce::int64 iterations = 0;
    while (wallMs() - t0 < seconds * 1000.0)
    {
        ++iterations;
        const int pick = fz.r.nextInt (100);
        const bool toHost = fz.r.nextBool();
        const int from = toHost ? (fz.r.nextInt (8) == 0 ? 2 + fz.r.nextInt (3) : 2) : (fz.r.nextInt (8) == 0 ? 2 + fz.r.nextInt (3) : 1);
        const auto& seeds = toHost ? hostSeeds : guestSeeds;
        if (pick < 55)
        {
            // a valid kind with mutated fields, as 'J' (or 'Z' when long)
            const auto m = fz.mutate (seeds[(std::size_t) fz.r.nextInt ((int) seeds.size())]);
            const auto text = juce::JSON::toString (m, true).toStdString();
            const bool z = text.size() >= 4096 || fz.r.nextInt (6) == 0;
            deliver (toHost, from, frameOf (from, plainOf (z ? 'Z' : 'J', z ? gz (text) : text)), "msg-" + m["t"].toString().substring (0, 12));
        }
        else if (pick < 70)
        {
            // JSON text with byte-level damage
            const auto text = juce::JSON::toString (seeds[(std::size_t) fz.r.nextInt ((int) seeds.size())], true).toStdString();
            deliver (toHost, from, frameOf (from, plainOf ('J', fz.mutateBytes (text))), "text-damaged");
        }
        else if (pick < 75)
        {
            // a random JSON value
            deliver (toHost, from, frameOf (from, plainOf ('J', juce::JSON::toString (fz.randomVar (0), true).toStdString())), "text-random");
        }
        else if (pick < 80)
        {
            // 'Z' with damaged or random gzip
            auto g = gz (juce::JSON::toString (seeds[(std::size_t) fz.r.nextInt ((int) seeds.size())], true).toStdString());
            deliver (toHost, from, frameOf (from, plainOf ('Z', fz.mutateBytes (g))), "gzip-damaged");
        }
        else if (pick < 86)
        {
            // media chunks ('M' / 'F'), sometimes for a file this side is waiting for
            const auto sha = juce::String (std::string (64, "0123456789abcdef"[fz.r.nextInt (16)]));
            auto& m = toHost ? host : guest;
            if (fz.r.nextBool() && m->wanted.count (sha) == 0)
            {
                LiveSessionManager::Want w;
                w.fromPeer = from;
                w.fromTag = toHost ? 2u : 1u;
                w.name = "f.wav";
                w.file = o.folder.getChildFile (sha + ".wav");
                m->wanted[sha] = w;
            }
            std::vector<std::uint8_t> p { (std::uint8_t) (fz.r.nextBool() ? 'M' : 'F') };
            const auto s = sha.toStdString();
            p.insert (p.end(), s.begin(), s.end());
            auto put32 = [&] (std::uint32_t x) {
                for (int b = 0; b < 4; ++b)
                    p.push_back ((std::uint8_t) (x >> (8 * b)));
            };
            const std::uint32_t index = fz.r.nextInt (4) == 0 ? (std::uint32_t) fz.r.nextInt() : (std::uint32_t) fz.r.nextInt (3);
            const std::uint32_t count = fz.r.nextInt (4) == 0 ? (std::uint32_t) fz.r.nextInt() : (std::uint32_t) (1 + fz.r.nextInt (3));
            const auto total = fz.r.nextInt (4) == 0 ? (std::uint64_t) fz.r.nextInt64() : (std::uint64_t) fz.r.nextInt (600000);
            put32 (index);
            put32 (count);
            put32 ((std::uint32_t) total);
            put32 ((std::uint32_t) (total >> 32));
            p.resize (p.size() + (std::size_t) fz.r.nextInt (fz.r.nextInt (4) == 0 ? 262144 + 64 : 4096), (std::uint8_t) fz.r.nextInt (256));
            if (fz.r.nextInt (10) == 0)
                p.resize ((std::size_t) fz.r.nextInt ((int) p.size()));
            deliver (toHost, from, frameOf (from, p), "media");
        }
        else if (pick < 91)
        {
            // the [2] fragment wrapper with lying headers (and sometimes a real split of a sealed message)
            std::vector<std::uint8_t> payload { 2 };
            const std::uint32_t id = (std::uint32_t) fz.r.nextInt (8);
            for (int b = 0; b < 4; ++b)
                payload.push_back ((std::uint8_t) (id >> (8 * b)));
            const int count = fz.r.nextInt (3) == 0 ? fz.r.nextInt (70000) : 2 + fz.r.nextInt (4);
            const int index = fz.r.nextInt (3) == 0 ? fz.r.nextInt (70000) : fz.r.nextInt (juce::jmax (1, count));
            payload.push_back ((std::uint8_t) (index & 255));
            payload.push_back ((std::uint8_t) (index >> 8));
            payload.push_back ((std::uint8_t) (count & 255));
            payload.push_back ((std::uint8_t) (count >> 8));
            payload.resize (payload.size() + (std::size_t) fz.r.nextInt (2048), (std::uint8_t) fz.r.nextInt (256));
            if (fz.r.nextInt (5) == 0)
                payload.resize ((std::size_t) fz.r.nextInt ((int) payload.size() + 1));
            deliver (toHost, from, payload, "fragment");
        }
        else if (pick < 95)
        {
            // sealed-frame damage (the MAC refuses it), wrong wrapper bytes, other plain-text types
            const int sub = fz.r.nextInt (4);
            if (sub == 0)
            {
                auto f = frameOf (from, plainOf ('J', "{\"t\":\"chat\",\"text\":\"x\"}"));
                f[(std::size_t) (1 + fz.r.nextInt ((int) f.size() - 1))] ^= (std::uint8_t) (1 + fz.r.nextInt (255));
                deliver (toHost, from, f, "sealed-flipped");
            }
            else if (sub == 1)
            {
                std::vector<std::uint8_t> f ((std::size_t) fz.r.nextInt (200));
                for (auto& b : f)
                    b = (std::uint8_t) fz.r.nextInt (256);
                deliver (toHost, from, f, "wrapper-random");
            }
            else if (sub == 2)
            {
                std::vector<std::uint8_t> p { (std::uint8_t) fz.r.nextInt (256) };
                p.resize ((std::size_t) fz.r.nextInt (300), 7);
                deliver (toHost, from, frameOf (from, p), "plain-othertype");
            }
            else
            {
                // a replay of a frame already delivered: the Opener drops it
                auto f = frameOf (from, plainOf ('J', "{\"t\":\"presence\",\"playing\":false}"));
                deliver (toHost, from, f, "replay-first");
                deliver (toHost, from, f, "replay-again");
            }
        }
        else
        {
            // journals: mutated host / guest journal files read back
            const auto file = work.getChildFile ("j.json");
            juce::String text;
            if (host->journalFile.existsAsFile())
                text = host->journalFile.loadFileAsString();
            if (text.isEmpty())
                host->writeJournal (true), text = host->journalFile.loadFileAsString();
            if (text.isEmpty())
                text = juce::JSON::toString (fz.randomVar (0));
            file.replaceWithText (u8 (fz.mutateBytes (text.toStdString())));
            ++counts["journal"];
            try
            {
                LiveSessionManager::readJournal (file);
                LiveSessionManager::readGuestJournal (file);
            }
            catch (...)
            {
                ++counts["_exceptions"];
                exceptions.add ("journal: exception");
            }
        }
        if (iterations % 500 == 0)
            report.replaceWithText (Obj() ("running", true) ("iterations", iterations) ("seconds", (wallMs() - t0) / 1000.0).line() + "\n");
    }
    Obj out;
    out ("seconds", (wallMs() - t0) / 1000.0) ("seed", seed) ("iterations", iterations) ("restarts", restarts) ("rssKb", procStatusKb ("VmRSS"))
        ("hwmKb", procStatusKb ("VmHWM")) ("exceptions", exceptions.size()) ("exceptionList", exceptions.joinIntoString (" | "))
        ("hostReceived", host->getStats().received) ("guestReceived", guest->getStats().received) ("hostCommits", host->getStats().commits)
        ("guestCommits", guest->getStats().commits) ("result", exceptions.isEmpty() ? "clean" : "exceptions");
    Obj c;
    for (const auto& [k, v] : counts)
        c (k.toRawUTF8(), v);
    out ("counts", c.v);
    report.replaceWithText (out.line() + "\n");
    host.reset();
    guest.reset();
    work.deleteRecursively();
    return 0;
}

// --- the update check's decisions on a real release list ---------------------------------------------------------------
// --updatecheck <releases.json> <out.json>: for each running version x build flavour, what core/UpdateCheck offers (the
// newest newer release, its asset for that flavour, the SHA256SUMS asset and its signature), and a few version comparisons.
int runUpdateCheck (const juce::StringArray& args)
{
    const auto i = args.indexOf ("--updatecheck");
    const auto text = juce::File (args[i + 1].unquoted()).loadFileAsString().toStdString();
    const juce::File out (args[i + 2].unquoted());
    std::string error;
    const auto releases = update::parseReleases (text, &error);
    juce::Array<juce::var> rows;
    for (const auto* running : { "0.1.27", "0.1.30", "0.1.31", "0.1.31.1", "0.1.31.2", "0.1.32", "0.1.33", "0.1.34", "0.1.35" })
        for (const auto flavour : { update::Flavour::windowsInstaller, update::Flavour::windowsPortable, update::Flavour::store, update::Flavour::linuxAppImage,
                                    update::Flavour::linuxTarball, update::Flavour::macos })
        {
            const auto v = update::parseVersion (running);
            const int best = update::checksForUpdates (flavour) ? update::newestIndex (releases, v) : -1;
            Obj row;
            row ("running", running) ("flavour", update::flavourId (flavour)) ("checks", update::checksForUpdates (flavour)) ("method", (int) update::methodFor (flavour));
            if (best >= 0)
            {
                const auto& r = releases[(std::size_t) best];
                const int a = update::assetFor (flavour, r.assets), sums = update::checksumsAsset (r.assets), sig = update::signatureAsset (r.assets);
                row ("offered", u8 (r.tag)) ("asset", a >= 0 ? u8 (r.assets[(std::size_t) a].name) : juce::String()) ("sums", sums >= 0 ? u8 (r.assets[(std::size_t) sums].name) : juce::String())
                    ("signature", sig >= 0 ? u8 (r.assets[(std::size_t) sig].name) : juce::String()); // (round 190zt: 0.1.35+ needs it)
            }
            else
                row ("offered", juce::var());
            rows.add (row.v);
        }
    juce::Array<juce::var> cmp;
    for (const auto& [a, b] : std::vector<std::pair<const char*, const char*>> { { "0.1.34", "v0.1.34-beta" }, { "0.1.33", "v0.1.34-beta" }, { "0.1.33-alpha", "0.1.34-beta" },
                                                                              { "0.1.31.2", "0.1.32-alpha" }, { "0.1.31", "0.1.31.1" }, { "0.1.34-beta", "0.1.34-alpha" },
                                                                              { "0.1.34", "0.1.34-rc.1" }, { "1.0.0-alpha", "1.0.0-alpha.1" }, { "v0.1.9", "v0.1.10" } })
        cmp.add (Obj() ("a", a) ("b", b) ("compare", update::compare (update::parseVersion (a), update::parseVersion (b))).v);
    out.replaceWithText (Obj() ("releases", (int) releases.size()) ("parseError", u8 (error)) ("offers", rows) ("compare", cmp).line() + "\n");
    return releases.empty() ? 1 : 0;
}
} // namespace

int runI (const juce::StringArray& args)
{
    if (args.contains ("--livesoak"))
        return runSoak (args);
    if (args.contains ("--sessionraw"))
        return runRaw (args);
    if (args.contains ("--sessionfuzz"))
        return runFuzz (args);
    if (args.contains ("--updatecheck"))
        return runUpdateCheck (args);
    return -1;
}
} // namespace lynx::auditw6

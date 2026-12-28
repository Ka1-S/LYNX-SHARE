// Round 192e: the disk is full. `--fulldisk192etest <report> <folder> [pictures]`: <folder> lies on a small file system of its own
// (tests/round/fulldisk192e.sh mounts one), never on a real disk: it is filled to the last byte.
//  - full at Record: the message says that no audio is recorded, Play says it again, notes are recorded all the same, and once space is
//    free the next Play records from its first sample without Record being touched
//  - full while it records: one message, no second one about a disk too slow, what fitted is in the file sample by sample
//  - the project is saved to a slow, a full, and a slow and full disk: the star stays until the file is there,
//    in the window's title and in the toolbar of every layout
//  - `--fulldisk192etest <report> <folder> <keep> takes`: the disk fills up in the middle of takes of every sample format, looped, in
//    stereo and from two inputs, and stays full while they are closed: the header of each file says what the file holds, and what it holds
//    is what was played. The projects and copies of the files go to <keep>; `<report> <folder> <keep> reopen`, a new process with a new
//    profile (no cache), opens them again (`old` instead: files whose header claims too much, as 0.1.35.1 left them). tests/round/takewav192e.py reads the copies with a reader that is not LYNX's
//  - the timed backup: made while Record is lit and nothing plays, none while a take runs, the first after it has the take
// Uses only what 0.1.35.1 has, or asks for it. Part of the app's class in Main.cpp, after KeepTakes192eCheck.inc.
template <class Issue>
static bool isDriveFull192e (Issue i)
{
    if constexpr (requires { Issue::driveFull; })
        return i == Issue::driveFull;
    else
        return false;
}

template <class Issue>
static constexpr bool hasDriveFull192e() { return requires { Issue::driveFull; }; }
template <class Issue>
static Issue driveFull192e()
{
    if constexpr (requires { Issue::driveFull; })
        return Issue::driveFull;
    else
        return Issue::none;
}

template <class Ui>
static juce::String toolbarShows192e (Ui& ui)
{
    if constexpr (requires { ui.savedShownForCheck(); })
        return ui.savedShownForCheck();
    else
        return {};
}

bool fullDisk192e (const juce::File& report, const juce::File& disk, const juce::String& shots, const juce::String& part = {})
{
    using namespace lynx;
    constexpr std::int64_t second = 44100, perSecond = second * 3; // (mono, 24 bit)
    juce::String text;
    Xm190Kit kit { text, shots };
    const auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
    const auto finish = [&] {
        text << "result=" << kit.result << "\n";
        report.replaceWithText (text);
        return kit.result == "OK";
    };
    disk.createDirectory();
    if (disk.getVolumeTotalSize() > (juce::int64) 256 << 20)
    {
        kit.check ("the folder lies on a small file system of its own", false, juce::String (disk.getVolumeTotalSize()) + " bytes");
        return finish();
    }
    const auto other = disk.getChildFile ("other-program.bin");
    const auto fill = [&] (std::int64_t leave) {
        other.deleteFile();
        juce::HeapBlock<char> block (1 << 20, true);
        juce::FileOutputStream out (other, 4096);
        for (int k = 0; k < 100000 && out.openedOk(); ++k)
        {
            out.flush();
            const auto n = juce::jmin<std::int64_t> (1 << 20, disk.getBytesFreeOnVolume() - leave);
            if (n <= 0 || ! out.write (block, (size_t) n))
                break;
        }
    };
    text << "the disk: " << juce::String (disk.getBytesFreeOnVolume()) << " bytes free of " << juce::String (disk.getVolumeTotalSize()) << "\n";

    // a sound in which every sample tells where it belongs
    const auto soundAt = [] (std::int64_t i) { return 0.4f * std::sin ((float) (i % 44100) * 0.0627f) + 0.3f * std::sin ((float) (i % 30011) * 0.0011f); };
    using I = AudioEngine::InputIssue;
    const auto nameOf = [] (const AudioEngine::RecordingNotice& n) -> juce::String {
        if (isDriveFull192e (n.issue)) return "full";
        if (n.issue == I::lowDisk) return "almost full " + n.detail;
        if (n.issue == I::framesLost) return "too slow " + n.detail;
        if (n.issue == I::failed) return "failed: " + n.detail.upToFirstOccurrenceOf (":", false, false);
        return "issue " + juce::String ((int) n.issue);
    };

    struct Rig
    {
        AudioEngine engine { true, 0, false, true };
        juce::StringArray notices;
        std::vector<AudioEngine::RecordingNotice> raw;
        std::int64_t fed = 0; // while the song played
        std::vector<float> in = std::vector<float> (512), silence = in, l = in, r = in;
        bool both = false; // the second input gets the sound, turned round
    };
    const auto poll = [&] (Rig& rig, int rounds = 3) {
        for (int k = 0; k < rounds; ++k)
        {
            rig.engine.timerCallbackForTests();
            rig.engine.dispatchPendingMessages();
            Xm190Kit::settle (10);
            if (const auto n = rig.engine.takeRecordingNotice(); n.issue != I::none)
                rig.notices.add (nameOf (n)), rig.raw.push_back (n);
        }
    };
    const auto told = [] (Rig& rig) {
        const auto all = rig.notices.joinIntoString ("; ");
        rig.notices.clear();
        return all.isEmpty() ? juce::String ("nothing") : all;
    };
    const auto open = [&] (Rig& rig, const juce::File& folder) {
        auto& engine = rig.engine;
        auto song = Song::makeDefault();
        song.bpm = 120.0;
        song.mode = PlayMode::song;
        song.playlist.clear();
        song.patterns.resize (1);
        song.patterns[0].notes.clear();
        if (song.mixer.size() < 2)
            song.mixer.resize (2);
        song.mixer[1].monitor = InputMonitor::off;
        song.mixer[1].recordSource = RecordSource::externalInput;
        if (song.playlistTracks.size() < 6)
            song.playlistTracks.resize (6);
        song.playlistTracks[4].mode = PlaylistTrackMode::audio;
        song.playlistTracks[4].mixerTrack = 1;
        Clip far;
        far.start = 100 * song.barTicks();
        far.length = song.barTicks();
        far.track = 20;
        song.playlist.push_back (far);
        engine.setSong (song);
        engine.setRecordingTarget (folder, "take");
        auto o = engine.getRecordOptions();
        o.recordNotes = o.recordAudio = true;
        o.loopRecord = o.waitForInput = o.askWhatToRecord = o.punchLoopRegion = o.compensateOutput = o.recordingMarkers = false;
        o.quantise = 0;
        o.countInBars = o.preRollBars = o.postRollBars = 0;
        engine.setRecordOptions (o);
        auto& devices = engine.getDeviceManager();
        devices.addAudioDeviceType (std::make_unique<LoopInputType192e>());
        devices.setCurrentAudioDeviceType ("192e loop", false);
        auto setup = devices.getAudioDeviceSetup();
        setup.outputDeviceName = setup.inputDeviceName = "192e loop";
        setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
        setup.inputChannels.setRange (0, 2, true);
        setup.outputChannels.setRange (0, 2, true);
        devices.setAudioDeviceSetup (setup, false);
        auto* device = devices.getCurrentAudioDevice();
        if (device != nullptr)
            engine.deviceCallback().audioDeviceAboutToStart (device);
        poll (rig);
        engine.setInsertInput (1, 0, false);
        engine.setInsertArmed (1, true);
        poll (rig);
        rig.notices.clear();
        return device != nullptr;
    };
    // the sound card: `frames` more; the disk's thread gets time to keep up
    const auto feed = [&] (Rig& rig, std::int64_t frames) {
        juce::AudioIODeviceCallbackContext context;
        const float* ins[] = { rig.in.data(), rig.silence.data() };
        float* outs[] = { rig.l.data(), rig.r.data() };
        for (std::int64_t done = 0, k = 1; done < frames; done += 512, ++k)
        {
            const auto plays = rig.engine.getTransport().playing.load();
            for (std::int64_t i = 0; i < 512; ++i)
            {
                rig.in[(std::size_t) i] = plays ? soundAt (rig.fed + i) : 0.0f;
                if (rig.both)
                    rig.silence[(std::size_t) i] = -rig.in[(std::size_t) i];
            }
            rig.engine.deviceCallback().audioDeviceIOCallbackWithContext (ins, 2, outs, 2, 512, context);
            if (plays)
                rig.fed += 512;
            if (k % 16 == 0)
                poll (rig, 1);
        }
    };
    const auto note = [&] (Rig& rig, int key) {
        for (const auto on : { true, false })
        {
            auto m = on ? juce::MidiMessage::noteOn (1, key, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, key);
            const auto clock = rig.engine.liveClock();
            m.setTimeStamp ((clock.timeMs + (rig.engine.getTransport().positionTicks.load() - clock.tick) / std::max (1.0e-6, clock.ticksPerMs)) / 1000.0);
            rig.engine.injectMidiInput (m);
            feed (rig, second / 4);
        }
    };
    const auto hasNote = [] (Rig& rig, int key) {
        for (const auto& p : rig.engine.getSong().patterns)
            for (const auto& n : p.notes)
                if (n.key == key)
                    return true;
        return false;
    };
    // the files with sound; `right`: how many samples from the start are what the sound card sent
    struct Found
    {
        int files = 0;
        std::int64_t frames = 0, right = 0;
        double clipSeconds = 0.0;
        int clips = 0;
    };
    const auto look = [&] (Rig& rig, const juce::File& folder) {
        Found f;
        for (const auto& w : folder.findChildFiles (juce::File::findFiles, true, "*.wav"))
            if (std::vector<std::vector<float>> audio; takes::readWav (w.getFullPathName().toStdString(), audio) && ! audio.empty() && ! audio[0].empty())
            {
                ++f.files;
                f.frames = (std::int64_t) audio[0].size();
                for (f.right = 0; f.right < f.frames && std::abs (audio[0][(std::size_t) f.right] - soundAt (f.right)) < 1.0e-5f;)
                    ++f.right;
            }
        for (const auto& c : rig.engine.getSong().playlist)
            if (c.kind == ClipKind::audio)
                ++f.clips, f.clipSeconds = (double) c.length / (double) rig.engine.getSong().barTicks() * 2.0;
        return f;
    };
    const auto show = [] (const Found& f) {
        return juce::String (f.files) + " file(s), " + juce::String ((double) f.frames / (double) second, 3) + " s of sound, " + juce::String ((double) f.right / (double) second, 3)
               + " s of it as played, " + juce::String (f.clips) + " clip(s), " + juce::String (f.clipSeconds, 3) + " s";
    };
    const auto stop = [&] (Rig& rig) {
        rig.engine.stop();
        feed (rig, 1024);
        poll (rig, 5);
    };

    // takes: takes that end on the full disk; plain: ordinary takes of five seconds, with room (the round compares the files of the old and
    // the new code byte for byte); reopen: the takes of `takes` again; old: those of the old code, opened by the app that runs
    if (part == "takes" || part == "plain" || part == "reopen" || part == "old")
    {
        const auto plain = part == "plain";
        const juce::File keep (shots);
        keep.createDirectory();
        using F = takes::SampleFormat;
        struct Case { const char* name; F format; bool stereo, two, loop; };
        const Case cases[] { { "24 bit", F::pcm24, false, false, false }, { "16 bit", F::pcm16, false, false, false }, { "32 bit float", F::float32, false, false, false },
                             { "24 bit stereo", F::pcm24, true, false, false }, { "24 bit, two inputs", F::pcm24, false, true, false }, { "24 bit, looped", F::pcm24, false, false, true } };
        // the file as bytes: what the header claims, what is there, and how many frames from the start are what was played
        struct Bytes { std::int64_t size = 0, claimed = 0, there = 0, right = 0; bool riffFits = false; int channels = 0; };
        const auto bytesOf = [&] (const juce::File& file) {
            Bytes b;
            juce::MemoryBlock m;
            file.loadFileAsData (m);
            const auto* p = static_cast<const unsigned char*> (m.getData());
            b.size = (std::int64_t) m.getSize();
            if (b.size < 44)
                return b;
            const auto four = [p] (int at) { return (std::int64_t) juce::ByteOrder::littleEndianInt (p + at); };
            b.channels = p[22];
            const auto isFloat = p[20] == 3;
            const auto bytes = p[34] / 8, frame = juce::jmax (1, bytes * b.channels);
            b.claimed = four (40) / frame;
            b.there = (b.size - 44) / frame;
            b.riffFits = four (4) == four (40) + 36 && four (40) + 44 <= b.size;
            const auto at = [&] (std::int64_t i, int c) {
                const auto* q = p + 44 + i * frame + c * bytes;
                if (isFloat)
                {
                    float x;
                    std::memcpy (&x, q, 4);
                    return x;
                }
                return bytes == 2 ? (float) (std::int16_t) juce::ByteOrder::littleEndianShort (q) / 32767.0f : (float) juce::ByteOrder::littleEndian24Bit (q) / 8388607.0f;
            };
            for (; b.right < b.there; ++b.right)
            {
                const auto x = soundAt (b.right), first = at (b.right, 0);
                if (std::abs (std::abs (first) - std::abs (x)) > 3.0e-5f || (b.channels == 2 && std::abs (first + at (b.right, 1)) > 3.0e-5f))
                    break;
            }
            return b;
        };
        if (part == "takes" || plain)
            for (const auto& c : cases)
            {
                const auto folder = disk.getChildFile (c.name);
                folder.createDirectory();
                Rig rig;
                auto settings = rig.engine.getRecordingSettings();
                settings.format = c.format;
                rig.engine.setRecordingSettings (settings);
                kit.check (juce::String (c.name) + ": a sound card", open (rig, folder));
                rig.both = c.stereo || c.two;
                if (c.stereo)
                    rig.engine.setInsertInput (1, 0, true);
                if (c.two)
                {
                    rig.engine.editSong ([] (Song& s) {
                        if (s.mixer.size() < 3)
                            s.mixer.resize (3);
                        s.mixer[2].monitor = InputMonitor::off;
                        s.mixer[2].recordSource = RecordSource::externalInput;
                        s.playlistTracks[5].mode = PlaylistTrackMode::audio;
                        s.playlistTracks[5].mixerTrack = 2;
                    });
                    rig.engine.setInsertInput (2, 1, false);
                    rig.engine.setInsertArmed (2, true);
                }
                if (c.loop)
                {
                    rig.engine.editSong ([] (Song& s) { s.loopStart = 0, s.loopEnd = 4 * s.barTicks(), s.loopOff = false; });
                    auto o = rig.engine.getRecordOptions();
                    o.loopRecord = true;
                    rig.engine.setRecordOptions (o);
                }
                poll (rig);
                if (! plain)
                    fill (35 * second * takes::bytesPerSample (c.format) * (c.stereo || c.two ? 2 : 1));
                rig.engine.setRecording (true);
                poll (rig);
                told (rig);
                rig.engine.startPlayback();
                for (int k = 0; k < (plain ? 3 : 60) && rig.notices.isEmpty(); ++k)
                    feed (rig, second);
                const auto said = told (rig);
                feed (rig, 2 * second);
                const auto more = told (rig);
                stop (rig); // (the disk is still full)
                told (rig);
                if (plain) // (with Record still lit the next take's file is there already, empty; it goes with Record)
                {
                    rig.engine.setRecording (false);
                    poll (rig);
                }
                const auto files = folder.findChildFiles (juce::File::findFiles, true, "*.wav");
                if (plain)
                    kit.check (juce::String (c.name) + ": an ordinary take", said == "nothing" && more == "nothing" && files.size() == (c.two ? 2 : 1), said + " | " + more + ", " + juce::String (files.size()) + " file(s)");
                else
                    kit.check (juce::String (c.name) + ": it is said once, " + (c.two ? "two files" : "one file"), said.startsWith ("failed: the disk is full") && ! said.contains (";") && more == "nothing"
                                   && files.size() == (c.two ? 2 : 1), said + " | " + more + ", " + juce::String (files.size()) + " file(s), " + juce::String (disk.getBytesFreeOnVolume()) + " bytes free");
                for (const auto& f : files)
                {
                    const auto b = bytesOf (f);
                    std::vector<std::vector<float>> audio;
                    const auto reads = takes::readWav (f.getFullPathName().toStdString(), audio);
                    kit.check (juce::String (c.name) + ", " + f.getFileName() + ": the header says what the file holds, all of it as played",
                               reads && b.riffFits && b.claimed == b.there && b.right == b.there && b.there > (plain ? 4 : 30) * second && b.channels == (c.stereo ? 2 : 1),
                               juce::String (b.size) + " bytes = " + juce::String (b.there) + " frames (" + juce::String ((double) b.there / (double) second, 3) + " s), the header claims " + juce::String (b.claimed)
                                   + ", as played " + juce::String (b.right) + ", the strict reader " + (reads ? "reads it" : "refuses it"));
                    f.copyFileTo (keep.getChildFile (juce::String (c.name) + " - " + f.getFileName()));
                }
                juce::String error;
                kit.check (juce::String (c.name) + ": the project is saved", ProjectFile::save (rig.engine.getSong(), keep.getChildFile (juce::String (c.name) + ".lynx"), error), error);
                rig.engine.setRecording (false);
                poll (rig);
                rig.engine.getDeviceManager().closeAudioDevice();
                other.deleteFile();
            }
        else
        {
            // (JUCE reads 16 bit as v / 32768, takes are written as x * 32767: 0.7 / 32768 and half a step of rounding, 0.0000366)
            const auto opened = [&] (const juce::File& file, std::int64_t frames, juce::String& what, bool sixteen = false) {
                const auto limit = sixteen ? 4.0e-5f : 3.0e-5f;
                SampleLibrary library;
                const auto s = library.load (file.getFullPathName());
                std::int64_t right = 0;
                if (s != nullptr)
                    while (right < (std::int64_t) s->frames() && std::abs (std::abs (s->leftData()[right]) - std::abs (soundAt (right))) <= limit)
                        ++right;
                auto end = s == nullptr ? 0 : (std::int64_t) s->frames(); // (silence at the end)
                while (end > right && s->leftData()[end - 1] == 0.0f)
                    --end;
                what = s == nullptr ? juce::String ("not opened") : juce::String ((juce::int64) s->frames()) + " frames, as played " + juce::String (right) + ", then silence from " + juce::String (end) + ", the file has " + juce::String (frames);
                // `old`: files as 0.1.35.1 left them (its header claims more than there is): all that is there, then nothing but silence
                return s != nullptr && right >= frames && (part == "old" ? end <= right : (std::int64_t) s->frames() == frames);
            };
            for (const auto& c : cases)
            {
                juce::String error;
                const auto song = ProjectFile::load (keep.getChildFile (juce::String (c.name) + ".lynx"), error);
                juce::StringArray paths;
                if (song.has_value())
                    for (const auto& clip : song->playlist)
                        if (clip.kind == ClipKind::audio && clip.channel >= 0 && clip.channel < (int) song->channels.size())
                            paths.addIfNotAlreadyThere (utf8text::toJuce (song->channels[(std::size_t) clip.channel].samplePath));
                kit.check (juce::String (c.name) + ", opened again: " + (c.two ? "two takes" : "one take") + " on the Playlist", paths.size() == (c.two ? 2 : 1), paths.joinIntoString (", ") + error);
                // the user's files as they are before the project is opened, played from and saved in the main window
                struct Kept { juce::File file; juce::MemoryBlock bytes; juce::Time changed; int beside = 0; };
                std::vector<Kept> before;
                const auto beside = [] (const juce::File& f) { return f.getParentDirectory().getNumberOfChildFiles (juce::File::findFilesAndDirectories); };
                for (const auto& p : paths)
                {
                    Kept k { juce::File (p), {}, juce::File (p).getLastModificationTime(), beside (juce::File (p)) };
                    k.file.loadFileAsData (k.bytes);
                    before.push_back (std::move (k));
                }
                if (part == "old" && song.has_value())
                {
                    const auto copy = keep.getChildFile ("opened").getChildFile (juce::String (c.name) + ".lynx");
                    copy.getParentDirectory().createDirectory();
                    keep.getChildFile (juce::String (c.name) + ".lynx").copyFileTo (copy);
                    AudioEngine offline (false);
                    MainComponent ui (offline, false);
                    ui.setSize (1280, 720);
                    ui.openFile (copy);
                    offline.dispatchPendingMessages();
                    Xm190Kit::settle (800);
                    const auto modal = juce::Component::getCurrentlyModalComponent() != nullptr;
                    juce::StringArray lengths;
                    for (const auto& clip : offline.getSong().playlist)
                        if (clip.kind == ClipKind::audio)
                            lengths.add (juce::String ((double) clip.length / (double) offline.getSong().barTicks() * 2.0, 3) + " s"); // (120 BPM)
                    offline.editSong ([] (Song& s) { s.mixer[1].pan = 0.25f; });
                    ui.saveForCheck (false);
                    ui.finishPendingSave();
                    Xm190Kit::settle (200);
                    juce::String held;
                    auto untouched = true;
                    for (const auto& k : before)
                    {
                        juce::MemoryBlock now;
                        k.file.loadFileAsData (now);
                        untouched = untouched && now == k.bytes && k.bytes.getSize() > 44 && k.file.getLastModificationTime() == k.changed && beside (k.file) == k.beside;
                        const auto b = bytesOf (k.file);
                        held << (held.isEmpty() ? "" : ", ") << juce::String ((double) b.there / (double) second, 3) << " s in the file, the header claims " << juce::String ((double) b.claimed / (double) second, 3) << " s";
                    }
                    kit.check (juce::String (c.name) + ": opened and saved in the main window, no question, the take's file and folder stay as they were",
                               untouched && ! modal && ui.currentFileForChecks() == copy && (c.loop ? lengths.size() > 1 : lengths.size() == (c.two ? 2 : 1)), held + "; on the Playlist " + lengths.joinIntoString (", "));
                    Xm190Kit::closeModals();
                }
                for (const auto& p : paths)
                {
                    juce::String what;
                    const auto b = bytesOf (juce::File (p));
                    // (an old header that claims less than there is hides the rest from every reader)
                    const auto good = opened (juce::File (p), part == "old" ? juce::jmin (b.claimed, b.there) : b.there, what, c.format == F::pcm16);
                    kit.check (juce::String (c.name) + ", opened again: " + juce::File (p).getFileName() + " plays what was recorded, no more", good, what);
                }
            }
            // a file as 0.1.35.1 left it: the header claims half a second more than there is
            if (part == "reopen")
            {
                const auto old = keep.getChildFile ("old.wav");
                keep.findChildFiles (juce::File::findFiles, false, "24 bit - *.wav").getFirst().copyFileTo (old);
                const auto b = bytesOf (old);
                {
                    juce::FileOutputStream out (old);
                    out.setPosition (4), out.writeInt ((int) ((b.there + second / 2) * 3 + 36));
                    out.setPosition (40), out.writeInt ((int) ((b.there + second / 2) * 3));
                }
                juce::String what;
                const auto good = opened (old, b.there, what);
                text << "     (an old file whose header claims " << juce::String (second / 2) << " frames more than it has: " << (good ? "opens with what is there: " : "") << what << ")\n";
            }
        }
        return finish();
    }

    // 1. full at Record: nothing free, one second under the limit (30 s of sound) and one over it
    struct Room { const char* name; std::int64_t leave; bool refuses; };
    for (const auto& [name, leave, refuses] : { Room { "nothing free", 0, true }, Room { "room for 29 s", 29 * perSecond, true }, Room { "room for 32 s", 32 * perSecond, false } })
        for (const auto countIn : { false, true })
        {
            const auto called = juce::String (name) + (countIn ? ", count-in" : "") + ": ";
            const auto folder = disk.getChildFile ("takes");
            folder.createDirectory();
            Rig rig;
            if (! open (rig, folder))
            {
                kit.check (called + "a sound card", false);
                continue;
            }
            const auto countInOf = [&] (bool on) {
                auto o = rig.engine.getRecordOptions();
                o.countInBars = on ? 1 : 0;
                rig.engine.setRecordOptions (o);
            };
            const auto play = [&] {
                rig.engine.startPlayback();
                for (int k = 0; k < 40 && ! rig.engine.getTransport().playing.load(); ++k)
                    feed (rig, second / 8);
            };
            countInOf (countIn);
            fill (leave);
            rig.engine.setRecording (true);
            poll (rig);
            const auto atRecord = told (rig);
            kit.check (called + "Record says it", refuses ? atRecord == "full" : atRecord.startsWith ("almost full 0."), atRecord);
            play();
            feed (rig, second);
            note (rig, 61);
            const auto atPlay = told (rig);
            kit.check (called + (refuses ? "Play says it again" : "Play says nothing more"), atPlay == (refuses ? "full" : "nothing"), atPlay);
            stop (rig);
            auto found = look (rig, folder);
            if (! refuses)
            {
                kit.check (called + "it is recorded", found.files == 1 && (countIn || found.right == found.frames) && std::abs (found.frames - rig.fed) <= 512 && found.clips == 1,
                           show (found) + ", played " + juce::String ((double) rig.fed / (double) second, 3) + " s");
                rig.engine.setRecording (false);
                poll (rig);
                rig.engine.getDeviceManager().closeAudioDevice();
                folder.deleteRecursively();
                continue;
            }
            kit.check (called + "no audio is recorded, the note is", found.files == 0 && found.clips == 0 && hasNote (rig, 61), show (found));
            told (rig);
            rig.engine.seek (0.0);
            feed (rig, 1024);
            fill (40 * perSecond); // (some space is freed; Record stays lit)
            rig.fed = 0;
            play();
            feed (rig, 3 * second);
            stop (rig);
            found = look (rig, folder);
            const auto again = told (rig);
            // (the first samples of a count-in's take lie in the block in which it ends: at most one block)
            kit.check (called + "space is freed: Play records again, from the first sample",
                       found.files == 1 && found.clips == 1 && std::abs (found.frames - rig.fed) <= 512 && (countIn || found.right == found.frames), show (found) + ", played "
                           + juce::String ((double) rig.fed / (double) second, 3) + " s; told: " + again);
            rig.engine.setRecording (false);
            poll (rig);
            rig.engine.getDeviceManager().closeAudioDevice();
            other.deleteFile();
            folder.deleteRecursively();
        }

    // the clip grid: a slot records audio
    {
        const auto folder = disk.getChildFile ("slots");
        folder.createDirectory();
        Rig rig;
        open (rig, folder);
        fill (0);
        rig.engine.setGridTrackArmed (4, true);
        const auto isAudio = rig.engine.gridTrackInput (4) == AudioEngine::GridInput::audio;
        const auto slot = [&] (int scene) {
            const auto began = rig.engine.recordSlot (4, scene);
            feed (rig, 3 * second);
            rig.engine.endSlotRecording (4, false);
            feed (rig, 3 * second);
            stop (rig);
            return began;
        };
        const auto first = slot (0);
        const auto one = told (rig);
        fill (0);
        const auto second2 = slot (1);
        const auto two = told (rig);
        kit.check ("clip grid, full: each slot says it", isAudio && first && second2 && one.contains ("full") && ! one.contains ("almost") && two.contains ("full") && ! two.contains ("almost"),
                   one + " | " + two);
        fill (40 * perSecond);
        slot (2);
        const auto found = look (rig, folder);
        kit.check ("clip grid, space is freed: the next slot records", found.files == 1 && found.frames > second, show (found) + "; told: " + told (rig));
        rig.engine.getDeviceManager().closeAudioDevice();
        other.deleteFile();
        folder.deleteRecursively();
    }

    // 2. full while it records, and Stop much later (the queue between the sound card and the disk holds 24 s)
    std::vector<AudioEngine::RecordingNotice> failed;
    {
        const auto folder = disk.getChildFile ("runs");
        folder.createDirectory();
        Rig rig;
        open (rig, folder);
        fill (35 * perSecond);
        rig.engine.setRecording (true);
        poll (rig);
        told (rig);
        rig.engine.startPlayback();
        for (int k = 0; k < 60 && rig.notices.isEmpty(); ++k)
            feed (rig, second);
        const auto filled = rig.fed;
        const auto first = told (rig);
        kit.check ("full while it records: it is said", first.startsWith ("failed: the disk is full"), first + ", after " + juce::String ((double) filled / (double) second, 1) + " s");
        failed = rig.raw;
        feed (rig, 40 * second);
        const auto goesOn = told (rig);
        kit.check ("it goes on playing, nothing more is said", goesOn == "nothing" && rig.engine.getTransport().playing.load(), goesOn);
        stop (rig);
        const auto atStop = told (rig);
        // (Record is still lit: the next take is looked at once Stop is through; the error stands, so nothing is said)
        kit.check ("Stop: nothing about a disk too slow", ! atStop.contains ("too slow"), atStop);
        const auto found = look (rig, folder);
        kit.check ("what fitted is there, sample by sample", found.files == 1 && found.frames > 33 * second && found.right == found.frames && found.clips == 1, show (found));
        text << "     (the clip is " << juce::String (found.clipSeconds - (double) found.frames / (double) second, 3) << " s longer than its sound: for 0.1.37)\n";
        rig.engine.seek (0.0);
        feed (rig, 1024);
        rig.engine.startPlayback();
        feed (rig, second);
        stop (rig);
        const auto next = told (rig);
        kit.check ("still full: the next Play says it", next == "full", next);
        rig.engine.setRecording (false);
        poll (rig);
        rig.engine.getDeviceManager().closeAudioDevice();
        other.deleteFile();
        folder.deleteRecursively();
    }

    // the messages, as the program shows them
    const auto dialog = [&] (const juce::String& name) {
        Xm190Kit::settle (120);
        auto* modal = juce::Component::getCurrentlyModalComponent();
        if (modal != nullptr)
            kit.snap (*modal, {}, name);
        Xm190Kit::closeModals();
        return modal != nullptr;
    };
    if (hasDriveFull192e<I>())
    {
        const auto language = i18n::current();
        juce::StringArray missing;
        for (const auto* id : { "en", "de", "es", "fr", "id", "it", "ja", "ko", "nl", "pl", "pt-BR", "ru", "tr", "zh-Hans", "zh-Hant" })
        {
            i18n::apply (id);
            AudioEngine::RecordingNotice n;
            n.issue = driveFull192e<I>();
            mixerinput::explain (n);
            if (! dialog (juce::String ("full-") + id))
                missing.add (id);
        }
        i18n::apply (language);
        kit.check ("the message opens in every language", missing.isEmpty(), missing.joinIntoString (", "));
    }
    {
        AudioEngine::RecordingNotice n;
        n.issue = I::lowDisk;
        n.detail = "0.5";
        mixerinput::explain (n);
        dialog ("almost");
    }

    // 3. saving: when does the star go out?
    const auto project = disk.getChildFile ("Song").getChildFile ("Song.lynx");
    const auto slow = [] (int ms) {
#if JUCE_LINUX || JUCE_MAC
        ::setenv ("LYNX_SLOWSYNC_MS", juce::String (ms).toRawUTF8(), 1); // (tests/slowdisk/slowdisk.c)
#else
        juce::ignoreUnused (ms);
#endif
    };
    // (what the file holds, against what the window shows)
    const auto tempoOf = [] (const juce::File& file) { return file.loadFileAsString().fromFirstOccurrenceOf ("\"bpm\":", false, false).getDoubleValue(); };
    {
        const auto wasExplain = std::exchange (writeblock::explain, true);
        project.getParentDirectory().createDirectory();
        juce::String error;
        auto song = Song::makeDefault();
        kit.check ("save: a project to begin with", ProjectFile::save (song, project, error), error);
        AudioEngine offline (false);
        MainComponent ui (offline, false);
        ui.setSize (1280, 720);
        ui.openFile (project);
        offline.dispatchPendingMessages();
        Xm190Kit::settle (400);
        const auto star = [&] { return ui.getName().startsWith ("* "); };
        kit.check ("save: the project is open, no star", ui.currentFileForChecks() == project && ! star(), ui.getName());
        const auto faster = [&] { offline.editSong ([] (Song& s) { s.bpm += 1.0; }); };
        const auto same = [&] { return std::abs (tempoOf (ui.currentFileForChecks()) - offline.getSong().bpm) < 1.0e-6; };
        enum class Then { stays, fails, freed };
        struct Case { const char* name; int ms; bool full; Then then; };
        for (const auto& c : { Case { "a slow disk", 1200, false, Then::stays }, Case { "a full disk", 0, true, Then::fails }, Case { "a slow and full disk", 1200, true, Then::fails },
                               Case { "a slow and full disk, space is freed meanwhile", 1200, true, Then::freed } })
        {
            offline.editSong ([] (Song& s) { s.bpm += 1.0; });
            Xm190Kit::settle (200);
            const auto before = project.loadFileAsString();
            const auto starBefore = star();
            if (c.full)
                fill (0);
            slow (c.ms);
            const auto began = now();
            ui.saveForCheck (false);
            auto dark = 0.0, last = now(), wrote = -1.0; // `dark`: how long no star was there and the file was still the old one
            auto freed = false;
            auto ended = -1.0;
            while (now() - began < 30000.0 && (ended < 0.0 || now() - ended < 400.0))
            {
                Xm190Kit::settle (20);
                const auto written = project.loadFileAsString() != before;
                if (written && wrote < 0.0)
                    wrote = now() - began;
                if (! written && ! star())
                    dark += now() - last;
                last = now();
                if (c.then == Then::freed && ! freed && now() - began > 600.0)
                    other.deleteFile(), freed = true;
                if (ended < 0.0 && ! ui.isSaveWriting())
                    ended = now();
            }
            slow (0);
            const auto asked = writeblocked::openDialogForCheck() != nullptr;
            if (asked)
                dialog ("save-failed");
            const auto written = project.loadFileAsString() != before;
#if ! JUCE_LINUX
            if (c.then == Then::freed)
            {
                text << "     (skipped, " << c.name << ": only on Linux can this check slow the disk down, and space can't be freed in time here)\n";
                if (asked)
                    Xm190Kit::closeModals();
                other.deleteFile();
                ui.saveForCheck (false);
                ui.finishPendingSave();
                Xm190Kit::settle (200);
                continue;
            }
#endif
            const auto good = c.then == Then::fails ? asked && ! written && star() : ! asked && written && ! star();
            kit.check (juce::String ("save, ") + c.name + ": " + (c.then == Then::fails ? "it says that it failed, the old file is whole, the star stays" : "it is saved, the star goes out"),
                       good && starBefore, juce::String (asked ? "a message" : "no message") + (written ? ", written after " + juce::String (wrote / 1000.0, 1) + " s" : juce::String (", not written"))
                           + (star() ? ", star" : ", no star") + ", the save took " + juce::String ((ended - began) / 1000.0, 1) + " s");
            kit.check (juce::String ("save, ") + c.name + ": no moment without a star before the file is there", dark < 60.0, juce::String (dark / 1000.0, 2) + " s");
            other.deleteFile();
            if (star()) // (a clean start for the next)
            {
                ui.saveForCheck (false);
                ui.finishPendingSave();
                Xm190Kit::settle (200);
            }
        }

        // while a save is still being written: Ctrl+S, then `steps` (ms after it). `dark`: how long no star was there although the file
        // is not what the window holds. `still`: the longest time the window's thread did not come round, without the steps' own time
        struct Seen { double dark = 0.0, still = 0.0; std::vector<double> took; };
        const auto during = [&] (std::vector<std::pair<double, std::function<void()>>> steps) {
            Seen seen;
            slow (1200);
            const auto began = now();
            ui.saveForCheck (false);
            std::size_t next = 0;
            auto last = now(), ended = -1.0;
            while (now() - began < 40000.0 && (next < steps.size() || ended < 0.0 || now() - ended < 400.0))
            {
                Xm190Kit::settle (10);
                seen.still = std::max (seen.still, now() - last);
                if (! star() && ! same())
                    seen.dark += std::min (60.0, now() - last);
                if (next < steps.size() && now() - began > steps[next].first)
                {
                    const auto from = now();
                    steps[next++].second();
                    seen.took.push_back (now() - from);
                }
                last = now();
                ended = ui.isSaveWriting() ? -1.0 : ended < 0.0 ? now() : ended;
            }
            slow (0);
            return seen;
        };
        const auto tell = [&] (const Seen& seen) {
            juce::StringArray steps;
            for (const auto t : seen.took)
                steps.add (juce::String (t, 0));
            return ui.currentFileForChecks().getFileName() + " has " + juce::String (tempoOf (ui.currentFileForChecks()), 1) + " BPM, the window " + juce::String (offline.getSong().bpm, 1)
                   + (star() ? ", star" : ", no star") + ", " + juce::String (seen.dark / 1000.0, 2) + " s without a star too early, the window stood still " + juce::String (seen.still, 0)
                   + " ms, the steps took " + steps.joinIntoString (" + ") + " ms";
        };
        faster();
        Xm190Kit::settle (100);
        auto first = offline.getSong().bpm;
        auto seen = during ({ { 300.0, faster } });
        kit.check ("a change while the save is written: the star stays afterwards", star() && std::abs (tempoOf (project) - first) < 1.0e-6 && ! same(), tell (seen));
        kit.check ("... the window never waits for the disk", seen.still < 400.0, juce::String (seen.still, 0) + " ms");

        seen = during ({ { 300.0, faster }, { 600.0, [&] { ui.saveForCheck (false); } } });
        kit.check ("a second Ctrl+S while the first is written: the newest is on the disk", ! star() && same(), tell (seen));
        kit.check ("... no star only once it is there", seen.dark < 150.0, juce::String (seen.dark, 0) + " ms");

        faster();
        Xm190Kit::settle (100);
        first = offline.getSong().bpm;
        seen = during ({ { 300.0, faster }, { 600.0, [&] { ui.runActionForSnapshot ("file.saveNewVersion"); } } });
        kit.check ("Save new version while a save is written: both files are right",
                   ! star() && same() && ui.currentFileForChecks() != project && std::abs (tempoOf (project) - first) < 1.0e-6, tell (seen));
        kit.check ("... no star only once it is there (new version)", seen.dark < 150.0, juce::String (seen.dark, 0) + " ms");

        faster();
        Xm190Kit::settle (100);
        first = offline.getSong().bpm;
        const auto version = ui.currentFileForChecks(), named = project.getSiblingFile ("Another name.lynx");
        seen = during ({ { 300.0, faster }, { 600.0, [&] { ui.saveForCheck (true, named); } } });
        kit.check ("Save as while a save is written: both files are right",
                   ! star() && same() && ui.currentFileForChecks() == named && std::abs (tempoOf (version) - first) < 1.0e-6, tell (seen));
        kit.check ("... no star only once it is there (Save as)", seen.dark < 150.0, juce::String (seen.dark, 0) + " ms");

        // the toolbar says the same as the window's title, in every layout
        for (const auto& [name, style] : { std::pair { "Pattern", layoutstyle::Style::pattern }, std::pair { "Clip launch", layoutstyle::Style::clipLaunch }, std::pair { "Simple", layoutstyle::Style::simple } })
        {
            ui.setLayoutStyle (style, false);
            ui.setSize (1920, 1000);
            faster();
            Xm190Kit::settle (300);
            const auto switchBefore = discover::layoutSwitch;
            juce::String room;
            if (toolbarShows192e (ui).isEmpty()) // (no room for the project's name beside the menus: without the layout switch, then wider)
            {
                discover::layoutSwitch = false;
                ui.resized();
                Xm190Kit::settle (300);
                room = "without the layout switch";
                for (const auto width : { 2200, 2560, 3200, 3840 })
                    if (toolbarShows192e (ui).isEmpty())
                    {
                        ui.setSize (width, 1000);
                        Xm190Kit::settle (300);
                        room = "without the layout switch, " + juce::String (width) + " px";
                    }
            }
            kit.check (juce::String ("the toolbar of ") + name + " shows the project's name or its save status", toolbarShows192e (ui).isNotEmpty(), room);
            // what the toolbar shows, with the window title's star and the engine's own state beside it, and a picture
            juce::String seenAll;
            const auto shown = [&] (const char* when) {
                const auto value = toolbarShows192e (ui);
                seenAll << (seenAll.isEmpty() ? "" : " | ") << when << ": " << value << (star() ? " *" : " -") << (offline.isModified() ? " changed" : " unchanged")
                        << (ui.isSaveWriting() ? " writing" : "");
                kit.snap (ui, { 0, 0, ui.getWidth(), 110 }, juce::String ("toolbar-") + layoutstyle::id (style) + "-" + when);
                return value;
            };
            const auto changed = shown ("changed");
            // Save as..., cancelled
            const auto windowBefore = saveextras::saveWindowAlways();
            saveextras::setSaveWindowAlways (true); // (LYNX's own window, not the system's file dialog)
            ui.saveForCheck (true);
            Xm190Kit::settle (300);
            const auto opened = findToolWindow ("save-project") != nullptr;
            closeToolWindow ("save-project");
            Xm190Kit::closeModals();
            Xm190Kit::settle (200);
            saveextras::setSaveWindowAlways (windowBefore);
            const auto cancelled = shown ("cancelled");
            kit.check (juce::String ("Save as cancelled, the toolbar of ") + name + ": still unsaved", opened && findToolWindow ("save-project") == nullptr && changed.isNotEmpty() && cancelled == changed && star() && ! ui.isSaveWriting() && ! same(),
                       (opened ? "" : "no window; ") + seenAll);
            seenAll.clear();
            // a save that fails: unsaved while it is written, and after its message is closed (space can turn up after the disk was filled, the
            // old file's blocks for one: then the file is written, there is nothing to see, and it is tried again)
            juce::String failing, failedShown;
            auto wasWriting = false, asked = false;
            for (int k = 0; k < 4; ++k)
            {
                fill (0);
                slow (1200);
                ui.saveForCheck (false);
                Xm190Kit::settle (300);
                failing = shown ("failing");
                wasWriting = ui.isSaveWriting();
                ui.finishPendingSave();
                slow (0);
                Xm190Kit::settle (200);
                asked = writeblocked::openDialogForCheck() != nullptr;
                Xm190Kit::closeModals();
                Xm190Kit::settle (200);
                failedShown = shown ("failed");
                if (asked || ! same())
                    break;
                seenAll << " (written after all, again)";
                faster();
                Xm190Kit::settle (300);
            }
            other.deleteFile();
            kit.check (juce::String ("a save that fails, the toolbar of ") + name + ": unsaved all the time, and after the message is closed",
                       wasWriting && asked && changed.isNotEmpty() && failing == changed && failedShown == changed && star() && ! same(),
                       changed + " | " + seenAll);
            seenAll.clear();
            slow (1200);
            ui.saveForCheck (false);
            Xm190Kit::settle (300);
            const auto during2 = shown ("writing");
            const auto writing = ui.isSaveWriting() && ! same();
            ui.finishPendingSave();
            slow (0);
            Xm190Kit::settle (300);
            const auto after = shown ("saved");
            kit.check (juce::String ("save, a slow disk, the toolbar of ") + name + ": unsaved until the file is there",
                       writing && changed.isNotEmpty() && during2 == changed && after != changed && ! star() && same(), changed + " | " + seenAll);
            discover::layoutSwitch = switchBefore;
        }
        ui.setLayoutStyle (layoutstyle::Style::pattern, false);
        ui.setSize (1280, 720);
        Xm190Kit::settle (300);

        // another project (as closing) while a save is written: it waits for the file; a save that fails asks
        faster();
        Xm190Kit::settle (100);
        fill (0);
        slow (600);
        ui.saveForCheck (false);
        Xm190Kit::settle (100);
        ui.newProjectForCheck();
        const auto asks = ui.discardQuestionForCheck() != nullptr;
        slow (0);
        Xm190Kit::settle (100);
        kit.check ("another project while a save fails: it asks to save the changes", asks && star() && ! same(), juce::String (asks ? "asks" : "does not ask") + (star() ? ", star" : ", no star"));
        Xm190Kit::closeModals();
        Xm190Kit::closeModals();
        other.deleteFile();
        first = offline.getSong().bpm;
        slow (600);
        ui.saveForCheck (false);
        Xm190Kit::settle (100);
        ui.newProjectForCheck();
        kit.check ("another project while a save is written: the file is there first, no question",
                   ui.discardQuestionForCheck() == nullptr && std::abs (tempoOf (named) - first) < 1.0e-6, juce::String (tempoOf (named), 1) + " BPM of " + juce::String (first, 1));
        slow (0);
        Xm190Kit::closeModals();
        Xm190Kit::closeModals();
        writeblock::explain = wasExplain;
    }
    {
        AudioEngine engine (false);
        {
            MainComponent closing (engine, false);
            closing.setSize (1280, 720);
            closing.openFile (project);
            engine.dispatchPendingMessages();
            Xm190Kit::settle (300);
            engine.editSong ([] (Song& s) { s.bpm = 77.0; });
            slow (600);
            closing.saveForCheck (false);
            Xm190Kit::settle (100);
        }
        slow (0);
        kit.check ("the window closes while a save is written: the file is there", std::abs (tempoOf (project) - 77.0) < 1.0e-6, juce::String (tempoOf (project), 1) + " BPM");
    }

    // 4. the timed backup: Record lit and nothing playing is no recording; none while a take waits, counts in or runs, and the first after
    // Stop has the take (many leave Record lit for hours: no backup was made)
    {
        const auto songFile = disk.getChildFile ("Lit").getChildFile ("Lit.lynx");
        songFile.getParentDirectory().createDirectory();
        Rig rig;
        const auto card = open (rig, songFile.getParentDirectory());
        juce::String error;
        kit.check ("backup: a project and a sound card", card && ProjectFile::save (rig.engine.getSong(), songFile, error), error);
        MainComponent ui (rig.engine, false);
        ui.setSize (1280, 720);
        ui.openFile (songFile);
        poll (rig, 20);
        rig.engine.setInsertArmed (1, true);
        const auto options = [&] (bool wait, int bars) {
            auto o = rig.engine.getRecordOptions();
            o.recordNotes = o.recordAudio = true;
            o.loopRecord = o.askWhatToRecord = o.punchLoopRegion = o.recordingMarkers = false;
            o.waitForInput = wait;
            o.countInBars = bars;
            o.preRollBars = o.postRollBars = 0;
            rig.engine.setRecordOptions (o);
        };
        const auto names = [] {
            juce::StringArray all;
            for (const auto& f : lynx::autosaveFolder().findChildFiles (juce::File::findFiles, false, "*.lynx"))
                all.add (f.getFullPathName());
            return all;
        };
        int changes = 0;
        const auto change = [&] { rig.engine.editSong ([n = ++changes] (Song& s) { s.channels[0].name = "change " + std::to_string (n); }); };
        // the timer's tick, the last backup `minutes` ago (11: longer than a backup may wait for a quiet moment); 0: an export starts. What it wrote
        const auto backup = [&] (int minutes) -> std::optional<Song> {
            const auto before = names();
            change();
            if (minutes > 0)
                ui.backupTickForCheck (minutes);
            else if (exportdone::beforeExport)
                exportdone::beforeExport();
            for (int k = 0; k < 500 && ui.backupWritingForCheck(); ++k)
                Xm190Kit::settle (10);
            for (const auto& n : names())
                if (! before.contains (n))
                    return ProjectFile::load (juce::File (n), error);
            return {};
        };
        const auto newest = [&] (const std::optional<Song>& s) { return s.has_value() && s->channels[0].name == rig.engine.getSong().channels[0].name; };
        const auto sounds = [] (const std::optional<Song>& s) {
            return ! s.has_value() ? -1 : (int) std::count_if (s->playlist.begin(), s->playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::audio; });
        };
        options (false, 0);
        kit.check ("backup, Record off: written when it is due", newest (backup (3)));
        rig.engine.setRecording (true);
        poll (rig);
        kit.check ("backup, Record lit and nothing playing: written when it is due", rig.engine.isRecording() && newest (backup (3)));
        kit.check ("backup, Record lit and nothing playing, an export starts: written", rig.engine.isRecording() && newest (backup (0)));
        options (true, 0);
        rig.engine.startPlayback();
        kit.check ("backup, the recording waits for the first note: none", rig.engine.isWaitingForInput() && ! backup (11).has_value());
        rig.engine.stop();
        poll (rig);
        options (false, 1);
        rig.engine.startPlayback();
        kit.check ("backup, the count-in: none", rig.engine.isCountingIn() && ! backup (11).has_value());
        for (int k = 0; k < 60 && ! rig.engine.getTransport().playing.load(); ++k)
            feed (rig, second / 8);
        feed (rig, 2 * second);
        kit.check ("backup, while it records: none, nor for an export", rig.engine.getTransport().playing.load() && ! backup (11).has_value() && ! backup (0).has_value());
        const auto clips = sounds (rig.engine.getSong());
        change();
        const auto before = names();
        rig.engine.stop();
        ui.backupTickForCheck (11); // (before the engine's own tick, which puts the take into the song)
        const auto early = names().size() - before.size();
        poll (rig, 5);
        const auto after = backup (3);
        kit.check ("backup, Stop with Record still lit: not before the take is in the song, then with it",
                   early == 0 && clips == 0 && rig.engine.isRecording() && newest (after) && sounds (after) == 1,
                   juce::String (early) + " too early, " + juce::String (sounds (after)) + " clip(s) in the one after it, " + juce::String (sounds (rig.engine.getSong())) + " in the song");
        rig.engine.setRecording (false);
        poll (rig);
        rig.engine.getDeviceManager().closeAudioDevice();
        Xm190Kit::closeModals();
    }
    return finish();
}

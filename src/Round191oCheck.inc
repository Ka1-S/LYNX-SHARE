    // Round 191o (0.1.35): a project opened over another one plays with the engine revisions it was saved with. Included in
    // the app class of Main.cpp; --round191otest <report> and --selftest "round191o". The app's own path: one AudioEngine,
    // setSong (project A), setSong (project B), the device callback; against an engine that opened B alone. The sweep over
    // every effect and instrument is tests/Reuse191oTests.inc.
    juce::String round191oCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        AutoLiveDevice device;
        // the projects opened one after the other, each with a moment of silence; the last one's first 1.5 s
        // (between: silent blocks played after each open; 0 = only what was built can differ, not where a running engine is)
        const auto play = [&device] (const std::vector<Song>& opened, int between) {
            AudioEngine e (true, -1, false, true);
            auto& cb = e.deviceCallback();
            cb.audioDeviceAboutToStart (&device);
            std::vector<float> l (512), r (512), out;
            float* outs[] = { l.data(), r.data() };
            juce::AudioIODeviceCallbackContext context;
            for (const auto& s : opened)
            {
                e.setSong (s);
                e.getTransport().metronome.store (false);
                for (int k = 0; k < between; ++k)
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
            }
            e.stop();
            e.seek (0.0);
            e.play();
            for (int k = 0; k < 140; ++k)
            {
                cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                out.insert (out.end(), l.begin(), l.end());
                out.insert (out.end(), r.begin(), r.end());
            }
            e.stop();
            cb.audioDeviceStopped();
            return out;
        };
        const auto difference = [] (const std::vector<float>& a, const std::vector<float>& b) {
            auto d = 0.0f;
            for (std::size_t i = 0; i < juce::jmin (a.size(), b.size()); ++i)
                d = juce::jmax (d, std::abs (a[i] - b[i]));
            return d;
        };
        const auto base = [] {
            auto s = Song::makeDefault();
            s.mode = PlayMode::song;
            s.playlist.clear();
            s.patterns.resize (1);
            s.patterns[0].notes.clear();
            while (s.mixer.size() < 2)
                s.mixer.emplace_back();
            s.mixer[0].effects.clear();
            s.mixer[1].effects.clear();
            ChannelDef c;
            c.mixerTrack = 1;
            s.channels = { c };
            return s;
        };
        const auto effectSong = [&base] (EffectKind kind, int rev) {
            auto s = base();
            s.channels[0].instrument = InstrumentKind::synth;
            Note n;
            n.length = 8 * ticksPerStep;
            n.key = 72;
            s.patterns[0].notes = { n };
            s.patterns[0].lengthTicks = 16 * ticksPerStep;
            Clip clip;
            clip.length = 32 * ticksPerStep;
            s.playlist.push_back (clip);
            auto slot = makeEffectSlot (kind);
            slot.engineRev = rev;
            s.mixer[1].effects.push_back (slot);
            return s;
        };
        // an audio clip in FL's Slice stretch: from revision 22 it renders by FL's slice law, read when the channel is built
        const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx191o-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)) + ".wav");
        {
            juce::AudioBuffer<float> b (1, 48000);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const auto t = (double) (i % 12000) / 48000.0;
                b.setSample (0, i, (float) (0.6 * std::exp (-18.0 * t) * std::sin (juce::MathConstants<double>::twoPi * (180.0 + 60.0 * (i / 12000)) * t)));
            }
            juce::WavAudioFormat format;
            if (auto stream = wav.createOutputStream())
                if (std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), 48000.0, 1, 24, {}, 0)); writer != nullptr)
                {
                    stream.release();
                    writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                }
        }
        const auto clipSong = [&] (int rev) {
            auto s = base();
            auto& c = s.channels[0];
            c.instrument = InstrumentKind::audioClip;
            c.samplePath = wav.getFullPathName().toStdString();
            c.sampler.keepPitch = true;
            c.sampler.stretchBeats = 3.0f;
            c.sampler.flStretchMode = 3;
            c.engineRev = rev;
            Clip clip;
            clip.kind = ClipKind::audio;
            clip.channel = 0;
            clip.length = 12 * ticksPerStep;
            s.playlist.push_back (clip);
            return s;
        };
        const auto pair = [&] (const juce::String& what, const Song& old, const Song& now) {
            for (const auto between : { 0, 4 })
            {
                const auto oldAlone = play ({ old }, between), nowAlone = play ({ now }, between);
                const auto steady = juce::jmax (difference (oldAlone, play ({ old }, between)), difference (nowAlone, play ({ now }, between)));
                const auto audible = difference (oldAlone, nowAlone);
                const auto oldOver = difference (play ({ now, old }, between), oldAlone), nowOver = difference (play ({ old, now }, between), nowAlone);
                // the control: the same project opened twice keeps its engines, as an edit does; what that alone changes (a
                // modulation that ran on) is no fault of the revisions
                const auto control = difference (play ({ now, now }, between), nowAlone);
                check (what + (between == 0 ? ", nothing played between" : ", silence played between") + ": an old project opened over a new one, and back, sounds as opened alone",
                       steady == 0.0f && audible > 1.0e-4f && oldOver == 0.0f && nowOver == 0.0f,
                       "old over new " + juce::String (oldOver, 5) + ", new over old " + juce::String (nowOver, 5) + "; the revisions differ by " + juce::String (audible, 5)
                           + ", two fresh opens by " + juce::String (steady, 5) + ", the same project opened twice by " + juce::String (control, 5));
            }
        };
        pair ("Corrode", effectSong (EffectKind::corrode, 0), effectSong (EffectKind::corrode, EffectSlot {}.engineRev));
        pair ("Timeprism", effectSong (EffectKind::timeprism, 0), effectSong (EffectKind::timeprism, EffectSlot {}.engineRev));
        pair ("Audio clip in Slice stretch", clipSong (0), clipSong (ChannelDef {}.engineRev));
        wav.deleteFile();

        // Round 192a: and as opened alone after the first project was heard: its delays' repeats, reverbs, LFO phases and
        // filters stayed in the engines of the same kind in the same place, and the second project started with them.
        const auto openedAfterPlaying = [&device] (const Song* first, const Song& now) {
            AudioEngine e (true, -1, false, true);
            auto& cb = e.deviceCallback();
            cb.audioDeviceAboutToStart (&device);
            std::vector<float> l (512), r (512), out;
            float* outs[] = { l.data(), r.data() };
            juce::AudioIODeviceCallbackContext context;
            const auto blocks = [&] (int count, bool keep) {
                for (int k = 0; k < count; ++k)
                {
                    cb.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, context);
                    if (keep)
                    {
                        out.insert (out.end(), l.begin(), l.end());
                        out.insert (out.end(), r.begin(), r.end());
                    }
                }
            };
            e.getTransport().metronome.store (false);
            if (first != nullptr)
            {
                e.setSong (*first);
                e.seek (0.0);
                e.play();
                blocks (100, false);
                e.stop(); // (as File > Open: stop, rewind, the new project)
                e.rewind();
            }
            e.setSong (now);
            blocks (4, false);
            e.seek (0.0);
            e.play();
            blocks (140, true);
            e.stop();
            cb.audioDeviceStopped();
            return out;
        };
        const auto afterPlaying = [&] (const juce::String& what, const Song& first, const Song& now) {
            const auto alone = openedAfterPlaying (nullptr, now);
            const auto steady = difference (alone, openedAfterPlaying (nullptr, now)), over = difference (alone, openedAfterPlaying (&first, now));
            auto peak = 0.0f;
            for (const auto v : alone)
                peak = juce::jmax (peak, std::abs (v));
            check (what + ": a project opened after another one played sounds as opened alone", steady == 0.0f && peak > 1.0e-3f && over == 0.0f,
                   "it differs by " + juce::String (over, 6) + ", two fresh opens by " + juce::String (steady, 6) + ", peak " + juce::String (peak, 3));
        };
        // (the first project: the same, with another note, so its sound and its effects' places in time differ)
        const auto lower = [] (Song s) {
            for (auto& n : s.patterns[0].notes)
                n.key = 57;
            return s;
        };
        const auto rev = EffectSlot {}.engineRev;
        for (const auto kind : { EffectKind::delay, EffectKind::reverb, EffectKind::chorus, EffectKind::autoPan, EffectKind::fruityDelay3, EffectKind::reeverb2,
                                 EffectKind::hyperChorus, EffectKind::vintagePhaser, EffectKind::fruityPanOMatic, EffectKind::filter })
            afterPlaying (effectInfo (kind).name, lower (effectSong (kind, rev)), effectSong (kind, rev));
        {
            auto s = effectSong (EffectKind::utility, rev);
            s.mixer[1].effects.clear();
            afterPlaying ("an instrument", lower (s), s);
            s.mixer[1].eq.gainDb = { 12.0f, 9.0f, -12.0f };
            afterPlaying ("an insert's EQ", lower (s), s);
        }
        {
            auto s = effectSong (EffectKind::patcher, rev);
            PatchNode node;
            node.effect = makeEffectSlot (EffectKind::delay);
            PatchWire in, out;
            in.from = patchFromHost;
            in.to = 0;
            out.from = 0;
            out.to = patchToHost;
            auto& doc = s.mixer[1].effects[0].patcher;
            doc.nodes = { node };
            doc.wires = { in, out };
            afterPlaying ("a delay in a Patcher", lower (s), s);
        }
        {
            // (the second project's first automation begins at beat 2: until then its channel has its own volume)
            const auto automated = [&] (std::int64_t from, float value) {
                auto s = effectSong (EffectKind::utility, rev);
                Automation a;
                a.name = "Volume";
                a.target = { AutomationTargetKind::channelVolume, 0, 0, 0 };
                AutomationPoint p0, p1;
                p0.value = p1.value = value;
                p1.tick = 2 * lynx::ppq;
                a.points = { p0, p1 };
                s.automations.push_back (a);
                Clip c;
                c.kind = ClipKind::automation;
                c.automation = 0;
                c.start = from;
                c.length = 2 * lynx::ppq;
                c.track = 2;
                s.playlist.push_back (c);
                return s;
            };
            afterPlaying ("an automated volume", automated (0, 0.1f), automated (2 * lynx::ppq, 0.6f));
        }
        // an edit, Undo and Redo of the same project keep what runs (guards the order: right before round 192a too)
        {
            AudioEngine e (true, -1, false, true);
            const auto s = effectSong (EffectKind::delay, rev);
            e.setSong (s);
            const auto effect = e.getEffect (1, 0);
            const auto instrument = e.getChannelInstrument (0);
            const auto kept = [&] { return effect != nullptr && instrument != nullptr && e.getEffect (1, 0) == effect && e.getChannelInstrument (0) == instrument; };
            e.editSong ([] (Song& song) { song.channels[0].volume *= 0.5f; });
            const auto edited = kept();
            e.undo();
            const auto undone = kept();
            e.redo();
            check ("an edit, Undo and Redo keep the running engines", edited && undone && kept());
            e.setSong (s);
            check ("a project opened starts engines of its own", e.getEffect (1, 0) != nullptr && e.getEffect (1, 0) != effect && e.getChannelInstrument (0) != instrument);
        }
        return result;
    }

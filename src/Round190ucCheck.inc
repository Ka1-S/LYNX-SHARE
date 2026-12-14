    // Round 190uc (issue #372, YoussefZidan-1: Linux, PipeWire at 48 kHz with 1024-sample buffers): "Pitch-correct sample"
    // opens Newtone on the Master; its Center / Variation / Transition knobs did their job but never moved, and the
    // edited audio was reported to stutter in the preview and after Send to Playlist.
    // Included in the app class of Main.cpp; --round190uctest <report> [full] [<keep folder>] and --selftest "round190uc".
    //  1. the knobs, through the real editor (mouse press / drag / release on the FL-look knob): the knob's value and its
    //     pixels follow the drag, with and without a selection, and the track keeps the value;
    //  2. the editor's preview through a stand-in audio device (the engine's own callback, `block`-sample callbacks at
    //     `rate`): what the device plays against the same preview made offline in one block (bit for bit, else
    //     -80 dB), no jump larger than the reference's, the whole length, the pitch Center 100 % asks for (a file played
    //     at the device's rate without resampling would be 1.5 semitones off at 44.1 vs 48 kHz);
    //  3. Send to Playlist: the file's rate, length and samples against the editor's render; the Playlist playing it
    //     through the device against the export of the same song (renderOffline), the length and the pitch;
    //  4. the Master's Newtone in slave mode (it plays the edited sample with the song) against the export.
    // The selftest runs 44.1 / 48 kHz files on 48 kHz / 1024 and 44.1 kHz / 512 devices; "full" adds 96 kHz, blocks
    // 64 / 256 / 2048 and 48 kHz files on every device. Nothing is left on screen; Send to Playlist writes into the check's
    // own temporary folder (deleted at the end), never Music/LYNX/Edits.
    // `realDevice` (diagnosis only, not in --selftest): the system's audio device (PipeWire on Linux) at 48 kHz / 1024
    // instead of the stand-in; nothing is captured here (record the device's output outside LYNX), the steps keep their
    // timing and the references go to `keep`.
    juce::String round190ucCheck (juce::String& log, bool full = false, const juce::String& keep = {}, bool realDevice = false)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto pump = [] (int ms, const std::function<bool()>& done) {
            const auto start = juce::Time::getMillisecondCounter();
            while (juce::Time::getMillisecondCounter() - start < (juce::uint32) ms)
            {
#if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
#elif JUCE_MAC
                for (int i = 0; i < 256 && CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0, true) == kCFRunLoopRunHandledSource; ++i) {}
#endif
                if (done && done())
                    return;
                juce::Thread::sleep (5);
            }
        };
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-round190uc", "");
        dir.createDirectory();
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);

        // a sung-like tone 0.3 semitone sharp of A3 (220 Hz), harmonics, a slow vibrato; it starts at its peak (the first
        // sample is not 0: where the device's stream starts is found exactly) and fades out over its last 20 ms
        const auto f0 = 220.0 * std::pow (2.0, 0.3 / 12.0);
        const auto writeTone = [&] (double rate) {
            const auto file = dir.getChildFile ("tone-" + juce::String ((int) rate) + ".wav");
            const auto n = (int) rate; // 1 s
            juce::AudioBuffer<float> b (1, n);
            double phase = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const auto t = i / rate;
                float v = 0.0f;
                for (int k = 1; k <= 6; ++k)
                    v += (float) (0.4 / k * std::cos (k * phase));
                const auto fade = std::min (1.0, (1.0 - t) / 0.02);
                b.setSample (0, i, (float) (0.5 * v * fade));
                phase += juce::MathConstants<double>::twoPi * f0 * (1.0 + 0.003 * std::sin (juce::MathConstants<double>::twoPi * 5.0 * t)) / rate;
            }
            file.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (file.createOutputStream().release(), rate, 1, 32, {}, 0));
            return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, n) ? file : juce::File();
        };
        // the frequency of the steady middle of a signal (zero crossings, interpolated)
        const auto frequencyOf = [] (const std::vector<float>& x, double rate) {
            const auto from = x.size() / 4, to = x.size() * 3 / 4;
            double first = -1.0, last = -1.0;
            int crossings = 0;
            for (auto i = from; i + 1 < to; ++i)
                if (x[i] <= 0.0f && x[i + 1] > 0.0f)
                {
                    const auto at = (double) i + x[i] / (double) (x[i] - x[i + 1]);
                    if (first < 0.0)
                        first = at;
                    last = at;
                    ++crossings;
                }
            return crossings > 1 ? rate * (crossings - 1) / (last - first) : 0.0;
        };
        const auto maxJump = [] (const std::vector<float>& x) {
            float m = 0.0f;
            for (std::size_t i = 1; i < x.size(); ++i)
                m = std::max (m, std::abs (x[i] - x[i - 1]));
            return m;
        };
        const auto firstSound = [] (const std::vector<float>& x) {
            for (std::size_t i = 0; i < x.size(); ++i)
                if (x[i] != 0.0f)
                    return (std::int64_t) i;
            return (std::int64_t) -1;
        };
        // played (from its first sample of sound) against reference (from its own): the worst difference in dB of the
        // reference's peak (-999 = bit for bit) and the largest sample-to-sample jump, over the reference's sound
        const auto compare = [&] (const std::vector<float>& played, const std::vector<float>& reference, juce::String& detail) {
            const auto a = firstSound (played), b = firstSound (reference);
            if (a < 0 || b < 0)
            {
                detail = "no sound";
                return false;
            }
            auto end = (std::int64_t) reference.size(); // (to the reference's last sound: the song loops after it in playback)
            while (end > b && reference[(std::size_t) end - 1] == 0.0f)
                --end;
            const auto length = end - b;
            if ((std::int64_t) played.size() - a < length)
            {
                detail = "only " + juce::String ((std::int64_t) played.size() - a) + " of " + juce::String (length) + " samples";
                return false;
            }
            float peak = 0.0f, err = 0.0f;
            for (std::int64_t i = 0; i < length; ++i)
            {
                peak = std::max (peak, std::abs (reference[(std::size_t) (b + i)]));
                err = std::max (err, std::abs (played[(std::size_t) (a + i)] - reference[(std::size_t) (b + i)]));
            }
            const auto db = err > 0.0f ? 20.0 * std::log10 ((double) err / std::max (1e-9f, peak)) : -999.0;
            const std::vector<float> part (played.begin() + a, played.begin() + a + length), ref (reference.begin() + b, reference.begin() + end);
            const auto jump = maxJump (part), refJump = maxJump (ref);
            detail = (db <= -999.0 ? juce::String ("bit for bit") : juce::String (db, 1) + " dB") + ", max jump " + juce::String (jump, 4) + " (reference "
                     + juce::String (refJump, 4) + ")";
            return db <= -80.0 && jump <= refJump * 1.001f + 1.0e-6f;
        };
        // the same with the played stream's start searched (±4096 samples) instead of taken from its first sound: `lag` =
        // how many samples later than its first sound the reference's first sample is heard
        const auto compareAligned = [&] (const std::vector<float>& played, const std::vector<float>& reference, juce::String& detail, int& lag) {
            const auto a = firstSound (played), b = firstSound (reference);
            lag = 0;
            if (a < 0 || b < 0)
            {
                detail = "no sound";
                return false;
            }
            auto end = (std::int64_t) reference.size();
            while (end > b && reference[(std::size_t) end - 1] == 0.0f)
                --end;
            const auto length = std::min<std::int64_t> (end - b, 4096);
            double best = 1.0e30;
            for (int L = -4096; L <= 4096; ++L)
            {
                if (a + L < 0 || a + L + length > (std::int64_t) played.size())
                    continue;
                double e = 0.0;
                for (std::int64_t i = 0; i < length && e < best; ++i)
                {
                    const auto d = (double) played[(std::size_t) (a + L + i)] - (double) reference[(std::size_t) (b + i)];
                    e += d * d;
                }
                if (e < best)
                    best = e, lag = L;
            }
            if (a + lag < 0)
            {
                detail = "no match";
                return false;
            }
            const std::vector<float> shifted (played.begin() + a + lag, played.end());
            std::vector<float> ref (reference.begin() + b, reference.end());
            ref.insert (ref.begin(), 0.0f); // (both start with a silent sample: firstSound finds the same start)
            std::vector<float> sh (shifted);
            sh.insert (sh.begin(), 0.0f);
            const auto ok = compare (sh, ref, detail);
            detail << ", heard " << lag << " samples after its first sound";
            return ok;
        };
        const auto keepWav = [&] (const juce::String& name, const std::vector<float>& x, double rate) {
            if (keep.isEmpty())
                return;
            juce::AudioBuffer<float> b (1, (int) x.size());
            if (! x.empty())
                b.copyFrom (0, 0, x.data(), (int) x.size());
            const auto file = juce::File (keep).getChildFile (name + ".wav");
            file.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (file.createOutputStream().release(), rate, 1, 32, {}, 0));
            if (w != nullptr)
                w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        };

        // ---- 1. the knobs, through the editor (an engine without a device) ---------------------------------------------
        {
            const auto file = writeTone (48000.0);
            AudioEngine offline (false);
            int slot = -1;
            offline.editSong ([&] (Song& s) { slot = mixerops::openSampleInMasterEditor (s, EffectKind::newtone, file.getFullPathName().toStdString()); }, false);
            auto editor = makeNewtoneEditor (offline, 0, slot);
            // (a fresh slot commits its analysis asynchronously.) Round 190yn: waited for, up to 10 s, instead of a fixed 300 ms:
            // macOS CI's runner delivered the commit later than that (the knobs below found the notes; this check did not)
            const auto committed = [&] {
                const auto& fx = offline.getSong().mixer[0].effects;
                return slot >= 0 && slot < (int) fx.size() && noteCountOf (newtonefx::trackOf (fx[(std::size_t) slot].state)) > 0;
            };
            pump (10000, committed);
            auto event = [] (juce::Component& target, juce::Point<int> p, juce::Point<int> down, bool dragged) {
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent (source, p.toFloat(), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         &target, &target, now, down.toFloat(), now, 1, dragged);
            };
            const auto boxOf = [&] (int knob) {
                const auto t = juce::StringArray::fromTokens (newtoneTestCommand (*editor, "knobbox:" + juce::String (knob)), " ", "");
                return t.size() == 4 ? juce::Rectangle<int> (t[0].getIntValue(), t[1].getIntValue(), t[2].getIntValue(), t[3].getIntValue()) : juce::Rectangle<int>();
            };
            const auto value = [&] (int knob) { return newtoneTestCommand (*editor, "knob:" + juce::String (knob)).getDoubleValue(); };
            // a vertical drag on knob `knob` by `dy` pixels (up = more; 150 px = the whole range), as JUCE delivers it
            const auto turn = [&] (int knob, int dy) {
                const auto c = boxOf (knob).getCentre();
                editor->mouseDown (event (*editor, c, c, false));
                for (int s = 1; s <= 6; ++s)
                    editor->mouseDrag (event (*editor, c.translated (0, -dy * s / 6), c, true));
                editor->mouseUp (event (*editor, c.translated (0, -dy), c, true));
            };
            const auto pixels = [&] (int knob) { return editor->createComponentSnapshot (boxOf (knob), true, 1.0f); };
            const auto differs = [] (const juce::Image& a, const juce::Image& b) {
                int changed = 0;
                for (int y = 0; y < std::min (a.getHeight(), b.getHeight()); ++y)
                    for (int x = 0; x < std::min (a.getWidth(), b.getWidth()); ++x)
                        changed += a.getPixelAt (x, y) != b.getPixelAt (x, y) ? 1 : 0;
                return changed;
            };
            const auto trackNow = [&] { return newtonefx::trackOf (offline.getSong().mixer[0].effects[(std::size_t) slot].state); };
            check ("knobs: the editor opened on the Master's Newtone with notes", slot >= 0 && noteCountOf (trackNow()) > 0);

            const char* names[] = { "Center", "Variation", "Transition" };
            const int drags[] = { 75, -45, -60 }; // Center to 50 %, Variation 100 -> 40 %, Transition 100 -> 60 %
            const double wanted[] = { 0.5, 0.2, 0.6 }; // (the knobs' 0..1 positions: Variation's top is 200 %)
            for (int k = 0; k < 3; ++k)
            {
                const auto before = pixels (k);
                const auto from = value (k);
                turn (k, drags[k]);
                pump (50, {});
                const auto after = pixels (k);
                const auto t = trackNow();
                const auto kept = t.has_value() && std::abs ((k == 0 ? t->centre : k == 1 ? t->variation / 2.0 : t->transition) - wanted[k]) < 1.0e-9;
                check (juce::String ("knobs: ") + names[k] + " follows the drag (value " + juce::String (from, 3) + " -> " + juce::String (value (k), 3) + ")",
                       std::abs (value (k) - wanted[k]) < 1.0e-9);
                const auto changed = differs (before, after);
                check (juce::String ("knobs: ") + names[k] + " is drawn at its new value", changed > 20, juce::String (changed) + " px changed");
                check (juce::String ("knobs: ") + names[k] + " is kept with the notes (saved, undoable)", kept);
                if (k == 0 && keep.isNotEmpty())
                {
                    juce::PNGImageFormat png;
                    for (const auto& [img, n] : { std::pair { before, "knob-before" }, std::pair { after, "knob-after" } })
                    {
                        const auto f = juce::File (keep).getChildFile (juce::String (n) + ".png");
                        f.deleteFile();
                        juce::FileOutputStream os (f);
                        png.writeImageToStream (img, os);
                    }
                }
            }
            // a second drag starts where the knob is now (it started from the old value every time)
            turn (0, 30);
            pump (50, {});
            check ("knobs: a second drag continues from the knob's value", std::abs (value (0) - 0.7) < 1.0e-9, juce::String (value (0), 3));
            // with a note selected the knob acts on it and shows what was set for it
            newtonefx::Track t0 = trackNow().value_or (newtonefx::Track {});
            setNewtoneShotState (*editor, "select:" + juce::String (std::max (0, firstVoiced (t0))));
            const auto selectedBefore = pixels (1);
            turn (1, 30);
            pump (50, {});
            check ("knobs: with a selection the knob moves too", std::abs (value (1) - 0.4) < 1.0e-9 && differs (selectedBefore, pixels (1)) > 20,
                   juce::String (value (1), 3));
            editor.reset();
            offline.editSong ([&] (Song& s) { s.mixer[0].effects.clear(); }, false);
        }

        // ---- 2-4. through a stand-in audio device ------------------------------------------------------------------------
        struct Capture
        {
            std::mutex lock;
            std::vector<float> l;
            bool on = false;
        };
        struct Setup
        {
            double fileRate, deviceRate;
            int block;
        };
        std::vector<Setup> setups { { 44100.0, 48000.0, 1024 }, { 48000.0, 48000.0, 1024 }, { 48000.0, 44100.0, 512 } };
        if (full)
        {
            for (const auto rate : { 44100.0, 48000.0, 96000.0 })
                for (const auto block : { 64, 256, 1024, 2048 })
                    for (const auto fileRate : { 44100.0, 48000.0 })
                    {
                        const auto known = std::any_of (setups.begin(), setups.end(), [&] (const Setup& s) {
                            return s.fileRate == fileRate && s.deviceRate == rate && s.block == block;
                        });
                        if (! known)
                            setups.push_back ({ fileRate, rate, block });
                    }
        }
        std::map<double, juce::File> tones;
        for (const auto& s : setups)
            if (tones.count (s.fileRate) == 0)
                tones[s.fileRate] = writeTone (s.fileRate);

        for (const auto& setup : setups)
        {
            const auto name = juce::String ((int) setup.fileRate) + " Hz file on " + juce::String ((int) setup.deviceRate) + " Hz / " + juce::String (setup.block);
            const auto tag = juce::String ((int) setup.fileRate) + "-" + juce::String ((int) setup.deviceRate) + "-" + juce::String (setup.block);
            const auto file = tones[setup.fileRate];
            Capture capture;
            AudioEngine live (realDevice);
            juce::String opened;
            if (realDevice)
            {
                auto deviceSetup = live.getDeviceManager().getAudioDeviceSetup();
                deviceSetup.sampleRate = setup.deviceRate;
                deviceSetup.bufferSize = setup.block;
                opened = live.getDeviceManager().setAudioDeviceSetup (deviceSetup, true);
                if (auto* d = live.getDeviceManager().getCurrentAudioDevice())
                    log << "     (device " << d->getTypeName() << " / " << d->getName() << ", " << d->getCurrentSampleRate() << " Hz, "
                        << d->getCurrentBufferSizeSamples() << " samples)\n";
            }
            else
                opened = live.openStandInDevice (setup.deviceRate, setup.block, [&capture] (const juce::AudioBuffer<float>& b) {
                    const std::lock_guard<std::mutex> l (capture.lock);
                    if (capture.on)
                        capture.l.insert (capture.l.end(), b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
                }, &setup == &setups.front() ? (int) (1000.0 * setup.block / setup.deviceRate) : 2); // (the first one in real time: the knob-during-preview step)
            check (name + ": the stand-in device opened", opened.isEmpty(), opened);
            if (opened.isNotEmpty())
                continue;
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.playlist.clear();
            int slot = -1;
            slot = mixerops::openSampleInMasterEditor (song, EffectKind::newtone, file.getFullPathName().toStdString());
            live.setSong (song);
            const auto settle = [&] (int ms) {
                const auto start = juce::Time::getMillisecondCounter();
                while (juce::Time::getMillisecondCounter() - start < (juce::uint32) ms)
                {
                    live.timerCallbackForTests();
                    pump (10, {});
                }
            };
            settle (200);
            auto editor = makeNewtoneEditor (live, 0, slot);
            settle (200);
            // Center 100 % on every note, as the knob does
            {
                const auto c = [&] {
                    const auto t = juce::StringArray::fromTokens (newtoneTestCommand (*editor, "knobbox:0"), " ", "");
                    return juce::Rectangle<int> (t[0].getIntValue(), t[1].getIntValue(), t[2].getIntValue(), t[3].getIntValue()).getCentre();
                }();
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
                editor->mouseDown (juce::MouseEvent (source, c.toFloat(), left, 1.0f, 0, 0, 0, 0, editor.get(), editor.get(), now, c.toFloat(), now, 1, false));
                const auto to = c.translated (0, -200).toFloat();
                editor->mouseDrag (juce::MouseEvent (source, to, left, 1.0f, 0, 0, 0, 0, editor.get(), editor.get(), now, c.toFloat(), now, 1, true));
                editor->mouseUp (juce::MouseEvent (source, to, left, 1.0f, 0, 0, 0, 0, editor.get(), editor.get(), now, c.toFloat(), now, 1, true));
            }
            settle (200);
            const auto sample = live.getSampleLibrary().load (file.getFullPathName());
            const auto state = live.getSong().mixer[0].effects[(std::size_t) slot].state;
            const auto edited = newtonefx::renderedSource (sample, state);
            check (name + ": Center 100 % edits the sample", edited != nullptr && edited != sample && edited->sampleRate == setup.fileRate);
            if (edited == nullptr || edited == sample)
                continue;
            const std::vector<float> editedL (edited->leftData(), edited->leftData() + edited->frames());
            const auto editedHz = frequencyOf (editedL, edited->sampleRate);
            check (name + ": the render is on A3 (220 Hz)", std::abs (editedHz - 220.0) < 1.5, juce::String (editedHz, 2) + " Hz");

            // 2. the preview: the device's stream against the same preview made in one block
            {
                std::vector<float> reference;
                {
                    PreviewPlayer p;
                    const auto n = (int) std::ceil ((double) edited->frames() * setup.deviceRate / setup.fileRate) + 256;
                    p.prepareToPlay (setup.deviceRate, n);
                    p.play (edited, false, 0.8f);
                    juce::AudioBuffer<float> b (2, n);
                    b.clear();
                    juce::MidiBuffer midi;
                    p.processBlock (b, midi);
                    reference.assign (b.getReadPointer (0), b.getReadPointer (0) + n);
                    while (! reference.empty() && reference.back() == 0.0f)
                        reference.pop_back();
                }
                {
                    const std::lock_guard<std::mutex> l (capture.lock);
                    capture.l.clear();
                    capture.on = true;
                }
                newtoneTestCommand (*editor, "preview");
                const auto wanted = reference.size() + (std::size_t) setup.block * 4;
                const auto start = juce::Time::getMillisecondCounter();
                keepWav ("preview-reference-" + tag, reference, setup.deviceRate);
                if (realDevice)
                    pump ((int) (1000.0 * (double) wanted / setup.deviceRate) + 1500, {});
                while (! realDevice && juce::Time::getMillisecondCounter() - start < 30000)
                {
                    pump (20, {});
                    const std::lock_guard<std::mutex> l (capture.lock);
                    if (capture.l.size() >= wanted + (std::size_t) firstSound (capture.l) && firstSound (capture.l) >= 0)
                        break;
                }
                std::vector<float> played;
                {
                    const std::lock_guard<std::mutex> l (capture.lock);
                    capture.on = false;
                    played = capture.l;
                }
                if (newtoneTestCommand (*editor, "previewing") == "1")
                    newtoneTestCommand (*editor, "preview"); // (stopped)
                juce::String detail;
                check (name + ": the preview the device plays is the preview made offline", compare (played, reference, detail), detail);
                const auto a = firstSound (played);
                const auto heard = a >= 0 ? std::vector<float> (played.begin() + a, played.end()) : std::vector<float>();
                auto end = (std::int64_t) heard.size();
                while (end > 0 && heard[(std::size_t) end - 1] == 0.0f)
                    --end;
                const auto expectFrames = (double) edited->frames() * setup.deviceRate / setup.fileRate;
                check (name + ": the preview lasts the edited sample's length", std::abs ((double) end - expectFrames) <= 2.0,
                       juce::String (end) + " of " + juce::String (expectFrames, 1) + " samples");
                const auto hz = frequencyOf (heard, setup.deviceRate);
                check (name + ": the preview sounds on A3", std::abs (hz - 220.0) < 1.5, juce::String (hz, 2) + " Hz");
                keepWav ("preview-" + tag, heard, setup.deviceRate);
            }

            // 3. Send to Playlist: the file, then the Playlist playing it against the export
            live.seek (0.0);
            const auto path = newtoneTestCommand (*editor, "toplaylist:" + dir.getChildFile ("edits").getFullPathName());
            settle (200);
            {
                juce::AudioFormatManager formats;
                formats.registerBasicFormats();
                std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (juce::File (path)));
                auto sameSamples = false;
                if (reader != nullptr && reader->lengthInSamples == (juce::int64) edited->frames())
                {
                    juce::AudioBuffer<float> b ((int) reader->numChannels, (int) reader->lengthInSamples);
                    reader->read (&b, 0, b.getNumSamples(), 0, true, true);
                    float err = 0.0f;
                    for (int i = 0; i < b.getNumSamples(); ++i)
                        err = std::max (err, std::abs (b.getSample (0, i) - edited->leftData()[i]));
                    sameSamples = err <= 1.5f / 8388608.0f; // (24-bit)
                }
                check (name + ": Send to Playlist writes the edited sample at its own rate and length", reader != nullptr && reader->sampleRate == setup.fileRate
                                                                                                         && reader->lengthInSamples == (juce::int64) edited->frames() && sameSamples,
                       reader == nullptr ? juce::String ("not written") : juce::String ((int) reader->sampleRate) + " Hz, " + juce::String (reader->lengthInSamples) + " frames");
                const auto clips = std::count_if (live.getSong().playlist.begin(), live.getSong().playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::audio; });
                check (name + ": Send to Playlist adds an audio clip", clips == 1);
            }
            // the song (the clip from bar 1) played through the device, and exported
            const auto seconds = (double) edited->frames() / setup.fileRate + 0.25;
            const auto playSong = [&] (std::vector<float>& out) {
                {
                    const std::lock_guard<std::mutex> l (capture.lock);
                    capture.l.clear();
                    capture.on = true;
                }
                live.seek (0.0);
                live.play();
                const auto wanted = (std::size_t) (seconds * setup.deviceRate) + (std::size_t) setup.block * 4;
                const auto start = juce::Time::getMillisecondCounter();
                if (realDevice)
                    while (juce::Time::getMillisecondCounter() - start < (juce::uint32) (1000.0 * seconds) + 1500)
                    {
                        live.timerCallbackForTests();
                        pump (10, {});
                    }
                while (! realDevice && juce::Time::getMillisecondCounter() - start < 30000)
                {
                    live.timerCallbackForTests();
                    pump (10, {});
                    const std::lock_guard<std::mutex> l (capture.lock);
                    const auto a = firstSound (capture.l);
                    if (a >= 0 && capture.l.size() >= wanted + (std::size_t) a)
                        break;
                }
                live.stop();
                settle (60);
                const std::lock_guard<std::mutex> l (capture.lock);
                capture.on = false;
                out = capture.l;
            };
            // the song exported as the Export window does (its own engine), 32-bit float at the device's rate, the playback
            // quality (the comparison is with playback)
            const auto exportSong = [&] {
                std::vector<float> out;
                exportopts::Options o;
                o.format = exportopts::Format::wav;
                o.wavBits = 32;
                o.sampleRate = setup.deviceRate;
                o.tail = exportopts::TailMode::leave;
                o.hqAllPlugins = false;
                o.disableMaxPolyphony = false;
                o.pluginWarmUp = false;
                const auto wavFile = dir.getChildFile ("export.wav");
                juce::String error;
                {
                    ExportJob job (live.getSong(), o, wavFile);
                    if (! job.run ({}, error))
                        log << "     (export: " << error << ")\n";
                }
                juce::AudioFormatManager formats;
                formats.registerBasicFormats();
                if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (wavFile)); reader != nullptr)
                {
                    juce::AudioBuffer<float> b ((int) reader->numChannels, (int) reader->lengthInSamples);
                    reader->read (&b, 0, b.getNumSamples(), 0, true, true);
                    out.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
                }
                wavFile.deleteFile();
                return out;
            };
            {
                std::vector<float> played;
                playSong (played);
                auto exported = exportSong();
                // (round 190yk: to the clip's end — from engine revision 16 a clip's sharp end fades its last frame out over
                // 10 ms, as FL's does; the export keeps that tail, while playback wraps to the clip's start under it)
                if (const auto first = firstSound (exported); first >= 0)
                    exported.resize (std::min (exported.size(), (std::size_t) first
                                                                    + (std::size_t) std::floor ((double) edited->frames() * setup.deviceRate / setup.fileRate)));
                juce::String detail;
                check (name + ": the Playlist plays the sent clip as the export renders it", compare (played, exported, detail), detail);
                const auto a = firstSound (exported);
                const auto heard = a >= 0 ? std::vector<float> (exported.begin() + a, exported.end()) : std::vector<float>();
                const auto hz = frequencyOf (std::vector<float> (heard.begin(), heard.begin() + (std::ptrdiff_t) std::min<std::size_t> (heard.size(), (std::size_t) (edited->frames() * setup.deviceRate / setup.fileRate))), setup.deviceRate);
                check (name + ": the sent clip sounds on A3", std::abs (hz - 220.0) < 1.5, juce::String (hz, 2) + " Hz");
                keepWav ("playlist-" + tag, played, setup.deviceRate);
                keepWav ("export-" + tag, exported, setup.deviceRate);
            }

            // 4. the Master's Newtone in slave mode (the clip's channel muted: the song keeps its length): it plays the
            // edited sample with the song
            live.editSong ([&] (Song& s) {
                for (auto& c : s.channels)
                    if (c.instrument == InstrumentKind::audioClip)
                        c.muted = true;
                s.mixer[0].effects[(std::size_t) slot].params[0] = 1.0f;
            }, false);
            settle (200);
            {
                std::vector<float> played;
                playSong (played);
                auto exported = exportSong();
                juce::String detail;
                int lag = 0;
                const auto same = compareAligned (played, exported, detail, lag);
                detail << ", delay compensation " << live.getLatencySamples();
                check (name + ": the Master's Newtone (slave) plays as the export renders it", same, detail);
                const auto a = firstSound (exported);
                const auto heard = a >= 0 ? std::vector<float> (exported.begin() + a, exported.end()) : std::vector<float>();
                const auto hz = frequencyOf (std::vector<float> (heard.begin(), heard.begin() + (std::ptrdiff_t) std::min<std::size_t> (heard.size(), (std::size_t) (edited->frames() * setup.deviceRate / setup.fileRate))), setup.deviceRate);
                check (name + ": the slave playback sounds on A3", std::abs (hz - 220.0) < 1.5, juce::String (hz, 2) + " Hz");
                keepWav ("slave-" + tag, played, setup.deviceRate);
                keepWav ("slave-export-" + tag, exported, setup.deviceRate);
            }
            // a knob turned while the preview plays: the preview goes on from where it was (it started over)
            if (! realDevice && &setup == &setups.front())
            {
                live.editSong ([&] (Song& s) { s.mixer[0].effects[(std::size_t) slot].params[0] = 0.0f; }, false);
                settle (100);
                newtoneTestCommand (*editor, "preview");
                const auto start = juce::Time::getMillisecondCounter();
                while (live.getPreviewPosition() < 0.3 * setup.fileRate && juce::Time::getMillisecondCounter() - start < 10000)
                    pump (5, {});
                const auto before = live.getPreviewPosition();
                const auto t = juce::StringArray::fromTokens (newtoneTestCommand (*editor, "knobbox:1"), " ", "");
                const auto c = juce::Rectangle<int> (t[0].getIntValue(), t[1].getIntValue(), t[2].getIntValue(), t[3].getIntValue()).getCentre();
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto now = juce::Time::getCurrentTime();
                const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
                const auto to = c.translated (0, 20).toFloat();
                editor->mouseDown (juce::MouseEvent (source, c.toFloat(), left, 1.0f, 0, 0, 0, 0, editor.get(), editor.get(), now, c.toFloat(), now, 1, false));
                editor->mouseDrag (juce::MouseEvent (source, to, left, 1.0f, 0, 0, 0, 0, editor.get(), editor.get(), now, c.toFloat(), now, 1, true));
                editor->mouseUp (juce::MouseEvent (source, to, left, 1.0f, 0, 0, 0, 0, editor.get(), editor.get(), now, c.toFloat(), now, 1, true));
                pump (60, {});
                const auto after = live.getPreviewPosition();
                check (name + ": a knob turned during the preview does not start it over", before > 0.0 && after >= before,
                       juce::String (before / setup.fileRate, 3) + " s -> " + juce::String (after / setup.fileRate, 3) + " s");
                if (newtoneTestCommand (*editor, "previewing") == "1")
                    newtoneTestCommand (*editor, "preview");
            }
            editor.reset();
            if (! realDevice)
                live.closeStandInDevice();
        }

        dir.deleteRecursively();
        layoutstyle::setCurrent (layoutBefore);
        return result;
    }
    static int firstVoiced (const lynx::newtonefx::Track& t)
    {
        for (int k = 0; k < (int) t.pitches.size(); ++k)
            if (t.pitches[(std::size_t) k].voiced())
                return k;
        return -1;
    }
    static int noteCountOf (const std::optional<lynx::newtonefx::Track>& t) { return t.has_value() ? (int) t->pitches.size() : 0; }

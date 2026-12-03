    // Round 190ud (issue #375, HalanoSiblee; docs/analise/REA_rodada190ud.md):
    //  1. the channel's pitch reaches what is already sounding: a Sampler note, an audio clip, a keep-length note on its
    //     pitch shifter, offline (a PITCH automation step) and live (the header knob, the Sampler page's PITCH knob) —
    //     src/engine/SamplerPitch190udTest.cpp;
    //  2. M4A / AAC as samples: listed and taken by every drop target (core/SampleFiles.h), decoded through the system
    //     (Windows: Media Foundation; macOS: Core Audio) or, on Linux, the user's ffmpeg into a checked WAV in the cache; with
    //     no ffmpeg the file still lists, the load fails cleanly and the user is told how to install it.
    // Included in the app class of Main.cpp; --round190udtest <report> and --selftest "round190ud". No window is opened
    // (the notice it raises goes to the hint bar and is cleared).
    juce::String round190udCheck (juce::String& log)
    {
        juce::StringArray errors;
        int checks = 0;
        auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            ++checks;
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok)
                errors.add (what);
        };

        // --- 1. the pitch --------------------------------------------------------------------------------------------
        {
            const auto result = lynx::AudioEngine::samplerPitch190udSelfTest ([&log] (const juce::String& line) { log << line << "\n"; });
            check ("the live pitch reaches sounding notes and clips (src/engine/SamplerPitch190udTest.cpp)", result.startsWith ("OK"), result);
        }

        // --- 2. M4A / AAC ----------------------------------------------------------------------------------------------
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("lynx-m4a190ud-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        folder.createDirectory();
        const juce::ScopeGuard cleanup { [folder] {
            lynx::hideFfmpegForTests (false);
            folder.deleteRecursively();
        } };
        check ("the Browser and every drop target take .m4a / .aac", lynx::SampleLibrary::isSampleFile (folder.getChildFile ("a.m4a"))
                                                                        && lynx::SampleLibrary::isSampleFile (folder.getChildFile ("b.AAC")));
        lynx::SampleLibrary library;
        check ("the sample file choosers offer .m4a", library.wildcard().contains ("*.m4a") && library.wildcard().contains ("*.aac"));

        // a 1.5 s 440 Hz tone (0.4, stereo 44.1 kHz), encoded to AAC-LC in an .m4a by the system (Windows / macOS: LYNX's
        // own M4A export, engine/AacEncoder) or by ffmpeg (Linux, when it is installed)
        constexpr int rate = 44100, frames = 66150;
        std::vector<float> tone ((std::size_t) frames);
        for (int i = 0; i < frames; ++i)
            tone[(std::size_t) i] = (float) (0.4 * std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / rate));
        const auto m4a = folder.getChildFile ("tone190ud.m4a");
        juce::String made;
        if (lynx::aac::available())
        {
            std::string error;
            if (lynx::aac::encode (m4a.getFullPathName().toStdString(), tone.data(), tone.data(), frames, 2, rate, 192, error))
                made = "the system's encoder";
            else
                log << "info: the system's encoder: " << error << "\n";
        }
        if (made.isEmpty())
            if (const auto ffmpeg = lynx::findFfmpeg(); ffmpeg.existsAsFile())
            {
                const auto wav = folder.getChildFile ("tone190ud.wav");
                {
                    juce::AudioBuffer<float> b (2, frames);
                    b.copyFrom (0, 0, tone.data(), frames);
                    b.copyFrom (1, 0, tone.data(), frames);
                    juce::WavAudioFormat format;
                    std::unique_ptr<juce::AudioFormatWriter> w (format.createWriterFor (wav.createOutputStream().release(), rate, 2, 24, {}, 0));
                    if (w != nullptr)
                        w->writeFromAudioSampleBuffer (b, 0, frames);
                }
                juce::ChildProcess p;
                if (p.start (juce::StringArray { ffmpeg.getFullPathName(), "-nostdin", "-v", "quiet", "-y", "-i", wav.getFullPathName(), "-c:a", "aac",
                                                 "-b:a", "192k", m4a.getFullPathName() },
                             0)
                    && p.waitForProcessToFinish (60000) && m4a.existsAsFile())
                    made = "ffmpeg";
            }
        if (made.isEmpty())
            log << "info: no M4A encoder here (no system encoder, no ffmpeg): the decode checks are skipped\n";
        else
        {
            log << "info: the test M4A was made by " << made << "\n";
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto sample = library.load (m4a.getFullPathName());
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            check ("an M4A loads as a sample", sample != nullptr && sample->frames() > 0,
                   sample != nullptr ? juce::String (sample->frames()) + " frames, " + juce::String (ms, 0) + " ms" : juce::String ("nothing"));
            if (sample != nullptr && sample->frames() > 0)
            {
                // (AAC adds its encoder delay / padding; the MPEG-4 file says how much to drop: within 50 ms of the tone)
                const auto seconds = (double) sample->frames() / sample->sampleRate;
                check ("its length and rate", std::abs (seconds - 1.5) < 0.05 && std::abs (sample->sampleRate - rate) < 1.0,
                       juce::String (seconds, 4) + " s at " + juce::String (sample->sampleRate, 0) + " Hz");
                // its pitch and level, in the middle (interpolated upward zero crossings over 0.5 s)
                const auto* l = sample->leftData();
                std::vector<double> t;
                float peak = 0.0f;
                const auto from = (int) (0.5 * sample->sampleRate), to = (int) (1.0 * sample->sampleRate);
                for (int i = from; i + 1 < to && i + 1 < (int) sample->frames(); ++i)
                {
                    peak = juce::jmax (peak, std::abs (l[i]));
                    if (l[i] <= 0.0f && l[i + 1] > 0.0f)
                        t.push_back (i + (double) l[i] / ((double) l[i] - (double) l[i + 1]));
                }
                const auto cents = t.size() > 4 ? 1200.0 * std::log2 ((double) (t.size() - 1) * sample->sampleRate / (t.back() - t.front()) / 440.0)
                                                : 9999.0;
                check ("it decodes to the tone (440 Hz, 0.4)", std::abs (cents) < 2.0 && std::abs (peak - 0.4f) < 0.02f,
                       juce::String (cents, 2) + " cents, peak " + juce::String (peak, 3));
               #if JUCE_MAC
                // (rollup 0.1.33: macOS reads .m4a directly through JUCE's CoreAudioFormat in SampleLibrary::createReader; the
                // decoded-WAV cache is the hook for Windows (Media Foundation) and Linux (ffmpeg) only, by design)
                log << "info: macOS: the M4A is read by Core Audio directly, no decoded copy in the cache\n";
               #else
                const auto wavCopy = lynx::videotracks::soundFileWav (m4a);
                check ("the decoded copy is a checked WAV in the cache", wavCopy.existsAsFile() && wavCopy.getSiblingFile (wavCopy.getFileName() + ".check").existsAsFile(),
                       wavCopy.getFullPathName());
               #endif
            }
        }

        // --- 3. no decoder (Linux without ffmpeg): the file lists, the load fails cleanly, the message says what to do ----
        {
            const auto text = lynx::media::soundFileMessage (folder.getChildFile ("x.m4a"), true);
            check ("the message without ffmpeg names ffmpeg and how to install it", text.contains ("ffmpeg") && text.contains ("apt install ffmpeg")
                                                                                     && text.contains ("M4A"));
#if JUCE_LINUX
            // a new file (nothing cached), ffmpeg hidden
            const auto other = folder.getChildFile ("other190ud.m4a");
            if (m4a.existsAsFile())
                m4a.copyFileTo (other);
            else
                other.replaceWithText ("not audio");
            lynx::hideFfmpegForTests (true);
            lynx::SampleLibrary bare;
            const auto none = bare.load (other.getFullPathName());
            check ("without ffmpeg an M4A does not load (nothing plays, nothing crashes)", none == nullptr || none->frames() == 0);
            check ("without ffmpeg the Browser still lists it", lynx::SampleLibrary::isSampleFile (other));
            bool noDecoder = false;
            const auto wav = folder.getChildFile ("never.wav");
            check ("without ffmpeg the decoder says so (the notice offers the install help)",
                   ! lynx::media::extractSoundFileToWav (other, wav, noDecoder) && noDecoder && ! wav.existsAsFile());
            lynx::hideFfmpegForTests (false);
            // the notice soundFileProblem posts (message thread): shown on the hint bar / notice host, then cleared
            // (Linux only here: juce::detail exists in the Linux / Windows message loops only)
            for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
            lynx::ui::clearNotices();
#endif
        }

        log << "checks: " << checks << ", failed: " << errors.size() << "\n";
        return errors.isEmpty() ? juce::String ("OK") : "FAIL: " + errors.joinIntoString ("; ");
    }

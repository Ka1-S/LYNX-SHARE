    // Round 191d sub-round B (0.1.35 NOTES-SWEEP B19): Cancel on a project open stops the reading itself. Before, the
    // panel's Cancel gave the old project back at once but the reading (parse, import, every sample decoded) ran on to its
    // end in the background, holding CPU and memory (robust035_190wx: "a cancelled reading finishes alone"). Now
    // AudioEngine::prepareFlpImport takes a cancel flag and stops at its next step (between the read, the parse, the
    // import's sample probes and the sample files; never inside one file's decode).
    // Checks, on a Live set made here with 24 short WAV clips, each sample read slowed to 150 ms (a slow disk:
    // AudioEngine::prepareDelayMsForTest): (1) read to its end it imports and decodes every clip, as before; (2) cancelled
    // 300 ms in, the reading ends within 0.5 s (uncancelled it takes 24 × 150 ms), with error "cancelled" and nothing kept;
    // (3) a flag set before the start returns at once. The reader clamps of the same round are unit tests
    // (tests/Notes191dBTests.inc). Included in the app class of Main.cpp; --round191dBtest <report> and --selftest
    // "round191dB". No window, no network.
    juce::String round191dBCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const juce::TemporaryFile tempDir;
        const auto dir = tempDir.getFile();
        dir.createDirectory();
        const juce::ScopeGuard cleanUp { [dir] { dir.deleteRecursively(); } };
        const auto delayBefore = AudioEngine::prepareDelayMsForTest.load();
        const juce::ScopeGuard restoreDelay { [delayBefore] { AudioEngine::prepareDelayMsForTest = delayBefore; } };

        // a set of 24 unwarped audio clips, each its own 0.25 s WAV (in its own folder per run: the sample cache is shared)
        const auto makeSet = [&dir] (const juce::String& run) {
            const auto folder = dir.getChildFile (run);
            folder.createDirectory();
            const auto v = [] (const char* name, const juce::String& value) { return juce::String ("<") + name + " Value=\"" + value + "\" />"; };
            juce::String clips;
            for (int k = 0; k < 24; ++k)
            {
                const auto wav = folder.getChildFile ("clip" + juce::String (k) + ".wav");
                {
                    juce::AudioBuffer<float> buffer (1, 11025);
                    for (int i = 0; i < buffer.getNumSamples(); ++i)
                        buffer.setSample (0, i, 0.25f * std::sin ((float) i * 0.05f * (float) (k + 1)));
                    juce::WavAudioFormat format;
                    std::unique_ptr<juce::OutputStream> out (wav.createOutputStream());
                    if (auto writer = std::unique_ptr<juce::AudioFormatWriter> (out != nullptr ? format.createWriterFor (out.get(), 44100.0, 1, 16, {}, 0) : nullptr))
                    {
                        out.release();
                        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
                    }
                }
                const auto at = juce::String (k * 2);
                clips << "<AudioClip Id=\"" << k << "\" Time=\"" << at << "\">" << v ("CurrentStart", at) << v ("CurrentEnd", juce::String (k * 2 + 1))
                      << v ("Name", "clip" + juce::String (k)) << v ("IsWarped", "false") << v ("WarpMode", "4")
                      << "<Loop>" << v ("LoopStart", "0") << v ("LoopEnd", "0.25") << v ("StartRelative", "0") << v ("LoopOn", "false")
                      << v ("OutMarker", "0.25") << "</Loop><SampleRef><FileRef>" << v ("RelativePathType", "0") << v ("RelativePath", "")
                      << v ("Path", wav.getFullPathName()) << "</FileRef></SampleRef></AudioClip>";
            }
            const auto mixer = [&v] (int id) {
                return "<Mixer><Volume><Manual Value=\"1\" /><AutomationTarget Id=\"" + juce::String (id) + "\" /></Volume><Pan><Manual Value=\"0\" />"
                       "<AutomationTarget Id=\"" + juce::String (id + 1) + "\" /></Pan><Speaker><Manual Value=\"true\" /></Speaker><Sends /></Mixer>";
            };
            juce::String s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
            s << "<AudioTrack Id=\"1\"><Name>" << v ("EffectiveName", "Clips") << v ("UserName", "Clips") << "</Name>" << v ("TrackGroupId", "-1")
              << "<DeviceChain>" << mixer (100) << "<AudioOutputRouting>" << v ("Target", "AudioOut/Main") << "</AudioOutputRouting>"
              << "<MainSequencer><Sample><ArrangerAutomation><Events>" << clips << "</Events></ArrangerAutomation></Sample></MainSequencer>"
              << "<DeviceChain><Devices /></DeviceChain></DeviceChain><AutomationEnvelopes><Envelopes /></AutomationEnvelopes></AudioTrack>";
            s << "</Tracks><MainTrack><DeviceChain>" << mixer (900) << "</DeviceChain></MainTrack></LiveSet>\n</Ableton>\n";
            const auto set = folder.getChildFile ("cancel.als");
            set.replaceWithText (s);
            return set;
        };
        const auto audioClips = [] (const Song& song) {
            int n = 0;
            for (const auto& c : song.playlist)
                n += c.kind == ClipKind::audio ? 1 : 0;
            return n;
        };

        // 1. read to its end: every clip, every sample decoded (as before)
        {
            AudioEngine::prepareDelayMsForTest = 0;
            SampleLibrary library;
            AudioEngine::PreparedFlp out;
            std::atomic<bool> cancel { false };
            AudioEngine::prepareFlpImport (makeSet ("full"), {}, library, out, &cancel);
            check ("an uncancelled read imports the set", out.ok, out.error);
            check ("its 24 audio clips are in", audioClips (out.song) == 24, juce::String (audioClips (out.song)));
            check ("their samples are decoded", out.decoded.size() >= 24, juce::String ((int) out.decoded.size()));
        }
        // 2. cancelled 300 ms into a slow read: it ends at once (one file's read at most), nothing kept
        {
            AudioEngine::prepareDelayMsForTest = 150;
            SampleLibrary library;
            AudioEngine::PreparedFlp out;
            std::atomic<bool> cancel { false };
            const auto set = makeSet ("cancel");
            std::atomic<bool> ended { false };
            std::thread reader ([&] {
                AudioEngine::prepareFlpImport (set, {}, library, out, &cancel);
                ended = true;
            });
            std::this_thread::sleep_for (std::chrono::milliseconds (300));
            const auto endedEarly = ended.load();
            const auto asked = juce::Time::getMillisecondCounterHiRes();
            cancel = true;
            reader.join();
            const auto took = juce::Time::getMillisecondCounterHiRes() - asked;
            check ("the slow read was still running when Cancel came", ! endedEarly);
            check ("cancelled, the reading ends within 0.5 s", took < 500.0, juce::String (took, 0) + " ms");
            check ("a cancelled reading says so and keeps nothing", ! out.ok && out.error == "cancelled" && out.decoded.empty(), out.error);
        }
        // 3. a flag already set: nothing is read
        {
            AudioEngine::prepareDelayMsForTest = 150;
            SampleLibrary library;
            AudioEngine::PreparedFlp out;
            std::atomic<bool> cancel { true };
            const auto set = makeSet ("before");
            const auto started = juce::Time::getMillisecondCounterHiRes();
            AudioEngine::prepareFlpImport (set, {}, library, out, &cancel);
            const auto took = juce::Time::getMillisecondCounterHiRes() - started;
            check ("a read cancelled before it starts returns at once", ! out.ok && out.error == "cancelled" && took < 150.0, juce::String (took, 0) + " ms");
        }
        return result;
    }

    // Round 190xh (0.1.35, audit W2 gap #2): --round190xhshot <prefix>: the Analyse sample panel on a 75-second minor
    // cadence with a raised leading tone (A minor, named but not sure: the panel says "Unsure (N %): check it by ear"),
    // 100 % and 150 %. Included in the app class of Main.cpp after Round190vjCheck.inc (savePng, lookAndFeel).
    bool runRound190xhShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        auto ok = false;
#if JUCE_LINUX || JUCE_WINDOWS
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-shot190xh", "", false);
        folder.createDirectory();
        const auto file = folder.getChildFile ("strings take 2.wav");
        {
            // i, iv, V, i in A minor (V with G#), a chord a second, a bass note under each, 75 s
            const double rate = 44100.0;
            std::vector<float> x ((std::size_t) (rate * 75.0), 0.0f);
            const int chords[4][3] = { { 0, 3, 7 }, { 5, 8, 12 }, { 7, 11, 14 }, { 0, 3, 7 } };
            for (int k = 0; k < 75; ++k)
                for (int v = 0; v < 4; ++v)
                {
                    const auto key = v < 3 ? 69 + chords[k % 4][v] : 45 + chords[k % 4][0];
                    const auto hz = 440.0 * std::pow (2.0, (key - 69) / 12.0);
                    const auto gain = v < 3 ? 0.08 : 0.12;
                    for (std::size_t i = 0; i < (std::size_t) rate; ++i)
                    {
                        const auto t = (double) i / rate;
                        const auto env = std::min ({ 1.0, t / 0.01, (1.0 - t) / 0.02 });
                        double s = 0.0;
                        for (int h = 1; h <= 6; ++h)
                            s += std::sin (juce::MathConstants<double>::twoPi * hz * h * t) / h;
                        x[(std::size_t) k * (std::size_t) rate + i] += (float) (gain * env * s);
                    }
                }
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> out (new juce::FileOutputStream (file));
            if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), rate, 1, 16, {}, 0)); w != nullptr)
            {
                out.release();
                const float* chans[] = { x.data() };
                w->writeFromFloatArrays (chans, 1, (int) x.size());
            }
        }
        AudioEngine offline (false);
        offline.setSong (makeNewProject());
        auto panel = analysesample::makePanel (offline, { file, -1, {} });
        panel->addToDesktop (0);
        panel->setVisible (true);
        for (int t = 0; t < 30000 && ! analysesample::panelReady (*panel); t += 50)
            settle (50);
        settle (100);
        ok = analysesample::panelReady (*panel);
        const auto area = panel->getLocalBounds();
        savePng (panel->createComponentSnapshot (area, true, 1.0f), prefix + "-analyse-unsure.png");
        savePng (panel->createComponentSnapshot (area, true, 1.5f), prefix + "-analyse-unsure@150.png");
        panel.reset();
        settle (50);
        folder.deleteRecursively();
#endif
        return ok;
    }

    // --round191kcshot <prefix> (round 191k-C, 191k-7): the LYNX side of the pair shots against Live 12's Velocity device
    // (cached capture live190cw/shots/als190cf-13: Drive 0, Comp. 0, Random 30, Out Hi 127, Out Low 1, Range 127, Lowest 1,
    // Clip, Operation Velocity): a Synth channel window's Misc tab with the channel's Velocity slot, the same tab without it
    // (the layout of every channel without a slot), and the paint cost per frame of both (message thread CPU, the median
    // of 40 whole repaints) written to <prefix>-paint.txt
    bool runRound191kCShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        auto ok = true;
        juce::String paint;
        for (const auto slot : { true, false })
        {
            AudioEngine offline { false };
            offline.setSong (Song::makeDefault());
            offline.editSong ([slot] (Song& s) {
                if (s.channels.empty())
                    s.channels.emplace_back();
                s.channels[0].instrument = InstrumentKind::synth;
                s.channels[0].name = "Synth";
                s.channels[0].mixerTrack = 0;
                if (slot)
                {
                    auto& v = s.channels[0].velocityFx;
                    v.on = true;
                    v.random = 30.0f;
                }
            }, false);
            offline.dispatchPendingMessages();
            auto window = makeChannelWindowForShot (offline, 0, 0);
            if (window == nullptr)
            {
                ok = false;
                continue;
            }
            ok = showChannelWindowTab (*window, -1) && ok;
            offline.dispatchPendingMessages();
            const auto name = juce::String (slot ? "misc-velocity" : "misc-noslot");
            savePng (shot::snapshot (*window), prefix + "-" + name + ".png");
            savePng (window->createComponentSnapshot (window->getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
            std::vector<double> cpu;
            juce::Image image (juce::Image::ARGB, window->getWidth(), window->getHeight(), true);
            for (int k = 0; k < 40; ++k)
            {
                window->repaint();
                juce::Graphics g (image);
                const auto c0 = threadCpuSeconds();
                window->paintEntireComponent (g, true);
                cpu.push_back (1000.0 * (threadCpuSeconds() - c0));
            }
            std::sort (cpu.begin(), cpu.end());
            paint << name << "\t" << window->getWidth() << "x" << window->getHeight() << "\tmedian_ms\t" << juce::String (cpu[cpu.size() / 2], 3)
                  << "\tp90_ms\t" << juce::String (cpu[cpu.size() * 9 / 10], 3) << "\n";
        }
        // 191k-6: Facet EQ with one dynamic bell (1 kHz, +6 dB, range -15 dB, threshold -40 dB) — its own times (attack
        // 30 %, release 70 %), External side chain, Free filtering 200 Hz … 4 kHz — next to the same band without them
        for (const auto own : { true, false })
        {
            using namespace lynx::facet;
            auto fx = makeEffectSlot (EffectKind::facetEq);
            fx.params[(std::size_t) param (0, 0)] = shapeValue (Shape::bell);
            fx.params[(std::size_t) param (0, 1)] = hzValue (1000.0);
            fx.params[(std::size_t) param (0, 2)] = gainValue (6.0);
            fx.params[(std::size_t) rangeParam0] = rangeValue (-15.0);
            fx.params[(std::size_t) thresholdParam0] = thresholdValue (-40.0);
            if (own)
            {
                fx.params[(std::size_t) bandAttackParam0] = bandTimeValue (0.3f);
                fx.params[(std::size_t) bandReleaseParam0] = bandTimeValue (0.7f);
                fx.params[(std::size_t) sideChainParam0] = sideChainValue (true, true);
                fx.params[(std::size_t) sideLowParam0] = sideHzValue (200.0);
                fx.params[(std::size_t) sideHighParam0] = 1.0f - sideHzValue (4000.0);
            }
            AudioEngine offline { false };
            auto song = Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[1].name = "Insert 1";
            song.mixer[1].effects.assign (1, fx);
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            auto editor = makeFacetEqEditor (offline, 1, 0, false);
            if (editor == nullptr)
            {
                ok = false;
                continue;
            }
            const auto name = juce::String (own ? "facet-band-dynamics" : "facet-dynamic-plain");
            savePng (shot::snapshot (*editor), prefix + "-" + name + ".png");
            savePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
            std::vector<double> cpu;
            juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
            for (int k = 0; k < 40; ++k)
            {
                editor->repaint();
                juce::Graphics g (image);
                const auto c0 = threadCpuSeconds();
                editor->paintEntireComponent (g, true);
                cpu.push_back (1000.0 * (threadCpuSeconds() - c0));
            }
            std::sort (cpu.begin(), cpu.end());
            paint << name << "\t" << editor->getWidth() << "x" << editor->getHeight() << "\tmedian_ms\t" << juce::String (cpu[cpu.size() / 2], 3)
                  << "\tp90_ms\t" << juce::String (cpu[cpu.size() * 9 / 10], 3) << "\n";
        }
        juce::File (prefix + "-paint.txt").replaceWithText (paint);
        // text fit in every language: the Misc tab with the slot and the Facet EQ band panel with its dynamics controls
        // (only cuts that the same view without them does not have are this round's)
        juce::StringArray fit;
        for (const auto& language : i18n::languages())
        {
            const juce::String lang (language.id);
            i18n::apply (lang);
            for (const auto with : { true, false })
            {
                textFitLog().clear();
                {
                    AudioEngine offline { false };
                    offline.setSong (Song::makeDefault());
                    offline.editSong ([with] (Song& s) {
                        if (s.channels.empty())
                            s.channels.emplace_back();
                        s.channels[0].instrument = InstrumentKind::synth;
                        s.channels[0].velocityFx.on = with;
                    }, false);
                    offline.dispatchPendingMessages();
                    if (auto window = makeChannelWindowForShot (offline, 0, 0))
                    {
                        showChannelWindowTab (*window, -1);
                        offline.dispatchPendingMessages();
                        checkTextFit (*window, "misc");
                    }
                }
                {
                    using namespace lynx::facet;
                    auto fx = makeEffectSlot (EffectKind::facetEq);
                    fx.params[(std::size_t) param (0, 0)] = shapeValue (Shape::bell);
                    fx.params[(std::size_t) rangeParam0] = rangeValue (-15.0);
                    if (with)
                        fx.params[(std::size_t) sideChainParam0] = sideChainValue (true, true);
                    AudioEngine offline { false };
                    auto song = Song::makeDefault();
                    song.mixer.resize (2);
                    song.mixer[1].effects.assign (1, fx);
                    offline.setSong (std::move (song));
                    offline.dispatchPendingMessages();
                    if (auto editor = makeFacetEqEditor (offline, 1, 0, false))
                        checkTextFit (*editor, "facet");
                }
                fit.add (lang + (with ? "\twith\t" : "\twithout\t") + juce::String (textFitLog().size()));
                for (const auto& line : textFitLog())
                    fit.add ("  " + line);
            }
        }
        i18n::apply ("en");
        juce::File (prefix + "-textfit.txt").replaceWithText (fit.joinIntoString ("\n") + "\n");
        return ok;
    }

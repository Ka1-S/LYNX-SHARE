    // Round 191v: the Envelope / instrument tab as FL 2026's (FL's page on every Sampler and on LYNX Synth).
    // LYNX --env191vshot <prefix> <sample.wav> [--shot-scale 1.5 --shot-suffix @150]: the tab of a Sampler with a sample
    // and of a LYNX Synth channel, every target (Panning, Volume, Mod X, Mod Y, Pitch), offscreen; writes
    // <prefix>-<sampler|synth>-<target>.png and <prefix>-checks.txt.
    // Included in the app class of Main.cpp (savePng).
    void runEnv191vShot (const juce::String& prefix, const juce::String& samplePath)
    {
        using namespace lynx;
        juce::StringArray checks;
        bool ok = true;
        AudioEngine engine (false);
        windowplaces::fromVar ({});
        auto song = Song::makeDefault();
        song.channels.clear();
        ChannelDef sampler;
        sampler.name = "Sample";
        sampler.instrument = InstrumentKind::sampler;
        sampler.samplePath = samplePath.toStdString();
        song.channels.push_back (sampler);
        ChannelDef synth;
        synth.name = "Synth";
        synth.instrument = InstrumentKind::synth;
        song.channels.push_back (synth);
        engine.setSong (song);
        engine.dispatchPendingMessages();
        static const char* const names[] { "pan", "vol", "modx", "mody", "pitch" };
        for (int c = 0; c < 2; ++c)
        {
            auto frame = makeChannelFrame (engine, c, 1);
            const auto shown = frame != nullptr && showChannelWindowTab (*frame, 1);
            checks.add ((shown ? "ok " : "FAIL ") + juce::String (c == 0 ? "sampler" : "synth") + " envelope tab");
            ok = ok && shown;
            if (! shown)
                continue;
            for (int t = 0; t < flvoice::targetCount; ++t)
            {
                showFlVoiceTarget (*frame, t);
                savePng (shot::snapshot (*frame), shot::fileName (prefix + "-" + (c == 0 ? "sampler" : "synth") + "-" + names[t] + ".png"));
            }
        }
        checks.add (juce::String ("result=") + (ok ? "OK" : "FAIL"));
        juce::File (shot::fileName (prefix + "-checks.txt")).replaceWithText (checks.joinIntoString ("\n") + "\n");
        quit();
    }

    // Round 191v self-test item (round191v): FL's page on a LYNX Sampler and on LYNX Synth edits what the engine plays,
    // the graphs' drags move FL's knobs, the project file keeps it all (and nothing new for a channel never edited
    // there), a project's FL Sampler keeps FL's own levels, and the Sampler's window keeps one size on its three tabs.
    juce::String round191vCheck (juce::String& log)
    {
        using namespace lynx;
        bool ok = true;
        auto check = [&] (const juce::String& name, bool pass, const juce::String& detail = {}) {
            log << (pass ? "  ok " : "  FAIL ") << name << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            ok = ok && pass;
        };
        AudioEngine engine (false);
        windowplaces::fromVar ({});
        auto song = Song::makeDefault();
        song.channels.clear();
        ChannelDef sampler;
        sampler.name = "Sample";
        sampler.instrument = InstrumentKind::sampler;
        song.channels.push_back (sampler);
        ChannelDef synth;
        synth.name = "Synth";
        synth.instrument = InstrumentKind::synth;
        song.channels.push_back (synth);
        ChannelDef flSampler = sampler; // a Sampler from an FL project (FL's voice, FL's levels)
        flSampler.name = "FL";
        flSampler.sampler.flChannel = flChannelFromVoice (flvoice::read ({}), true);
        song.channels.push_back (flSampler);
        engine.setSong (song);
        engine.dispatchPendingMessages();
        const auto& ch = [&engine] (int c) -> const ChannelDef& { return engine.getSong().channels[(std::size_t) c]; };

        // the Sampler: FL's page over LYNX's own values; the first drag gives it FL's voice at LYNX's levels
        {
            auto frame = makeChannelFrame (engine, 0, 1);
            check ("sampler: the window shows the Envelope / instrument tab", frame != nullptr && showChannelWindowTab (*frame, 1));
            if (frame != nullptr)
            {
                std::vector<juce::Rectangle<int>> sizes;
                for (int tab = 0; tab < 3; ++tab)
                {
                    showChannelWindowTab (*frame, tab);
                    sizes.push_back (frame->getLocalBounds());
                }
                check ("sampler: one window size on Sample, Envelope / instrument and Misc",
                       sizes[0] == sizes[1] && sizes[1] == sizes[2], sizes[0].toString() + " / " + sizes[1].toString() + " / " + sizes[2].toString());
                showChannelWindowTab (*frame, 1);
                check ("sampler: no FL voice before an edit", ch (0).sampler.flChannel.empty());
                showFlVoiceTarget (*frame, flvoice::volume);
                const auto hint = flVoiceDragGraph (*frame, 1, false, 10.0f);
                engine.dispatchPendingMessages();
                check ("sampler: a drag over the attack shows its time as FL does (share of the knob)", hint.has_value() && *hint == "Attack time: 35%", hint.value_or ("none"));
                const auto& s = ch (0).sampler;
                check ("sampler: the drag gave it FL's voice at LYNX's levels", flsamplervoice::has (s) && s.flVoiceLynxLevels);
                if (flsamplervoice::has (s))
                {
                    const auto v = flsamplervoice::read (s);
                    const auto& vol = v.articulators[flvoice::volume];
                    check ("sampler: the drag turned Use envelope on and moved the attack by 4 % of its knob",
                           vol.envelope && std::abs (vol.attack - (20000 + 2617)) <= 2, juce::String (vol.attack));
                }
                check ("sampler: LYNX's own envelope untouched", s.attack == 0.0f && s.release == 0.0f && s.sustain == 1.0f);
                showFlVoiceTarget (*frame, flvoice::cutoff);
                const auto tensionHint = flVoiceDragGraph (*frame, 3, true, 20.0f);
                engine.dispatchPendingMessages();
                check ("sampler: a right-button drag over the decay sets its tension", tensionHint.has_value() && tensionHint->startsWith ("Decay tension"),
                       tensionHint.value_or ("none"));
                const auto modX = flsamplervoice::read (ch (0).sampler).articulators[flvoice::cutoff];
                check ("sampler: Mod X's envelope on with its decay tension", modX.envelope && modX.decayTension > 0, juce::String (modX.decayTension));
            }
        }
        // LYNX Synth: FL's plugin page, the voice layer off until an edit
        {
            check ("synth: no FL voice before an edit", ! ch (1).synth.flVoiceOn);
            auto frame = makeChannelFrame (engine, 1, 1);
            check ("synth: the window shows the Envelope / instrument tab", frame != nullptr && showChannelWindowTab (*frame, 1));
            if (frame != nullptr)
            {
                showFlVoiceTarget (*frame, flvoice::volume);
                const auto dragged = flVoiceDragGraph (*frame, -1, false, 20.0f);
                engine.dispatchPendingMessages();
                check ("synth: the page is FL's", dragged.has_value());
                const auto& s = ch (1).synth;
                const auto v = flsamplervoice::fromValues (s.flVoice.data());
                check ("synth: a drag over the LFO graph sets the volume LFO's amount", s.flVoiceOn && v.articulators[flvoice::volume].lfoAmount == 20,
                       juce::String (v.articulators[flvoice::volume].lfoAmount));
                check ("synth: the 90 values carry PPQ 96", s.flVoice[88] == 96);
            }
        }
        // a project's FL Sampler keeps FL's levels after an edit on its page
        {
            auto frame = makeChannelFrame (engine, 2, 1);
            if (frame != nullptr && showChannelWindowTab (*frame, 1))
            {
                showFlVoiceTarget (*frame, flvoice::volume);
                flVoiceDragGraph (*frame, 3, false, 5.0f);
                engine.dispatchPendingMessages();
            }
            check ("FL sampler: edited on its page, FL's levels and pan law kept",
                   ! ch (2).sampler.flVoiceLynxLevels && ch (2).sampler.flChannel.size() == 90 && ch (2).sampler.flChannel[89] == 2
                       && flsamplervoice::read (ch (2).sampler).articulators[flvoice::volume].envelope);
        }
        // the project file
        {
            juce::String error;
            const auto text = ProjectFile::toJson (engine.getSong(), false);
            const auto back = ProjectFile::fromJson (text, error);
            check ("file: reads back", back.has_value(), error);
            if (back && back->channels.size() == 3)
            {
                check ("file: the Sampler's FL voice and its LYNX levels", back->channels[0].sampler.flChannel == ch (0).sampler.flChannel
                                                                              && back->channels[0].sampler.flVoiceLynxLevels);
                check ("file: the Synth's FL voice", back->channels[1].synth.flVoiceOn && back->channels[1].synth.flVoice == ch (1).synth.flVoice);
                check ("file: the FL Sampler's levels", ! back->channels[2].sampler.flVoiceLynxLevels);
            }
            Song plain = Song::makeDefault();
            plain.channels = { sampler, synth };
            const auto plainText = ProjectFile::toJson (plain, false);
            check ("file: nothing new for channels never edited there", ! plainText.contains ("flVoice") && ! plainText.contains ("flChannel"));
        }
        return ok ? "OK" : "FAIL";
    }

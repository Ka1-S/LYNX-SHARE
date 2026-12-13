    // Round 190tx (issue #362, QUEUE 0.1.34 item 9): LMMS projects (.mmp, .mmpz; core/LmmsImport.h) through the app's own
    // open path. A hand-made project (TripleOscillator, AudioFileProcessor on a WAV beside it, Kicker, a Beat/Bassline,
    // a sample track, an automation clip, two mixer channels with a send, an instrument LYNX lacks) is written as .mmp and
    // as .mmpz, opened by AudioEngine::importFlpFile (the File › Open / drag-and-drop / Browser pipeline), checked, rendered
    // offline (it must sound); the File › Open / drop filter and the Browser's details take both extensions. No window is
    // opened and no message is pumped (safe on every platform). Included in the app class of Main.cpp;
    // --round190txtest <report> and --selftest "round190tx".
    juce::String round190txCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190tx-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
        folder.createDirectory();
        // a 0.3 s 220 Hz tone beside the project (the AudioFileProcessor's and the sample track's file)
        {
            const auto wav = folder.getChildFile ("tone.wav");
            juce::WavAudioFormat format;
            std::unique_ptr<juce::OutputStream> stream (wav.createOutputStream());
            if (stream != nullptr)
                if (std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.get(), 44100.0, 1, 16, {}, 0)); writer != nullptr)
                {
                    stream.release();
                    juce::AudioBuffer<float> b (1, 13230);
                    for (int i = 0; i < b.getNumSamples(); ++i)
                        b.setSample (0, i, 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 220.0 * i / 44100.0));
                    writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                }
        }
        const juce::String env = R"(<eldata fres="0.5" ftype="0" fcut="14000" fwet="0"><elvol pdel="0" att="0" hold="0.5" dec="0.5" sustain="0.5" rel="0.1" amt="0"/><elcut amt="0"/><elres amt="0"/></eldata>)";
        const auto track = [&env] (const juce::String& name, const juce::String& inst, const juce::String& attrs, const juce::String& clips, const juce::String& extra = {}) {
            return "<track type=\"0\" name=\"" + name + "\" muted=\"0\"><instrumenttrack " + attrs + " pitch=\"0\" basenote=\"57\" usemasterpitch=\"1\">" + inst + env
                   + "<fxchain enabled=\"0\" numofeffects=\"0\"/>" + extra + "</instrumenttrack>" + clips + "</track>";
        };
        const juce::String afp = R"(<instrument name="audiofileprocessor"><audiofileprocessor src="tone.wav" sframe="0" eframe="1" looped="0" amp="100" reversed="0"/></instrument>)";
        const auto text = juce::String (R"(<?xml version="1.0"?>
<!DOCTYPE lmms-project>
<lmms-project version="1.0" creator="LMMS" creatorversion="1.2.2" type="song"><head bpm="125" mastervol="100" masterpitch="0" timesig_numerator="4" timesig_denominator="4"/><song><trackcontainer type="song">)")
                          + track ("Lead", R"(<instrument name="tripleoscillator"><tripleoscillator vol0="60" wavetype0="2" vol1="0" vol2="0"/></instrument>)", R"(pan="0" fxch="1")",
                                   R"(<pattern pos="0" len="192"><note pos="0" len="96" key="57" vol="100" pan="0"/></pattern>)", R"(<vol value="100" id="5001"/>)")
                          + track ("Tone", afp, R"(vol="80" pan="0" fxch="2")", R"(<pattern pos="0" len="192"><note pos="96" len="48" key="57" vol="100" pan="0"/></pattern>)")
                          + track ("Kick", R"(<instrument name="kicker"><kicker startfreq="150" endfreq="40" decay="300" startnote="0" endnote="0"/></instrument>)", R"(vol="100" pan="0" fxch="0")",
                                   R"(<pattern pos="0" len="192"><note pos="0" len="48" key="57" vol="100" pan="0"/></pattern>)")
                          + track ("Acid", R"(<instrument name="lb302"><lb302/></instrument>)", R"(vol="100" pan="0" fxch="0")", {})
                          + R"(<track type="1" name="Beat" muted="0"><bbtrack><trackcontainer type="bbtrackcontainer">)"
                          + track ("Hit", afp, R"(vol="100" pan="0" fxch="0")", R"(<pattern pos="0" len="192" steps="16"><note pos="0" len="-192" key="57" vol="100" pan="0"/><note pos="96" len="-192" key="57" vol="100" pan="0"/></pattern>)")
                          + R"(</trackcontainer></bbtrack><bbtco pos="192" len="384" muted="0"/></track>)"
                          + R"(<track type="2" name="Audio" muted="0"><sampletrack vol="100" pan="0"/><sampletco pos="384" len="96" muted="0" src="tone.wav"/></track>)"
                          + R"(<track type="5" name="Automation" muted="0"><automationtrack/><automationpattern pos="0" len="192" name="Lead volume" prog="1"><time pos="0" value="100"/><time pos="192" value="20"/><object id="5001"/></automationpattern></track>)"
                          + R"(</trackcontainer><fxmixer><fxchannel num="0" name="Master" volume="1"/><fxchannel num="1" name="Lead" volume="0.8"><send channel="0" amount="1"/><send channel="2" amount="0.5"/></fxchannel>)"
                          + R"(<fxchannel num="2" name="Bus" volume="1"><send channel="0" amount="1"/></fxchannel></fxmixer><controllers/></song></lmms-project>)" + "\n";
        const auto mmp = folder.getChildFile ("Round 190tx.mmp");
        const auto mmpzFile = folder.getChildFile ("Round 190tx.mmpz");
        mmp.replaceWithText (text, false, false, "\n");
        {
            const auto utf8 = text.toStdString();
            std::vector<std::uint8_t> z;
            const auto n = (std::uint32_t) utf8.size();
            z = { (std::uint8_t) (n >> 24), (std::uint8_t) (n >> 16), (std::uint8_t) (n >> 8), (std::uint8_t) n };
            const auto packed = zlibStored (std::vector<std::uint8_t> (utf8.begin(), utf8.end()));
            z.insert (z.end(), packed.begin(), packed.end());
            mmpzFile.replaceWithData (z.data(), z.size());
        }
        check ("the open / drop filter takes .mmp and .mmpz", MainComponent::isProjectFile (mmp) && MainComponent::isProjectFile (mmpzFile)
                                                               && ! MainComponent::isProjectFile (folder.getChildFile ("x.mmpx")));
        {
            juce::MemoryBlock data;
            mmpzFile.loadFileAsData (data);
            check ("the Browser's details: the LMMS that saved it", lmmsCreatorVersion ((const std::uint8_t*) data.getData(), data.getSize()) == "1.2.2");
        }

        int channels = -1, patterns = -1, clips = -1;
        for (const auto& file : { mmp, mmpzFile })
        {
            AudioEngine offline (false);
            juce::String error;
            const auto ok = offline.importFlpFile (file, error);
            check ("opens " + file.getFileName() + " through the import", ok, error);
            if (! ok)
                continue;
            const auto& s = offline.getSong();
            const auto& rep = offline.getImportReport();
            if (file == mmp)
            {
                channels = (int) s.channels.size(), patterns = (int) s.patterns.size(), clips = (int) s.playlist.size();
                check ("tempo 125, 4/4", std::abs (s.bpm - 125.0) < 1.0e-9 && s.beatsPerBar == 4);
                const auto kindOf = [&s] (const std::string& name) {
                    for (const auto& c : s.channels)
                        if (c.name.rfind (name, 0) == 0)
                            return c.instrument;
                    return InstrumentKind::controller;
                };
                check ("TripleOscillator -> 3x Osc, AudioFileProcessor -> Sampler, Kicker -> Kick, LB302 -> an empty Sampler",
                       kindOf ("Lead") == InstrumentKind::threeosc && kindOf ("Tone") == InstrumentKind::sampler && kindOf ("Kick") == InstrumentKind::kick
                           && kindOf ("Acid") == InstrumentKind::sampler);
                bool toneFound = false;
                for (const auto& c : s.channels)
                    if (c.name == "Tone")
                        toneFound = juce::File (juce::String::fromUTF8 (c.samplePath.c_str())) == folder.getChildFile ("tone.wav");
                check ("the AudioFileProcessor's sample is found beside the project", toneFound);
                check ("rows: the Song Editor's 7 tracks", s.playlistTracks.size() == 7, juce::String ((int) s.playlistTracks.size()));
                int beatClips = 0, audioClips = 0, autoClips = 0;
                for (const auto& c : s.playlist)
                {
                    beatClips += c.kind == ClipKind::pattern && c.track == 4;
                    audioClips += c.kind == ClipKind::audio;
                    autoClips += c.kind == ClipKind::automation;
                }
                check ("the Beat/Bassline repeats over its 2-bar clip; one audio clip; one automation clip", beatClips == 2 && audioClips == 1 && autoClips == 1,
                       juce::String (beatClips) + " / " + juce::String (audioClips) + " / " + juce::String (autoClips));
                check ("mixer: Lead sends 50 % to Bus and plays to the Master",
                       s.mixer.size() == 3 && s.mixer[1].name == "Lead" && s.mixer[1].toMaster && s.mixer[1].sends.size() == 1 && s.mixer[1].sends[0].target == 2);
                check ("the volume automation drives the channel's Levels adjustment",
                       s.automations.size() == 1 && s.automations[0].target.kind == AutomationTargetKind::channelAdjust && s.automations[0].points.size() == 65);
                check ("the import report: converted instruments, LB302 named",
                       rep.converted.count ("LMMS TripleOscillator (as 3x Osc)") && rep.converted.count ("LMMS AudioFileProcessor (as the Sampler)")
                           && std::any_of (rep.notReproduced.begin(), rep.notReproduced.end(), [] (const auto& e) { return e.first.find ("LB302") != std::string::npos; })
                           && rep.missingSamples == 0);
                const auto peak = offline.renderOffline (2.0, 44100.0);
                check ("the project sounds (offline render)", std::isfinite (peak) && peak > 0.01f, juce::String (peak, 4));
            }
            else
                check (".mmpz opens to the same song", (int) s.channels.size() == channels && (int) s.patterns.size() == patterns && (int) s.playlist.size() == clips);
        }
        folder.deleteRecursively();
        return result;
    }

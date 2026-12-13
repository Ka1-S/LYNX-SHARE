    // Round 190xe (0.1.35, Live set interop): an effect an .als import translated keeps the Live device it came from
    // through a .lynx save (EffectSlot::liveOrigin, "liveOrigin" in the project), and the .als export writes that device
    // back; a Live preset's samples are looked up from its own library (livePresetImportOptions). Included in the app class
    // of Main.cpp; --selftest "als190xe". No window, no modal.
    juce::String als190xeCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto v = [] (const std::string& tag, const std::string& value) { return "<" + tag + " Value=\"" + value + "\" />"; };
        const auto mixer = [&v] (int id) {
            return "<Mixer><Volume><Manual Value=\"1\" /><AutomationTarget Id=\"" + std::to_string (id) + "\" /></Volume><Pan><Manual Value=\"0\" /><AutomationTarget Id=\""
                   + std::to_string (id + 1) + "\" /></Pan><Speaker><Manual Value=\"true\" /></Speaker><Sends /></Mixer>";
        };
        std::string set = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"selftest\">\n<LiveSet><Tracks>";
        set += "<MidiTrack Id=\"10\"><Name>" + v ("EffectiveName", "Keys") + v ("UserName", "Keys") + "</Name>" + v ("TrackGroupId", "-1") + "<DeviceChain>" + mixer (100)
               + "<AudioOutputRouting>" + v ("Target", "AudioOut/Main") + "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events>"
               + "<MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0") + v ("CurrentEnd", "4") + "<Loop>" + v ("LoopStart", "0") + v ("LoopEnd", "4")
               + v ("StartRelative", "0") + v ("LoopOn", "false") + v ("OutMarker", "4") + "</Loop><Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>"
               + "<MidiNoteEvent Time=\"0\" Duration=\"1\" Velocity=\"100\" OffVelocity=\"64\" IsEnabled=\"true\" /></Notes>" + v ("MidiKey", "60")
               + "</KeyTrack></KeyTracks></Notes></MidiClip></Events></ArrangerAutomation></ClipTimeable></MainSequencer><DeviceChain><Devices>"
               + "<StereoGain Id=\"3\"><On><Manual Value=\"true\" /></On>" + v ("UserName", "") + "<Gain><Manual Value=\"0.5012\" /><AutomationTarget Id=\"700\" /></Gain>"
               + "<StereoWidth><Manual Value=\"1\" /></StereoWidth><Balance><Manual Value=\"0\" /></Balance><Mute><Manual Value=\"false\" /></Mute>" + v ("LegacyMode", "false")
               + "</StereoGain></Devices></DeviceChain></DeviceChain></MidiTrack></Tracks><MainTrack><DeviceChain>" + mixer (900)
               + "</DeviceChain></MainTrack><Scenes /></LiveSet>\n</Ableton>\n";
        const auto song = importAls (std::vector<std::uint8_t> (set.begin(), set.end()));
        check ("a Live set with a Utility imports", song.has_value());
        if (! song)
            return result;
        const EffectSlot* slot = nullptr;
        for (const auto& m : song->mixer)
            for (const auto& fx : m.effects)
                if (! fx.liveOrigin.empty())
                    slot = &fx;
        check ("the translated Utility keeps its Live device", slot != nullptr && slot->liveOrigin.xml().find ("<StereoGain") != std::string::npos);
        juce::String error;
        const auto back = ProjectFile::fromJson (ProjectFile::toJson (*song), error);
        check ("a .lynx save keeps it", back.has_value(), error);
        if (! back || slot == nullptr)
            return result;
        const EffectSlot* again = nullptr;
        for (const auto& m : back->mixer)
            for (const auto& fx : m.effects)
                if (! fx.liveOrigin.empty())
                    again = &fx;
        check ("the origin comes back byte for byte", again != nullptr && again->liveOrigin == slot->liveOrigin);
        const auto out = exportAls (*back);
        check ("the .als export writes Live's Utility back", out.liveDevicesWritten == 1 && out.xml.find ("<StereoGain") != std::string::npos,
               juce::String (out.liveDevicesWritten));
        // a Live preset's library: the ancestor folder that holds "Ableton Folder Info"
        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-als190xe-selftest");
        root.deleteRecursively();
        root.getChildFile ("My Pack/Ableton Folder Info").createDirectory();
        const auto preset = root.getChildFile ("My Pack/Presets/Instruments/Simpler/Thing.adv");
        preset.getParentDirectory().createDirectory();
        const auto options = livePresetImportOptions (preset);
        check ("a preset's samples are looked up in its own library first",
               ! options.libraryRoots.empty() && juce::File (juce::String::fromUTF8 (options.libraryRoots.front().c_str())) == root.getChildFile ("My Pack"));
        root.deleteRecursively();
        // a translated instrument's Live device through a .lynx save too (ChannelDef::liveOrigin: Operator / Meld)
        {
            Song withOrigin = *song;
            ChannelDef c;
            c.name = "FM";
            c.instrument = InstrumentKind::tetra;
            c.liveOrigin.device = std::make_shared<const std::string> ("<Operator Id=\"0\" />");
            c.liveOrigin.fingerprint = liveOriginFingerprint (c);
            withOrigin.channels.push_back (c);
            juce::String e2;
            const auto saved = ProjectFile::fromJson (ProjectFile::toJson (withOrigin), e2);
            check ("an instrument's Live device comes back from a .lynx save",
                   saved.has_value() && ! saved->channels.empty() && saved->channels.back().liveOrigin == c.liveOrigin, e2);
        }
        // the samples read after an open (Live's Sample Reference.als): only files no Playlist clip plays, and only many
        {
            Song big;
            for (int i = 0; i < 300; ++i)
            {
                ChannelDef c;
                c.instrument = InstrumentKind::audioClip;
                c.samplePath = "/samples/s" + std::to_string (i) + ".wav";
                big.channels.push_back (c);
            }
            check ("300 Session-only samples are read after the open", AudioEngine::lazySamplesOf (big).size() == 300,
                   juce::String ((int) AudioEngine::lazySamplesOf (big).size()));
            Clip clip;
            clip.kind = ClipKind::audio;
            clip.channel = 0;
            clip.length = 960;
            big.playlist.push_back (clip);
            check ("a file a Playlist clip plays is read with the open", AudioEngine::lazySamplesOf (big).size() == 299);
            big.channels.resize (100);
            check ("a hundred are all read with the open", AudioEngine::lazySamplesOf (big).empty());
        }
        return result;
    }

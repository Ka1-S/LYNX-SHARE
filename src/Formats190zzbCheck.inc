    // Round 190zz-b (0.1.35 B11 formats). Included in the app class (--selftest "formats190zzb"; --formats190zzbshot <dir>):
    // 1. G-audioExport e3c13c: the Export window's MID box (FL 2026's render form: MID between FLAC and M4A, File › Export ›
    //    MIDI file opens it so): the MID button writes the notes alone as a .mid (File › Export › MIDI file's writer), the
    //    audio settings greyed, "Disk space: 0 B"; the MID tick beside an audio format = a .mid as well (ui/ExportDialog
    //    exportMidiCheck). Nothing is written to the settings; the .mid goes to a scratch folder that is removed.
    // 2. G-lynxDowngrade 8b3e08: a copy for 0.1.29 (0.1.28's format, stamped 0.1.29); 9c4643: a frozen Tetra channel keeps
    //    its frozen audio in the copy for 0.1.27 (named apart), an unfrozen one gets the "freeze them" line as well.
    juce::String formats190zzbCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        if (shots.isNotEmpty())
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), shots.isNotEmpty() || ui::showingForShots());
        // --- 1. the MID box ------------------------------------------------------------------------------------------------
        {
            AudioEngine engine (false);
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            if (! song.patterns.empty())
            {
                for (int k = 0; k < 8; ++k)
                {
                    Note n;
                    n.start = k * (ppq / 2);
                    n.length = ppq / 4;
                    n.key = 60 + (k % 4) * 3;
                    n.channel = 0;
                    song.patterns[0].notes.push_back (n);
                }
                Clip clip;
                clip.pattern = 0;
                clip.start = 0;
                clip.length = 4 * ppq;
                song.playlist.push_back (clip);
            }
            engine.setSong (song);
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-formats190zzb-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
            const auto r = exportMidiCheck (engine, folder, shots.isNotEmpty() ? juce::File (shots).getChildFile ("formats190zzb").getFullPathName() : juce::String());
            check ("export window MID box (" + r + ")", r == "OK");
            folder.deleteRecursively();
        }
        // --- 2. older releases -----------------------------------------------------------------------------------------------
        {
            auto song = Song::makeDefault();
            ChannelDef frozen, live;
            frozen.name = "Lead (frozen)";
            frozen.instrument = InstrumentKind::tetra;
            StandIn stem;
            stem.path = "/tmp/lead-frozen.wav";
            stem.lengthTicks = 4 * ppq;
            frozen.freeze.stems.push_back (stem);
            frozen.freeze.source = "x";
            live.name = "Pad";
            live.instrument = InstrumentKind::tetra;
            song.channels.push_back (frozen);
            song.channels.push_back (live);
            if (shots.isNotEmpty()) // (the project the before / after pictures of the Save a copy window are made from: --tempomarkershot)
            {
                juce::String error;
                ProjectFile::save (song, juce::File (shots).getChildFile ("formats190zzb-frozen-tetra.lynx"), error);
            }
            const auto for127 = olderlynx::forRelease (song, "0.1.27");
            const auto lineWith = [] (const olderlynx::Copy& c, const char* begin) -> juce::String {
                for (const auto& l : c.lost)
                    if (juce::String (l.text).startsWith (begin))
                        return l.detail.isEmpty() ? juce::String ("-") : l.detail;
                return {};
            };
            const auto silentLine = lineWith (for127, "Tetra is not in this release");
            const auto frozenLine = lineWith (for127, "Frozen channels of an instrument this release lacks");
            const auto hintLine = lineWith (for127, "To keep their sound in this release, freeze these channels");
            check ("0.1.27: the unfrozen Tetra is named silent", silentLine.contains ("Pad") && ! silentLine.contains ("Lead"), silentLine);
            check ("0.1.27: the frozen Tetra plays its frozen audio", frozenLine.contains ("Lead") && ! frozenLine.contains ("Pad"), frozenLine);
            check ("0.1.27: the freeze hint names the silent one", hintLine.contains ("Pad") && ! hintLine.contains ("Lead"), hintLine);
            const auto root = juce::JSON::parse (for127.json);
            bool keptFreeze = false;
            if (auto* channels = root["channels"].getArray())
                for (const auto& c : *channels)
                    keptFreeze = keptFreeze || (c["name"].toString() == "Lead (frozen)" && c["freeze"].isObject() && c["instrument"].toString() == "sampler");
            check ("0.1.27: the frozen channel keeps its freeze", keptFreeze);
            // 0.1.29 = 0.1.28's format, stamped 0.1.29
            const auto for129 = olderlynx::forRelease (song, "0.1.29"), for128 = olderlynx::forRelease (song, "0.1.28");
            const auto r129 = juce::JSON::parse (for129.json), r128 = juce::JSON::parse (for128.json);
            check ("0.1.29 is offered", olderlynx::releases().contains ("0.1.29"));
            check ("0.1.29 copy stamped 0.1.29", for129.ok && r129["savedBy"].toString() == "0.1.29", r129["savedBy"].toString());
            auto same = r129.clone();
            if (auto* o = same.getDynamicObject())
                o->setProperty ("savedBy", r128["savedBy"]);
            check ("0.1.29 copy = 0.1.28 copy", juce::JSON::toString (same, true) == for128.json && for129.lost.size() == for128.lost.size());
        }
        return result;
    }

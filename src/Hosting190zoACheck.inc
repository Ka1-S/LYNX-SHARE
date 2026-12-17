    // Round 190zo-A (audit 190zl finding 2): a Remote API edit of a project whose hosted plugins keep big saved states (sonible
    // smartEQ4: 3.4 MB of base64 each) must not copy, serialise and decode all of them again on every edit, and must answer
    // and fence exactly as before: no-op = no step, the device-state hash = SHA-256 of the channels + mixer JSON, a new state
    // still checked. The plugins are not installed (no plugin code: the slots keep their states), so this measures LYNX's own
    // work. Included in the app class of Main.cpp; LYNX --hosting190zoAtest <report>.
    juce::String hosting190zoACheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto expect = [&] (bool ok, const juce::String& what) {
            log << (ok ? "ok   " : "FAIL ") << what << "\n";
            if (! ok)
                result = "FAILED";
        };
        AudioEngine engine (false);
        auto song = Song::makeDefault();
        // 8 hosted slots on insert 1 and a hosted channel, each with 3.4 MB of state (valid), all different
        for (int k = 0; k < 9; ++k)
        {
            juce::MemoryBlock bytes (2550000, true); // (3.4 MB as LYNX saves a plugin's state: JUCE's "size.base64")
            static_cast<char*> (bytes.getData())[0] = (char) (1 + k);
            const auto state = bytes.toBase64Encoding().toStdString();
            PluginRef ref;
            ref.id = "VST3-NotInstalled190zoA-" + std::to_string (k);
            ref.name = "Not installed " + std::to_string (k);
            ref.state = std::move (state);
            if (k < 8)
            {
                EffectSlot slot;
                slot.kind = EffectKind::plugin;
                slot.plugin = ref;
                song.mixer[1].effects.push_back (slot);
            }
            else if (! song.channels.empty())
            {
                song.channels.edit()[0].instrument = InstrumentKind::plugin;
                song.channels.edit()[0].plugin = ref;
            }
        }
        // one state JSON must escape (not base64: kept as it is, written escaped; the hash takes the whole text for it)
        song.mixer[1].effects[7].plugin.state = std::string ("not \"base64\" \\ \x01 text");
        engine.setSong (song);
        const auto ms = [] (const std::function<void()>& f) {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            f();
            return juce::Time::getMillisecondCounterHiRes() - t0;
        };

        // the hash: what a client got before (the channels + mixer as exact JSON, SHA-256)
        Song devices;
        devices.channels = engine.getSong().channels;
        devices.mixer = engine.getSong().mixer;
        const auto json = ProjectFile::toJsonExact (devices).toStdString();
        const juce::String expected (sha256Hex (reinterpret_cast<const std::uint8_t*> (json.data()), json.size()));
        juce::String hash;
        const auto hashMs = ms ([&] { hash = engine.remoteDeviceStateHash(); });
        expect (hash == expected, "device-state hash unchanged (" + juce::String (hashMs, 1) + " ms)");

        const auto undoBefore = engine.canUndo();
        bool changed = true;
        const auto noopMs = ms ([&] { changed = engine.editSongRemoteTransaction ([] (Song&) {}); });
        expect (! changed && engine.canUndo() == undoBefore, "a no-op edit is no step (" + juce::String (noopMs, 1) + " ms)");

        const auto tempoMs = ms ([&] { changed = engine.editSongRemoteTransaction ([] (Song& s) { s.bpm = 133.0; }); });
        expect (changed && engine.getSong().bpm == 133.0 && engine.canUndo(), "a tempo edit is one step (" + juce::String (tempoMs, 1) + " ms)");
        expect (engine.getSong().mixer[1].effects.size() == 8 && engine.getSong().mixer[1].effects[3].plugin.state.size() > 3000000
                    && engine.getSong().mixer[1].effects[3].plugin.state.str() == song.mixer[1].effects[3].plugin.state.str(),
                "the states are kept as they were");

        const auto small = juce::MemoryBlock ("ABC", 3).toBase64Encoding().toStdString();
        const auto stateMs = ms ([&] { changed = engine.editSongRemoteTransaction ([&small] (Song& s) { s.mixer[1].effects[2].plugin.state = small; }); });
        expect (changed && engine.getSong().mixer[1].effects[2].plugin.state.str() == small, "a state-only edit is a step (" + juce::String (stateMs, 1) + " ms)");

        bool refused = false;
        try
        {
            engine.editSongRemoteTransaction ([] (Song& s) { s.mixer[1].effects[1].plugin.state = "@@not base64@@"; });
        }
        catch (const RemoteError& e)
        {
            refused = e.code == "invalid";
        }
        expect (refused && engine.getSong().mixer[1].effects[1].plugin.state.size() > 3000000, "a new state that is not base64 is refused");

        engine.undo();
        expect (engine.getSong().mixer[1].effects[2].plugin.state.size() > 3000000, "undo brings the state back");
        log << "times_ms hash=" << juce::String (hashMs, 1) << " noop=" << juce::String (noopMs, 1) << " tempo=" << juce::String (tempoMs, 1)
            << " state=" << juce::String (stateMs, 1) << "\n";
        return result;
    }

    void runHosting190zoATest (const juce::String& reportPath)
    {
        juce::String log, result;
        try
        {
            result = hosting190zoACheck (log);
        }
        catch (const std::exception& e)
        {
            log << "FAIL threw: " << e.what() << "\n";
            result = "FAILED";
        }
        juce::File (reportPath).replaceWithText (log + "result=" + result + "\n");
        setApplicationReturnValue (result == "OK" ? 0 : 1);
        quit();
    }

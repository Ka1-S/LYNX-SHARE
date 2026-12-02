    // Round 190ub (issue #371, esiowry; FL 2026 live check docs/analise/REA_rodada190ub.md): an armed insert records the audio
    // routed into it at its "Record" position with no input device; each take equals the export of its insert over the same
    // range and lands to the sample; with a device input the insert's sum (FL), "External input only" the input alone.
    // Through the live engine on a stand-in device (src/engine/InsertRecord190ubTest.cpp); no window is opened.
    // Included in the app class of Main.cpp; --round190ubtest <report> and --selftest "round190ub".
    juce::String round190ubCheck (juce::String& log)
    {
        const auto result = lynx::AudioEngine::insertRecord190ubSelfTest ([&log] (const juce::String& line) { log << line << "\n"; });
        return result.startsWith ("OK") ? juce::String ("OK") : result;
    }

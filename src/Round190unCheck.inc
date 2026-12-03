    // Round 190un (issue #381, chlantutztetr): changing the tempo with a long warped clip froze LYNX (each tempo step
    // rendered the clip's whole stretch on the message thread). The stretch now renders off it (core/StretchDefer.h) and
    // the clip plays its old stretch at the new tempo meanwhile: src/engine/TempoStretch190unTest.cpp.
    // Included in the app class of Main.cpp; --round190untest <report> [seconds] and --selftest "round190un". No window.
    juce::String round190unCheck (juce::String& log, double seconds = 233.0)
    {
        const auto result = lynx::AudioEngine::tempoStretch190unSelfTest ([&log] (const juce::String& line) { log << line << "\n"; }, seconds);
        return result.startsWith ("OK") ? juce::String ("OK") : result;
    }

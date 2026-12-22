    // Round 191y (0.1.35): a hosted plugin's channel window with FL 2026's three tabs. Included in the app class of
    // Main.cpp; --round191ytest <report> [<shots folder>] and --selftest "round191y".
    //  1. PluginWindows::tabsCheck: a stand-in channel plugin's window has "Plugin editor", "Plugin options" and
    //     "Miscellaneous functions" in FL's order with FL's icon meanings, each tab shows its page at its own size, the third
    //     is the channel's Misc page (made when first shown); a mixer slot's plugin keeps FL's two tabs.
    //  2. The "Plugin options" icon is one of LYNX's own (a plug and a gear, not the plug alone, not the wrench).
    juce::String round191yCheck (juce::String& log, const juce::File& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        {
            const auto& options = icons::get (Icon::pluginOptions);
            const auto& plug = icons::get (Icon::pluginPicker);
            const auto& wrench = icons::get (Icon::wrench);
            const auto bounds = options.stroke.getBounds().getUnion (options.fill.getBounds());
            check ("the Plugin options icon draws inside the icon grid", ! options.stroke.isEmpty() && ! options.fill.isEmpty()
                                                                           && juce::Rectangle<float> (1.0f, 1.0f, 22.0f, 22.0f).contains (bounds),
                   bounds.toString());
            check ("it is neither the plug nor the wrench", options.stroke.toString() != plug.stroke.toString() && options.stroke.toString() != wrench.stroke.toString());
        }
       #if JUCE_MAC
        log << "     (tabs: skipped on macOS)\n";
       #else
        juce::String tabsLog;
        const auto r = PluginWindows::tabsCheck (tabsLog, shots);
        log << tabsLog;
        check ("a channel plugin's window has FL's three tabs; a mixer slot's has two", r == "OK", r);
       #endif
        return result;
    }

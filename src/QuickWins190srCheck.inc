    // Round 190sr, the coordinator's quick wins for 0.1.33 (one commit each): #318 (About's version can be selected), and
    // the ones after it. Included in the app class of Main.cpp; --quickwins190srtest <report> and --selftest "quickwins190sr".
    juce::String quickWins190srCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        const auto findId = [] (juce::Component& root, const juce::String& id) -> juce::Component* {
            std::function<juce::Component* (juce::Component&)> find = [&] (juce::Component& c) -> juce::Component* {
                if (c.getComponentID() == id)
                    return &c;
                for (auto* child : c.getChildren())
                    if (auto* inner = find (*child))
                        return inner;
                return nullptr;
            };
            return find (root);
        };

        // ---- #318: About › the version line is text that can be selected and copied
        {
            auto about = MainComponent::makeAboutWindow();
            auto* line = dynamic_cast<juce::TextEditor*> (findId (*about, "about.version"));
            check ("318 the version line is a text box", line != nullptr);
            if (line != nullptr)
            {
                line->selectAll();
                check ("318 read-only, and its whole text selects", line->isReadOnly() && line->getHighlightedText() == line->getText()
                           && line->getText().contains (JUCE_APPLICATION_VERSION_STRING), line->getHighlightedText());
                check ("318 inside the window", line->getHeight() >= 18 && line->getWidth() >= 200);
            }
        }
        return result;
    }

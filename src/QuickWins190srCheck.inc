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
        // ---- #298: Manage shortcuts › "Find by keys": the actions a key combination runs, in every place
        {
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (860, 620);
            juce::String countText;
            const auto ids = findShortcutForCheck (*panel, keys::Chord { keys::space, keys::none }, &countText);
            check ("298 Space lists Play / stop", ids.contains ("transport.playStop"), ids.joinIntoString (", "));
            keys::KeyMap map;
            bool all = ! ids.isEmpty();
            for (const auto& id : ids)
            {
                const auto& chords = map.chordsFor (id.toStdString());
                all = all && std::find (chords.begin(), chords.end(), keys::Chord { keys::space, keys::none }) != chords.end();
            }
            check ("298 and only actions on Space", all, countText);
            const auto none = findShortcutForCheck (*panel, keys::Chord { keys::f12, (std::uint8_t) (keys::ctrl | keys::alt | keys::shift) }, &countText);
            check ("298 an unused combination lists nothing and says so", none.isEmpty() && countText.isNotEmpty(), countText);
        }
        // ---- #351: the command palette › a row's right-click › "Change shortcut...", which opens Manage shortcuts waiting for keys
        {
            keys::KeyMap map;
            std::vector<PaletteItem> items;
            for (auto& e : actionSearchEntries (map))
                items.push_back ({ e, [] { return true; } });
            ActionSearchOverlay palette (std::move (items));
            palette.setSize (1200, 800);
            std::string asked;
            palette.onChangeShortcut = [&asked] (const std::string& id) { asked = id; };
            palette.setQueryAndSelectForCheck ("pattern.next", 0);
            const auto shownId = palette.selectedId();
            const auto menu = palette.rowMenuForCheck (0);
            bool ran = false;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                if (it.getItem().text == tr ("Change shortcut...") && it.getItem().action != nullptr)
                {
                    it.getItem().action();
                    ran = true;
                }
            check ("351 an action's row has Change shortcut... and it names the row's action", ran && ! shownId.empty() && asked == shownId,
                   juce::String (shownId) + " / " + juce::String (asked));
            auto panel = makeShortcutManagerPanel (false);
            panel->setSize (860, 620);
            const auto said = changeShortcutForCheck (*panel, "pattern.next", keys::Chord { keys::space, keys::none });
            check ("351 Manage shortcuts opens on it, waiting for keys, and warns about a clash", said != "not catching" && said.contains ("Space"), said);
        }
        return result;
    }

    // Round 190yi (0.1.35, NOTES-SWEEP must-haves): the welcome card's timeline choice says "Timeline layout" (notes A15a /
    // C38), the Simple drop strip's extras note no longer names the removed "+ Add track" (B38), the Plugin manager's
    // "File not found" cell says what to do next (B33), and a crash report knows how its session started (C19 / S9).
    // Included in the app class of Main.cpp; --round190yitest <report> and --selftest "round190yi". Opens no window.
    juce::String round190yiCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        // ---- A15a / C38: the card for Logic, Cubase, REAPER, Pro Tools and Studio One users
        {
            const juce::String english (onboarding::choiceText (onboarding::Choice::timeline));
            check ("the timeline card promises the timeline layout", english.startsWith ("Timeline layout with the Mixer at hand"), english);
            check ("the timeline card no longer leads with 'Simple layout'", ! english.containsIgnoreCase ("Simple layout"), english);
            check ("the timeline card has a translation", tr (english) != english || i18n::current() == "en", tr (english));
            check ("the timeline card still opens the Simple layout", onboarding::layoutFor (onboarding::Choice::timeline) == layoutstyle::Style::simple);
        }

        // ---- B38: the drop strip's extras note
        {
            bool found = false;
            for (const auto& item : extras::items)
                if (item.id == "simple.dropStrip")
                {
                    found = true;
                    const juce::String note (juce::CharPointer_UTF8 (item.note.data()), item.note.size());
                    check ("the drop strip note names no title-bar Add track", ! note.contains ("title bar") && ! note.contains ("+ Add track"), note);
                    check ("the drop strip note keeps the round +", note.contains ("the round + under the tracks adds a track"), note);
                }
            check ("the drop strip extra is listed", found);
        }

        // ---- B33: the Plugin manager's status cells (the sample rows: one failed file, one moved away)
        {
            AudioEngine offline (false);
            auto manager = makePluginManagerPanel (offline, false);
            manager->setSize (1040, 420);
            juce::TableListBox* table = nullptr;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (auto* t = dynamic_cast<juce::TableListBox*> (child); t != nullptr && table == nullptr)
                        table = t;
                    find (*child);
                }
            };
            find (*manager);
            check ("the Plugin manager has its table", table != nullptr && table->getTableListBoxModel() != nullptr);
            if (table != nullptr && table->getTableListBoxModel() != nullptr)
            {
                auto& header = table->getHeader();
                int status = 0;
                for (int i = 0; i < header.getNumColumns (false); ++i)
                    if (header.getColumnName (header.getColumnIdOfIndex (i, false)) == tr ("Status"))
                        status = header.getColumnIdOfIndex (i, false);
                check ("the table has its Status column", status != 0);
                auto* model = table->getTableListBoxModel();
                int missing = 0, failed = 0;
                juce::String missingTip;
                for (int row = 0; row < model->getNumRows(); ++row)
                {
                    const auto tip = model->getCellTooltip (row, status);
                    if (tip.contains (tr ("Remove from the list")) && tip.contains (tr ("Find new plugins")))
                    {
                        ++missing;
                        missingTip = tip;
                    }
                    if (tip.contains ("Right-click > Try again") || tip.contains (tr ("The scan couldn't load this file (it crashed, hung or isn't a plugin). Right-click > Try again.")))
                        ++failed;
                }
                check ("the missing file's Status cell names its next steps", missing == 1, missingTip);
                check ("the failed file's Status cell keeps Try again", failed == 1);
            }
        }

        // ---- C19 / S9: the start mode of a session goes with its report
        {
            check ("a normal start is named 'normal'", juce::String (startupguard::startModeName (startupguard::Why::none)) == "normal");
            crashreport::ReportInput in;
            in.id = "0f8b6a52-1c2d-4e3f-9a0b-1234567890ab";
            in.kind = "crash";
            in.version = "0.1.35";
            in.startMode = startupguard::startModeName (startupguard::Why::unfinishedSafe);
            const auto json = juce::String (crashreport::buildJson (in, {}));
            check ("the report's app part carries startMode", json.contains ("\"startMode\": \"clean\"},"), json.upToFirstOccurrenceOf ("\"system\"", false, false));
        }
        return result;
    }

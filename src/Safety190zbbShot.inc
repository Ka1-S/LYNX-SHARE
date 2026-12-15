    // --safety190zbbshot <prefix> (round 190zb_b, 0.1.35 audit: crash offers, update channel, settings transfer, safe start,
    // changed defaults, cache view): the windows and strips the sub-round added or changed, off screen (again with
    // --shot-scale 1.5 --shot-suffix @150 for the 150 % pictures, and --lang de / ru / pt-BR for the translations).
    // <prefix>-checks.txt lists the checks and the texts read. All LYNX-own: FL has no crash dialog offer, update channel,
    // settings export, safe start, changed-default notice or cache view (no FL DFM to mirror); they follow LYNX's dialog,
    // Settings and notice styles.
    //   crash-offer        the "closed unexpectedly" dialog after a crash in a VST2: the plugin's choice and the one-time
    //                      "every plugin" choice (ui/CrashReporter.cpp makeSeparateOfferDialogForSnapshot)
    //   settings-updates   Settings › General › Updates with "Update channel"
    //   settings-backup    Settings › General › Backup with Export settings... / Import settings...
    //   settings-cache     Settings › General › Cache (fixed sizes: no disk walk in a shot)
    //   safe-start-bar     the strip of a safe start (ui/SafeStartBar.h), 1280 px wide
    //   notice-*           the plugin-free start, changed-defaults and settings-imported notices
    // Included in the app class of Main.cpp.
    bool runSafety190zbbShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        juce::String checks;
        bool allOk = true;
        const auto check = [&checks, &allOk, &prefix] (const juce::String& what, bool ok) {
            checks << (ok ? "ok   " : "FAIL ") << what << "\n";
            allOk = allOk && ok;
            juce::File (prefix + "-checks.txt").replaceWithText (checks);
        };
        const auto write = [&prefix] (juce::Component& c, const juce::String& name) { savePng (lynx::shot::snapshot (c), prefix + "-" + name + ".png"); };
        const auto area = [&prefix] (juce::Component& c, juce::Rectangle<int> r, const juce::String& name) {
            r = r.getIntersection (c.getLocalBounds());
            if (! r.isEmpty())
                saveArea (c, r, prefix + "-" + name + ".png");
        };
        // a label's or a button's text fits its width at the font it draws with
        const auto fits = [] (const juce::String& text, const juce::Font& font, int width) {
            juce::GlyphArrangement g;
            g.addLineOfText (font, text, 0.0f, 0.0f);
            return g.getBoundingBox (0, -1, true).getWidth() <= (float) width + 0.5f;
        };

        // ---- the crash dialog's offer (H-sandbox fbd1aa, H-vst3 bd1ba2, H-vst2 750417)
        {
            auto dialog = crashreporter::makeSeparateOfferDialogForSnapshot();
            dialog->setVisible (true);
            write (*dialog, "crash-offer");
            check ("crash dialog: the plugin's and the every-plugin choices", crashreporter::separateChoicesOf (*dialog) == "plugin+every");
            // (the toggles' widths for the parent's text-fit run: the dialog is 640 px wide, the text right of the tick)
            for (auto* child : dialog->getChildren())
                if (auto* t = dynamic_cast<juce::ToggleButton*> (child); t != nullptr && t->isVisible())
                    checks << "     toggle " << t->getWidth() << " px: " << t->getButtonText() << "\n";
        }

        // ---- Settings › General: Update channel, Export / Import settings, Cache
        {
            AudioEngine offline (false);
            auto page = makeGeneralPage (offline, {}, false);
            page->setSize (680, 4200);
            page->setVisible (true);
            std::map<juce::String, juce::Component*> found;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                if (auto* b = dynamic_cast<juce::Button*> (&c))
                    found[b->getButtonText()] = b;
                if (auto* l = dynamic_cast<juce::Label*> (&c))
                    found["label:" + l->getText()] = l;
                if (auto* box = dynamic_cast<juce::ComboBox*> (&c); box != nullptr && box->getNumItems() > 0)
                    found["box:" + box->getItemText (0)] = box;
                for (auto* child : c.getChildren())
                    walk (*child);
            };
            walk (*page);
            const auto at = [&found] (const juce::String& key) { return found.count (key) ? found[key] : nullptr; };
            const auto crop = [&] (juce::Component* c, const juce::String& name, int above, int below) {
                if (c != nullptr)
                    area (*page, juce::Rectangle<int> (0, c->getY() - above, page->getWidth(), above + below), name);
            };
            auto* channel = at ("box:" + tr ("Stable (final versions only)"));
            auto* exportButton = at (tr ("Export settings..."));
            auto* clear = at (tr ("Clear cache..."));
            check ("General: Update channel (Stable / Beta)", channel != nullptr);
            check ("General: Export settings... / Import settings...", exportButton != nullptr && at (tr ("Import settings...")) != nullptr);
            check ("General: Cache with Clear cache... and the video sound folder", clear != nullptr && at (tr ("Video sound tracks folder")) != nullptr);
            for (auto* b : { exportButton, at (tr ("Import settings...")), clear, at (tr ("Video sound tracks folder")) })
                if (auto* button = dynamic_cast<juce::TextButton*> (b))
                    check ("General: \"" + button->getButtonText() + "\" fits its button",
                           button->getBestWidthForHeight (button->getHeight()) <= button->getWidth() + 2);
            if (auto* label = dynamic_cast<juce::Label*> (at ("label:" + tr ("Update channel"))))
                check ("General: \"Update channel\" fits its label", fits (label->getText(), label->getFont(), label->getWidth() - label->getBorderSize().getLeftAndRight()));
            if (auto* label = dynamic_cast<juce::Label*> (at ("label:" + tr ("Sample copies at most"))))
                check ("General: \"Sample copies at most\" fits its label", fits (label->getText(), label->getFont(), label->getWidth() - label->getBorderSize().getLeftAndRight()));
            crop (channel, "settings-updates", 90, 70);
            crop (exportButton, "settings-backup", 60, 80);
            crop (clear, "settings-cache", 110, 40);
        }

        // ---- the safe start strip (J-safeStart be1c9f)
        {
            SafeStartBar bar;
            bar.setBounds (0, 0, 1280, SafeStartBar::height);
            bar.setVisible (true);
            write (bar, "safe-start-bar");
            check ("safe start strip: the message fits at 1280 px", bar.messageFits());
            check ("safe start strip: Restart normally", bar.restartButton().getButtonText() == tr ("Restart normally"));
        }

        // ---- the notices (J-safeStart 3d44a7, J-profile 244538, J-profile fc6946)
        {
            const auto card = [&] (ui::Notice n, const juce::String& name) {
                auto c = ui::makeNoticeCard (n);
                c->setVisible (true);
                write (*c, name);
            };
            ui::Notice late;
            late.kind = ui::Notice::Kind::info;
            late.text = tr ("LYNX SHARE closed unexpectedly last time, after it had started");
            late.detail = tr ("If a plugin caused it, open {0} again without third-party plugins: they stay in the project, switched off with their settings.",
                              { "Night Drive.lynx" });
            late.actionText = tr ("Start without plugins");
            late.action = [] {};
            card (late, "notice-plugin-free-start");
            ui::Notice changed;
            changed.kind = ui::Notice::Kind::info;
            // (the 0.1.35 list itself, as a profile from 0.1.34 sees it; the card shows the first three as the app does)
            const auto ids = extras::changedDefaults ("0.1.34", "0.1.35", {});
            juce::StringArray names;
            for (const auto id : ids)
                if (names.size() < 3)
                    names.add (tr (lynx::utf8text::toJuce (std::string (extras::titleOf (id)))));
            check ("changed defaults: 0.1.34 -> 0.1.35 lists extras", ! ids.empty());
            changed.text = tr ("{0} LYNX extras are on by default now", { juce::String ((int) ids.size()) });
            changed.detail = names.joinIntoString ("; ")
                             + (ids.size() > 3 ? "; " + tr ("and {0} more", { juce::String ((int) ids.size() - 3) }) : juce::String());
            changed.actionText = tr ("Show in Settings");
            changed.action = [] {};
            card (changed, "notice-changed-defaults");
            ui::Notice imported;
            imported.kind = ui::Notice::Kind::done;
            imported.text = tr ("Settings imported from {0}", { "LYNX SHARE settings 2026-12-14.zip" });
            imported.detail = tr ("The settings they replaced are in the folder {0} in the settings folder.", { "Settings before the import 2026-12-14 10-30-00" });
            card (imported, "notice-settings-imported");
        }

        checks << "result=" << (allOk ? "OK" : "FAIL") << "\n";
        juce::File (prefix + "-checks.txt").replaceWithText (checks);
        return allOk;
    }

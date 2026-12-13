    // Round 190tn (issue #363): the preset box of FL's native effects. Every native effect LYNX has carries a bank of LYNX's
    // own presets (core/EffectBanks190tn.inc): its ◀ ▶ step through FL's presets first (when FL Studio is installed), then the
    // "LYNX" group; the box reads "Presets" while none is loaded, as FL 2026's wrapper (live check 12-01). Each pick is one
    // undo step named as FL's ("next/previous preset", "select preset"), marks the project modified, and survives saving.
    // Through the real editors, off screen. Included in the app class of Main.cpp; --round190tntest <report> [<shot prefix>]
    // and --selftest "round190tn".
    juce::String round190tnCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        // ---- 1. the banks: every native effect has at least 4 presets (Fruity Center 2, Phase Inverter 3: their only
        // control has that many states); every preset resolves, and a test mix through it is not silent, not clipping, no NaN
        {
            constexpr double sr = 48000.0;
            const auto n = (int) sr;
            std::vector<float> inL ((std::size_t) n), inR ((std::size_t) n);
            std::uint32_t seed = 12345;
            for (int i = 0; i < n; ++i)
            {
                const auto t = i / sr;
                double v = 0.0;
                for (const auto f : { 110.0, 138.6, 164.8 })
                    v += (std::fmod (t * f, 1.0) * 2.0 - 1.0) * 0.12;
                const auto beat = std::fmod (t, 0.5);
                v += std::sin (6.283185307179586 * 55.0 * beat) * std::exp (-beat * 18.0) * 0.18;
                seed = seed * 1664525u + 1013904223u;
                v += ((double) (seed >> 8) / 8388608.0 - 1.0) * 0.02;
                inL[(std::size_t) i] = (float) v;
                inR[(std::size_t) i] = (float) (v * 0.9);
            }
            int kinds = 0, total = 0, bad = 0;
            juce::StringArray problems;
            for (const auto kind : presets::flNativesWithOwnBank())
            {
                ++kinds;
                const auto& bank = presets::factory (kind);
                const auto wanted = kind == EffectKind::flCenter ? 2u : kind == EffectKind::flPhaseInverter ? 3u : 4u;
                if (bank.size() < wanted)
                {
                    ++bad;
                    problems.add (juce::String (effectInfo (kind).name) + ": " + juce::String ((int) bank.size()) + " presets");
                }
                for (const auto& preset : bank)
                {
                    ++total;
                    std::vector<std::string> unresolved;
                    auto slot = makeEffectSlot (kind);
                    if (auto own = nativeslots::make (kind))
                        slot = *own;
                    slot.params = presets::apply (kind, preset, 120.0, &unresolved);
                    if (! preset.state.empty())
                        slot.state = preset.state;
                    auto fx = makeEffect (slot);
                    bool finite = true;
                    double sum = 0.0, peak = 0.0;
                    if (fx != nullptr)
                    {
                        fx->prepare (sr);
                        fx->reset();
                        fx->setPlaying (true);
                        auto l = inL, r = inR;
                        constexpr int block = 256;
                        for (int at = 0; at + block <= n; at += block)
                        {
                            fx->setSongPosition ((double) at / sr * 2.0 * 960.0);
                            fx->process (l.data() + at, r.data() + at, block, slot.params, 120.0);
                        }
                        for (int i = n / 4; i < n; ++i)
                        {
                            finite = finite && std::isfinite (l[(std::size_t) i]) && std::isfinite (r[(std::size_t) i]);
                            sum += (double) l[(std::size_t) i] * l[(std::size_t) i] + (double) r[(std::size_t) i] * r[(std::size_t) i];
                            peak = std::max ({ peak, (double) std::abs (l[(std::size_t) i]), (double) std::abs (r[(std::size_t) i]) });
                        }
                    }
                    const auto rms = std::sqrt (sum / (double) (n * 3 / 2));
                    if (fx == nullptr || ! unresolved.empty() || ! finite || rms < 0.003 || peak > 1.0)
                    {
                        ++bad;
                        problems.add (juce::String (effectInfo (kind).name) + " / " + juce::String::fromUTF8 (preset.name.c_str()) + ": "
                                      + (fx == nullptr ? juce::String ("no effect")
                                                       : ! unresolved.empty() ? "unresolved " + juce::String (unresolved.front())
                                                                              : "rms " + juce::String (rms, 4) + " peak " + juce::String (peak, 3) + (finite ? "" : " NaN")));
                    }
                }
            }
            check ("every native effect has its LYNX bank (" + juce::String (kinds) + " effects, " + juce::String (total) + " presets): resolved, no NaN, not silent, not clipping",
                   bad == 0 && kinds >= 50 && total >= 300, problems.joinIntoString ("; "));
        }

#if ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "editor part skipped on this platform (the check pumps the message queue)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto plain = [] (juce::String t) { return t.upToFirstOccurrenceOf ("\t", false, false).removeCharacters ("&"); };
        const auto rows = [&plain] (const juce::PopupMenu& menu) {
            juce::StringArray out;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                const auto& item = it.getItem();
                out.add (item.isSeparator ? juce::String ("-") : item.isSectionHeader ? "#" + plain (item.text) : plain (item.text));
            }
            return out;
        };
        const auto pick = [&plain] (const juce::PopupMenu& menu, const juce::String& text) {
            for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                if (plain (it.getItem().text) == text && it.getItem().action != nullptr)
                {
                    it.getItem().action();
                    return true;
                }
            return false;
        };
        const auto save = [&shots] (juce::Component& c, const juce::String& name) {
            if (shots.isEmpty())
                return;
            const auto scale = shot::scale();
            const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
            const juce::File file (shots + "-" + name + (scale != 1.0f ? "@" + juce::String (juce::roundToInt (scale * 100.0f)) : juce::String()) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (image, stream);
        };
        const auto layoutBefore = layoutstyle::current();
        layoutstyle::setCurrent (layoutstyle::Style::pattern);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto withFl = ! findFlStudioRoots().data.empty();
        log << "     FL Studio " << (withFl ? "installed" : "not installed") << "\n";

        AudioEngine engine (false);
        struct Case
        {
            EffectKind kind;
            const char* shot;
        };
        // the issue's Fruity Filter and Reeverb 2 (preset bar), Fruity Delay 3, and three editors without the bar (their
        // settings live in their state): EQUO, Love Philter, Delay Bank
        for (const auto& c : { Case { EffectKind::fruityFilter, "fruity-filter" }, Case { EffectKind::reeverb2, "reeverb2" },
                               Case { EffectKind::fruityDelay3, "delay3" }, Case { EffectKind::equo, "equo" },
                               Case { EffectKind::lovePhilter, "love-philter" }, Case { EffectKind::fruityDelayBank, "delay-bank" } })
        {
            const juce::String name (effectInfo (c.kind).name);
            {
                Song song;
                song.mixer.resize (2);
                song.mixer[0].name = "Master";
                song.mixer[1].name = "Insert 1";
                song.bpm = 120.0;
                auto fx = natives::newEffect (c.kind, flStudioAccess(), 120.0).value_or (makeEffectSlot (c.kind));
                song.mixer[1].effects.push_back (std::move (fx));
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                engine.markSaved();
            }
            auto editor = makeNativeEffectEditor (engine, 1, 0);
            if (editor == nullptr)
            {
                check (name + ": an editor", false);
                continue;
            }
            settle (20);
            const auto& bank = presets::factory (c.kind);
            check (name + ": the box reads \"Presets\" before a pick (FL's wrapper)", nativePresetTextForCheck (*editor) == tr ("Presets"),
                   nativePresetTextForCheck (*editor));
            save (*editor, juce::String (c.shot) + "-start");

            // the list: FL's presets first (when installed), then the "LYNX" group, then FL's Randomize / Hybridize
            const auto menu = nativePresetMenuForCheck (*editor);
            const auto list = rows (menu);
            log << "     " << name << " list: " << list.joinIntoString (" | ").substring (0, 400) << "\n";
            const auto firstOwn = bank.empty() ? -1 : list.indexOf (juce::String::fromUTF8 (bank.front().name.c_str()));
            const auto header = list.indexOf ("#LYNX");
            check (name + ": LYNX's bank in the list", firstOwn >= 0 && list.indexOf (juce::String::fromUTF8 (bank.back().name.c_str())) > firstOwn);
            check (name + ": FL's presets first, then the \"LYNX\" group (none without FL)",
                   (header < 0 && firstOwn == 0) || (header > 0 && header == firstOwn - 1), "header " + juce::String (header) + ", first " + juce::String (firstOwn));
            check (name + ": Randomize and Hybridize after the presets", list.indexOf (tr ("Randomize")) > firstOwn && list.indexOf (tr ("Hybridize")) > firstOwn);
            if (shots.isNotEmpty())
                saveMenus (juce::StringArray { name + " presets" }, std::vector<juce::PopupMenu> { menu },
                           shots + "-" + c.shot + "-list" + (shot::scale() != 1.0f ? "@" + juce::String (juce::roundToInt (shot::scale() * 100.0f)) : juce::String()) + ".png");

            // ▶ from no preset: the first of the whole list (FL's first when installed, else LYNX's first); one undo step
            // "next/previous preset", the project marked modified
            const auto before = engine.getSong().mixer[1].effects[0];
            nativePresetStepForCheck (*editor, 1);
            settle (10);
            const auto& afterStep = engine.getSong().mixer[1].effects[0];
            const auto stepLabel = engine.getHistoryLabel (engine.getHistoryPosition());
            check (name + ": ▶ loads the list's first preset", ! afterStep.presetName.empty() && (withFl || afterStep.presetName == bank.front().name),
                   juce::String::fromUTF8 (afterStep.presetName.c_str()));
            check (name + ": ▶ is one undo step \"next/previous preset\" and marks the project modified",
                   stepLabel.action == undonames::Action::presetStep && engine.isModified() && engine.canUndo());
            // ◀ from the first wraps to the last: LYNX's last (a test profile has no user presets)
            nativePresetStepForCheck (*editor, -1);
            settle (10);
            check (name + ": ◀ wraps to the end of the list", withFl || engine.getSong().mixer[1].effects[0].presetName == bank.back().name,
                   juce::String::fromUTF8 (engine.getSong().mixer[1].effects[0].presetName.c_str()));

            // a pick from the list: LYNX's second preset, one undo step "select preset"
            const auto chosen = bank.size() > 1 ? bank[1] : bank.front();
            const auto picked = pick (nativePresetMenuForCheck (*editor), juce::String::fromUTF8 (chosen.name.c_str()));
            settle (10);
            const auto& afterPick = engine.getSong().mixer[1].effects[0];
            check (name + ": a pick from the list loads it", picked && afterPick.presetName == chosen.name, juce::String::fromUTF8 (afterPick.presetName.c_str()));
            check (name + ": the pick is one undo step \"select preset\"",
                   engine.getHistoryLabel (engine.getHistoryPosition()).action == undonames::Action::presetSelect);
            check (name + ": the box shows the preset's name", nativePresetTextForCheck (*editor) == juce::String::fromUTF8 (chosen.name.c_str()));
            if (! chosen.state.empty())
                check (name + ": the preset brings its own state", afterPick.state.vec() == chosen.state);
            save (*editor, juce::String (c.shot) + "-picked");

            // the project keeps it: name, parameters and state through save and load
            {
                juce::String error;
                const auto back = ProjectFile::fromJson (ProjectFile::toJson (engine.getSong()), error);
                const auto ok = back.has_value() && back->mixer.size() > 1 && ! back->mixer[1].effects.empty()
                                && back->mixer[1].effects[0].presetName == afterPick.presetName && back->mixer[1].effects[0].params == afterPick.params
                                && back->mixer[1].effects[0].state.vec() == afterPick.state.vec();
                check (name + ": the picked preset survives saving and loading", ok, error);
            }

            // undo, step by step: the pick, the ◀, the ▶ — back to the start
            for (int k = 0; k < 3; ++k)
                engine.undo();
            settle (10);
            const auto& undone = engine.getSong().mixer[1].effects[0];
            check (name + ": undo brings the start back", undone.presetName == before.presetName && undone.params == before.params && undone.state.vec() == before.state.vec());
            editor.reset();
            settle (10);
        }
        layoutstyle::setCurrent (layoutBefore);
        return result;
#endif
    }

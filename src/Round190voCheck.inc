    // Round 190vo (rollup 0.1.34): File › "Save a copy for an older LYNX..." › LYNX SHARE 0.1.33 (engine/ProjectDowngrade.cpp,
    // toRelease0133). A project with every 0.1.34 addition that reaches a project file (rollup034/MERGES.md, checked against
    // `git diff v0.1.33-alpha..wip/rollup034` on the writer, the effect registry and the data model): Diptych (190vk) on an
    // insert between two other effects, at the first and the last slot of another, on a channel's own chain and under a
    // Patcher, with automation on one of its knobs; and what the other 0.1.34 rounds write with keys 0.1.33 already has: a
    // Morphine channel with Polyphony and Glide mode (190vd), a Follow Action Chain on the clip grid (190ug), a pattern's event
    // lane (190ug's Live clip envelopes), (the Master row's options, the Analyse panel and the extras are settings, never in a project). Checks:
    //  1. every effect kind added after 0.1.33's last (Harmonia) is turned into a switched-off Utility in its slot by the
    //     copy for 0.1.33, with one line, and every slot keeps its place (a new effect kind that this step forgets fails here);
    //  2. the project really writes each addition; the copy keeps every other key, the slot order, the Morphine state, the
    //     follow chain and the event lane; says each line once and nothing else; the default song gets no line;
    //  3. the copy for 0.1.32 is this copy plus the 0.1.32 step (the Diptych line once, from the 0.1.33 step);
    //  4. the copy opens again, with the slots in their places.
    // With `dir`, the files of the round trip through the released 0.1.33 build are left there: original.lynx (0.1.34's file),
    // copy-0.1.33.lynx (+ .txt: its lines), expected-0.1.33.lynx (what 0.1.33 should play: the slots in their places).
    // Included in the app class (--selftest "round190vo", --round190votest <report> [<dir>]).
    static juce::String copyFor0133Check (const juce::File& dir, juce::String& log)
    {
        using namespace lynx;
        if (dir != juce::File() && ! dir.createDirectory())
            return "ERROR no folder " + dir.getFullPathName();

        // ---- 1. every effect kind newer than 0.1.33's last
        {
            int newer = 0;
            for (int k = (int) EffectKind::harmonia + 1; k <= (int) lastEffectKind; ++k)
            {
                ++newer;
                auto song = Song::makeDefault();
                const auto kind = (EffectKind) k;
                song.mixer[1].effects = { makeEffectSlot (EffectKind::utility), makeEffectSlot (kind), makeEffectSlot (EffectKind::reverb) };
                const auto own = juce::JSON::parse (ProjectFile::toJson (song))["mixer"][1]["effects"][1]["kind"].toString();
                const auto copy = olderlynx::forRelease (song, "0.1.33");
                const auto parsed = juce::JSON::parse (copy.json);
                const auto& fx = parsed["mixer"][1]["effects"];
                if (own.isEmpty() || ! copy.ok || fx.size() != 3 || copy.json.contains ("\"" + own + "\"")
                    || fx[1]["kind"].toString() != "utility" || (bool) fx[1]["on"] || copy.lost.size() != 1)
                    return "ERROR the copy for 0.1.33 does not handle the effect kind " + own + " (slots " + juce::String (fx.size()) + ", lines " + juce::String ((int) copy.lost.size()) + ")";
            }
            if (newer != 2)
                return "ERROR the effect kinds after Harmonia: " + juce::String (newer) + " (Diptych, round 190ya's Surround Panner; a new kind needs a line in toRelease0133 and in this check)";
            log << "new effect kinds since 0.1.33: " << newer << " (Diptych, Surround Panner), each flattened in its slot\n";
        }

        auto song = Song::makeDefault(); // Kick 0, Clap 1, Hat 2, Snare 3, Synth 4
        // Diptych between two effects, first and last of another insert, a channel's own chain is not in the file format
        // (a Patcher's graph is, below), automation on the first one's knob
        auto dip = [] { auto s = makeEffectSlot (EffectKind::diptych); s.params[0] = 0.7f; return s; };
        auto util = [] (float v) { auto s = makeEffectSlot (EffectKind::utility); s.params[0] = v; return s; };
        song.mixer[1].effects = { util (0.2f), dip(), makeEffectSlot (EffectKind::reverb) };
        song.mixer[2].effects = { dip(), util (0.4f), dip() };
        song.mixer[3].effects = { makeEffectSlot (EffectKind::reverb) }; // (no Diptych: no line for it)
        auto& pattern = song.patterns[0];
        AutomationTarget target;
        target.kind = AutomationTargetKind::effectParam;
        target.index = 1, target.slot = 1, target.param = 0;
        eventedit::setEvent (eventedit::laneFor (pattern, target), 0, 0.25f);
        eventedit::setEvent (eventedit::laneFor (pattern, target), 2 * ppq, 0.75f);
        // Live's clip envelope on a channel (190ug: an event lane of the pattern, an existing key)
        AutomationTarget pan;
        pan.kind = AutomationTargetKind::channelPan;
        pan.index = 4;
        eventedit::setEvent (eventedit::laneFor (pattern, pan), 0, 0.5f);

        // Morphine with Polyphony / Glide mode (190vd): FL's own raw engine values in the channel's state
        auto morphine = *banks::defaultChannel (InstrumentKind::morphine, "Morphine 190vo");
        for (const auto& [index, value] : { std::pair<int, float> { 3, 7.0f }, { 2, 3.0f } })
            if (const auto at = morphineParamOffset (morphine.pluginState, index); at >= 0)
                std::memcpy (morphine.pluginState.data() + at, &value, 4);
            else
                return "ERROR set-up: no Morphine parameter " + juce::String (index);
        morphine.mixerTrack = 1;
        song.channels.push_back (morphine);

        // a Follow Action Chain (190ug) on three clips of a clip grid track
        launcher::ensureGrid (song);
        for (int scene = 0; scene < 3; ++scene)
        {
            if (scene > 0)
                launcher::insertScene (song, scene);
            Clip clip;
            clip.kind = ClipKind::pattern;
            clip.pattern = 0;
            clip.length = 4 * ppq;
            if (launcher::setClip (song, 0, scene, clip) < 0)
                return "ERROR set-up: a clip in scene " + juce::String (scene);
        }
        if (launcher::createFollowChain (*song.clipGrid, 0, 0, 0, 2) != 3)
            return "ERROR set-up: the follow chain";

        const auto original = ProjectFile::toJson (song);
        const auto parsed = juce::JSON::parse (original);
        const auto kindsAt = [] (const juce::var& root, int insert) {
            juce::StringArray kinds;
            if (const auto* fx = root["mixer"][insert]["effects"].getArray())
                for (const auto& e : *fx)
                    kinds.add (e["kind"].toString() + (e.hasProperty ("on") && ! (bool) e["on"] ? "(off)" : ""));
            return kinds.joinIntoString (" ");
        };
        if (kindsAt (parsed, 1) != "utility diptych reverb" || kindsAt (parsed, 2) != "diptych utility diptych" || ! parsed.hasProperty ("clipGrid"))
            return "ERROR the 0.1.34 project does not write every addition: " + kindsAt (parsed, 1) + " | " + kindsAt (parsed, 2);

        // ---- 2. the copy for 0.1.33
        const auto copy = olderlynx::forRelease (original, "0.1.33");
        if (! copy.ok)
            return "ERROR the copy for 0.1.33: " + copy.error;
        juce::String text;
        for (const auto& l : copy.lost)
            text << (l.sound ? "sound: " : "view: ") << juce::String::fromUTF8 (l.text).replace ("{0}", l.detail) << "\n";
        log << text;
        if (copy.lost.size() != 1 || ! juce::String (copy.lost[0].text).startsWith ("Diptych (the dimension chorus) is not in this release")
            || ! copy.lost[0].sound || copy.lost[0].detail.upToFirstOccurrenceOf (",", false, false).isEmpty())
            return "ERROR the copy for 0.1.33 has " + juce::String ((int) copy.lost.size()) + " lines (one Diptych line expected):\n" + text;
        const auto root = juce::JSON::parse (copy.json);
        if (root["savedBy"].toString() != "0.1.33" || root["copiedFrom"].toString().isEmpty())
            return "ERROR the copy is stamped " + root["savedBy"].toString();
        if (kindsAt (root, 1) != "utility utility(off) reverb" || kindsAt (root, 2) != "utility(off) utility utility(off)" || kindsAt (root, 3) != "reverb")
            return "ERROR the copy's slots: " + kindsAt (root, 1) + " | " + kindsAt (root, 2) + " | " + kindsAt (root, 3);
        if (copy.json.contains ("\"diptych\""))
            return "ERROR the copy keeps a Diptych";
        // nothing else changes: every key of the original is in the copy but the slot the step flattened (its saved values)
        const auto keys = [] (const juce::var& v, auto& self, const juce::String& path, juce::StringArray& out) -> void {
            if (const auto* o = v.getDynamicObject())
                for (const auto& p : o->getProperties())
                {
                    const auto name = p.name.toString();
                    if (name == "effects" || name == "params")
                        continue; // (the slots: compared above)
                    out.add (path + "/" + name);
                    self (p.value, self, path + "/" + name, out);
                }
            else if (const auto* a = v.getArray())
                for (int i = 0; i < a->size(); ++i)
                    self ((*a)[i], self, path + "[]", out);
        };
        juce::StringArray before, after;
        keys (parsed, keys, {}, before);
        keys (root, keys, {}, after);
        before.sort (false);
        after.sort (false);
        before.removeDuplicates (false);
        after.removeDuplicates (false);
        after.removeString ("/copiedFrom");
        before.removeString ("/copiedFrom");
        for (const auto& k : before)
            if (! after.contains (k) && k != "/savedBy")
                return "ERROR the copy lost the key " + k;
        for (const auto& k : after)
            if (! before.contains (k))
                return "ERROR the copy gained the key " + k;
        // the Morphine state, the follow chain, the event lanes, the automation and the other inserts' effects are untouched
        const auto text0 = [] (const juce::var& v) { return juce::JSON::toString (v, true); }; // (var == compares objects by identity)
        if (text0 (root["channels"][5]["pluginState"]) != text0 (parsed["channels"][5]["pluginState"]) || text0 (root["clipGrid"]) != text0 (parsed["clipGrid"])
            || kindsAt (root, 3) != kindsAt (parsed, 3))
            return "ERROR the copy changed the Morphine state, the clip grid or another insert";
        if (const auto plain = olderlynx::forRelease (Song::makeDefault(), "0.1.33"); ! plain.ok || ! plain.lost.empty())
            return "ERROR lines for the default song (" + juce::String ((int) plain.lost.size()) + ")";

        // ---- 3. the copy for 0.1.32 = this copy, then the 0.1.32 step: the Diptych line once, the slots the same
        {
            const auto releases = olderlynx::releases();
            if (releases.joinIntoString (" ") != "0.1.34 0.1.33 0.1.32 0.1.31 0.1.30 0.1.29 0.1.28 0.1.27 0.1.26")
                return "ERROR the release list: " + releases.joinIntoString (" ");
            for (const auto* release : { "0.1.32", "0.1.31", "0.1.30", "0.1.28" })
            {
                const auto older = olderlynx::forRelease (original, release);
                if (! older.ok)
                    return "ERROR the copy for " + juce::String (release) + ": " + older.error;
                int lines = 0;
                for (const auto& l : older.lost)
                    lines += juce::String (l.text).startsWith ("Diptych (the dimension chorus)") ? 1 : 0;
                const auto olderRoot = juce::JSON::parse (older.json);
                if (lines != 1 || older.json.contains ("\"diptych\"") || olderRoot["mixer"][1]["effects"].size() != 3 || olderRoot["mixer"][2]["effects"].size() != 3)
                    return "ERROR the copy for " + juce::String (release) + ": the Diptych line " + juce::String (lines) + " times, slots " + juce::String (olderRoot["mixer"][1]["effects"].size());
            }
            // the 0.1.32 copy of the 0.1.33 copy (what a user saving twice gets): no second Diptych line
            const auto twice = olderlynx::forRelease (copy.json, "0.1.32");
            for (const auto& l : twice.lost)
                if (juce::String (l.text).startsWith ("Diptych"))
                    return "ERROR the 0.1.32 copy of a 0.1.33 copy names Diptych again";
        }

        // ---- 4. the copy opens again
        juce::String why;
        const auto back = ProjectFile::fromJson (copy.json, why);
        if (! back)
            return "ERROR the copy does not open: " + why;
        if (back->mixer[1].effects.size() != 3 || back->mixer[1].effects[1].kind != EffectKind::utility || back->mixer[1].effects[1].enabled
            || back->mixer[1].effects[2].kind != EffectKind::reverb || back->mixer[2].effects.size() != 3 || back->mixer[2].effects[1].kind != EffectKind::utility
            || ! back->mixer[2].effects[1].enabled || ! back->clipGrid)
            return "ERROR the copy opened again with other slots";
        {
            // automation of the Diptych's knob is detached (the lane stays for 0.1.33 to open; the target is the Utility's own)
            const auto* lane = eventedit::findLane (back->patterns[0], target);
            if (lane == nullptr)
                log << "the Diptych knob's event lane was detached (a switched-off Utility has nothing to move)\n";
        }

        if (dir != juce::File())
        {
            auto expected = song;
            for (const auto insert : { 1, 2 })
                for (auto& slot : expected.mixer[(std::size_t) insert].effects)
                    if (slot.kind == EffectKind::diptych)
                    {
                        slot = makeEffectSlot (EffectKind::utility);
                        slot.enabled = false;
                    }
            if (! dir.getChildFile ("original.lynx").replaceWithText (original, false, false, nullptr)
                || ! dir.getChildFile ("copy-0.1.33.lynx").replaceWithText (copy.json, false, false, nullptr)
                || ! dir.getChildFile ("copy-0.1.33.lynx.txt").replaceWithText (text, false, false, nullptr)
                || ! dir.getChildFile ("expected-0.1.33.lynx").replaceWithText (ProjectFile::toJson (expected), false, false, nullptr))
                return "ERROR the files were not written";
        }
        return "OK";
    }

    static int runRound190voTest (const juce::String& report, const juce::String& folder)
    {
        juce::String log;
        const auto result = copyFor0133Check (folder.isEmpty() ? juce::File() : juce::File (folder), log);
        juce::File (report).replaceWithText (log + "round190vo=" + result + "\n");
        std::printf ("%s\nround190vo=%s\n", log.toRawUTF8(), result.toRawUTF8());
        return result == "OK" ? 0 : 1;
    }

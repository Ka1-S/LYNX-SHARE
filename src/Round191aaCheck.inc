    // Round 191aa (0.1.35): the channel's Miscellaneous functions page with FL 2026's control types, order and enabled
    // states (FL captures misc035_191aa/gui/raw: f06 a VST3 channel, f13 a Sampler, f07-f09 / f14-f15 SLIDE with Porta /
    // Mono, h1-h3 the tab hints, a1-a9 the direction buttons' hints), and the channel windows' tabs with FL's names.
    // Included in the app class of Main.cpp; --round191aatest <report> [<shots folder>] and --selftest "round191aa".
    //  1. Sampler, hosted VST, LYNX Synth and 3x Osc channels: FL's number boxes (Max; Cut, By; Range, Repeat; Echoes), the
    //     Fine tune and Mid sliders, the six direction buttons and Vol / Key in the section titles (no direction box), the
    //     knobs FL has; FL's order inside each section; every control inside the page, none over another.
    //  2. Enabled states: MOD X / MOD Y live on every channel; SLIDE greyed until Porta or Mono is on (FL, both kinds).
    //  3. A direction button sets the channel's arpeggiator direction (FL's order -> LYNX's / the .flp's values).
    //  4. The channel windows' tabs: "Sample settings" / "Plugin editor", "Envelope / instrument settings",
    //     "Miscellaneous functions" (FL's hints), each hint starting with its name once.
    juce::String round191aaCheck (juce::String& log, const juce::File& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        AudioEngine engine (false);
        windowplaces::fromVar ({});
        auto song = Song::makeDefault();
        song.channels.clear();
        const std::pair<const char*, InstrumentKind> kinds[] { { "Sampler", InstrumentKind::sampler }, { "VST", InstrumentKind::plugin },
                                                               { "Synth", InstrumentKind::synth }, { "3x Osc", InstrumentKind::threeosc } };
        for (const auto& [name, kind] : kinds)
        {
            ChannelDef c;
            c.name = name;
            c.instrument = kind;
            song.channels.push_back (c);
        }
        engine.setSong (song);
        engine.dispatchPendingMessages();
        const auto before = engine.getSong().channels;

        for (int ch = 0; ch < (int) std::size (kinds); ++ch)
        {
            const juce::String who = kinds[ch].first;
            auto page = makeChannelMiscPage (engine, ch);
            if (page == nullptr)
            {
                check (who + ": a Misc page", false);
                continue;
            }
            auto controls = miscPageControls (*page);
            check (who + ": the page lists its controls", controls.size() > 40, juce::String ((int) controls.size()));
            const auto find = [&controls] (const juce::String& id) -> const MiscControlInfo* {
                for (const auto& c : controls)
                    if (c.id == id)
                        return &c;
                return nullptr;
            };
            const auto typeOf = [&find] (const juce::String& id) { const auto* c = find (id); return c != nullptr ? c->type : juce::String ("missing"); };
            const auto box = [&find] (const juce::String& id) { const auto* c = find (id); return c != nullptr ? c->bounds : juce::Rectangle<int>(); };
            // 1. FL's control types
            juce::StringArray wrong;
            for (const auto* id : { "poly.max", "group.cut", "group.by", "arp.range", "arp.repeat", "echo.echoes" })
                if (typeOf (id) != "box")
                    wrong.add (juce::String (id) + "=" + typeOf (id));
            for (const auto* id : { "root.finetune", "tracking.mid" })
                if (typeOf (id) != "slider")
                    wrong.add (juce::String (id) + "=" + typeOf (id));
            for (const auto* id : { "levels.pan", "levels.vol", "levels.modx", "levels.mody", "poly.slide", "time.gate", "time.shift", "time.swing",
                                    "tracking.pan", "tracking.modx", "tracking.mody", "arp.time", "arp.gate", "echo.feed", "echo.pan", "echo.modx",
                                    "echo.mody", "echo.pitch", "echo.time" })
                if (typeOf (id) != "knob")
                    wrong.add (juce::String (id) + "=" + typeOf (id));
            for (const auto* id : { "tracking.vol", "tracking.key", "arp.direction0", "arp.direction1", "arp.direction2", "arp.direction3",
                                    "arp.direction5", "arp.direction4" })
                if (typeOf (id) != "titleButton")
                    wrong.add (juce::String (id) + "=" + typeOf (id));
            int combos = 0;
            for (const auto& c : controls)
                combos += c.type == "combo" ? 1 : 0;
            check (who + ": FL's control types (number boxes, sliders, knobs, title buttons)", wrong.isEmpty(), wrong.joinIntoString (", "));
            check (who + ": one list box (Chord), no direction box", combos == 1 && typeOf ("arp.chord") == "combo");
            // FL's order: left to right in a row, a lower row under it
            const auto leftToRight = [&box] (std::initializer_list<const char*> ids) {
                juce::Rectangle<int> last;
                bool first = true;
                for (const auto* id : ids)
                {
                    const auto r = box (id);
                    if (r.isEmpty() || (! first && r.getX() < last.getRight()))
                        return false;
                    last = r;
                    first = false;
                }
                return true;
            };
            const auto below = [&box] (const char* upper, const char* lower) { return box (lower).getY() >= box (upper).getBottom() - 2 && ! box (lower).isEmpty(); };
            juce::StringArray order;
            const auto need = [&order] (const char* what, bool ok) { if (! ok) order.add (what); };
            need ("levels", leftToRight ({ "levels.pan", "levels.vol", "levels.modx", "levels.mody" }));
            need ("polyphony", leftToRight ({ "poly.max", "poly.slide" }) && leftToRight ({ "poly.porta", "poly.mono" }) && below ("poly.max", "poly.porta"));
            need ("time", leftToRight ({ "time.gate", "time.shift", "time.swing" }) && below ("time.gate", "time.fullporta"));
            need ("tracking", leftToRight ({ "tracking.vol", "tracking.key" }) && leftToRight ({ "tracking.pan", "tracking.modx", "tracking.mody" })
                                  && below ("tracking.vol", "tracking.pan") && below ("tracking.pan", "tracking.mid"));
            need ("group", below ("group.cut", "group.by") && below ("group.by", "group.cutself"));
            need ("arpeggiator", leftToRight ({ "arp.direction0", "arp.direction1", "arp.direction2", "arp.direction3", "arp.direction5", "arp.direction4" })
                                     && below ("arp.direction0", "arp.time") && leftToRight ({ "arp.time", "arp.gate", "arp.range", "arp.repeat" })
                                     && below ("arp.time", "arp.slide") && leftToRight ({ "arp.slide", "arp.chordlabel", "arp.chord" }));
            need ("echo", leftToRight ({ "echo.feed", "echo.pan", "echo.modx", "echo.mody", "echo.pitch", "echo.time" }) && below ("echo.feed", "echo.echoes")
                              && below ("echo.pingpong", "echo.fat") && box ("echo.echoes").getRight() <= box ("echo.pingpong").getX());
            need ("root note", leftToRight ({ "root.reset", "root.mainpitch", "root.addtokey", "root.finetune" }) && below ("root.finetune", "root.keyboard"));
            need ("rows", below ("levels.pan", "group.cut") && below ("group.cutself", "root.reset") && leftToRight ({ "levels.mody", "poly.max" })
                              && leftToRight ({ "poly.slide", "time.gate" }) && leftToRight ({ "time.swing", "tracking.pan" })
                              && leftToRight ({ "group.cut", "arp.time" }) && leftToRight ({ "arp.repeat", "echo.feed" }));
            check (who + ": FL's order in every section", order.isEmpty(), order.joinIntoString (", "));
            // every control inside the page, none over another (the title buttons inside their section's title)
            juce::StringArray outside, overlap;
            for (std::size_t i = 0; i < controls.size(); ++i)
            {
                const auto& a = controls[i];
                if (! a.visible || a.type == "title")
                    continue;
                if (! page->getLocalBounds().contains (a.bounds) || a.bounds.isEmpty())
                    outside.add (a.id + " " + a.bounds.toString());
                for (std::size_t j = i + 1; j < controls.size(); ++j)
                    if (const auto& b = controls[j]; b.visible && b.type != "title" && a.bounds.intersects (b.bounds))
                        overlap.add (a.id + "/" + b.id);
            }
            check (who + ": every control inside the page", outside.isEmpty(), outside.joinIntoString (", "));
            check (who + ": no control over another", overlap.isEmpty(), overlap.joinIntoString (", "));
            {
                // the title buttons sit in their section's title, before its text
                int inTitles = 0;
                for (const auto& c : controls)
                    if (c.type == "title" && (c.tip == tr ("Tracking") || c.tip == tr ("Arpeggiator")))
                    {
                        for (const auto& b : controls)
                            if (b.type == "titleButton" && c.bounds.withWidth (juce::jmax (1, c.bounds.getWidth())).contains (b.bounds.getCentre()))
                                ++inTitles;
                    }
                check (who + ": Vol / Key and the six direction buttons in their section titles", inTitles == 8, juce::String (inTitles));
            }
            // FL's hints of the direction buttons, the boxes' texts
            {
                const auto* random = find ("arp.direction4");
                check (who + ": direction hints name each direction", random != nullptr && random->tip == tr ("Arpeggiator direction: {0}", { tr ("Random") }),
                       random != nullptr ? random->tip : juce::String());
                check (who + ": FL's empty number box (Max) and Echoes 4", miscPageBoxText (*page, "poly.max") == "---" && miscPageBoxText (*page, "echo.echoes") == "4",
                       miscPageBoxText (*page, "poly.max") + " / " + miscPageBoxText (*page, "echo.echoes"));
            }
            // 2. enabled states (FL: MOD X / MOD Y live; SLIDE live with Porta or Mono)
            const auto enabled = [&] (const char* id) {
                controls = miscPageControls (*page);
                const auto* c = find (id);
                return c != nullptr && c->enabled;
            };
            check (who + ": Levels MOD X / MOD Y live (FL)", enabled ("levels.modx") && enabled ("levels.mody"));
            const auto setPoly = [&engine, ch] (bool porta, bool mono) {
                engine.editSong ([ch, porta, mono] (Song& s) {
                    auto& d = s.channels[(std::size_t) ch];
                    setChannelPortamento (d, porta, channelPortamentoBeats (d));
                    setChannelMono (d, mono);
                });
            };
            const auto off = ! enabled ("poly.slide");
            setPoly (true, false);
            const auto withPorta = enabled ("poly.slide");
            setPoly (false, true);
            const auto withMono = enabled ("poly.slide");
            setPoly (false, false);
            const auto offAgain = ! enabled ("poly.slide");
            check (who + ": SLIDE greyed until Porta or Mono is on (FL)", off && withPorta && withMono && offAgain,
                   juce::String ((int) off) + juce::String ((int) withPorta) + juce::String ((int) withMono) + juce::String ((int) offAgain));
            // 3. the direction buttons in FL's order set LYNX's values (0 off, 1 up, 2 down, 3 up-down, 4 random, 5 sticky)
            {
                const int expect[] { 0, 1, 2, 3, 5, 4 };
                juce::String got;
                bool ok = true;
                for (int b = 5; b >= 0; --b)
                {
                    clickMiscArpDirection (*page, b);
                    const auto now = engine.getSong().channels[(std::size_t) ch].arp.direction;
                    controls = miscPageControls (*page);
                    const auto* lit = find ("arp.direction" + juce::String (expect[b]));
                    got << now << (lit != nullptr && lit->on ? "*" : "") << " ";
                    ok = ok && now == expect[b] && lit != nullptr && lit->on;
                }
                check (who + ": each direction button sets its direction and lights", ok, got.trim());
            }
            if (shots != juce::File() && ch < 2)
            {
                shots.createDirectory();
                auto frame = makeChannelFrame (engine, ch, -1);
                if (frame != nullptr)
                    savePng (shot::snapshot (*frame), shots.getChildFile (juce::String ("misc-") + (ch == 0 ? "sampler" : "vst") + "-frame.png").getFullPathName());
                savePng (shot::snapshot (*page), shots.getChildFile (juce::String ("misc-") + (ch == 0 ? "sampler" : "vst") + "-page.png").getFullPathName());
            }
        }
        // the page edited nothing on its own (made, laid out, read: the song as it was, but for the edits above)
        {
            const auto& now = engine.getSong().channels;
            bool same = now.size() == before.size();
            for (std::size_t i = 0; same && i < now.size(); ++i)
                same = now[i].maxPolyphony == before[i].maxPolyphony && now[i].cutGroup == before[i].cutGroup && now[i].cutBy == before[i].cutBy
                       && now[i].misc.fineTune == before[i].misc.fineTune && now[i].misc.echo.echoes == before[i].misc.echo.echoes
                       && now[i].arp.range == before[i].arp.range && now[i].arp.octaveRepeat == before[i].arp.octaveRepeat
                       && now[i].misc.key.mid == before[i].misc.key.mid && now[i].misc.levels.modX == before[i].misc.levels.modX;
            check ("the pages change no value by themselves", same);
        }
        // 4. FL's tab names in the channel windows
        {
            const auto names = [&engine] (int ch) {
                juce::StringArray out;
                if (auto frame = makeChannelFrame (engine, ch, 0))
                    for (const auto& [title, tip] : channelFrameTabNames (*frame))
                        out.add (title + " | " + tip);
                return out;
            };
            const auto sampler = names (0), synth = names (2), osc = names (3);
            const auto firstOf = [] (const juce::StringArray& a, int i) { return a.size() > i ? a[i].upToFirstOccurrenceOf (" | ", false, false) : juce::String(); };
            const auto tipOf = [] (const juce::StringArray& a, int i) { return a.size() > i ? a[i].fromFirstOccurrenceOf (" | ", false, false) : juce::String(); };
            check ("Sampler window: Sample settings, Envelope / instrument settings, Miscellaneous functions",
                   sampler.size() == 3 && firstOf (sampler, 0) == tr ("Sample settings") && firstOf (sampler, 1) == tr ("Envelope / instrument settings")
                       && firstOf (sampler, 2) == tr ("Miscellaneous functions"),
                   sampler.joinIntoString (" / "));
            check ("Synth window: Plugin editor, Envelope / instrument settings, Miscellaneous functions",
                   synth.size() == 3 && firstOf (synth, 0) == tr ("Plugin editor") && firstOf (synth, 1) == tr ("Envelope / instrument settings")
                       && firstOf (synth, 2) == tr ("Miscellaneous functions"),
                   synth.joinIntoString (" / "));
            check ("3x Osc window: Plugin editor ... Miscellaneous functions last", osc.size() >= 2 && firstOf (osc, 0) == tr ("Plugin editor")
                                                                                     && firstOf (osc, osc.size() - 1) == tr ("Miscellaneous functions"),
                   osc.joinIntoString (" / "));
            bool once = true;
            for (const auto* list : { &sampler, &synth, &osc })
                for (int i = 0; i < list->size(); ++i)
                {
                    const auto title = firstOf (*list, i), tip = tipOf (*list, i);
                    once = once && tip.startsWith (title) && ! tip.fromFirstOccurrenceOf (title, false, false).contains (title);
                }
            check ("each tab's hint starts with its name, once", once, sampler.joinIntoString (" / "));
            check ("Sample settings' hint is FL's", tipOf (sampler, 0) == tr ("Sample settings"), tipOf (sampler, 0));
        }
        return result;
    }

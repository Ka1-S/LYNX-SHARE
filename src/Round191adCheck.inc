    // Round 191ad (0.1.35, Discord reports on 0.1.34). Included in the app class of Main.cpp; --round191adtest <report>
    // [<shots folder>] and --selftest "round191ad".
    //  A. "opening programs on patcher results in this": a built-in effect node of a Patcher opened a list of parameter
    //     sliders (Fruity Parametric EQ 2's 37 rows). It now opens the editor its kind has in a mixer slot
    //     (PatcherWindows::nodeOpensNativeEditor). For every effect kind that opens so: the node's window holds a native
    //     effect editor, titled "<name> - Patcher", paints, and a drag over its controls changes the node (the song's
    //     Patcher) and nothing in the mixer; in a mixer slot's Patcher and in a channel's. Edison, Newtone / Newtime, the
    //     Formula Controller and Facet EQ keep the parameter list. LYNX_FIX191AD=0 (fix191adNodeEditors off): EQ 2's node
    //     opens the list again (the check bites).
    //  B. Alt+wheel "so weirdly buggy, on trackpad": the Playlist's track heights under a trackpad's many small deltas, a
    //     fast swipe, momentum and turning back, in the Pattern layout (FL's zoom levels) and the Simple one; a wheel's
    //     notch the same as before. The same streams with the fix off (PlaylistComponent::fix191adWheel) must differ.
    juce::String round191adCheck (juce::String& log, const juce::File& shots = {})
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        if (shots != juce::File())
            shots.createDirectory();
        const auto keepNodes = PatcherWindows::fix191adNodeEditors;
        const auto keepWheel = PlaylistComponent::fix191adWheel;
        PatcherWindows::fix191adNodeEditors = true;
        PlaylistComponent::fix191adWheel = true;
        round191adPatcher (check, log, shots);
        round191adWheel (check, log);
        PatcherWindows::fix191adNodeEditors = keepNodes;
        PlaylistComponent::fix191adWheel = keepWheel;
        return result;
    }

    // ---- A: the Patcher's effect nodes
    // the native effect editor inside `c` (a tool window's content may be wrapped in a viewport), or nullptr
    static juce::Component* nativeEditorIn191ad (juce::Component& c)
    {
        if (lynx::tickNativeEffectEditor (c))
            return &c;
        for (auto* child : c.getChildren())
            if (auto* found = nativeEditorIn191ad (*child))
                return found;
        return nullptr;
    }

    template <typename Check>
    void round191adPatcher (Check& check, juce::String& log, const juce::File& shots)
    {
        using namespace lynx;
        // (on the heap: two engines in one frame, inside --selftest's own, outgrew a Windows main thread's 1 MB stack)
        const auto engineHolder = std::make_unique<AudioEngine> (false);
        auto& engine = *engineHolder;
        // a Patcher on insert 1's first slot (channel = false) or on a new channel (true) holding one effect node, cabled
        // between the host's input and output
        const auto setUp = [&] (EffectKind kind, bool channel) {
            auto song = Song::makeDefault();
            PatchNode node;
            node.effect = makeEffectSlot (kind);
            node.x = 200.0f, node.y = 150.0f;
            PatchWire in, out;
            in.to = 0;
            out.from = 0;
            if (channel)
            {
                ChannelDef ch;
                ch.instrument = InstrumentKind::patcher;
                ch.name = "Patcher";
                ch.patcher.nodes = { node };
                ch.patcher.wires = { in, out };
                song.channels.push_back (ch);
            }
            else
            {
                while (song.mixer.size() < 3)
                    song.mixer.emplace_back();
                auto slot = makeEffectSlot (EffectKind::patcher);
                slot.patcher.nodes = { node };
                slot.patcher.wires = { in, out };
                song.mixer[1].effects = { slot };
                song.mixer[2].effects = { makeEffectSlot (kind) }; // (the same effect in a mixer slot: what its editor edits there)
            }
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            return channel ? (int) engine.getSong().channels.size() - 1 : 1;
        };
        const auto nodeOf = [&] (bool channel, int index) -> const EffectSlot* {
            const auto& song = engine.getSong();
            const auto& doc = channel ? song.channels[(std::size_t) index].patcher : song.mixer[(std::size_t) index].effects[0].patcher;
            return doc.nodes.empty() ? nullptr : &doc.nodes[0].effect;
        };
        const auto keyOf = [] (bool channel, int index) {
            return (channel ? "patcher-ch-" + juce::String (index) : "patcher-fx-" + juce::String (index) + "-0") + "-node-0";
        };
        const auto mouseOn = [] (juce::Component& target, juce::Point<float> p, juce::Point<float> down) {
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target,
                                     &target, now, down, now, 1, false);
        };
        // drags up over a grid of points of the editor's body: true when the effect (`of`) changed
        const auto dragOver = [&] (juce::Component& editor, const std::function<const EffectSlot*()>& of) {
            const auto before = *of();
            const auto w = (float) editor.getWidth(), h = (float) editor.getHeight();
            for (int gy = 1; gy <= 5; ++gy)
                for (int gx = 1; gx <= 7; ++gx)
                {
                    const juce::Point<float> p (w * (float) gx / 8.0f, 40.0f + (h - 40.0f) * (float) gy / 6.0f); // (under the header)
                    editor.mouseDown (mouseOn (editor, p, p));
                    for (int k = 1; k <= 4; ++k)
                        editor.mouseDrag (mouseOn (editor, p.translated (0.0f, -12.0f * (float) k), p));
                    editor.mouseUp (mouseOn (editor, p.translated (0.0f, -48.0f), p));
                    juce::PopupMenu::dismissAllActiveMenus(); // (a click that opens a menu: closed again)
                    engine.dispatchPendingMessages();
                    if (of() == nullptr)
                        return false;
                }
            const auto* after = of();
            return after != nullptr && (after->params != before.params || after->state.vec() != before.state.vec() || after->enabled != before.enabled);
        };
        const auto dragAround = [&] (juce::Component& editor, bool channel, int index) {
            return dragOver (editor, [&] { return nodeOf (channel, index); });
        };
        // the same drags on the editor of the same effect in a mixer slot (insert 2): edited there?
        const auto mixerEdits = [&] () {
            auto editor = makeNativeEffectEditor (engine, 2, 0, 1.25f, 0);
            editor->setVisible (true);
            return dragOver (*editor, [&]() -> const EffectSlot* {
                const auto& m = engine.getSong().mixer;
                return m.size() > 2 && ! m[2].effects.empty() ? &m[2].effects[0] : nullptr;
            });
        };

        int opened = 0, native = 0, painted = 0, edited = 0, editedInMixer = 0, mixerSame = 0, kept = 0;
        juce::StringArray notNative, notEdited, wrongTitle, mixerChanged, onlyInMixer;
        for (int k = 0; k <= (int) lastEffectKind; ++k)
        {
            const auto kind = (EffectKind) k;
            const auto slot = makeEffectSlot (kind);
            if (slot.kind != kind || kind == EffectKind::plugin || kind == EffectKind::patcher)
                continue;
            const auto name = juce::String (effectInfo (kind).name);
            const auto index = setUp (kind, false);
            const auto mixerBefore = engine.getSong().mixer.size();
            PatcherWindows::openNodeEditor (engine, false, index, 0, 0);
            engine.dispatchPendingMessages();
            auto* window = findToolWindow (keyOf (false, index));
            if (! PatcherWindows::nodeOpensNativeEditor (slot))
            {
                // the kinds that keep the parameter list (or their own window: the pads, displays, Hardware Insert)
                if (window != nullptr && window->getContentComponent() != nullptr && nativeEditorIn191ad (*window->getContentComponent()) == nullptr)
                    ++kept;
                delete window;
                // (the displays and Big Clock / Tuner / NoteBook open in their own registries, holding this engine: closed
                // here, or a display's timer reads the engine after the check has gone)
                VisualWindows::closeAll();
                FlExtraWindows::closeAll();
                continue;
            }
            ++opened;
            auto* editor = window != nullptr && window->getContentComponent() != nullptr ? nativeEditorIn191ad (*window->getContentComponent()) : nullptr;
            if (editor == nullptr)
            {
                notNative.add (name);
                delete window;
                continue;
            }
            ++native;
            if (! window->getName().endsWith (" - " + tr ("Patcher")))
                wrongTitle.add (name + ": " + window->getName());
            {
                // (a software image: Windows' default is a Direct2D one, whose pixels read back empty here)
                juce::Image image (juce::Image::ARGB, juce::jmax (1, editor->getWidth()), juce::jmax (1, editor->getHeight()), true, juce::SoftwareImageType());
                juce::Graphics g (image);
                editor->paintEntireComponent (g, false);
                const auto a = image.getPixelAt (image.getWidth() / 3, image.getHeight() / 3), b = image.getPixelAt (image.getWidth() / 2, image.getHeight() / 2);
                if (editor->getWidth() > 100 && editor->getHeight() > 60 && (a.getAlpha() > 0 || b.getAlpha() > 0))
                    ++painted;
                if (shots != juce::File() && (kind == EffectKind::parametricEq || kind == EffectKind::fruityLimiter || kind == EffectKind::fruityDelay3 || kind == EffectKind::reeverb2))
                    savePng (shot::snapshot (*window->getContentComponent()), shots.getChildFile ("patcher-node-after-" + juce::String (k) + ".png").getFullPathName());
            }
            const auto nodeEdited = dragAround (*editor, false, index);
            if (nodeEdited)
                ++edited;
            else
                notEdited.add (name);
            // the mixer: the same inserts, the Patcher still in its slot, the plain copy on insert 2 untouched
            {
                const auto& song = engine.getSong();
                const auto fresh = makeEffectSlot (kind);
                if (song.mixer.size() == mixerBefore && song.mixer[(std::size_t) index].effects.size() == 1
                    && song.mixer[(std::size_t) index].effects[0].kind == EffectKind::patcher && song.mixer[2].effects.size() == 1
                    && song.mixer[2].effects[0].params == fresh.params && song.mixer[2].effects[0].state.vec() == fresh.state.vec())
                    ++mixerSame;
                else
                    mixerChanged.add (name);
            }
            delete window;
            // the same drags on the effect in a mixer slot (a fresh song: at its defaults again)
            setUp (kind, false);
            const auto inMixer = mixerEdits();
            if (inMixer)
                ++editedInMixer;
            if (inMixer && ! nodeEdited)
                onlyInMixer.add (name);
        }
        log << "A: " << opened << " effect kinds open a native editor in a Patcher, " << kept << " keep their own window or the list\n";
        check ("A1 every such node opens its native effect editor", opened > 60 && native == opened, juce::String (native) + "/" + juce::String (opened) + " " + notNative.joinIntoString (", "));
        check ("A2 its window is titled \"<name> - Patcher\"", wrongTitle.isEmpty(), wrongTitle.joinIntoString ("; "));
        check ("A3 each editor paints", painted == native, juce::String (painted) + "/" + juce::String (native));
        check ("A4 the same drags edit the node wherever they edit the effect in a mixer slot", onlyInMixer.isEmpty() && edited * 10 >= native * 8,
               "node " + juce::String (edited) + "/" + juce::String (native) + ", mixer " + juce::String (editedInMixer) + "; only in the mixer: " + onlyInMixer.joinIntoString (", ")
                   + "; neither: " + notEdited.joinIntoString (", "));
        check ("A5 the mixer keeps its inserts (edits reach the node only)", mixerSame == native, mixerChanged.joinIntoString (", "));
        check ("A6 Edison, Newtone, Newtime, Formula Controller, Facet EQ keep the parameter list",
               ! PatcherWindows::nodeOpensNativeEditor (makeEffectSlot (EffectKind::edison)) && ! PatcherWindows::nodeOpensNativeEditor (makeEffectSlot (EffectKind::newtone))
                   && ! PatcherWindows::nodeOpensNativeEditor (makeEffectSlot (EffectKind::formulaController))
                   && ! PatcherWindows::nodeOpensNativeEditor (makeEffectSlot (EffectKind::facetEq)) && kept > 0,
               "kept " + juce::String (kept));
        for (const auto kind : { EffectKind::parametricEq, EffectKind::fruityLimiter, EffectKind::fruityDelay3, EffectKind::reeverb2, EffectKind::grossBeat, EffectKind::fruityFilter })
            check ("A7 " + juce::String (effectInfo (kind).name) + ": edited from its node editor", ! notEdited.contains (juce::String (effectInfo (kind).name)) && ! notNative.contains (juce::String (effectInfo (kind).name)));

        // a channel's (generator) Patcher: the same editor
        {
            const auto index = setUp (EffectKind::parametricEq, true);
            PatcherWindows::openNodeEditor (engine, true, index, 0, 0);
            engine.dispatchPendingMessages();
            auto* window = findToolWindow (keyOf (true, index));
            auto* editor = window != nullptr && window->getContentComponent() != nullptr ? nativeEditorIn191ad (*window->getContentComponent()) : nullptr;
            check ("A8 a channel Patcher's Parametric EQ 2 node opens EQ 2's editor", editor != nullptr);
            check ("A9 ...and edits that node", editor != nullptr && dragAround (*editor, true, index));
            delete window;
        }
        // the switch off: 0.1.34's parameter list (the check bites); its picture for the shots
        {
            PatcherWindows::fix191adNodeEditors = false;
            const auto index = setUp (EffectKind::parametricEq, false);
            PatcherWindows::openNodeEditor (engine, false, index, 0, 0);
            engine.dispatchPendingMessages();
            auto* window = findToolWindow (keyOf (false, index));
            check ("A10 fix off (LYNX_FIX191AD=0): EQ 2's node opens the parameter list again",
                   window != nullptr && window->getContentComponent() != nullptr && nativeEditorIn191ad (*window->getContentComponent()) == nullptr);
            if (window != nullptr && window->getContentComponent() != nullptr && shots != juce::File())
                savePng (shot::snapshot (*window->getContentComponent()), shots.getChildFile ("patcher-node-before-eq2.png").getFullPathName());
            delete window;
            PatcherWindows::fix191adNodeEditors = true;
        }
        VisualWindows::closeAll();
        FlExtraWindows::closeAll();
    }

    // ---- B: Alt+wheel over the Playlist
    template <typename Check>
    void round191adWheel (Check& check, juce::String& log)
    {
        using namespace lynx;
        // (on the heap: two engines in one frame, inside --selftest's own, outgrew a Windows main thread's 1 MB stack)
        const auto engineHolder = std::make_unique<AudioEngine> (false);
        auto& engine = *engineHolder;
        {
            // the demo song with a clip on track 100: about 108 rows, taller than the view at any height, so the view can
            // scroll to hold the anchor (FL's Playlist always has 500 rows; with a few rows that all fit, nothing scrolls and
            // the rows grow down from the top, before and after this round)
            auto song = demos::make (1);
            if (! song.playlist.empty())
            {
                auto far = song.playlist[0];
                far.track = 100;
                song.playlist.push_back (far);
            }
            engine.setSong (std::move (song));
        }
        engine.dispatchPendingMessages();
        const auto alt = juce::ModifierKeys (juce::ModifierKeys::altModifier);
        struct Step
        {
            float dy;
            bool smooth, inertial;
        };
        struct Trace
        {
            std::vector<int> heights;   // the row's height after each event
            std::vector<double> drift;  // the anchor's drift from the gesture's start, px
            int startHeight = 0;
            double worstDrift = 0.0;
            int worstJump = 0;          // the largest change of the row height in one event, px
            bool offLevel = false;      // a height between FL's zoom levels (Pattern layout)
            double startAnchor = 0.0, endAnchor = 0.0; // the track + place under the pointer, first and last
            int tracks = 0;
        };
        // a fresh Playlist (Pattern or Simple), the pointer at y over the grid, then `steps`
        const auto run = [&] (bool simple, bool fix, int y, const std::vector<std::vector<Step>>& gestures) {
            PlaylistComponent::fix191adWheel = fix;
            auto playlist = std::make_unique<PlaylistComponent> (engine);
            playlist->setSimpleHeaders (simple);
            playlist->setLiveStyle (false);
            playlist->setBounds (0, 0, 1466, 930);
            playlist->setVisible (true);
            auto source = juce::Desktop::getInstance().getMainMouseSource();
            const juce::Point<float> at (1100.0f, (float) y);
            Trace t;
            t.startHeight = playlist->rowHeightForCheck();
            t.tracks = playlist->numTracksForSnapshot();
            t.startAnchor = playlist->anchorForCheck (y);
            int last = t.startHeight;
            for (const auto& gesture : gestures)
            {
                const auto start = playlist->anchorForCheck (y);
                for (const auto& s : gesture)
                {
                    juce::MouseWheelDetails wheel;
                    wheel.deltaX = 0.0f;
                    wheel.deltaY = s.dy;
                    wheel.isReversed = false;
                    wheel.isSmooth = s.smooth;
                    wheel.isInertial = s.inertial;
                    const auto now = juce::Time::getCurrentTime();
                    playlist->mouseWheelMove (juce::MouseEvent (source, at, alt, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, playlist.get(), playlist.get(), now, at, now, 0, false), wheel);
                    const auto h = playlist->rowHeightForCheck();
                    const auto now2 = playlist->anchorForCheck (y);
                    // the drift in px: the same track, how far its place under the pointer moved
                    const auto drift = (int) std::floor (now2) == (int) std::floor (start) ? std::abs (now2 - start) * h : 1000.0;
                    t.heights.push_back (h);
                    t.drift.push_back (drift);
                    t.worstDrift = std::max (t.worstDrift, drift);
                    t.worstJump = std::max (t.worstJump, std::abs (h - last));
                    if (! simple && (h - polish::minTrackHeight) % 2 != 0)
                        t.offLevel = true;
                    last = h;
                    t.endAnchor = now2;
                }
            }
            return t;
        };
        const auto repeat = [] (int n, Step s) { return std::vector<Step> ((std::size_t) n, s); };
        const auto tiny = 1.0f / 7.0f / 70.0f; // a 70th of a notch (a trackpad's few pixels)
        const auto describe = [] (const Trace& t) {
            return "start " + juce::String (t.startHeight) + " px, end " + juce::String (t.heights.empty() ? t.startHeight : t.heights.back())
                   + " px, worst jump " + juce::String (t.worstJump) + " px, worst drift " + juce::String (t.worstDrift, 2) + " px" + (t.offLevel ? ", off FL's levels" : "")
                   + " (anchor " + juce::String (t.startAnchor, 3) + " -> " + juce::String (t.endAnchor, 3) + ", " + juce::String (t.tracks) + " rows)";
        };
        const auto y = 520;

        // B1: wheel notches, Pattern layout: FL's 3 levels (6 px) a notch, the same before and after
        {
            const std::vector<std::vector<Step>> g { repeat (4, { 0.234f, false, false }) };
            const auto on = run (false, true, y, g), off = run (false, false, y, g);
            log << "B1 notches (Pattern) on: " << describe (on) << " | off: " << describe (off) << "\n";
            check ("B1 Pattern: a wheel notch is still FL's 3 levels (6 px), as before", on.heights == off.heights && on.heights.size() == 4
                       && on.heights.back() - on.startHeight == 24 && on.worstJump == 6, describe (on));
            check ("B1 ...the anchor holds (<= 1 px)", on.worstDrift <= 1.0, describe (on));
        }
        // B2: a trackpad's 210 small deltas (3 notches' worth), Pattern layout: FL's levels one at a time, 9 levels in all
        {
            const std::vector<std::vector<Step>> g { repeat (210, { tiny, true, false }) };
            const auto on = run (false, true, y, g), off = run (false, false, y, g);
            log << "B2 trackpad 210 x 1/70 notch (Pattern) on: " << describe (on) << " | off: " << describe (off) << "\n";
            check ("B2 Pattern trackpad: on FL's levels, a level (2 px) at most a step", ! on.offLevel && on.worstJump <= 2, describe (on));
            check ("B2 ...3 notches' worth = 9 levels (18 px), as 3 notches", on.heights.back() - on.startHeight == 18, describe (on));
            check ("B2 ...the anchor holds (<= 1 px)", on.worstDrift <= 1.0, describe (on));
            check ("B2 fix off: the same stream left FL's levels and the rows crept from the pointer (the check bites)", off.offLevel && off.worstDrift > 1.0, describe (off));
        }
        // B3: back and forth: 105 up, 105 down: the same height, the anchor back
        {
            std::vector<Step> g = repeat (105, { tiny, true, false });
            const auto down = repeat (105, { -tiny, true, false });
            g.insert (g.end(), down.begin(), down.end());
            const auto on = run (false, true, y, { g });
            log << "B3 up and back (Pattern): " << describe (on) << "\n";
            check ("B3 Pattern: up and back again ends where it started", on.heights.back() == on.startHeight && on.drift.back() <= 1.0, describe (on));
        }
        // B4: a fast macOS swipe (3 events of 2 notches' worth each, then 30 momentum events)
        {
            std::vector<Step> g = repeat (3, { 0.3f, true, false });
            const auto momentum = repeat (30, { 0.02f, true, true });
            g.insert (g.end(), momentum.begin(), momentum.end());
            const auto on = run (false, true, y, { g }), off = run (false, false, y, { g });
            log << "B4 fast swipe + momentum (Pattern) on: " << describe (on) << " | off: " << describe (off) << "\n";
            check ("B4 Pattern fast swipe: at most a notch's 3 levels (6 px) an event", on.worstJump <= 6, describe (on));
            check ("B4 ...the momentum after the fingers changes nothing", on.heights[2] == on.heights.back(), describe (on));
            check ("B4 fix off: the swipe jumped and the momentum went on (the check bites)", off.worstJump > 6 && off.heights[2] != off.heights.back(), describe (off));
        }
        // B5: Simple layout: notches x1.2 as before; a trackpad's small deltas: no jump over 2 px, the anchor holds, monotonic
        {
            const std::vector<std::vector<Step>> notches { repeat (3, { 0.234f, false, false }) };
            const auto on = run (true, true, y, notches), off = run (true, false, y, notches);
            log << "B5 notches (Simple) on: " << describe (on) << " | off: " << describe (off) << "\n";
            check ("B5 Simple: a wheel notch scales as before", on.heights == off.heights && on.heights.back() > on.startHeight, describe (on));
            const std::vector<std::vector<Step>> pad { repeat (280, { tiny, true, false }) };
            const auto padOn = run (true, true, y, pad);
            bool monotonic = true;
            for (std::size_t i = 1; i < padOn.heights.size(); ++i)
                monotonic = monotonic && padOn.heights[i] >= padOn.heights[i - 1];
            log << "B5 trackpad 280 x 1/70 notch (Simple): " << describe (padOn) << "\n";
            check ("B5 Simple trackpad: grows steadily (no step back, <= 2 px a step)", monotonic && padOn.worstJump <= 2 && padOn.heights.back() > padOn.startHeight, describe (padOn));
            check ("B5 ...the anchor holds (<= 1 px)", padOn.worstDrift <= 1.0, describe (padOn));
        }
        // B6: a Windows precision touchpad's pieces of a notch (WM_MOUSEWHEEL 10 / 120, gesture::normaliseWheel turns them
        // smooth): 36 pieces = 3 notches = 9 levels
        {
            const auto piece = gesture::normaliseWheel (0.0, gesture::windowsWheelNotch * 10.0 / 120.0, false, true);
            const std::vector<std::vector<Step>> g { repeat (36, { (float) piece.y, piece.smooth, false }) };
            const auto on = run (false, true, y, g);
            log << "B6 Windows touchpad 36 pieces of 10/120 (Pattern): " << describe (on) << "\n";
            check ("B6 Windows touchpad pieces: 3 notches' worth = 9 levels, a level at most a step, anchor held",
                   on.heights.back() - on.startHeight == 18 && on.worstJump <= 2 && ! on.offLevel && on.worstDrift <= 1.0, describe (on));
        }
        PlaylistComponent::fix191adWheel = true;
    }

    // --dragsweep192b <report.tsv> <fx | inst | main> [name filter, comma separated] [part/parts]  (round 192b)
    //
    // Every control with a value, in every native editor and every view of the main window, dragged with the mouse through its
    // window (ComponentPeer::handleMouseEvent: a press, moves, a release), and what the window then shows compared with the same
    // window painted anew. The window keeps its picture as a screen does: only what LYNX itself asks to be repainted changes in
    // it. Nothing here repaints anything before that picture is taken (the demo's drag did: a knob that stood still until the
    // mouse was let go looked right in every check).
    //
    // One line per control: window, state (stopped / playing, scrolled), the control's class, its hint, the verdict and pixels:
    //   ok       it moved with the mouse, nothing left unpainted
    //   stale    the value moved, the window kept old pixels (`stale` of them) until something else repainted it
    //   late     nothing moved while the button was down, the control changed at the release
    //   still    nothing moved, neither during the drag nor at the release (a value at its end, or a drag that sets nothing)
    //   click    as late, on a spot that is no slider and has no value to automate: a button, it acts at the release
    //   after    right while dragged, old pixels left after the release
    //   gone     the control went away under the drag (a page that rebuilds itself)
    //   covered  a window opened by an earlier control lies over it and could not be closed: not measured
    // Included in the app class of Main.cpp; a tool for a private X server, not part of --selftest.
    struct DragSweep192b
    {
        struct Window final : juce::Component
        {
            explicit Window (juce::Component& c) : content (c)
            {
                kept.setBounds (0, 0, juce::jmax (1, c.getWidth()), juce::jmax (1, c.getHeight()));
                setSize (kept.getWidth(), kept.getHeight());
                c.setTopLeftPosition (0, 0);
                kept.addAndMakeVisible (c);
                addAndMakeVisible (kept);
                kept.setBufferedToImage (true);
                setOpaque (true);
                setTopLeftPosition (0, 0);
                addToDesktop (juce::ComponentPeer::windowIsTemporary);
                setVisible (true);
            }
            ~Window() override
            {
                removeFromDesktop();
                kept.setBufferedToImage (false);
                kept.removeChildComponent (&content);
            }
            void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
            juce::Image shown() // what a screen would show now
            {
                juce::Image image (juce::Image::RGB, getWidth(), getHeight(), true, juce::SoftwareImageType());
                juce::Graphics g (image);
                paintEntireComponent (g, false);
                return image;
            }
            static void repaintTree (juce::Component& c) // (the Playlist and the Mixer keep pictures of their own inside)
            {
                c.repaint();
                for (auto* child : c.getChildren())
                    repaintTree (*child);
            }
            juce::Image anew()
            {
                repaintTree (kept);
                return shown();
            }
            juce::Component kept;
            juce::Component& content;
        };

        struct Control
        {
            juce::Component::SafePointer<juce::Component> component;
            juce::Point<int> at; // in the component
            juce::String hint, type;
            bool value = false; // a slider, or a spot with a value that can be automated
        };

        lynx::AudioEngine* engine = nullptr;
        std::function<void()> runDevice; // empty: stopped
        std::function<void()> uncover;   // closes what a control before this one opened over the rest (the main window)
        juce::File report, shots;
        juce::String rows { "window\tstate\tclass\tcontrol\tverdict\tmoved\tstale\tafter\n" };
        std::map<juce::String, int> counts;
        juce::int64 clock = juce::Time::currentTimeMillis();
        int failuresPictured = 0;
        std::set<juce::String> headersSeen;

        void pump (int ms, bool held = false, bool playing = true)
        {
            // (`held`: LYNX asks the modifiers now and then whether the button is still down; no real button is)
            std::optional<SlowHost191p::HeldButton> button;
            if (held)
                button.emplace();
            const auto hold = [&button] {
                if (button)
                    button->hold();
            };
            for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < (juce::uint32) ms;)
            {
                hold();
                if (playing && runDevice)
                    runDevice();
                engine->dispatchPendingMessages();
               #if JUCE_LINUX || JUCE_WINDOWS
                for (int i = 0; i < 64; ++i)
                {
                    hold();
                    if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
                        break;
                }
               #endif
                juce::Thread::sleep (3);
            }
        }

        // pixels that differ, those marked in `noise` left out (meters, a playhead: what moves by itself)
        static int different (const juce::Image& a, const juce::Image& b, const std::vector<std::uint8_t>* noise = nullptr, juce::Rectangle<int>* where = nullptr,
                              std::vector<std::uint8_t>* mark = nullptr, bool subpixel = false)
        {
            // (`subpixel`: a shape less than one pixel beside its place, as the song position's thumb while it plays, is no stale
            // picture: each pixel's colour is then looked for beside it too, in both pictures)
            const auto beside = [] (const juce::Image::BitmapData& in, int x, int y, const juce::uint8* wanted) {
                for (int c = 0; c < 3; ++c)
                {
                    int low = 255, high = 0;
                    for (int j = juce::jmax (0, y - 1); j <= juce::jmin (in.height - 1, y + 1); ++j)
                        for (int i = juce::jmax (0, x - 1); i <= juce::jmin (in.width - 1, x + 1); ++i)
                        {
                            const auto v = (int) in.getPixelPointer (i, j)[c];
                            low = juce::jmin (low, v);
                            high = juce::jmax (high, v);
                        }
                    if (wanted[c] < low - 4 || wanted[c] > high + 4)
                        return false;
                }
                return true;
            };
            const juce::Image::BitmapData pa (a, juce::Image::BitmapData::readOnly), pb (b, juce::Image::BitmapData::readOnly);
            const auto w = juce::jmin (pa.width, pb.width), h = juce::jmin (pa.height, pb.height);
            int n = 0, left = w, right = -1, top = h, bottom = -1;
            for (int y = 0; y < h; ++y)
            {
                const auto *la = pa.getLinePointer (y), *lb = pb.getLinePointer (y);
                if (std::memcmp (la, lb, (std::size_t) (w * pa.pixelStride)) == 0)
                    continue;
                for (int x = 0; x < w; ++x)
                {
                    const auto *p = la + x * pa.pixelStride, *q = lb + x * pb.pixelStride;
                    if (std::abs (p[0] - q[0]) + std::abs (p[1] - q[1]) + std::abs (p[2] - q[2]) <= 12) // (an edge of a repainted part may be a shade off)
                        continue;
                    if (subpixel && beside (pa, x, y, q) && beside (pb, x, y, p))
                        continue;
                    const auto at = (std::size_t) (y * w + x);
                    if (mark != nullptr)
                        (*mark)[at] = 1;
                    if (noise != nullptr && (*noise)[at] != 0)
                        continue;
                    ++n;
                    left = std::min (left, x); right = std::max (right, x); top = std::min (top, y); bottom = std::max (bottom, y);
                }
            }
            if (where != nullptr)
                *where = n > 0 ? juce::Rectangle<int> (left, top, right - left + 1, bottom - top + 1) : juce::Rectangle<int>();
            return n;
        }

        static juce::String className (const juce::Component& c)
        {
            auto name = juce::String (typeid (c).name());
           #if JUCE_LINUX
            int status = 0;
            if (auto* text = abi::__cxa_demangle (typeid (c).name(), nullptr, nullptr, &status))
            {
                name = juce::String (text).replace ("lynx::", "").replace ("(anonymous namespace)::", "");
                std::free (text);
            }
           #endif
            return name;
        }

        // every control with a value the window shows: a slider, or a spot whose hint has a value or can be automated
        std::vector<Control> controlsOf (Window& window) const
        {
            struct Found { Control c; std::vector<juce::Point<int>> points; };
            std::vector<Found> found;
            for (int y = 3; y < window.getHeight(); y += 6)
                for (int x = 3; x < window.getWidth(); x += 6)
                {
                    auto* c = window.getComponentAt (x, y);
                    if (c == nullptr || c == &window || c == &window.kept || ! c->isEnabled())
                        continue;
                    if (dynamic_cast<juce::Button*> (c) != nullptr || dynamic_cast<juce::ComboBox*> (c) != nullptr || dynamic_cast<juce::TextEditor*> (c) != nullptr
                        || dynamic_cast<juce::ScrollBar*> (c) != nullptr)
                        continue;
                    if (auto* slider = c->findParentComponentOfClass<juce::Slider>()) // (its value box)
                        c = slider;
                    const auto local = c->getLocalPoint (&window, juce::Point<int> (x, y));
                    const auto hint = lynx::ui::hintFor (c, local);
                    auto* source = dynamic_cast<lynx::modring::TargetSource*> (c);
                    const auto target = source != nullptr ? source->modTargetAt (local) : lynx::modring::taggedTarget (*c);
                    if (dynamic_cast<juce::Slider*> (c) == nullptr && hint.value.isEmpty() && ! hint.automatable && ! target)
                        continue;
                    auto name = hint.text.upToFirstOccurrenceOf ("\n", false, false).replaceCharacter ('\t', ' ').substring (0, 90);
                    if (target)
                        name << " [" << (int) target->kind << "/" << target->index << "/" << target->slot << "/" << target->param << "]";
                    auto it = std::find_if (found.begin(), found.end(), [&] (const Found& f) { return f.c.component == c && f.c.hint == name; });
                    if (it == found.end())
                        it = found.insert (found.end(), Found { Control { c, local, name, className (*c), dynamic_cast<juce::Slider*> (c) != nullptr || target }, {} });
                    it->points.push_back (local);
                }
            std::vector<Control> out;
            std::map<juce::String, int> alike; // (the fourth strip's fader is the first one's code)
            for (auto& f : found)
            {
                juce::Point<int> sum;
                for (const auto& p : f.points)
                    sum += p;
                const auto centre = sum / (int) f.points.size();
                f.c.at = *std::min_element (f.points.begin(), f.points.end(), [centre] (auto a, auto b) { return a.getDistanceSquaredFrom (centre) < b.getDistanceSquaredFrom (centre); });
                // (a Mixer fader is taken by its cap; a press on the rail beside it moves the cap there step by step)
                if (auto* strips = dynamic_cast<lynx::MixerStrips*> (f.c.component.getComponent()); strips != nullptr && f.c.hint.contains (" - Volume - "))
                    for (int t = 0; t < (int) engine->getSong().mixer.size(); ++t)
                        if (const auto cap = strips->faderCapForSnapshot (t); cap.getX() - 2 <= f.c.at.x && f.c.at.x < cap.getRight() + 2)
                        {
                            f.c.at = cap.getCentre();
                            f.c.value = true;
                        }
                if (dynamic_cast<juce::Slider*> (f.c.component.getComponent()) == nullptr
                    && ++alike[f.c.type + "|" + f.c.hint.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ ")] > 3)
                    continue;
                out.push_back (f.c);
            }
            return out;
        }

        void send (Window& window, juce::Point<float> at, bool down)
        {
            if (auto* peer = window.getPeer())
                peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, at * window.getDesktopScaleFactor(),
                                        down ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) : juce::ModifierKeys(),
                                        juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, clock += 16);
        }

        void picture (const juce::Image& image, juce::Rectangle<int> area, const juce::String& name) const
        {
            if (auto out = shots.getChildFile (juce::File::createLegalFileName (name) + ".png").createOutputStream())
                juce::PNGImageFormat().writeImageToStream (image.getClippedImage (area.expanded (60).getIntersection (image.getBounds())), *out);
        }

        void dragOne (Window& window, const Control& control, const juce::String& windowName, const juce::String& state)
        {
            if (control.component == nullptr || ! control.component->isShowing())
                return;
            const auto saved = engine->getSong();
            const auto start = window.getLocalPoint (control.component.getComponent(), control.at).toFloat();
            const auto free = [&] {
                auto* c = window.getComponentAt (start.roundToInt());
                return control.component != nullptr && c != nullptr && (c == control.component || control.component->isParentOf (c));
            };
            if (! free() && uncover)
            {
                uncover();
                // (a control before this one brought its own window to the front: this one's comes forward again)
                for (auto* c = control.component.getComponent(); c != nullptr; c = c->getParentComponent())
                    if (dynamic_cast<lynx::Workspace*> (c->getParentComponent()) != nullptr)
                        c->toFront (false);
                pump (60);
            }
            if (! free())
            {
                if (control.component != nullptr)
                {
                    ++counts["covered"];
                    rows << windowName << "\t" << state << "\t" << control.type << "\t" << control.hint << "\tcovered\t0\t0\t0\n";
                }
                return;
            }
            clock += 2000; // (never a double-click with the control before it)
            send (window, start, false);
            pump (50);
            // what moves by itself while nothing is touched
            std::vector<std::uint8_t> noise ((std::size_t) (window.getWidth() * window.getHeight()), 0);
            const auto idle = window.anew();
            pump (120);
            const auto before = window.anew();
            different (idle, before, nullptr, nullptr, &noise);

            juce::String verdict = "ok";
            int moved = 0, stale = 0, after = 0;
            juce::Rectangle<int> where;
            juce::Image shown, right;
            send (window, start, true);
            pump (50, true);
            const auto pressed = window.anew();
            auto at = start;
            for (const auto direction : { -1.0f, 1.0f }) // (up, then well below the start: one of the two is not the value's end)
            {
                const auto steps = direction < 0.0f ? 6 : 12;
                const auto last = direction < 0.0f ? window.shown() : right;
                for (int i = 0; i < steps && control.component != nullptr; ++i)
                {
                    at += { -direction * 1.0f, direction * 5.0f };
                    send (window, at, true);
                    pump (12, true);
                }
                // the device stands still from here, so that the two pictures show the same moment
                for (int k = 0; k < 6; ++k)
                {
                    pump (40, true, false);
                    shown = window.shown();
                    if (different (last, shown, &noise) > 0)
                        break;
                }
                right = window.anew();
                const auto again = window.anew(); // (a view that paints itself differently each time is no stale picture)
                std::vector<std::uint8_t> mask (noise);
                different (right, again, nullptr, nullptr, &mask);
                moved = juce::jmax (moved, different (pressed, right, &mask));
                juce::Rectangle<int> spot;
                if (const auto n = different (shown, right, &mask, &spot, nullptr, true); n > stale)
                {
                    stale = n;
                    where = spot;
                    if (n > 4 && shots != juce::File() && failuresPictured < 400)
                    {
                        ++failuresPictured;
                        const auto name = windowName + "-" + state + "-" + control.hint.substring (0, 40) + "-" + juce::String (direction < 0.0f ? "up" : "down");
                        picture (shown, where, name + "-shown");
                        picture (right, where, name + "-right");
                    }
                }
            }
            // (a value of two or three steps needs a longer way than the 60 pixels above)
            for (const auto direction : { -1.0f, 1.0f })
                for (int i = 0; i < 24 && moved <= 10 && control.value && control.component != nullptr; ++i)
                {
                    at.y += direction * (direction < 0.0f ? 10.0f : 20.0f);
                    send (window, at, true);
                    pump (12, true);
                    if (i % 6 == 5)
                    {
                        pump (40, true, false);
                        shown = window.shown();
                        right = window.anew();
                        moved = juce::jmax (moved, different (pressed, right, &noise));
                        if (const auto n = different (shown, right, &noise, &where, nullptr, true); n > stale)
                            stale = n;
                    }
                }
            send (window, at, false);
            juce::ModifierKeys::currentModifiers = {};
            pump (150);
            for (int k = 0; k < 20 && juce::PopupMenu::dismissAllActiveMenus(); ++k) // (gone before the next control: a menu takes the clicks meant for it)
            {
                verdict = "menu";
                pump (40);
            }
            if (auto* modal = juce::ModalComponentManager::getInstance(); modal->getNumModalComponents() > 0)
            {
                modal->cancelAllModalComponents();
                pump (50);
                verdict = "modal";
            }
            if (control.component == nullptr)
                verdict = "gone";
            pump (60, false, false);
            const auto rest = window.shown(), restRight = window.anew();
            juce::Rectangle<int> restSpot;
            after = different (rest, restRight, &noise, &restSpot, nullptr, true);
            if (after > 4 && failuresPictured < 400)
            {
                ++failuresPictured;
                const auto name = windowName + "-" + state + "-" + control.hint.substring (0, 40) + "-after";
                picture (rest, restSpot, name + "-shown");
                picture (restRight, restSpot, name + "-right");
            }
            // (held against the picture before the press, the pointer over the control in both)
            send (window, start, false);
            pump (60);
            const auto changedAtRelease = different (before, window.anew(), &noise);
            if (verdict == "ok")
                verdict = stale > 4 ? "stale" : moved <= 10 ? (changedAtRelease > 10 ? (control.value ? "late" : "click") : "still") : after > 4 ? "after" : "ok";
            ++counts[verdict];
            rows << windowName << "\t" << state << "\t" << control.type << "\t" << control.hint << "\t" << verdict << "\t" << moved << "\t" << stale
                 << "\t" << after << (stale > 4 ? "\t" + where.toString() : juce::String()) << "\n";
            engine->editSong ([&saved] (lynx::Song& s) { s = saved; }, false);
            pump (40);
        }

        void sweep (Window& window, const juce::String& windowName, const juce::String& state)
        {
            pump (250);
            const auto controls = controlsOf (window);
            for (const auto& c : controls)
            {
                // (the plugin window's own header, the same in every editor: once is enough)
                static const juce::StringArray header { "Undo this plugin's last change", "Redo this plugin's change", "Setting A: compare two settings (A / B)",
                                                        "Setting B: compare two settings (A / B)", "Presets: factory presets, your presets, save", "Previous preset", "Next preset" };
                if (! c.value && header.contains (c.hint) && ! headersSeen.insert (c.hint).second)
                    continue;
                dragOne (window, c, windowName, state);
            }
            rows << "# " << windowName << "\t" << state << "\t" << (int) controls.size() << " controls\n";
            write();
        }

        void write() const
        {
            juce::String summary = "# ";
            for (const auto& [verdict, n] : counts)
                summary << verdict << " " << n << "  ";
            report.replaceWithText (rows + summary + "\n");
        }
    };

    bool runDragSweep192b (const juce::File& report, const juce::String& what, const juce::String& filter, const juce::String& partText = {})
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        ui::installSliderContract();
        const juce::ScopedValueSetter<bool> showing (ui::showingForShots(), true);
        const auto names = juce::StringArray::fromTokens (filter == "-" ? juce::String() : filter, ",", {});
        // `partText` "2/6": every sixth editor from the second (the sweep mostly waits for LYNX's own timers: parts run side by side)
        const auto parts = juce::jmax (1, partText.fromFirstOccurrenceOf ("/", false, false).getIntValue()), part = juce::jmax (1, partText.getIntValue());
        int editorsSeen = 0;
        const auto wanted = [&] (const juce::String& name) {
            if (names.size() > 0 && ! names.contains (name, true))
                return false;
            return what == "main" || editorsSeen++ % parts == part - 1;
        };
        DragSweep192b sweep;
        sweep.report = report;
        sweep.shots = report.getSiblingFile (report.getFileNameWithoutExtension() + "-shots");
        sweep.shots.createDirectory();
        const auto drag = [&sweep] (AudioEngine& e, juce::Component* editor, const juce::String& name) {
            if (editor == nullptr)
            {
                sweep.rows << "# " << name << "\tno editor\n";
                return;
            }
            sweep.engine = &e;
            editor->setVisible (true);
            e.dispatchPendingMessages();
            DragSweep192b::Window window (*editor);
            sweep.sweep (window, name, "stopped");
        };

        if (what == "fx")
            for (int k = 0; k <= (int) lastEffectKind; ++k)
            {
                const auto kind = (EffectKind) k;
                const auto name = juce::String::fromUTF8 (effectInfo (kind).name != nullptr ? effectInfo (kind).name : "?");
                if (kind == EffectKind::plugin || kind == EffectKind::parallel || kind == EffectKind::hardwareInsert || ! wanted (name))
                    continue;
                auto slot = natives::newEffect (kind, flStudioAccess());
                if (! slot)
                {
                    sweep.rows << "# " << name << "\tneeds FL Studio\n";
                    continue;
                }
                AudioEngine offline (false);
                auto song = Song::makeDefault();
                song.mixer.resize (2);
                song.mixer[1].effects.assign (1, *slot);
                offline.setSong (std::move (song));
                offline.dispatchPendingMessages();
                auto editor = kind == EffectKind::facetEq ? makeFacetEqEditor (offline, 1, 0, false)
                              : ProEditorWindows::handles (kind) && ! (kind == EffectKind::ember && slot->params[(std::size_t) mixsuite::ember::voicing] > 0.5f)
                                  ? makeProEditor (offline, 1, 0, false) : makeNativeEffectEditor (offline, 1, 0, 1.0f, 0);
                drag (offline, editor.get(), name);
            }
        else if (what == "inst")
        {
            std::vector<std::pair<juce::String, ChannelDef>> channels;
            for (const auto& [name, kind] : std::vector<std::pair<const char*, InstrumentKind>> { { "LYNX Synth", InstrumentKind::synth }, { "Kick", InstrumentKind::kick } })
            {
                ChannelDef c;
                c.name = name;
                c.instrument = kind;
                channels.push_back ({ name, c });
            }
            for (const auto& e : natives::instrumentEngines())
            {
                auto c = natives::makeChannel (e.kind, flStudioAccess());
                if (! c)
                    c = banks::defaultChannel (e.kind, e.name);
                if (c)
                    channels.push_back ({ e.name, *c });
                else if (part == 1)
                    sweep.rows << "# " << e.name << "\tneeds FL Studio\n";
            }
            for (const auto& [name, channel] : channels)
            {
                const auto mine = wanted (name);
                for (int tab = 0; tab < 3; ++tab)
                {
                    if (! mine || (tab > 0 && name != "LYNX Synth" && name != "Sampler")) // (the tabs after the first are the same for all)
                        continue;
                    AudioEngine offline (false);
                    Song song;
                    song.mixer = Song::defaultMixer (2);
                    song.channels.push_back (channel);
                    song.patterns.emplace_back();
                    offline.setSong (std::move (song));
                    offline.dispatchPendingMessages();
                    auto frame = makeChannelFrame (offline, 0, tab);
                    drag (offline, frame.get(), name + (tab > 0 ? " tab " + juce::String (tab + 1) : juce::String()));
                }
            }
        }
        else if (what == "main")
        {
            constexpr int block = 512;
            SlowHost191p::Device device (block);
            AudioEngine e (true, -1, false, true);
            auto song = Song::makeDefault();
            song.mode = PlayMode::song;
            song.linkTracksToMixer = true;
            while (song.channels.size() < 24)
                song.channels.push_back (song.channels[song.channels.size() % 4]);
            while (song.mixer.size() < 40)
                song.mixer.emplace_back();
            song.playlistTracks.resize (20);
            for (int t = 0; t < 20; ++t)
            {
                song.playlistTracks[(std::size_t) t].mode = PlaylistTrackMode::audio;
                song.playlistTracks[(std::size_t) t].mixerTrack = t + 1;
            }
            song.patterns.resize (1);
            song.patterns[0].lengthTicks = 64 * ppq;
            for (int n = 0; n < 32; ++n)
            {
                Note note;
                note.channel = n % 4;
                note.key = 48 + n;
                note.start = n * 2 * ppq;
                note.length = ppq;
                song.patterns[0].notes.push_back (note);
            }
            song.playlist.clear();
            for (int t = 0; t < 3; ++t)
            {
                Clip clip;
                clip.track = t;
                clip.start = t * 4 * ppq;
                clip.length = 64 * ppq;
                song.playlist.push_back (clip);
            }
            // some controls automated, some not: the first channel's and the third insert's volume and pan
            for (const auto& target : { AutomationTarget { AutomationTargetKind::channelVolume, 0, 0, 0 }, AutomationTarget { AutomationTargetKind::channelPan, 0, 0, 0 },
                                        AutomationTarget { AutomationTargetKind::mixerVolume, 3, 0, 0 }, AutomationTarget { AutomationTargetKind::mixerPan, 3, 0, 0 } })
            {
                Automation a;
                a.name = "Ramp";
                a.target = target;
                a.points = { { 0, 0.2f, 0.0f }, { 256 * ppq, 0.8f, 0.0f } };
                Clip clip;
                clip.kind = ClipKind::automation;
                clip.automation = (int) song.automations.size();
                clip.track = 5 + clip.automation;
                clip.length = 256 * ppq;
                song.automations.push_back (a);
                song.playlist.push_back (clip);
            }
            e.setSong (std::move (song));
            auto& callback = e.deviceCallback();
            callback.audioDeviceAboutToStart (&device);
            std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
            float* outs[] = { l.data(), r.data() };
            const juce::AudioIODeviceCallbackContext context;
            const auto run = [&] { callback.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, block, context); };
            sweep.engine = &e;
            {
                MainComponent ui (e, false);
                ui.setSize (1600, 900);
                e.dispatchPendingMessages();
                ui.waitForBrowserForSnapshot();
                sweep.uncover = [&ui] { ui.runActionForSnapshot ("view.closePluginWindows"); };
                DragSweep192b::Window window (ui);
                run();
                const auto views = [&] (const juce::String& state) {
                    const std::pair<int, const char*> tabs[] = { { 0, "rack" }, { 1, "piano roll" }, { 2, "playlist" }, { 3, "mixer" } };
                    for (const auto& [tab, name] : tabs)
                        if (wanted (name))
                            for (const auto scrolled : { false, true })
                            {
                                ui.selectTabForSnapshot (tab);
                                e.dispatchPendingMessages();
                                if (tab == 0)
                                    ui.scrollRackForSnapshot (scrolled ? 150 : 0);
                                else if (tab == 3)
                                    ui.getMixerForSnapshot().scrollForCheck ({ scrolled ? 400 : 0, 0 });
                                else if (tab == 2)
                                    ui.getPlaylistForSnapshot().setViewForSnapshot (120.0, scrolled ? 4 : 0, scrolled ? 3 : 0);
                                else if (scrolled)
                                    continue;
                                sweep.sweep (window, name, state + (scrolled ? ", scrolled" : ""));
                            }
                    for (const auto style : { layoutstyle::Style::clipLaunch, layoutstyle::Style::simple })
                    {
                        const juce::String name = style == layoutstyle::Style::clipLaunch ? "clip-launch" : "simple";
                        if (! wanted (name))
                            continue;
                        ui.selectTabForSnapshot (2);
                        ui.setLayoutStyle (style);
                        e.dispatchPendingMessages();
                        if (auto* simple = ui.getSimpleWorkflowForSnapshot(); simple != nullptr && style == layoutstyle::Style::simple)
                            simple->hideChooser();
                        ui.resized();
                        sweep.sweep (window, name, state);
                        ui.setLayoutStyle (layoutstyle::Style::pattern);
                        e.dispatchPendingMessages();
                    }
                };
                views ("stopped");
                e.play();
                sweep.runDevice = [&] { run(); };
                views ("playing");
                sweep.runDevice = {};
                sweep.uncover = {};
                e.stop();
            }
            callback.audioDeviceStopped();
        }
        else
            return false;
        sweep.write();
        return sweep.counts["stale"] == 0 && sweep.counts["late"] == 0 && sweep.counts["after"] == 0;
    }

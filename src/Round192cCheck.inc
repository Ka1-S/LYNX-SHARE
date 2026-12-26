    // Round 192c (0.1.36): the faults of Helix's page found while it was redesigned (NOTES: helix036_192c/PROPOSAL.md).
    // Included in the app class of Main.cpp; --round192ctest <report> and --selftest "round192c". Opens no window: the
    // channel window's page and the Device View's card are made off-screen, driven by their own mouse handlers and compared
    // as pictures.
    //  1. Drive and Morph of both filters are on the device in the channel window (they were laid out 0 px high);
    //  2. the envelope and LFO boxes turn as their values are heard: times and rates over their decades, Amp Sustain in dB
    //     (they were linear: one pixel of Decay was 0.1 s); reset gives the default to the bit;
    //  3. the matrix has the fine drag (Ctrl), Alt+click resets a cell;
    //  4. the envelopes' squares and the filters' numbered dots move with the mouse;
    //  5. the filter picture follows what plays: Filter+'s types, Morph, Split;
    //  6. / 7. a control without effect is dimmed: Slope, Type and Circuit under a Filter+ type, Drive on the Clean circuit,
    //     Unison+ while Unison is None, Voices while Unison+ sets the count;
    //  8. every control that takes a modulation source shows it: while the source hangs over it and after the drop;
    //  9. the LFO's Attack says its name;
    // 10. the Modern effect's "Fold" is the wave fold in every language, not the menus' fold / unfold;
    // (1 ... 10 on the page before the new one, which can still be opened)
    // 11. the frame of the new page (HelixPage.inc): calm for a new Helix, a section opens itself for what is at work inside,
    //     no preset hides a value of its own;
    // 12. its Sound page (step 3): a source or a filter that is off says so and one click switches it on; one Voices knob for
    //     the engine's two counts; the preset's name, list and steps; the macros named after what they move; every parameter
    //     and every modulation source reachable; no text cut in 15 languages; colours that can be read in every theme; older
    //     projects and all presets sound the same after looking;
    // and nothing is written by looking: every preset through every view, and every control pressed without a move.
    // `shots`: a folder for pictures of the new page (--round192ctest <report> <folder>)
    juce::String round192cCheck (juce::String& log, const juce::File& shots = {})
    {
        using namespace lynx;
        namespace w = wt;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto languageWas = i18n::current();
        i18n::apply ("en");
        const auto pageWas = helixcards::useNewPage (false);

        AudioEngine offline (false);
        using Values = std::vector<std::pair<int, double>>;
        // the channel: a new Helix with these values changed, no modulation but what they ask for
        const auto load = [&offline] (const Values& values) {
            offline.editSong ([&values] (Song& s) {
                if (s.channels.empty())
                    s.channels.resize (1);
                ChannelDef c;
                c.instrument = InstrumentKind::helix;
                c.name = "Helix";
                c.mixerTrack = s.channels[0].mixerTrack;
                c.modelParams = helixDefaults();
                for (int row = 0; row < w::allTargetCount; ++row)
                    for (int src = 0; src < w::allSourceCount; ++src)
                        c.modelParams[(std::size_t) w::cellIndex (row, src)] = 0.0f;
                for (const auto& [index, v] : values)
                    c.modelParams[(std::size_t) index] = (float) v;
                s.channels[0] = c;
            }, false);
            offline.dispatchPendingMessages();
        };
        const auto stored = [&offline] (int index) { return (double) offline.getSong().channels[0].modelParams[(std::size_t) index]; };
        const auto allStored = [&offline] {
            const auto& c = offline.getSong().channels[0];
            return std::make_pair (std::vector<float> (c.modelParams.begin(), c.modelParams.end()), c.pluginState.vec());
        };
        const auto locate = [] (Song& s) -> ChannelDef* { return s.channels.empty() ? nullptr : &s.channels[0]; };
        const auto makePage = [&] {
            auto p = makeHelixEditor (offline, locate, 0);
            offline.dispatchPendingMessages();
            return p;
        };
        const auto makeCard = [&] {
            auto c = makeHelixDevice (offline, 0);
            c->setSize (helixDeviceWidth, helixDeviceHeight);
            offline.dispatchPendingMessages();
            return c;
        };
        // the shown component with this ID / whose class has this name / whose tooltip starts so
        const auto find = [] (juce::Component& root, const std::function<bool (juce::Component&)>& is) {
            juce::Component* found = nullptr;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (found == nullptr && child->isVisible() && is (*child))
                        found = child;
                    if (found == nullptr && child->isVisible())
                        walk (*child);
                }
            };
            walk (root);
            return found;
        };
        const auto control = [&] (juce::Component& root, int index) {
            return find (root, [id = "helix." + juce::String (index)] (juce::Component& c) { return c.getComponentID() == id; });
        };
        const auto named = [&] (juce::Component& root, const char* className) {
            return find (root, [className] (juce::Component& c) { return juce::String (typeid (c).name()).contains (className); });
        };
        const auto tipped = [&] (juce::Component& root, const juce::String& start) {
            return find (root, [start] (juce::Component& c) {
                auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c);
                return t != nullptr && t->getTooltip().startsWith (start);
            });
        };
        // the mouse: a press, moves of a few pixels each, the release
        const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
        const auto drag = [&left] (juce::Component& c, juce::Point<float> from, juce::Point<float> by, juce::ModifierKeys held = {}) {
            const auto source = juce::Desktop::getInstance().getMainMouseSource();
            const auto now = juce::Time::getCurrentTime();
            const juce::ModifierKeys mods (held.getRawFlags() | left.getRawFlags());
            const auto event = [&] (juce::Point<float> p, juce::ModifierKeys m) {
                return juce::MouseEvent (source, p, m, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, from, now, 1, p != from);
            };
            c.mouseDown (event (from, mods));
            constexpr int moves = 6;
            if (! by.isOrigin())
                for (int i = 1; i <= moves; ++i)
                    c.mouseDrag (event (from + by * ((float) i / (float) moves), mods));
            c.mouseUp (event (from + by, held));
        };
        const auto centre = [] (juce::Component& c) { return c.getLocalBounds().toFloat().getCentre(); };
        const juce::ModifierKeys fine (juce::ModifierKeys::commandModifier); // (Ctrl; Cmd on a Mac)
        // pictures: how many pixels of two of them differ (−1: another size)
        const auto shot = [] (juce::Component& c, std::optional<juce::Rectangle<int>> area = {}) {
            return c.createComponentSnapshot (area.value_or (c.getLocalBounds()));
        };
        const auto differing = [] (const juce::Image& a, const juce::Image& b) {
            if (a.getBounds() != b.getBounds())
                return -1;
            int n = 0;
            for (int y = 0; y < a.getHeight(); ++y)
                for (int x = 0; x < a.getWidth(); ++x)
                {
                    const auto p = a.getPixelAt (x, y), q = b.getPixelAt (x, y);
                    n += std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue()) > 24 ? 1 : 0;
                }
            return n;
        };
        const auto within = [] (double v, double lo, double hi) { return v >= lo && v <= hi; };
        const auto about = [] (double v, double want, double tolerance) { return std::abs (v - want) <= tolerance; };
        const auto text = [] (double v) { return juce::String (v, 4); };
        const auto u8 = [] (const std::string& t) { return utf8text::toJuce (t); };
        const auto nameOf = [&u8] (int index) { // ("Filter 1 Drive")
            const auto* p = findEngineParam (helixEngineParams(), index);
            return p != nullptr ? u8 (p->name) : juce::String (index);
        };
        const auto F = [] (int k, int field) { return w::filterBase (k) + field; };
        const auto X = [] (int i) { return w::extBase + i; };

        // ---- 1. Drive and Morph in the channel window: inside the device, none over another control
        {
            load ({});
            auto page = makePage();
            auto* panel = named (*page, "HelixPanel");
            check ("1 the device is there", panel != nullptr);
            juce::StringArray bad;
            for (int k = 0; k < 2 && panel != nullptr; ++k)
                for (const int field : { w::flt::drive, w::flt::morph })
                {
                    const auto name = nameOf (F (k, field));
                    auto* c = control (*panel, F (k, field));
                    if (c == nullptr || c->getWidth() < 24 || c->getHeight() < 24 || ! panel->getLocalBounds().contains (c->getBounds()))
                    {
                        bad.add (name + (c != nullptr ? " at " + c->getBounds().toString() : juce::String (" missing")));
                        continue;
                    }
                    for (auto* other : panel->getChildren())
                        if (other != c && other->isVisible() && other->getBounds().intersects (c->getBounds()))
                            bad.add (name + " over " + other->getBounds().toString());
                }
            check ("1 Drive and Morph of both filters can be seen and turned", bad.isEmpty(), bad.joinIntoString (", "));
            // the card follows Live's Wavetable, which shows neither on the Clean circuit: its picture keeps its height
            auto card = makeCard();
            auto* picture = named (*card, "FilterDisplay");
            check ("1 the card keeps Live's layout", picture != nullptr && picture->getHeight() == 70, picture != nullptr ? picture->getBounds().toString() : juce::String());
        }

        // ---- 2. the envelope and LFO boxes: 18 px up is a tenth of the way
        {
            const auto amp = w::envBase (0), env2 = w::envBase (1), lfo = w::lfoBase (0);
            struct Case
            {
                const char* name;
                int index, source;
                double from;
                float pixelsDown;
                double low, high;
            };
            const Case cases[] {
                { "Amp Decay", amp + w::env::decay, 0, 0.1, -18.0f, 0.24, 0.28 },        // (linear: 2.1 s)
                { "Amp Release", amp + w::env::release, 0, 0.1, 18.0f, 0.036, 0.042 },   // (linear: the shortest)
                { "Amp Sustain", amp + w::env::sustain, 0, 1.0, 18.0f, 0.40, 0.50 },     // −7 dB (linear: −0.9 dB)
                { "Env 2 Attack", env2 + w::env::attack, 1, 0.01, -18.0f, 0.030, 0.038 },
                { "Env 2 Sustain", env2 + w::env::sustain, 1, 0.5, -18.0f, 0.59, 0.61 }, // (percent: linear stays)
                { "LFO 1 Rate", lfo + w::lfo::rate, 3, 1.0, -18.0f, 2.0, 2.5 },          // (linear: 4 Hz)
                { "LFO 1 Amount", lfo + w::lfo::amount, 3, 0.5, -18.0f, 0.59, 0.61 },
            };
            for (const auto& c : cases)
            {
                load ({ { c.index, c.from } });
                auto page = makePage();
                helixcards::showView (*page, 0, c.source, 0);
                auto* box = control (*page, c.index);
                if (box == nullptr)
                {
                    check (juce::String ("2 ") + c.name + ": its box is shown", false);
                    continue;
                }
                drag (*box, centre (*box), {});
                check (juce::String ("2 ") + c.name + ": a click writes nothing", stored (c.index) == (double) (float) c.from, text (stored (c.index)));
                drag (*box, centre (*box), { 0.0f, c.pixelsDown });
                check (juce::String ("2 ") + c.name + ": a tenth of the way", within (stored (c.index), c.low, c.high),
                       text (c.from) + " -> " + text (stored (c.index)) + ", expected " + text (c.low) + " ... " + text (c.high));
                box->mouseDoubleClick (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), centre (*box), left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                         box, box, juce::Time::getCurrentTime(), centre (*box), juce::Time::getCurrentTime(), 2, false));
                check (juce::String ("2 ") + c.name + ": reset gives the default to the bit",
                       (float) stored (c.index) == (float) w::defaults()[(std::size_t) c.index], juce::String (stored (c.index), 9));
            }
        }

        // a time or a frequency typed: by its unit
        {
            const auto amp = w::envBase (0);
            load ({ { F (0, w::flt::on), 1.0 } });
            auto page = makePage();
            helixcards::showView (*page, 0, 0, 0);
            const auto typed = [&] (int index, const char* value, double want) {
                const auto taken = helixcards::typeInto (*page, index, value);
                check ("2 \"" + juce::String (value) + "\" typed into " + nameOf (index), taken && about (stored (index), want, want * 0.001), text (stored (index)));
            };
            typed (amp + w::env::decay, "2 s", 2.0);
            typed (amp + w::env::decay, "250 ms", 0.25);
            typed (amp + w::env::decay, "300", 0.3); // (it reads in ms now)
            typed (F (0, w::flt::freq), "440", 440.0);
            typed (F (0, w::flt::freq), "2 kHz", 2000.0);
            typed (F (0, w::flt::freq), "1,5k", 1500.0);
        }
        // what a control shows, typed back with a point or a comma, writes nothing: every value shown, at three odd places
        // of its range (so every unit: ms, s, Hz, kHz, dB, %, st, ct, deg, oct, /s, dB/oct, L / R, names)
        {
            const auto shownBy = [] (juce::Component& c) {
                auto* source = dynamic_cast<ui::HintSource*> (&c);
                return source != nullptr ? source->hintAt ({}).value : juce::String();
            };
            juce::StringArray changed, units;
            int typedBack = 0;
            for (const double place : { 0.0137, 0.2713, 0.7391 })
            {
                Values values;
                for (const auto& p : helixEngineParams())
                {
                    const auto range = (double) p.high - p.low;
                    // (long ranges by their decades: milliseconds and seconds, Hz and kHz)
                    const auto v = p.low + range * (range > 15.0 && ! p.stepped ? std::pow (place, 3.0) : place);
                    values.emplace_back (p.index, p.stepped ? std::round (v) : v);
                }
                for (int source = 0; source < 5; ++source)
                    for (const char* point : { ".", "," })
                    {
                        load (values);
                        auto page = makePage();
                        helixcards::showView (*page, 0, source, source % 2);
                        const auto before = allStored();
                        std::function<void (juce::Component&)> typeBack = [&] (juce::Component& c) {
                            for (auto* child : c.getChildren())
                            {
                                const auto id = child->getComponentID();
                                if (child->isVisible() && id.startsWith ("helix."))
                                {
                                    const auto shown = shownBy (*child);
                                    const auto index = id.fromFirstOccurrenceOf (".", false, false).getIntValue();
                                    const bool taken = helixcards::typeInto (*page, index, shown.replace (".", point));
                                    ++typedBack;
                                    units.addIfNotAlreadyThere (shown.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ%/"));
                                    if (! taken || allStored() != before)
                                        changed.addIfNotAlreadyThere (nameOf (index) + " \"" + shown + "\"");
                                }
                                typeBack (*child);
                            }
                        };
                        typeBack (*page);
                    }
            }
            bool allUnits = true;
            for (const char* unit : { "ms", "s", "Hz", "kHz", "dB", "%", "st", "ct", "deg", "oct", "L", "R" })
                allUnits = allUnits && units.contains (unit);
            check ("2 " + juce::String (typedBack) + " shown values typed back write nothing", typedBack > 500 && changed.isEmpty(), changed.joinIntoString (", "));
            check ("2 ... in every unit", allUnits, units.joinIntoString (" "));
        }
        // and typed while the box shows another unit, with a point or a comma: that value
        {
            const auto amp = w::envBase (0), lfo = w::lfoBase (0);
            struct Case
            {
                int index, source;
                double now, want;
                const char* value;
            };
            const Case cases[] {
                { amp + w::env::decay, 0, 2.0, 0.25, "250.0 ms" },  { amp + w::env::decay, 0, 2.0, 0.25, "250,0 ms" },
                { amp + w::env::release, 0, 0.1, 1.25, "1.25 s" },  { amp + w::env::release, 0, 0.1, 1.25, "1,25 s" },
                { amp + w::env::attack, 0, 0.001, 3.5, "3,50 s" },  { amp + w::env::sustain, 0, 1.0, 0.5011872, "-6,0 dB" },
                { w::glide, 0, 0.0, 1.5, "1.50 s" },                { w::glide, 0, 1.5, 0.035, "35,0 ms" },
                { lfo + w::lfo::rate, 3, 1.0, 12.5, "12,5 Hz" },    { lfo + w::lfo::attack, 3, 0.0, 2.0, "2 s" },
                { lfo + w::lfo::phase, 3, 0.0, 90.0, "90 deg" },    { F (0, w::flt::freq), 0, 5000.0, 250.0, "250 Hz" },
                { F (0, w::flt::freq), 0, 250.0, 2500.0, "2,50 kHz" }, { F (0, w::flt::drive), 0, 0.0, 12.5, "12,5 dB" },
                { w::ext3Base + w::ext3::grainSize, 0, 0.08, 0.15, "150,0 ms" },
                { w::ext2Base + w::ext2::eqMidFreq, 0, 500.0, 2500.0, "2,50 kHz" },
            };
            for (const auto& c : cases)
            {
                load ({ { c.index, c.now } });
                auto page = makePage();
                helixcards::showView (*page, 0, c.source, 0);
                const auto taken = helixcards::typeInto (*page, c.index, c.value);
                check ("2 \"" + juce::String (c.value) + "\" typed into " + nameOf (c.index) + " at " + text (c.now),
                       taken && about (stored (c.index), c.want, c.want * 0.01), text (stored (c.index)));
            }
        }

        // ---- 3. the matrix: Ctrl drags at a tenth of the speed, Alt+click empties the cell
        {
            const auto cell = w::cellIndex (w::tgt::filterFreq, w::src::env2);
            load ({ { cell, 0.5 } });
            auto page = makePage();
            helixcards::showView (*page, 1, 0, 0);
            auto* matrix = named (*page, "MatrixView");
            check ("3 the matrix is shown", matrix != nullptr);
            if (matrix != nullptr)
            {
                // the only row; a column per source beside the 78 px of names, Env 2 the second of nine
                const juce::Point<float> at (78.0f + (float) ((matrix->getWidth() - 78) / 9) * 1.5f, 16.0f + 9.0f);
                drag (*matrix, at, { 0.0f, -15.0f });
                check ("3 15 px up add 10 %", about (stored (cell), 0.6, 0.001), text (stored (cell)));
                drag (*matrix, at, { 0.0f, 15.0f }, fine);
                check ("3 with Ctrl 15 px down take 1 %", about (stored (cell), 0.59, 0.0011), text (stored (cell)));
                drag (*matrix, at, {}, juce::ModifierKeys (juce::ModifierKeys::altModifier));
                check ("3 Alt+click empties the cell", stored (cell) == 0.0, text (stored (cell)));
                const auto pitchBend = w::cellIndex (w::tgt::pitch, w::src::env2);
                const auto typed = [&] (int index, const char* value, double want) {
                    const auto taken = helixcards::typeInto (*page, index, value);
                    check (juce::String ("3 \"") + value + "\" typed into a cell", taken && about (stored (index), want, 0.0001), text (stored (index)));
                };
                typed (cell, "25 %", 0.25);
                typed (cell, "-12.5", -0.125);
                typed (pitchBend, "2 st", 2.0 / 48.0);
                check ("3 a word is no amount", ! helixcards::typeInto (*page, cell, "abc") && about (stored (cell), -0.125, 0.0001));
            }
        }

        // ---- 4. the envelopes' squares and the filters' dots, in the window and in the card
        for (const bool inCard : { false, true })
        {
            const juce::String where (inCard ? "4 card: " : "4 window: ");
            const auto b = w::envBase (1);
            load ({ { b + w::env::attack, 1.0 }, { b + w::env::decay, 1.0 }, { b + w::env::sustain, 0.5 }, { b + w::env::release, 1.0 },
                    { b + w::env::initial, 0.0 }, { b + w::env::peak, 1.0 }, { b + w::env::final, 0.0 }, { b + w::env::attackSlope, 0.0 },
                    { b + w::env::decaySlope, 0.0 }, { b + w::env::releaseSlope, 0.0 },
                    { F (0, w::flt::on), 1.0 }, { F (0, w::flt::freq), w::filterHz (0.5) }, { F (0, w::flt::res), 0.0 } });
            auto page = inCard ? makeCard() : makePage();
            helixcards::showView (*page, 0, 1, 0);
            const auto others = [&] (std::vector<int> moved) { // (what else changed: nothing)
                return [&, moved, before = allStored().first] {
                    const auto after = allStored().first;
                    juce::StringArray names;
                    for (std::size_t i = 0; i < after.size(); ++i)
                        if (after[i] != before[i] && std::find (moved.begin(), moved.end(), (int) i) == moved.end())
                            names.add (juce::String ((int) i));
                    return names.joinIntoString (",");
                };
            };
            auto* view = named (*page, "SourceDisplay");
            check (where + "the envelope's picture", view != nullptr);
            if (view != nullptr)
            {
                // A, D and R 1 s each and the hold's 0.9 s: 3.9 s over the picture's width
                const auto r = view->getLocalBounds().toFloat().reduced (10.0f);
                const auto second = r.getWidth() / 3.9f;
                // its line runs through every stage (attack and decay were never drawn): between the squares, in each stage's
                // middle, there is something brighter than the ground
                {
                    const auto picture = shot (*view);
                    const auto drawnAt = [&] (float seconds) {
                        const auto x = juce::roundToInt (r.getX() + second * seconds);
                        float brightest = 0.0f;
                        for (int py = 0; py < picture.getHeight(); ++py)
                            brightest = juce::jmax (brightest, picture.getPixelAt (x, py).getBrightness());
                        return brightest > 0.4f;
                    };
                    juce::StringArray missing;
                    for (const auto& [stage, at] : { std::pair<const char*, float> { "attack", 0.5f }, { "decay", 1.5f }, { "hold", 2.45f }, { "release", 3.4f } })
                        if (! drawnAt (at))
                            missing.add (stage);
                    check (where + "the envelope's line is drawn in every stage", missing.isEmpty(), "not drawn: " + missing.joinIntoString (", "));
                }
                {
                    const auto rest = others ({ b + w::env::attack, b + w::env::peak });
                    drag (*view, { r.getX() + second, r.getY() }, { second, r.getHeight() * 0.25f });
                    check (where + "the peak's square sets Attack and Peak",
                           about (stored (b + w::env::attack), 2.0, 0.02) && about (stored (b + w::env::peak), 0.75, 0.01) && rest().isEmpty(),
                           text (stored (b + w::env::attack)) + " s, " + text (stored (b + w::env::peak)) + ", others: " + rest());
                }
                offline.editSong ([b] (Song& s) { s.channels[0].modelParams[(std::size_t) (b + w::env::attack)] = 1.0f; }, false);
                offline.dispatchPendingMessages();
                {
                    const auto rest = others ({ b + w::env::sustain });
                    drag (*view, { r.getX() + 2.0f * second, r.getCentreY() }, { 0.0f, -r.getHeight() * 0.25f });
                    check (where + "the sustain's square sets Sustain alone", about (stored (b + w::env::sustain), 0.75, 0.01) && rest().isEmpty(),
                           text (stored (b + w::env::sustain)) + ", others: " + rest());
                }
                {
                    const auto rest = others ({ b + w::env::release, b + w::env::final });
                    drag (*view, { r.getRight(), r.getBottom() }, { -0.5f * second, -r.getHeight() * 0.25f });
                    check (where + "the end's square sets Release and Final",
                           about (stored (b + w::env::release), 0.5, 0.02) && about (stored (b + w::env::final), 0.25, 0.01) && rest().isEmpty(),
                           text (stored (b + w::env::release)) + " s, " + text (stored (b + w::env::final)) + ", others: " + rest());
                }
            }
            auto* filter = named (*page, "FilterDisplay");
            check (where + "the filters' picture", filter != nullptr);
            if (filter != nullptr)
            {
                const auto r = filter->getLocalBounds().toFloat().reduced (4.0f, 6.0f);
                const juce::Point<float> dot (r.getCentreX(), r.getBottom() - 8.0f);
                const auto rest = others ({ F (0, w::flt::freq), F (0, w::flt::res) });
                drag (*filter, dot, { r.getWidth() * 0.25f, 0.0f });
                check (where + "the filter's dot sets its frequency alone",
                       about (w::filterNorm (stored (F (0, w::flt::freq))), 0.75, 0.005) && stored (F (0, w::flt::res)) == 0.0,
                       text (stored (F (0, w::flt::freq))) + " Hz, " + text (stored (F (0, w::flt::res))));
                const auto hz = stored (F (0, w::flt::freq));
                drag (*filter, dot.translated (r.getWidth() * 0.25f, 0.0f), { 0.0f, -(r.getHeight() - 16.0f) * 0.5f });
                check (where + "and up its resonance alone", about (stored (F (0, w::flt::res)), 0.625, 0.03) && stored (F (0, w::flt::freq)) == hz && rest().isEmpty(),
                       text (stored (F (0, w::flt::res))) + ", others: " + rest());
            }
        }

        // ---- 5. the filter picture follows the filter that plays
        {
            const auto picture = [&] (Values values) {
                values.emplace_back (F (0, w::flt::on), 1.0);
                values.emplace_back (F (0, w::flt::freq), 640.0);
                load (values);
                auto page = makePage();
                auto* view = named (*page, "FilterDisplay");
                return view != nullptr ? shot (*view) : juce::Image();
            };
            const auto lowpass = picture ({});
            for (int type = 1; type < w::xfilter::count; ++type)
            {
                const auto n = differing (lowpass, picture ({ { X (w::ext::filterType), (double) type } }));
                check ("5 Filter+ " + u8 (w::paramText (X (w::ext::filterType), type)) + " is drawn as itself", n > 40, juce::String (n) + " pixels");
            }
            {
                const auto n = differing (picture ({ { F (0, w::flt::type), 4.0 }, { F (0, w::flt::morph), 0.0 } }),
                                          picture ({ { F (0, w::flt::type), 4.0 }, { F (0, w::flt::morph), 0.5 } }));
                check ("5 Morph moves the Morph type's curve", n > 40, juce::String (n) + " pixels");
            }
            const auto routed = [&] (int route) {
                return picture ({ { F (1, w::flt::on), 1.0 }, { F (1, w::flt::type), 1.0 }, { F (1, w::flt::freq), 2000.0 }, { w::routing, (double) route } });
            };
            const auto n = differing (routed (w::routeParallel), routed (w::routeSplit));
            check ("5 Split shows each filter's own curve", n > 40, juce::String (n) + " pixels");
        }

        // ---- 6. a filter control without effect is dimmed (the pictures taken while their values are the channel's)
        {
            struct Pictures
            {
                juce::Image slope, type, circuit, drive, freq;
            };
            const auto device = [&] (Values values) {
                values.emplace_back (F (0, w::flt::on), 1.0);
                load (values);
                auto page = makePage();
                Pictures p;
                // the boxes in the filter's title row, from its Slope switch: Type at its left, Circuit at its right
                if (auto* slope = tipped (*page, tr ("Slope: 12 dB / 24 dB per octave (lit: 24)")))
                {
                    const auto rowShot = [&] (int dx, int width) { return shot (*slope->getParentComponent(), slope->getBounds().translated (dx, 0).withWidth (width)); };
                    p.slope = rowShot (0, 18), p.type = rowShot (-41, 40), p.circuit = rowShot (19, 40);
                }
                if (auto* c = control (*page, F (0, w::flt::drive)); c != nullptr && ! c->getBounds().isEmpty())
                    p.drive = shot (*c);
                if (auto* c = control (*page, F (0, w::flt::freq)))
                    p.freq = shot (*c);
                return p;
            };
            const auto live = device ({}), comb = device ({ { X (w::ext::filterType), (double) w::xfilter::combPlus } }),
                       driven = device ({ { F (0, w::flt::circuitLpHp), 2.0 } });
            check ("6 Slope is dimmed under a Filter+ type", differing (live.slope, comb.slope) > 4);
            check ("6 Type is dimmed under a Filter+ type", differing (live.type, comb.type) > 4);
            check ("6 Circuit is dimmed under a Filter+ type", differing (live.circuit, comb.circuit) > 4);
            check ("6 Drive is dimmed on the Clean circuit, which has none", differing (live.drive, driven.drive) > 4);
            check ("6 Frequency, which every type uses, stays", live.freq.isValid() && differing (live.freq, comb.freq) == 0);
        }

        // ---- 7. Unison+ rests while Unison is None; its count replaces the device's Voices
        {
            struct Pictures
            {
                juce::Image blend, width, stack, voices;
            };
            const auto device = [&] (int mode, int count) {
                load ({ { w::unisonMode, (double) mode }, { X (w::ext::unisonCount), (double) count } });
                auto page = makePage();
                Pictures p;
                if (auto* c = control (*page, X (w::ext::unisonBlend)))
                    p.blend = shot (*c);
                if (auto* c = control (*page, X (w::ext::unisonWidth)))
                    p.width = shot (*c);
                if (auto* c = tipped (*page, tr ("Stack: unison voices an octave or a fifth apart")))
                    p.stack = shot (*c);
                if (auto* c = control (*page, w::unisonVoices))
                    p.voices = shot (*c);
                return p;
            };
            const auto none = device (w::unisonNone, 0), classic = device (w::unisonClassic, 0), counted = device (w::unisonClassic, 4);
            check ("7 Blend is dimmed while Unison is None", differing (none.blend, classic.blend) > 4);
            check ("7 Width is dimmed while Unison is None", differing (none.width, classic.width) > 4);
            check ("7 Stack is dimmed while Unison is None", differing (none.stack, classic.stack) > 4);
            check ("7 Voices is dimmed while Unison+ sets the count", differing (classic.voices, counted.voices) > 4);
        }

        // ---- 8. a modulation source over a control and its amount after the drop: knobs, boxes and sliders
        {
            const auto osc = w::oscBase (0), amp = w::envBase (0);
            struct Case
            {
                const char* name;
                int index;
            };
            const Case cases[] { { "Filter 1 Freq (knob)", F (0, w::flt::freq) }, { "Osc 1 Pan (box)", osc + w::osc::pan },
                                 { "Osc 1 Pos (slider)", osc + w::osc::position }, { "Amp Attack (box)", amp + w::env::attack },
                                 { "Unison Amount (box)", w::unisonAmount } };
            for (const auto& c : cases)
            {
                const auto row = w::targetOfParam (c.index);
                const Values values { { w::unisonMode, (double) w::unisonClassic }, { amp + w::env::attack, 0.01 }, { F (0, w::flt::freq), 640.0 } };
                load (values);
                auto page = makePage();
                auto* target = control (*page, c.index);
                auto* drop = dynamic_cast<juce::DragAndDropTarget*> (target);
                if (row < 0 || drop == nullptr)
                {
                    check (juce::String ("8 ") + c.name + ": takes a source", false);
                    continue;
                }
                const auto before = shot (*target);
                const juce::DragAndDropTarget::SourceDetails lfo1 ("helixmod:" + juce::String (w::src::lfo1), nullptr, {});
                check (juce::String ("8 ") + c.name + ": takes a source", drop->isInterestedInDragSource (lfo1));
                drop->itemDragEnter (lfo1);
                check (juce::String ("8 ") + c.name + ": lights up under it", differing (before, shot (*target)) > 4);
                drop->itemDragExit (lfo1);
                check (juce::String ("8 ") + c.name + ": and goes out again", differing (before, shot (*target)) == 0);
                drop->itemDropped (lfo1);
                check (juce::String ("8 ") + c.name + ": the drop sets 50 %", stored (w::cellIndex (row, w::src::lfo1)) == 0.5);
                check (juce::String ("8 ") + c.name + ": shows its modulation", differing (before, shot (*target)) > 4);
            }
        }

        // ---- 9. the LFO's Attack: its name is drawn (in Russian another one than in English; the value reads the same)
        {
            const auto attack = [&] (const char* language) {
                i18n::apply (language);
                load ({});
                auto page = makePage();
                helixcards::showView (*page, 0, 3, 0);
                auto* c = control (*page, w::lfoBase (0) + w::lfo::attack);
                auto picture = c != nullptr ? shot (*c) : juce::Image();
                i18n::apply ("en");
                return picture;
            };
            const auto en = attack ("en"), ru = attack ("ru");
            check ("9 the LFO's Attack says its name", en.isValid() && differing (en, ru) > 4);
        }

        // ---- 10. Modern's second value: the wave fold in every language
        {
            struct Expected final : juce::Component // (the caption as the page draws it, on the page's ground)
            {
                juce::String caption;
                void paint (juce::Graphics& g) override
                {
                    g.fillAll (theme::colour::bg0);
                    g.setColour (theme::colour::textPrimary);
                    ui::drawFittingText (g, caption, getLocalBounds().toFloat(), juce::Justification::centredRight, theme::font (10.0f), 7.0f);
                }
            };
            juce::StringArray wrong;
            int languages = 0;
            for (const auto& l : i18n::languages())
            {
                i18n::apply (l.id);
                load ({ { w::oscBase (0) + w::osc::effectMode, (double) w::effectModern } });
                auto page = makePage();
                auto* panel = named (*page, "HelixPanel");
                auto* fold = control (*page, w::oscBase (0) + w::osc::effect2);
                if (panel == nullptr || fold == nullptr)
                    continue;
                ++languages;
                Expected expected;
                expected.caption = trc ("@oscillator effect: Fold");
                expected.setSize (24, fold->getHeight());
                const auto n = differing (shot (*panel, fold->getBounds().withX (fold->getX() - 26).withWidth (24)), shot (expected));
                if (n != 0)
                    wrong.add (juce::String (l.id) + " (" + juce::String (n) + ")");
            }
            i18n::apply ("en");
            check ("10 Fold means the wave fold in " + juce::String (languages) + " languages", languages >= 15 && wrong.isEmpty(), wrong.joinIntoString (", "));
        }

        // ---- nothing is written by looking: every preset, every view, and every control pressed without a move
        {
            const auto& bank = banks::bankOf (InstrumentKind::helix);
            juce::StringArray changed;
            for (int preset = 0; preset < (int) bank.size(); ++preset)
            {
                offline.editSong ([preset] (Song& s) {
                    ChannelDef c;
                    c.instrument = InstrumentKind::helix;
                    c.name = "Helix";
                    c.mixerTrack = s.channels[0].mixerTrack;
                    if (auto loaded = banks::withPreset (c, preset))
                        c = *loaded;
                    s.channels[0] = c;
                }, false);
                offline.dispatchPendingMessages();
                const auto before = allStored();
                for (const bool inCard : { false, true })
                {
                    auto page = inCard ? makeCard() : makePage();
                    for (int tab = 0; tab < 5; ++tab)
                        for (int source = 0; source < (tab == 0 ? 5 : 1); ++source)
                        {
                            helixcards::showView (*page, tab, source, source % 2);
                            (void) shot (*page);
                            offline.dispatchPendingMessages();
                        }
                    std::function<void (juce::Component&)> press = [&] (juce::Component& c) {
                        for (auto* child : c.getChildren())
                        {
                            if (child->isVisible() && child->getComponentID().startsWith ("helix."))
                                drag (*child, centre (*child), {});
                            press (*child);
                        }
                    };
                    press (*page);
                }
                if (allStored() != before)
                    changed.add (u8 (bank[(std::size_t) preset].name));
            }
            check ("looking at " + juce::String ((int) bank.size()) + " presets writes nothing", ! bank.empty() && changed.isEmpty(), changed.joinIntoString (", "));
        }
        // ---- 11. the new page's frame (HelixPage.inc), behind its hidden switch
        {
            using View = helixcards::PageView;
            const auto undoSteps = [&offline] { return offline.getUndoStepCount(); };
            // the shown control of a parameter: a knob or a box, or its menu, button or square
            const auto shown = [&] (juce::Component& page, int index) {
                return find (page, [knob = "helix." + juce::String (index), choice = "helixpick." + juce::String (index)] (juce::Component& c) {
                    return c.getComponentID() == knob || c.getComponentID() == choice;
                });
            };
            const auto loadPreset = [&offline] (int preset) {
                offline.editSong ([preset] (Song& s) {
                    ChannelDef c;
                    c.instrument = InstrumentKind::helix;
                    c.name = "Helix";
                    c.mixerTrack = s.channels[0].mixerTrack;
                    c.modelParams = helixDefaults();
                    if (auto loaded = preset >= 0 ? banks::withPreset (c, preset) : std::nullopt)
                        c = *loaded;
                    s.channels[0] = c;
                    s.automations.clear();
                    s.midiLinks.clear();
                }, false);
                offline.dispatchPendingMessages();
            };
            const auto pressAll = [&] (juce::Component& root) {
                std::function<void (juce::Component&)> press = [&] (juce::Component& c) {
                    for (int i = 0; i < c.getNumChildComponents(); ++i)
                    {
                        auto* child = c.getChildComponent (i);
                        if (child->isVisible() && child->getComponentID().startsWith ("helix."))
                            drag (*child, centre (*child), {});
                        press (*child);
                    }
                };
                press (root);
            };
            // every view: the pages, the sources, both filters, the modulators
            std::vector<View> views;
            for (int i = 0; i < 8; ++i)
                views.push_back ({ 0, i, i % 2, i % 7, false });
            views.push_back ({ 1, 0, 0, 0, false });
            views.push_back ({ 2, 0, 0, 3, false });
            // what stands behind "More..." in each, with a value other than the default's
            struct Behind
            {
                View view;
                std::vector<std::pair<int, double>> values;
            };
            std::vector<Behind> behind;
            for (int k = 0; k < 3; ++k)
                behind.push_back ({ { 0, k, 0, 0, false }, { { w::oscIndex (k, w::osc::effect1), 0.3 }, { w::oscIndex (k, w::osc::effect2), 0.3 },
                                                             { w::warpModeIndex (k), 3.0 }, { w::warpAmountIndex (k), 0.4 } } });
            for (int k = 0; k < 2; ++k)
                behind.push_back ({ { 0, 0, k, 0, false }, { { F (k, w::flt::circuitLpHp), 1.0 }, { F (k, w::flt::drive), 6.0 }, { w::routing, 1.0 } } });
            behind.push_back ({ { 0, 0, 0, 0, false }, { { X (w::ext::unisonWidth), 0.5 }, { X (w::ext::unisonBlend), 0.5 }, { X (w::ext::unisonStack), 1.0 } } });
            for (int k = 0; k < 3; ++k)
                behind.push_back ({ { 1, 0, 0, k, false }, { { w::envBase (k) + w::env::attackSlope, 0.25 }, { w::envBase (k) + w::env::decaySlope, 0.25 },
                                                             { w::envBase (k) + w::env::releaseSlope, 0.25 }, { w::envBase (k) + w::env::loopMode, 1.0 } } });
            for (int k = 0; k < 2; ++k)
                behind.push_back ({ { 2, 0, 0, 3 + k, false }, { { w::lfoBase (k) + w::lfo::shaping, 0.4 }, { w::lfoBase (k) + w::lfo::phase, 90.0 },
                                                                 { w::lfoBase (k) + w::lfo::attack, 1.0 } } });
            behind.push_back ({ { 0, 0, 0, 0, false }, { { w::macroIndex (4), 0.5 }, { w::macroIndex (7), 0.5 } } });

            // the switch: off, today's page; on, the new one; the card is the same with both
            load ({});
            helixcards::showAllControls (false);
            helixcards::useNewPage (false);
            auto today = makePage();
            auto card = makeCard();
            const auto cardToday = shot (*card);
            check ("11 without the switch the window shows the page before it", named (*today, "HelixPanel") != nullptr && ! helixcards::showPage (*today, {}));
            today.reset();
            helixcards::useNewPage (true);
            card = makeCard();
            check ("11 the card does not change with the switch", differing (cardToday, shot (*card)) == 0);
            card.reset();
            loadPreset (-1);
            auto page = makePage();
            check ("11 with it the window shows the new page", named (*page, "HelixPanel") == nullptr && helixcards::showPage (*page, {}) && page->getWidth() == 960 && page->getHeight() == 536,
                   page->getBounds().toString());

            // a new Helix is calm: nothing behind "More..." shows
            {
                juce::StringArray open, closed;
                for (const auto& b : behind)
                {
                    helixcards::showPage (*page, b.view);
                    for (const auto& [index, v] : b.values)
                        if (shown (*page, index) != nullptr)
                            open.add (nameOf (index));
                    auto more = b.view;
                    more.more = true;
                    helixcards::showPage (*page, more);
                    for (const auto& [index, v] : b.values)
                        if (shown (*page, index) == nullptr)
                            closed.add (nameOf (index));
                }
                check ("11 a new Helix shows nothing of More...", open.isEmpty(), open.joinIntoString (", "));
                check ("11 More... shows it", closed.isEmpty(), closed.joinIntoString (", "));
                helixcards::showAllControls (true);
                closed.clear();
                for (const auto& b : behind)
                {
                    helixcards::showPage (*page, b.view);
                    for (const auto& [index, v] : b.values)
                        if (shown (*page, index) == nullptr)
                            closed.add (nameOf (index));
                }
                helixcards::showAllControls (false);
                check ("11 Show all controls shows it", closed.isEmpty(), closed.joinIntoString (", "));
            }
            // what is at work opens its section: another value, automation, a controller link, a modulation
            {
                juce::StringArray hidden;
                for (const auto& b : behind)
                    for (const auto& [index, v] : b.values)
                        for (int how = 0; how < 4; ++how)
                        {
                            const auto row = w::targetOfParam (index);
                            if (how == 3 && row < 0)
                                continue;
                            loadPreset (-1);
                            offline.editSong ([&, index = index, v = v] (Song& s) {
                                const AutomationTarget target { AutomationTargetKind::channelParam, 0, 0, index };
                                if (how == 0)
                                    s.channels[0].modelParams[(std::size_t) index] = (float) v;
                                else if (how == 1)
                                {
                                    Automation a;
                                    a.target = target;
                                    s.automations.push_back (a);
                                }
                                else if (how == 2)
                                    s.midiLinks.push_back (MidiLink (20, -1, target));
                                else
                                    s.channels[0].modelParams[(std::size_t) w::cellIndex (row, w::src::lfo1)] = 0.37f;
                            }, false);
                            offline.dispatchPendingMessages();
                            auto fresh = makePage();
                            helixcards::showPage (*fresh, b.view);
                            static const char* ways[4] { "changed", "automated", "linked", "modulated" };
                            if (shown (*fresh, index) == nullptr)
                                hidden.add (nameOf (index) + " " + ways[how]);
                        }
                loadPreset (-1);
                check ("11 a section opens itself for what is at work inside", hidden.isEmpty(), hidden.joinIntoString (", "));
            }
            // a way through the default does not shut the section under the mouse
            {
                const auto index = w::oscIndex (0, w::osc::effect2);
                offline.editSong ([index] (Song& s) { s.channels[0].modelParams[(std::size_t) index] = 0.3f; }, false);
                offline.dispatchPendingMessages();
                auto fresh = makePage();
                const bool before = shown (*fresh, index) != nullptr;
                offline.editSong ([index] (Song& s) { s.channels[0].modelParams[(std::size_t) index] = 0.0f; }, false);
                offline.dispatchPendingMessages();
                check ("11 it stays open at the way through the default", before && shown (*fresh, index) != nullptr);
            }
            // names and values of a row on one line; nothing over another control, nothing outside the page
            {
                loadPreset (-1);
                auto fresh = makePage();
                helixcards::showPage (*fresh, {});
                const auto sameLine = [&] (int a, int b) {
                    auto *one = shown (*fresh, a), *two = shown (*fresh, b);
                    return one != nullptr && two != nullptr && one->getY() == two->getY() && one->getHeight() == two->getHeight();
                };
                check ("11 Volume and Transpose, Frequency and Resonance stand on one line",
                       sameLine (w::volume, w::transpose) && sameLine (F (0, w::flt::freq), F (0, w::flt::res)));
                juce::StringArray bad;
                for (const auto& type : { 0.0, 4.0 }) // (Lowpass; Morph with its third knob)
                    for (const double poly : { 1.0, 0.0 })
                        for (const bool all : { false, true })
                        {
                            offline.editSong ([&, type = type] (Song& s) {
                                s.channels[0].modelParams[(std::size_t) F (0, w::flt::type)] = s.channels[0].modelParams[(std::size_t) F (1, w::flt::type)] = (float) type;
                                s.channels[0].modelParams[(std::size_t) w::monoPoly] = (float) poly;
                            }, false);
                            offline.dispatchPendingMessages();
                            helixcards::showAllControls (all);
                            for (auto v : views)
                                for (const bool more : { false, true })
                                {
                                    v.more = more;
                                    helixcards::showPage (*fresh, v);
                                    std::vector<juce::Component*> solid;
                                    for (auto* c : fresh->getChildren())
                                    {
                                        const auto kind = juce::String (typeid (*c).name());
                                        if (! c->isVisible() || kind.contains ("Pick") || kind.contains ("Tab")) // (a square stands on its row, a handle beside its knob)
                                            continue;
                                        if (! fresh->getLocalBounds().contains (c->getBounds()) || c->getBounds().isEmpty())
                                            bad.addIfNotAlreadyThere (c->getComponentID() + " outside");
                                        for (auto* other : solid)
                                            if (other->getBounds().intersects (c->getBounds()))
                                                bad.addIfNotAlreadyThere (c->getComponentID() + " over " + other->getComponentID());
                                        solid.push_back (c);
                                    }
                                }
                        }
                helixcards::showAllControls (false);
                check ("11 no control over another", bad.isEmpty(), bad.joinIntoString (", "));
            }
            // looking writes nothing: every preset, every page and source, More open and closed, all controls, every knob pressed
            // without a move. And no preset hides a value of its own
            {
                const auto& bank = banks::bankOf (InstrumentKind::helix);
                const auto normal = helixDefaults();
                juce::StringArray changed, hidden;
                for (int preset = 0; preset < (int) bank.size(); ++preset)
                {
                    loadPreset (preset);
                    const auto before = allStored();
                    const auto steps = undoSteps();
                    auto fresh = makePage();
                    std::set<int> seen;
                    for (const bool all : { false, true })
                    {
                        helixcards::showAllControls (all);
                        for (auto v : views)
                            for (const bool more : { false, true })
                            {
                                v.more = more;
                                helixcards::showPage (*fresh, v);
                                if (! all && ! more)
                                    for (auto* c : fresh->getChildren())
                                        if (c->isVisible() && c->getComponentID().startsWith ("helix"))
                                            seen.insert (c->getComponentID().fromFirstOccurrenceOf (".", false, false).getIntValue());
                                if (all != more)
                                    (void) shot (*fresh);
                                if (all && more)
                                    pressAll (*fresh);
                                offline.dispatchPendingMessages();
                            }
                    }
                    helixcards::showAllControls (false);
                    const auto name = u8 (bank[(std::size_t) preset].name);
                    if (allStored() != before || undoSteps() != steps)
                        changed.add (name);
                    // the envelopes and filters the ten views leave out
                    for (int i = 0; i < 7; ++i)
                    {
                        helixcards::showPage (*fresh, { 0, 0, i % 2, i, false });
                        for (auto* c : fresh->getChildren())
                            if (c->isVisible() && c->getComponentID().startsWith ("helix"))
                                seen.insert (c->getComponentID().fromFirstOccurrenceOf (".", false, false).getIntValue());
                    }
                    const auto& state = before.first;
                    const auto value = [&state, &normal] (int index) { return index < (int) state.size() ? state[(std::size_t) index] : normal[(std::size_t) index]; };
                    for (const auto& p : helixEngineParams())
                    {
                        if (std::abs (value (p.index) - normal[(std::size_t) p.index]) <= 1.0e-5f * std::max (1.0f, std::abs (normal[(std::size_t) p.index])) || seen.count (p.index) > 0)
                            continue;
                        // values that have no effect as they stand, or stand on the page under another name
                        bool known = p.index == w::hiQ || p.index == X (w::ext::unisonCount) || p.index == w::ext3Base + w::ext3::sampleClean // (the one Voices knob shows it)
                                     || p.index == w::monoPoly || p.index == w::subTranspose || p.index == w::polyVoices || p.index == w::glide
                                     || p.index == w::unisonVoices || p.index == w::unisonAmount;
                        for (int k = 0; k < 2; ++k)
                        {
                            known = known || p.index == X (w::ext::filterType + k) || p.index == X (w::ext::lfoDraw + k) || p.index == w::lfoBase (k) + w::lfo::type
                                    || p.index == w::lfoBase (k) + (value (w::lfoBase (k) + w::lfo::sync) > 0.5f ? w::lfo::rate : w::lfo::syncedRate);
                            for (const int field : { w::flt::type, w::flt::slope, w::flt::morph, w::flt::circuitLpHp, w::flt::circuitBpNoMo })
                                known = known || p.index == F (k, field);
                        }
                        // (an effect that is off, a sample that is not there)
                        for (const auto& [on, last] : { std::pair<int, int> { X (w::ext::distOn), X (w::ext::distMix) }, { X (w::ext::chorusOn), X (w::ext::chorusMix) },
                                                        { X (w::ext::delayOn), X (w::ext::delayMix) }, { X (w::ext::reverbOn), X (w::ext::reverbMix) },
                                                        { w::ext2Base + w::ext2::shiftOn, w::ext2Base + w::ext2::shiftMix }, { w::ext2Base + w::ext2::eqOn, w::ext2Base + w::ext2::eqHigh },
                                                        { w::ext2Base + w::ext2::mbOn, w::ext2Base + w::ext2::mbGain } })
                            known = known || (p.index > on && p.index <= last && value (on) < 0.5f);
                        known = known || (before.second.empty() && ((p.index > w::ext2Base + w::ext2::sampleOn && p.index <= w::ext2Base + w::ext2::sampleWarpAmount) || p.index >= w::ext3Base));
                        if (! known)
                            hidden.add (name + ": " + nameOf (p.index));
                    }
                }
                check ("11 looking at " + juce::String ((int) bank.size()) + " presets on the new page writes nothing", bank.size() >= 27 && changed.isEmpty(), changed.joinIntoString (", "));
                check ("11 no preset hides a value of its own", hidden.isEmpty(), hidden.joinIntoString (", "));
            }
            // pictures: every view of a new Helix (closed, More, all controls), then each preset as its window opens
            if (shots != juce::File())
            {
                const auto save = [&shots] (juce::Component& c, const juce::String& name, float scale = 1.0f) {
                    shots.createDirectory();
                    const auto file = shots.getChildFile (juce::File::createLegalFileName (name) + ".png");
                    file.deleteFile();
                    if (juce::FileOutputStream out (file); out.openedOk())
                        juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, scale), out);
                };
                loadPreset (-1);
                auto fresh = makePage();
                static const char* sources[8] { "osc1", "osc2", "osc3", "sub", "noise", "sample", "granular", "spectral" };
                static const char* modulators[7] { "amp", "env2", "env3", "lfo1", "lfo2", "chaos1", "chaos2" };
                static const char* ways[3] { "", "-more", "-all" };
                for (int way = 0; way < 3; ++way)
                {
                    helixcards::showAllControls (way == 2);
                    for (int i = 0; i < 10; ++i)
                    {
                        helixcards::showPage (*fresh, { i < 8 ? 0 : i - 7, i < 8 ? i : 0, 0, i % 7, way == 1 });
                        save (*fresh, "new-" + juce::String (i < 8 ? sources[i] : i == 8 ? "effects" : "modulation") + "-" + modulators[i % 7] + ways[way]);
                    }
                }
                helixcards::showAllControls (false);
                helixcards::showPage (*fresh, {});
                save (*fresh, "new-osc1@150", 1.5f);
                // the amounts at a knob, the list and the grid with a preset's modulation
                loadPreset (9);
                helixcards::showPage (*fresh, {});
                for (const int source : { w::src::lfo1, w::src::macro1 + 1 })
                    if (auto* drop = dynamic_cast<juce::DragAndDropTarget*> (control (*fresh, F (0, w::flt::freq))))
                        drop->itemDropped ({ "helixmod:" + juce::String (source), nullptr, {} });
                offline.dispatchPendingMessages();
                save (*fresh, "amounts-at-the-knob");
                helixcards::showPage (*fresh, { 2, 0, 0, 3, false, false });
                save (*fresh, "modulation-list");
                helixcards::showPage (*fresh, { 2, 0, 0, 3, false, true });
                save (*fresh, "modulation-grid");
                loadPreset (-1);
                // the sources that play a sample, with one; the page in the longer languages
                offline.editSong ([] (Song& s) {
                    w::HelixUserData d;
                    d.sampleName = "Vocal chop.wav";
                    d.sample.rate = 48000.0;
                    d.sample.l.resize (48000);
                    for (std::size_t i = 0; i < d.sample.l.size(); ++i)
                    {
                        const auto t = (double) i / 48000.0;
                        d.sample.l[i] = (float) (0.7 * std::sin (1400.0 * t + 3.0 * std::sin (9.0 * t)) * std::exp (-3.0 * std::fmod (t, 0.33)) * (1.0 - 0.6 * t));
                    }
                    d.spectral = w::analyseSpectrum (d.sample);
                    s.channels[0].pluginState = w::encodeUserData (d);
                    for (const int on : { w::ext2Base + w::ext2::sampleOn, w::ext3Base + w::ext3::grainOn, w::ext3Base + w::ext3::specOn })
                        s.channels[0].modelParams[(std::size_t) on] = 1.0f;
                    s.channels[0].modelParams[(std::size_t) (w::ext2Base + w::ext2::sampleStart)] = 0.2f;
                    s.channels[0].modelParams[(std::size_t) (w::ext3Base + w::ext3::grainPosition)] = 0.4f;
                }, false);
                offline.dispatchPendingMessages();
                for (int i = 5; i < 8; ++i)
                    for (const bool more : { false, true })
                    {
                        helixcards::showPage (*fresh, { 0, i, 0, 5, more });
                        save (*fresh, "sample-" + juce::String (sources[i]) + (more ? "-more" : ""));
                    }
                for (const auto* language : { "ru", "de", "pt-BR", "ja" })
                {
                    i18n::apply (language);
                    auto translated = makePage();
                    for (int i = 0; i < 3; ++i)
                    {
                        helixcards::showPage (*translated, { i, 1, 0, 1, true });
                        save (*translated, "language-" + juce::String (language) + "-" + juce::String (i));
                    }
                }
                i18n::apply ("en");
                const auto& bank = banks::bankOf (InstrumentKind::helix);
                for (int preset = 0; preset < (int) bank.size(); ++preset)
                {
                    loadPreset (preset);
                    auto opened = makePage();
                    save (*opened, "preset-" + juce::String (preset).paddedLeft ('0', 2) + "-" + u8 (bank[(std::size_t) preset].name));
                    for (const int other : { 1, 2 })
                    {
                        helixcards::showPage (*opened, { other, 0, 0, 0, false });
                        save (*opened, "preset-" + juce::String (preset).paddedLeft ('0', 2) + (other == 1 ? "-effects" : "-modulation"));
                    }
                }
            }
            page.reset();

            // ---- 12. the Sound page
            offline.setUndoLevels (1000); // (the steps are counted)
            const auto picked = [&] (juce::Component& root, int key) {
                return find (root, [id = "helixpick." + juce::String (key)] (juce::Component& c) { return c.getComponentID() == id; });
            };
            const auto put = [&offline] (const Values& values) {
                offline.editSong ([&values] (Song& s) {
                    for (const auto& [index, v] : values)
                        s.channels[0].modelParams[(std::size_t) index] = (float) v;
                }, false);
                offline.dispatchPendingMessages();
            };
            const auto withSample = [&offline] {
                offline.editSong ([] (Song& s) {
                    w::HelixUserData d;
                    d.sampleName = "test.wav";
                    d.sample.rate = 48000.0;
                    d.sample.l.resize (24000);
                    for (std::size_t i = 0; i < d.sample.l.size(); ++i)
                        d.sample.l[i] = (float) (0.8 * std::sin (0.06 * (double) i) * std::exp (-(double) i / 9000.0));
                    d.spectral = w::analyseSpectrum (d.sample);
                    s.channels[0].pluginState = w::encodeUserData (d);
                }, false);
                offline.dispatchPendingMessages();
            };
            const auto E2 = [] (int i) { return w::ext2Base + i; };
            const auto E3 = [] (int i) { return w::ext3Base + i; };
            // what is off: shown on a click on its name, silent, said so; one click switches it on
            {
                const int switches[10] { w::oscIndex (0, w::osc::on), w::oscIndex (1, w::osc::on), w::oscIndex (2, w::osc::on), w::subOn, X (w::ext::noiseOn),
                                         E2 (w::ext2::sampleOn), E3 (w::ext3::grainOn), E3 (w::ext3::specOn), F (0, w::flt::on), F (1, w::flt::on) };
                const int inside[10] { w::oscIndex (0, w::osc::position), w::oscIndex (1, w::osc::position), w::oscIndex (2, w::osc::position), w::subGain,
                                       X (w::ext::noiseLevel), E2 (w::ext2::sampleGain), E3 (w::ext3::grainGain), E3 (w::ext3::specGain), F (0, w::flt::freq), F (1, w::flt::freq) };
                juce::StringArray bad;
                loadPreset (-1);
                withSample();
                for (int i = 0; i < 10; ++i)
                {
                    Values off;
                    for (const auto s : switches)
                        off.emplace_back (s, 0.0);
                    put (off);
                    auto fresh = makePage();
                    const auto before = allStored();
                    const auto steps = undoSteps();
                    auto* row = picked (*fresh, i < 8 ? -980 + i : -910 + i - 8);
                    if (row == nullptr)
                    {
                        bad.add (juce::String (i) + ": no row");
                        continue;
                    }
                    drag (*row, { (float) row->getWidth() - 12.0f, (float) row->getHeight() * 0.5f }, {});
                    offline.dispatchPendingMessages();
                    auto* bar = picked (*fresh, -840 + i);
                    auto* knob = control (*fresh, inside[i]);
                    if (allStored() != before || undoSteps() != steps)
                        bad.add (juce::String (i) + ": the look at it wrote something");
                    if (bar == nullptr || knob == nullptr)
                    {
                        bad.add (juce::String (i) + (bar == nullptr ? ": no bar" : ": no knob"));
                        continue;
                    }
                    const auto dimmed = shot (*knob);
                    drag (*bar, centre (*bar), {});
                    offline.dispatchPendingMessages();
                    knob = control (*fresh, inside[i]);
                    if (stored (switches[i]) < 0.5 || undoSteps() != steps + 1 || picked (*fresh, -840 + i) != nullptr)
                        bad.add (juce::String (i) + ": the click did not switch it on in one step");
                    if (knob == nullptr || differing (dimmed, shot (*knob)) < 20)
                        bad.add (juce::String (i) + ": its knob looks the same on and off");
                }
                check ("12 a source or filter that is off says so, and one click switches it on", bad.isEmpty(), bad.joinIntoString (", "));
                // an oscillator that is off but heard as another one's FM is not called without effect
                loadPreset (-1);
                put ({ { w::oscIndex (0, w::osc::on), 1.0 }, { w::oscIndex (1, w::osc::on), 0.0 }, { w::warpModeIndex (0), (double) w::warp::fm }, { w::warpAmountIndex (0), 0.5 } });
                auto fresh = makePage();
                helixcards::showPage (*fresh, { 0, 1, 0, 0, false });
                auto* knob = control (*fresh, w::oscIndex (1, w::osc::position));
                const auto lit = knob != nullptr ? shot (*knob) : juce::Image();
                put ({ { w::warpModeIndex (0), 0.0 } });
                knob = control (*fresh, w::oscIndex (1, w::osc::position));
                check ("12 an oscillator that is off is not dimmed while another one is modulated by it", knob != nullptr && differing (lit, shot (*knob)) >= 20);
            }
            // the effects' controls rest too while their effect is off, and say why
            {
                loadPreset (-1);
                helixcards::showAllControls (true);
                auto fresh = makePage();
                helixcards::showPage (*fresh, { 1, 0, 0, 0, false });
                juce::StringArray bad;
                for (const auto& [on, mix] : { std::pair<int, int> { X (w::ext::distOn), X (w::ext::distMix) }, { E2 (w::ext2::shiftOn), E2 (w::ext2::shiftMix) },
                                               { X (w::ext::chorusOn), X (w::ext::chorusMix) }, { X (w::ext::delayOn), X (w::ext::delayMix) }, { X (w::ext::reverbOn), X (w::ext::reverbMix) },
                                               { E2 (w::ext2::eqOn), E2 (w::ext2::eqMidFreq) }, { E2 (w::ext2::mbOn), E2 (w::ext2::mbGain) } })
                {
                    auto* knob = control (*fresh, mix);
                    auto* hinted = dynamic_cast<ui::HintSource*> (knob);
                    const auto off = knob != nullptr ? shot (*knob) : juce::Image();
                    const bool says = hinted != nullptr && hinted->hintAt ({}).text.contains ("is off");
                    put ({ { on, 1.0 } });
                    if (! says || differing (off, shot (*knob)) < 20 || hinted->hintAt ({}).text.contains ("is off"))
                        bad.add (nameOf (mix));
                }
                helixcards::showAllControls (false);
                check ("12 the controls of an effect that is off are dimmed and say why", bad.isEmpty(), bad.joinIntoString (", "));
            }
            // the one Voices knob
            {
                const int own = w::unisonVoices, plus = X (w::ext::unisonCount);
                juce::StringArray bad;
                loadPreset (-1);
                put ({ { w::unisonMode, 1.0 } });
                auto fresh = makePage();
                for (const int n : { 5, 12, 4, 16, 8, 9, 2 })
                {
                    const auto steps = undoSteps();
                    if (! helixcards::typeInto (*fresh, own, juce::String (n)))
                        bad.add ("no knob");
                    offline.dispatchPendingMessages();
                    const auto a = (int) stored (own), b = (int) stored (plus);
                    if ((n <= 8 ? a != n || b != 0 : b != n) || undoSteps() != steps + 1)
                        bad.add (juce::String (n) + " -> " + juce::String (a) + " / " + juce::String (b));
                }
                for (const auto& [a, b, plays] : { std::array<int, 3> { 5, 0, 5 }, { 5, 12, 12 }, { 3, 2, 2 } }) // (what is there is shown, and left)
                {
                    put ({ { own, (double) a }, { plus, (double) b } });
                    const auto before = allStored();
                    auto again = makePage();
                    if (! helixcards::typeInto (*again, own, juce::String (plays)) || allStored() != before)
                        bad.add ("shows another count for " + juce::String (a) + " / " + juce::String (b));
                }
                put ({ { own, 5.0 }, { plus, 12.0 } });
                offline.editSong ([plus] (Song& s) { s.midiLinks.push_back (MidiLink (20, -1, { AutomationTargetKind::channelParam, 0, 0, plus })); }, false);
                offline.dispatchPendingMessages();
                (void) helixcards::typeInto (*fresh, own, "4");
                offline.dispatchPendingMessages();
                if ((int) stored (own) != 5 || (int) stored (plus) != 4)
                    bad.add ("a linked count: " + juce::String (stored (own)) + " / " + juce::String (stored (plus)));
                check ("12 one Voices knob, 2 to 16: up to 8 the device's count, above Unison+'s", bad.isEmpty(), bad.joinIntoString (", "));
            }
            // the preset box: the bank's list, in its order; the page stays while presets are compared
            {
                loadPreset (-1);
                auto fresh = makePage();
                helixcards::showPage (*fresh, { 1, 0, 0, 0, false });
                auto* box = find (*fresh, [] (juce::Component& c) { return c.getComponentID() == "helixpreset"; });
                juce::TextButton* arrows[2] {};
                if (box != nullptr)
                    for (auto* c : box->getChildren())
                        if (auto* b = dynamic_cast<juce::TextButton*> (c))
                            (arrows[0] == nullptr ? arrows[0] : arrows[1]) = b;
                check ("12 the top row has the preset box", box != nullptr && arrows[1] != nullptr && arrows[1]->onClick != nullptr && channelPresetName (*fresh).isEmpty());
                const auto& bank = banks::bankOf (InstrumentKind::helix);
                juce::StringArray bad;
                for (int i = 0; i < (int) bank.size() && arrows[1] != nullptr; ++i)
                {
                    const auto want = banks::withPreset (offline.getSong().channels[0], i);
                    const auto steps = undoSteps();
                    arrows[1]->onClick();
                    offline.dispatchPendingMessages();
                    const auto& c = offline.getSong().channels[0];
                    if (! want || want->modelParams != c.modelParams || want->pluginState.vec() != c.pluginState.vec() || undoSteps() != steps + 1
                        || channelPresetName (*fresh) != u8 (bank[(std::size_t) i].name) || picked (*fresh, X (w::ext::distOn)) == nullptr)
                        bad.add (u8 (bank[(std::size_t) i].name));
                }
                check ("12 its arrow goes through the bank, one step each, on the same page", bad.isEmpty(), bad.joinIntoString (", "));
                const auto menu = channelPresetMenu (*fresh);
                check ("12 its list has the bank's categories", menu && menu->getNumItems() >= 4, menu ? juce::String (menu->getNumItems()) : juce::String());
            }
            // one preset box, not two: the window's, where it has one with the name in it; the page's in a docked window
            {
                loadPreset (2);
                const auto shownBox = [&find] (juce::Component& root) {
                    auto* box = find (root, [] (juce::Component& c) { return c.getComponentID() == "helixpreset"; });
                    return box != nullptr && box->isVisible();
                };
                auto own = makeChannelFrame (offline, 0);
                const bool twice = shownBox (*own);
                auto* next = dynamic_cast<juce::TextButton*> (find (*own, [] (juce::Component& c) { return c.getComponentID() == "channelpreset.next"; }));
                auto docked = makeChannelWindowForShot (offline, 0, 0);
                const bool there = shownBox (*docked);
                check ("12 the preset stands once: in the window's strip, or docked in the page", ! twice && next != nullptr && next->isVisible() && there,
                       juce::String ((int) twice) + " " + juce::String ((int) (next != nullptr && next->isVisible())) + " " + juce::String ((int) there));
                // docked in a 1000 x 700 LYNX (the Pattern layout leaves 1000 x 601): made smaller, it stays so, and shows the whole page
                const juce::Rectangle<int> area (0, 0, 1000, 601);
                const auto whole = docked->getBounds();
                const auto fit = dockedFit (*docked, whole.withPosition (400, 300), area);
                docked->setBounds (fit);
                for (const int tab : { 1, 0 }) // (a really docked window fits itself again after a tab: section 14)
                {
                    (void) showChannelWindowTab (*docked, tab);
                    docked->setBounds (dockedFit (*docked, docked->getBounds(), area));
                }
                offline.dispatchPendingMessages();
                const auto now = docked->getBounds();
                auto* last = find (*docked, [] (juce::Component& c) { return c.getComponentID() == "helixpick.-990"; });
                juce::Component* page = last != nullptr ? last->getParentComponent() : nullptr;
                const auto seen = page != nullptr ? docked->getLocalArea (page, page->getLocalBounds()) : juce::Rectangle<int>();
                check ("12 docked in a 1000 px window the whole page can be reached", whole.getHeight() > area.getHeight() && area.expanded (2).contains (now) && ! seen.isEmpty()
                           && area.contains (seen + now.getPosition()), // (a scale is kept in whole percent: the frame may be a pixel larger)
                       whole.toString() + " fits as " + fit.toString() + ", is " + now.toString() + ", the page " + seen.toString());
            }
            // the macros' names
            {
                const auto& bank = banks::bankOf (InstrumentKind::helix);
                juce::StringArray bad;
                int named192c = 0;
                for (int preset = -1; preset < (int) bank.size(); ++preset)
                {
                    loadPreset (preset);
                    auto fresh = makePage();
                    bool any = false;
                    for (int j = 0; j < w::plusMacroCount; ++j)
                    {
                        juce::StringArray moved;
                        for (int row = 0; row < w::allTargetCount; ++row)
                            if (stored (w::cellIndex (row, w::src::macro1 + j)) != 0.0)
                                moved.add (tr (u8 (w::targetName (row, (int) stored (w::oscIndex (0, w::osc::effectMode)), (int) stored (w::oscIndex (1, w::osc::effectMode))))));
                        const auto want = moved.isEmpty() ? "Macro " + juce::String (j + 1) : moved.size() == 1 ? moved[0] : juce::String (moved.size()) + " targets";
                        auto* knob = control (*fresh, w::macroIndex (j));
                        if (knob == nullptr || knob->getTitle() != want)
                            bad.add (juce::String (preset) + ": " + (knob != nullptr ? knob->getTitle() : juce::String ("none")) + ", not " + want);
                        any = any || ! moved.isEmpty();
                    }
                    named192c += any ? 1 : 0;
                }
                check ("12 a macro has the name of what it moves", bad.isEmpty() && named192c >= 18, bad.joinIntoString (", ") + " " + juce::String (named192c) + " presets");
            }
            // every parameter of the engine can be reached: as a control or in a control's right-click menu, once each on one view
            {
                loadPreset (-1);
                withSample();
                auto fresh = makePage();
                helixcards::showAllControls (true);
                std::set<int> seen;
                juce::StringArray twice;
                for (const double poly : { 1.0, 0.0 })
                    for (const double synced : { 0.0, 1.0 })
                        for (const double type : { 0.0, 2.0 }) // (Lowpass, Bandpass: each its own Circuit)
                        {
                            put ({ { w::monoPoly, poly }, { w::lfoBase (0) + w::lfo::sync, synced }, { w::lfoBase (1) + w::lfo::sync, synced }, { F (0, w::flt::type), type }, { F (1, w::flt::type), type } });
                            for (auto v : views)
                                for (int modulator = 0; modulator < 7; ++modulator)
                                {
                                    v.modulator = modulator;
                                    helixcards::showPage (*fresh, v);
                                    for (const auto index : helixcards::parametersShown (*fresh))
                                        seen.insert (index);
                                }
                        }
                helixcards::showAllControls (false);
                juce::StringArray missing;
                int parameters = 0;
                for (const auto& p : helixEngineParams())
                {
                    ++parameters;
                    if (seen.count (p.index) == 0 && p.index != w::hiQ) // (Live's Hi-Q: kept in the state, read by nothing, on no page before either)
                        missing.add (nameOf (p.index));
                }
                check ("12 all " + juce::String (parameters) + " automatable parameters are on the page", missing.isEmpty() && parameters >= 200, missing.joinIntoString (", "));
                // ... and all that the page before it had as knobs
                helixcards::useNewPage (false);
                auto old = makePage();
                juce::StringArray lost;
                std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                    if (c.getComponentID().startsWith ("helix."))
                        if (const auto index = c.getComponentID().fromFirstOccurrenceOf (".", false, false).getIntValue(); seen.count (index) == 0)
                            lost.addIfNotAlreadyThere (nameOf (index));
                    for (auto* child : c.getChildren())
                        walk (*child);
                };
                walk (*old);
                helixcards::useNewPage (true);
                check ("12 nothing of the page before it is lost", lost.isEmpty(), lost.joinIntoString (", "));
                // the grid: every source of a row
                put ({ { w::cellIndex (w::tgt::filterFreq, w::src::macro1 + 6), 0.25 } }); // (macros 5 ... 8 show once one is at work)
                helixcards::showPage (*fresh, { 2, 0, 0, 0, false, true });
                juce::StringArray noCell;
                for (int source = 0; source < w::allSourceCount; ++source)
                    if (! helixcards::typeInto (*fresh, w::cellIndex (w::tgt::filterFreq, source), "10"))
                        noCell.add (u8 (w::sourceName (source)));
                offline.dispatchPendingMessages();
                for (int source = 0; source < w::allSourceCount; ++source)
                    if (std::abs (stored (w::cellIndex (w::tgt::filterFreq, source)) - 0.1) > 1.0e-6)
                        noCell.addIfNotAlreadyThere (u8 (w::sourceName (source)) + " not set");
                check ("12 the grid has all " + juce::String (w::allSourceCount) + " sources", noCell.isEmpty(), noCell.joinIntoString (", "));
            }
            // ---- 13. the modulation: the amounts at the control, the list, the grid
            {
                const auto rowOf = [&] (juce::Component& root, int cell) {
                    return find (root, [id = "helixamount." + juce::String (cell)] (juce::Component& c) { return c.getComponentID() == id; });
                };
                const auto panelOf = [&] (juce::Component& root) { return find (root, [] (juce::Component& c) { return c.getComponentID() == "helixamounts"; }); };
                const auto cross = [&] (juce::Component& row) { drag (row, { (float) row.getWidth() - 11.0f, (float) row.getHeight() * 0.5f }, {}); };
                const auto same = [] (double a, double b) { return std::abs (a - b) < 1.0e-6; };
                const auto first = [] (int row) { const auto st = w::targetSemitones (row); return st > 0.0 ? 0.5 / st : 0.5; };
                // a source dropped on every control that can take one: its amount stands beside it, inside the page, in one step
                juce::StringArray bad;
                std::set<int> dropped;
                loadPreset (-1);
                withSample();
                put ({ { w::unisonMode, 1.0 }, { w::monoPoly, 0.0 }, { F (0, w::flt::type), 4.0 }, { F (1, w::flt::type), 4.0 } });
                {
                    auto fresh = makePage();
                    helixcards::showAllControls (true);
                    int source = 0;
                    for (auto v : views)
                        for (int modulator = v.source == 0 ? 0 : 6; modulator < 7; ++modulator)
                            for (int filterShown = 0; filterShown < (v.source == 0 && modulator == 0 ? 2 : 1); ++filterShown)
                            {
                                v.modulator = modulator, v.filter = filterShown;
                                helixcards::showPage (*fresh, v);
                                for (const auto& p : helixEngineParams())
                                {
                                    const auto row = w::targetOfParam (p.index);
                                    auto* target = row >= 0 ? control (*fresh, p.index) : nullptr;
                                    auto* drop = dynamic_cast<juce::DragAndDropTarget*> (target);
                                    if (drop == nullptr || dropped.count (p.index) != 0)
                                        continue;
                                    dropped.insert (p.index);
                                    source = (source + 1) % w::allSourceCount;
                                    const auto cell = w::cellIndex (row, source);
                                    put ({ { cell, 0.0 } });
                                    const auto steps = undoSteps();
                                    drop->itemDropped ({ "helixmod:" + juce::String (source), nullptr, {} });
                                    offline.dispatchPendingMessages();
                                    auto* panel = panelOf (*fresh);
                                    auto* amount = panel != nullptr ? rowOf (*panel, cell) : nullptr;
                                    if (! same (stored (cell), first (row)) || undoSteps() != steps + 1)
                                        bad.add (nameOf (p.index) + ": " + juce::String (stored (cell)));
                                    if (amount == nullptr || ! fresh->getLocalBounds().contains (panel->getBounds()) || panel->getBounds().intersects (target->getBounds()))
                                    {
                                        bad.add (nameOf (p.index) + (panel == nullptr ? ": no panel" : amount == nullptr ? ": no amount" : ": the panel stands at " + panel->getBounds().toString()));
                                        continue;
                                    }
                                    const juce::Component::SafePointer<juce::Component> gone (amount);
                                    cross (*amount);
                                    offline.dispatchPendingMessages();
                                    if (stored (cell) != 0.0 || undoSteps() != steps + 2 || rowOf (*fresh, cell) != nullptr || gone == nullptr)
                                        bad.add (nameOf (p.index) + ": its cross");
                                }
                            }
                    helixcards::showAllControls (false);
                }
                std::set<int> rowsDropped;
                for (const auto index : dropped)
                    rowsDropped.insert (w::targetOfParam (index));
                for (const auto& p : helixEngineParams()) // (two controls can share a row: a rate in Hz and in bars)
                    if (const auto row = w::targetOfParam (p.index); row >= 0 && rowsDropped.count (row) == 0)
                        bad.add (nameOf (p.index) + ": no control");
                check ("13 a source dropped on a control opens its amount there, " + juce::String ((int) dropped.size()) + " controls", bad.isEmpty() && ! dropped.empty(), bad.joinIntoString (", "));
                // the panel's ways: the amount drawn and typed, Escape, the ring, the knob's middle, undo
                bad.clear();
                {
                    loadPreset (-1);
                    auto fresh = makePage();
                    const auto index = w::oscIndex (0, w::osc::position), row = w::targetOfParam (index), cell = w::cellIndex (row, w::src::lfo1);
                    auto* knob = control (*fresh, index);
                    dynamic_cast<juce::DragAndDropTarget&> (*knob).itemDropped ({ "helixmod:" + juce::String (w::src::lfo1), nullptr, {} });
                    offline.dispatchPendingMessages();
                    auto* amount = rowOf (*fresh, cell);
                    if (amount != nullptr)
                    {
                        drag (*amount, { 130.0f, (float) amount->getHeight() * 0.5f }, { -20.0f, 0.0f });
                        offline.dispatchPendingMessages();
                        if (const auto now = stored (cell); ! (now < 0.45 && now > 0.0))
                            bad.add ("the drag gives " + juce::String (now));
                        if (! helixcards::typeInto (*fresh, cell, "-25") || ! same (stored (cell), -0.25))
                            bad.add ("typed: " + juce::String (stored (cell)));
                        if (! helixcards::typeInto (*fresh, cell, "0") || rowOf (*fresh, cell) == nullptr)
                            bad.add ("a row at 0 went away under the hand");
                        (void) helixcards::typeInto (*fresh, cell, "40");
                    }
                    else
                        bad.add ("no amount");
                    if (auto* panel = panelOf (*fresh); panel == nullptr || ! panel->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) || panelOf (*fresh) != nullptr)
                        bad.add ("Escape does not close it");
                    const auto hint = dynamic_cast<ui::HintSource&> (*knob).hintAt ({}).text;
                    if (! hint.contains ("LFO 1 +40 %"))
                        bad.add ("the knob's hint: " + hint);
                    const auto middle = juce::Point<float> ((float) knob->getWidth() * 0.5f, 13.0f + (float) (knob->getHeight() - 26) * 0.5f);
                    drag (*knob, middle, {});
                    if (panelOf (*fresh) != nullptr)
                        bad.add ("a click on the knob's middle opens it");
                    drag (*knob, middle.translated (0.0f, -17.0f), {}); // (its ring is 34 px across)
                    if (panelOf (*fresh) == nullptr)
                        bad.add ("a click on the ring does not open it");
                    helixcards::showPage (*fresh, { 1, 0, 0, 0, false });
                    if (panelOf (*fresh) != nullptr)
                        bad.add ("it stays when its knob goes");
                    offline.undo();
                    offline.dispatchPendingMessages();
                    if (stored (cell) != 0.0)
                        bad.add ("undo gives " + juce::String (stored (cell)));
                }
                check ("13 the amounts at a knob: drawn, typed, closed, opened by its ring, undone", bad.isEmpty(), bad.joinIntoString (", "));
                // every target and every source through "Add a modulation": list and grid show the same, and both set it
                bad.clear();
                {
                    loadPreset (-1);
                    auto fresh = makePage();
                    (void) helixcards::typeInto (*fresh, w::macroIndex (0), "50"); // (a step: what was undone before is no longer counted)
                    offline.dispatchPendingMessages();
                    for (int target = 0; target < w::allTargetCount; ++target)
                    {
                        const auto source = target % w::allSourceCount, cell = w::cellIndex (target, source);
                        put ({ { cell, 0.0 } });
                        helixcards::showPage (*fresh, { 2, 0, 0, 0, false, false });
                        const auto steps = undoSteps();
                        const bool there = helixcards::addModulation (*fresh, target, source);
                        offline.dispatchPendingMessages();
                        const auto name = u8 (w::targetName (target)) + " / " + u8 (w::sourceName (source));
                        if (! there || ! same (stored (cell), first (target)) || undoSteps() != steps + 1 || rowOf (*fresh, cell) == nullptr)
                            bad.add (name + ": not in the list");
                        const auto st = w::targetSemitones (target);
                        if (! helixcards::typeInto (*fresh, cell, "12") || ! same (stored (cell), st > 0.0 ? 12.0 / st : 0.12))
                            bad.add (name + ": the list sets " + juce::String (stored (cell)));
                        helixcards::showPage (*fresh, { 2, 0, 0, 0, false, true });
                        put ({ { w::cellIndex (0, w::src::macro1 + 7), 0.1 } }); // (the grid's columns of the macros 5 ... 8)
                        if (rowOf (*fresh, cell) != nullptr || ! helixcards::typeInto (*fresh, cell, "6") || ! same (stored (cell), st > 0.0 ? 6.0 / st : 0.06))
                            bad.add (name + ": the grid sets " + juce::String (stored (cell)));
                    }
                }
                check ("13 every target and every source, in the list and in the grid", bad.isEmpty(), bad.joinIntoString (", "));
                // the list agrees with the tab's number: the sound's own rows first, then those of every new sound
                bad.clear();
                {
                    const auto normal = helixDefaults();
                    for (int preset = -1; preset < (int) banks::bankOf (InstrumentKind::helix).size(); ++preset)
                    {
                        loadPreset (preset);
                        auto fresh = makePage();
                        helixcards::showPage (*fresh, { 2, 0, 0, 0, false, false });
                        const auto list = helixcards::modulationList (*fresh);
                        int amounts = 0;
                        bool right = list.number == list.above;
                        for (int target = 0; target < w::allTargetCount; ++target)
                            for (int source = 0; source < w::allSourceCount; ++source)
                            {
                                const auto cell = w::cellIndex (target, source);
                                amounts += stored (cell) != 0.0 ? 1 : 0;
                                if (auto* row = rowOf (*fresh, cell); row != nullptr && row->isVisible()) // (the ones that every new sound has stand below the line)
                                    right = right && (same (stored (cell), normal[(std::size_t) cell]) ? row->getY() > list.above * row->getHeight() : row->getY() < list.above * row->getHeight());
                            }
                        if (! right || list.rows != amounts)
                            bad.add (juce::String (preset) + ": " + juce::String (list.number) + " on the tab, " + juce::String (list.above) + " above the line, " + juce::String (list.rows) + " of " + juce::String (amounts) + " rows");
                    }
                    // one of every new sound's rows is changed: it stays under the hand, and stands above the line afterwards
                    loadPreset (-1);
                    auto fresh = makePage();
                    helixcards::showPage (*fresh, { 2, 0, 0, 0, false, false });
                    const auto cell = w::cellIndex (w::tgt::amp, w::src::velocity);
                    if (auto* row = rowOf (*fresh, cell); row != nullptr)
                    {
                        const auto y = row->getY();
                        const auto source = juce::Desktop::getInstance().getMainMouseSource();
                        const juce::Point<float> from (400.0f, 11.0f), to (370.0f, 11.0f);
                        const auto event = [&] (juce::Point<float> p) {
                            const auto now = juce::Time::getCurrentTime();
                            return juce::MouseEvent (source, p, left, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, row, row, now, from, now, 1, p != from);
                        };
                        row->mouseDown (event (from));
                        row->mouseDrag (event (to));
                        offline.dispatchPendingMessages();
                        const auto during = helixcards::modulationList (*fresh);
                        if (row->getY() != y || during.above != 0 || during.number != 1)
                            bad.add ("in the drag it goes from " + juce::String (y) + " to " + juce::String (row->getY()) + ", the tab has " + juce::String (during.number));
                        row->mouseUp (event (to));
                        (void) helixcards::followAutomation (*fresh);
                        if (row->getY() != 0 || helixcards::modulationList (*fresh).above != 1)
                            bad.add ("after the drag it stands at " + juce::String (row->getY()));
                    }
                    else
                        bad.add ("no row of Velocity on Amp");
                }
                check ("13 the list's rows above the line are the tab's number", bad.isEmpty(), bad.joinIntoString (", "));
                // a macro's hint names all that it moves
                {
                    loadPreset (-1);
                    put ({ { w::cellIndex (w::tgt::filterFreq, w::src::macro1), 0.3 }, { w::cellIndex (w::tgt::oscPos, w::src::macro1), 0.2 }, { w::cellIndex (w::tgt::pitch, w::src::macro1), 0.25 } });
                    auto fresh = makePage();
                    auto* knob = control (*fresh, w::macroIndex (0));
                    auto* hinted = dynamic_cast<ui::HintSource*> (knob);
                    const auto hint = hinted != nullptr ? hinted->hintAt ({}).text : juce::String();
                    check ("13 a macro's hint names all its targets", knob != nullptr && knob->getTitle() == "3 targets" && hint.contains ("Osc 1 Pos, Filter 1 Freq, Pitch"), hint);
                }
                // an automation that switches an effect on: the page shows the effect while it plays, and off again when it stops
                {
                    loadPreset (-1);
                    offline.editSong ([&] (Song& s) {
                        Automation a;
                        a.target = { AutomationTargetKind::channelParam, 0, 0, X (w::ext::reverbOn) };
                        a.points.clear();
                        for (const std::int64_t tick : { std::int64_t { 0 }, std::int64_t { 96000 } })
                        {
                            AutomationPoint p;
                            p.tick = tick, p.value = 1.0f;
                            a.points.push_back (p);
                        }
                        s.automations.push_back (a);
                        Clip clip;
                        clip.kind = ClipKind::automation;
                        clip.automation = (int) s.automations.size() - 1;
                        clip.start = 0, clip.length = 96000;
                        s.playlist.push_back (clip);
                        s.mode = PlayMode::song;
                    }, false);
                    offline.dispatchPendingMessages();
                    auto fresh = makePage();
                    helixcards::showPage (*fresh, { 1, 0, 0, 0, false });
                    const auto size = X (w::ext::reverbSize);
                    const auto follow = [&] {
                        juce::Thread::sleep (20); // (the engine works the shown values out anew every 5 or 12 ms)
                        (void) helixcards::followAutomation (*fresh);
                        return control (*fresh, size) != nullptr;
                    };
                    const bool before = follow();
                    const auto was = allStored();
                    offline.play();
                    const bool playing = follow();
                    offline.stop();
                    const bool after = follow();
                    check ("13 an effect that an automation switches on shows while it plays", ! before && playing && ! after && allStored() == was,
                           juce::String ((int) before) + " " + juce::String ((int) playing) + " " + juce::String ((int) after));
                    offline.editSong ([] (Song& s) { s.playlist.pop_back(), s.automations.pop_back(), s.mode = PlayMode::pattern; }, false);
                    offline.dispatchPendingMessages();
                }
                // no text cut in the languages: the grid, and the amounts at a knob
                {
                    juce::StringArray cut;
                    for (const auto& language : i18n::languages())
                    {
                        i18n::apply (language.id);
                        auto fresh = makePage();
                        fresh->setVisible (true);
                        helixcards::showPage (*fresh, {});
                        if (auto* drop = dynamic_cast<juce::DragAndDropTarget*> (control (*fresh, F (0, w::flt::freq))))
                            drop->itemDropped ({ "helixmod:" + juce::String (w::src::pitchBend), nullptr, {} });
                        offline.dispatchPendingMessages();
                        if (panelOf (*fresh) == nullptr)
                            cut.add (juce::String (language.id) + " no panel");
                        for (int i = 0; i < 2; ++i)
                        {
                            for (const auto& c : textfit::paintedCuts (*fresh))
                                cut.addIfNotAlreadyThere (juce::String (language.id) + " " + c.text);
                            helixcards::showPage (*fresh, { 2, 0, 0, 0, false, true });
                        }
                    }
                    i18n::apply ("en");
                    check ("13 the amounts and the grid: no text is cut in any language", cut.isEmpty(), cut.joinIntoString (", "));
                }
                // a screen reader: every control has a name, a knob its value
                {
                    loadPreset (-1);
                    withSample();
                    juce::Component window;
                    std::unique_ptr<juce::Component> fresh = makePage();
                    window.setSize (fresh->getWidth(), fresh->getHeight());
                    window.addAndMakeVisible (*fresh);
                    window.addToDesktop (juce::ComponentPeer::windowIsTemporary);
                    window.setVisible (true);
                    juce::StringArray nameless;
                    int read = 0;
                    std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                        for (auto* child : c.getChildren())
                            if (child->isVisible())
                            {
                                if (child->getComponentID().startsWith ("helix") && child->getComponentID() != "helixpreset" && child->getComponentID() != "helixamounts")
                                {
                                    ++read;
                                    auto* h = child->getAccessibilityHandler();
                                    if (h == nullptr || h->getTitle().trim().isEmpty() || (child->getComponentID().startsWith ("helix.") && (h->getValueInterface() == nullptr || h->getValueInterface()->getCurrentValueAsString().isEmpty())))
                                        nameless.addIfNotAlreadyThere (child->getComponentID());
                                }
                                walk (*child);
                            }
                    };
                    for (const auto& v : views)
                    {
                        helixcards::showPage (*fresh, v);
                        walk (*fresh);
                    }
                    window.removeFromDesktop();
                    window.removeChildComponent (fresh.get());
                    check ("13 a screen reader has a name for every control", nameless.isEmpty() && read > 200, juce::String (read) + " controls, without: " + nameless.joinIntoString (", "));
                }
            }
            // the dots of the filter picture, whole at both ends
            {
                juce::StringArray bad;
                for (const double hz : { 20.0, 20480.0 })
                {
                    loadPreset (-1);
                    put ({ { F (0, w::flt::on), 1.0 }, { F (1, w::flt::on), 0.0 }, { F (0, w::flt::freq), hz }, { F (0, w::flt::res), 0.3 } });
                    auto fresh = makePage();
                    helixcards::showPage (*fresh, {});
                    auto* picture = named (*fresh, "FilterDisplay");
                    if (picture == nullptr)
                        continue;
                    const auto image = shot (*picture);
                    const auto red = theme::colour::accent;
                    int from = image.getWidth(), to = -1;
                    for (int y = 0; y < image.getHeight(); ++y)
                        for (int x = 0; x < image.getWidth(); ++x)
                            if (const auto p = image.getPixelAt (x, y); std::abs (p.getRed() - red.getRed()) + std::abs (p.getGreen() - red.getGreen()) + std::abs (p.getBlue() - red.getBlue()) < 12)
                                from = std::min (from, x), to = std::max (to, x);
                    if (to - from < 9 || from < 1 || to > image.getWidth() - 2)
                        bad.add (juce::String (hz) + " Hz: " + juce::String (from) + " to " + juce::String (to) + " of " + juce::String (image.getWidth()));
                }
                check ("12 the filter's dot is whole at 20 Hz and 20 kHz", bad.isEmpty(), bad.joinIntoString (", "));
            }
            // looking at an older project's channel, or at any preset, leaves its state and its sound
            {
                const auto render = [&offline] {
                    const auto& c = offline.getSong().channels[0];
                    std::vector<double> state (c.modelParams.begin(), c.modelParams.end());
                    const auto normal = w::defaults();
                    for (auto i = state.size(); i < (std::size_t) w::stateSize; ++i)
                        state.push_back (normal[i]);
                    w::HelixUserData d;
                    const bool own = w::decodeUserData (c.pluginState.vec(), d);
                    return w::renderReference (state, { { 0, 60, 0.8f, 9000 }, { 2000, 67, 0.6f, 9000 } }, 48000.0, 14400, 256, 120.0, own ? &d : nullptr);
                };
                const auto& bank = banks::bankOf (InstrumentKind::helix);
                juce::StringArray bad;
                const int olderSizes[4] { w::liveStateSize, w::ext2Base, w::ext3Base, w::ext4Base }; // (as those versions wrote them)
                for (int i = 0; i < (int) bank.size() + 4; ++i)
                {
                    const auto older = i - (int) bank.size();
                    loadPreset (older < 0 ? i : 0);
                    if (older >= 0)
                        offline.editSong ([&] (Song& s) {
                            auto values = std::vector<float> (s.channels[0].modelParams.begin(), s.channels[0].modelParams.end());
                            values.resize ((std::size_t) olderSizes[older]);
                            if (older > 0)
                                values[(std::size_t) w::extBase] = (float) older; // (their revision)
                            s.channels[0].modelParams.assign (values.begin(), values.end());
                            s.channels[0].engineRev = older < 2 ? 0 : 20;
                        }, false);
                    offline.dispatchPendingMessages();
                    const auto before = allStored();
                    const auto sound = render();
                    auto fresh = makePage();
                    for (const bool all : { false, true })
                    {
                        helixcards::showAllControls (all);
                        for (auto v : views)
                        {
                            helixcards::showPage (*fresh, v);
                            pressAll (*fresh);
                            offline.dispatchPendingMessages();
                        }
                    }
                    helixcards::showAllControls (false);
                    const auto name = older < 0 ? u8 (bank[(std::size_t) i].name) : "older project " + juce::String (older);
                    float loudest = 0.0f;
                    for (const auto v : sound)
                        loudest = std::max (loudest, std::abs (v));
                    if (allStored() != before || render() != sound)
                        bad.add (name + " changed");
                    if (! (loudest > 1.0e-4f))
                        bad.add (name + " is silent");
                }
                check ("12 all presets and four older projects are the same, bit by bit, after a walk through the page", bad.isEmpty(), bad.joinIntoString (", "));
            }
            // the languages: no text cut, on any page, at the size it has in the window
            {
                loadPreset (-1);
                withSample();
                juce::StringArray cut;
                int texts = 0;
                for (const auto& language : i18n::languages())
                {
                    i18n::apply (language.id);
                    for (const bool all : { false, true })
                    {
                        helixcards::showAllControls (all);
                        auto fresh = makePage();
                        fresh->setVisible (true);
                        for (auto v : views)
                        {
                            helixcards::showPage (*fresh, v);
                            ++texts;
                            for (const auto& c : textfit::paintedCuts (*fresh))
                                cut.addIfNotAlreadyThere (juce::String (language.id) + " " + c.text);
                        }
                    }
                }
                helixcards::showAllControls (false);
                i18n::apply ("en");
                check ("12 no text is cut in " + juce::String ((int) i18n::languages().size()) + " languages (" + juce::String (texts) + " views)", cut.isEmpty(), cut.joinIntoString (", "));
            }
            // the themes: the text, the quiet text and a lit button's text against what they stand on
            {
                juce::StringArray weak;
                for (const auto& theme : themes::builtInThemes())
                {
                    const auto p = themes::derivePalette (theme.accent, theme.background);
                    const auto lit = themes::buttonLook (p, themes::ButtonKind::secondary, true, 0.0, false, true);
                    for (const auto& [what, ink, ground] : { std::tuple<const char*, std::uint32_t, std::uint32_t> { "text on a panel", p.textPrimary, p.bg2 }, { "quiet text on a panel", p.textSecondary, p.bg2 },
                                                             { "text in a box", p.textPrimary, p.bg1 }, { "quiet text in a picture", p.textSecondary, p.bg0 }, { "quiet text beside the panels", p.textSecondary, p.bg1 }, { "text on a chosen row", p.textPrimary, p.border },
                                                             { "a lit button's text", lit.content, lit.fill } })
                        if (const auto ratio = themes::contrastRatio (ink, ground); ratio < 4.5)
                            weak.add (juce::String (theme.name) + ": " + what + " " + juce::String (ratio, 2));
                }
                check ("12 every text is at least 4.5:1 in every theme", weak.isEmpty(), weak.joinIntoString (", "));
            }
        }
        helixcards::useNewPage (pageWas);
        i18n::apply (languageWas);
        if (const auto windows = channelWindows192cCheck (log, false); windows != "OK" && result == "OK")
            result = windows;
        if (const auto page = braidPage192cCheck (log); page != "OK" && result == "OK")
            result = page;
        if (const auto places = pagePlaces192cCheck (log, false); places != "OK" && result == "OK")
            result = places;
        if (const auto repeats = pageRepeats192cCheck (log, 12, { 1.25 }); repeats != "OK" && result == "OK")
            result = repeats;
        if (const auto outside = pageOutside192cCheck (log, false); outside != "OK" && result == "OK")
            result = outside;
        if (const auto alone = pageItems192cCheck (log, false); alone != "OK" && result == "OK")
            result = alone;
        if (const auto outlines = outlines192cCheck (log); outlines != "OK" && result == "OK")
            result = outlines;
        return result;
    }

    // Windows (JUCE fix 710): an outline whose rectangle lies just outside the painted area, but whose line reaches into it, is drawn
    // there as in a whole paint. Every kind of outline in Direct2D, at a display's scales, the area ending in the first and the second
    // row or column that the line touches, on each side
    juce::String outlines192cCheck (juce::String& log)
    {
       #if JUCE_WINDOWS
        enum { rounded, ellipse, rectangle, path, line, kinds };
        static const char* const names[] = { "rounded rectangle", "ellipse", "rectangle", "stroked path", "line" };
        int off[kinds] = {}, wrong[kinds] = {}, tried = 0;
        juce::String first[kinds];
        bool direct = true;
        for (const auto scale : { 1.0f, 1.25f, 1.5f, 1.75f })
            for (const auto thick : { 1.0f, 3.0f })
                for (const auto shift : { 0.0f, 0.25f, 0.5f, 0.84f })
                    for (int kind = 0; kind < kinds; ++kind)
                    {
                        const juce::Rectangle<float> r (20.0f + shift, 20.0f + shift, 30.0f, 24.0f);
                        const auto size = (int) std::ceil (70.0f * scale);
                        const auto draw = [&] (const juce::Rectangle<int>* area) {
                            juce::Image image (juce::Image::ARGB, size, size, true, juce::NativeImageType());
                            {
                                juce::Graphics g (image);
                                direct = direct && juce::String (typeid (g.getInternalContext()).name()).contains ("Direct2D");
                                if (area != nullptr)
                                    g.reduceClipRegion (*area);
                                if (scale > 1.0f)
                                    g.addTransform (juce::AffineTransform::scale (scale));
                                g.setColour (juce::Colours::white);
                                if (kind == rounded)
                                    g.drawRoundedRectangle (r, 4.0f, thick);
                                else if (kind == ellipse)
                                    g.drawEllipse (r, thick);
                                else if (kind == rectangle)
                                    g.drawRect (r, thick);
                                else if (kind == line) // (all four sides)
                                    for (const auto& side : { juce::Line<float> (r.getTopLeft(), r.getTopRight()), juce::Line<float> (r.getBottomLeft(), r.getBottomRight()),
                                                              juce::Line<float> (r.getTopLeft(), r.getBottomLeft()), juce::Line<float> (r.getTopRight(), r.getBottomRight()) })
                                        g.drawLine (side, thick);
                                else
                                {
                                    juce::Path p;
                                    p.addRoundedRectangle (r, 4.0f);
                                    g.strokePath (p, juce::PathStrokeType (thick));
                                }
                            }
                            return image;
                        };
                        const auto whole = draw (nullptr);
                        const auto reach = kind == rectangle ? r : r.expanded (thick * 0.5f); // (a rectangle's line lies inside it)
                        const auto left = (int) std::floor (reach.getX() * scale), top = (int) std::floor (reach.getY() * scale), right = (int) std::ceil (reach.getRight() * scale),
                                   bottom = (int) std::ceil (reach.getBottom() * scale);
                        for (int in = 1; in <= 2; ++in)
                            for (const auto& area : { juce::Rectangle<int> (0, 0, size, top + in), juce::Rectangle<int> (0, 0, left + in, size),
                                                      juce::Rectangle<int> (0, bottom - in, size, size - bottom + in), juce::Rectangle<int> (right - in, 0, size - right + in, size) })
                            {
                                ++tried;
                                const auto part = draw (&area);
                                const juce::Image::BitmapData a (part, juce::Image::BitmapData::readOnly), b (whole, juce::Image::BitmapData::readOnly);
                                int most = 0;
                                for (int y = area.getY(); y < area.getBottom(); ++y)
                                    for (int x = area.getX(); x < area.getRight(); ++x)
                                        most = juce::jmax (most, std::abs ((int) a.getPixelColour (x, y).getAlpha() - (int) b.getPixelColour (x, y).getAlpha()));
                                if (most > 1)
                                {
                                    ++wrong[kind];
                                    off[kind] = juce::jmax (off[kind], most);
                                    if (first[kind].isEmpty())
                                        first[kind] = ", first at " + juce::String (juce::roundToInt (scale * 100.0f)) + " %, line " + juce::String (thick) + ", at " + juce::String (r.getX()) + ", area " + area.toString();
                                }
                            }
                    }
        if (! direct)
        {
            log << "     19 not run: pictures are not drawn with Direct2D here\n";
            return "OK";
        }
        bool ok = true;
        for (int kind = 0; kind < kinds; ++kind)
        {
            ok = ok && wrong[kind] == 0;
            log << (wrong[kind] == 0 ? "ok   " : "FAIL ") << "19 Direct2D, " << names[kind] << ": " << wrong[kind] << " of " << tried / kinds << " partial paints lose some of its line, up to " << off[kind] << " of 255" << first[kind] << "\n";
        }
        return ok ? "OK" : "ERROR 19 an outline is missing at the edge of a partial paint";
       #else
        juce::ignoreUnused (log);
        return "OK";
       #endif
    }

    // Every built-in instrument's channel window docked in a LYNX of 1000 x 700 and of 1400 x 860 (the Pattern layout's room for
    // docked windows): the window and its page are whole inside it, on every tab, at 65 % of the page's size or more; sized by its right and its bottom edge,
    // smaller and larger, the page follows; Captionize and back gives the same window; the size is in the project and there again after closing and opening; a window that
    // was only made smaller to fit writes no size. `docking`: real windows docked in a stand-in main window, where docking is
    // on (--round192cwindowstest <report>); else, as in the self-test, the same windows off the screen, placed by dockedFit.
    juce::String channelWindows192cCheck (juce::String& log, bool docking)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::StringArray bad;
        int seen = 0;
        docking = docking && nativechild::dockingEnabled();
        const auto started = juce::Time::getMillisecondCounter();
        auto* const dockBefore = dynamic_cast<Workspace*> (editorDockArea());
        const auto detachedBefore = editorsDetachedNow();
        juce::DocumentWindow standIn ("LYNX (channel windows check)", juce::Colours::black, 0, docking);
        juce::Component room;
        auto desk = std::make_unique<Workspace>();
        if (docking)
        {
            room.addAndMakeVisible (*desk);
            standIn.setUsingNativeTitleBar (true);
            standIn.setContentNonOwned (&room, false);
            standIn.setBounds (20, 20, 960, 660);
            standIn.setVisible (true);
            setEditorDock (desk.get());
            setEditorsDetached (false);
        }
        struct Open // one window, closed at the end
        {
            std::unique_ptr<juce::Component> made;
            juce::DocumentWindow* window = nullptr;
            ~Open() { closeChannelSettings(); }
        };
        AudioEngine lister (false);
        struct Entry
        {
            juce::String label;
            std::optional<ChannelDef> channel;
        };
        std::vector<Entry> entries;
        {
            ChannelDef c; // (the list below has every instrument but this one)
            c.name = "Sampler";
            c.instrument = InstrumentKind::sampler;
            entries.push_back ({ "Sampler", c });
        }
        for (const auto& e : generators::entries (lister))
            if (e.kind != InstrumentKind::plugin && e.kind != InstrumentKind::sampler)
                entries.push_back ({ e.label, e.make() });
        for (const auto& entry : entries)
        {
            const auto& channel = entry.channel;
            if (! channel || ! hasChannelSettings (channel->instrument) || channel->instrument == InstrumentKind::patcher) // (a window of its own)
                continue;
            ++seen;
            for (const auto& area : { juce::Rectangle<int> (0, 0, 1000, 601), juce::Rectangle<int> (0, 0, 1400, 761) })
            {
                AudioEngine engine (false);
                Song song;
                song.mixer = Song::defaultMixer (2);
                song.channels.push_back (*channel);
                song.channels.back().editorScale = 0;
                song.patterns.emplace_back();
                engine.setSong (std::move (song));
                engine.dispatchPendingMessages();
                desk->setBounds (area);
                const auto say = [&bad, &entry, &area] (const juce::String& what) { bad.add (juce::String (entry.label) + " at " + juce::String (area.getWidth()) + ": " + what); };
                const auto open = [&] {
                    auto o = std::make_unique<Open>();
                    if (docking)
                    {
                        openChannelSettings (engine, 0);
                        const auto docked = dockedEditorWindows();
                        o->window = docked.empty() ? nullptr : docked.back();
                    }
                    else
                    {
                        o->made = makeChannelWindowForShot (engine, 0, 0);
                        o->window = dynamic_cast<juce::DocumentWindow*> (o->made.get());
                        if (o->window != nullptr)
                            o->window->setBounds (dockedFit (*o->window, o->window->getBounds().withCentre (area.getCentre()), area));
                    }
                    engine.dispatchPendingMessages();
                    return o;
                };
                // the smallest size a window can be given
                const auto least = [] (juce::DocumentWindow& window) -> juce::Point<int> {
                    auto* content = window.getContentComponent();
                    auto* page = content != nullptr ? content->getChildComponent (0) : nullptr;
                    if (page == nullptr)
                        return {};
                    const auto border = window.getContentComponentBorder();
                    const auto factor = (double) editorscale::minPercent / editorscale::defaultPercent;
                    return { juce::roundToInt (page->getWidth() * factor) + border.getLeftAndRight(), juce::roundToInt (page->getHeight() * factor) + border.getTopAndBottom() };
                };
                const auto placeOf = [&] (juce::DocumentWindow& window) { return docking ? nativechild::boundsIn (window, *desk) : window.getBounds(); };
                // the page inside its window, and as large as the window lets it be; empty: right
                const auto pageFault = [] (juce::DocumentWindow& window) -> juce::String {
                    auto* content = window.getContentComponent();
                    auto* page = content != nullptr ? content->getChildComponent (0) : nullptr;
                    if (page == nullptr)
                        return "no page";
                    const auto r = content->getLocalArea (page, page->getLocalBounds());
                    const auto slack = juce::jmin (content->getWidth() - r.getWidth(), content->getHeight() - r.getHeight());
                    if (! content->getLocalBounds().expanded (1).contains (r) || slack > 2)
                        return "the page " + r.toString() + " in " + content->getLocalBounds().toString();
                    return {};
                };
                juce::Rectangle<int> last;
                {
                    auto o = open();
                    if (o->window == nullptr)
                    {
                        say ("no window");
                        continue;
                    }
                    auto& window = *o->window;
                    const auto tabs = juce::jmax (1, channelWindowTabs (window));
                    for (int tab = 0; tab <= tabs; ++tab) // (and the first one again)
                    {
                        (void) showChannelWindowTab (window, tab % tabs);
                        if (! docking)
                            window.setBounds (dockedFit (window, window.getBounds(), area)); // (a docked one does it by itself)
                        engine.dispatchPendingMessages();
                        // (below 65 % the labels of 11 to 12 px are no longer readable: such a page needs another layout)
                        if (auto* content = window.getContentComponent(); content != nullptr && content->getChildComponent (0) != nullptr)
                            if (const auto part = (double) content->getWidth() / content->getChildComponent (0)->getWidth(); part < 0.65)
                                say ("tab " + juce::String (tab % tabs) + " is drawn at " + juce::String (juce::roundToInt (part * 100.0)) + " %");
                        if (const auto at = placeOf (window); ! area.contains (at))
                            say ("tab " + juce::String (tab % tabs) + " stands at " + at.toString());
                        if (const auto fault = pageFault (window); fault.isNotEmpty())
                            say ("tab " + juce::String (tab % tabs) + ": " + fault);
                    }
                    if (engine.getSong().channels[0].editorScale != 0)
                        say ("fitting wrote the size " + juce::String (engine.getSong().channels[0].editorScale));
                    // its edges, as the mouse moves them (ResizableBorderComponent): the right one, then the bottom one
                    auto* limits = window.getConstrainer();
                    if (limits == nullptr || ! window.isResizable())
                    {
                        say ("cannot be sized");
                        continue;
                    }
                    const auto whole = window.getBounds();
                    for (const auto& [right, part] : { std::pair { true, 0.8 }, { true, 0.95 }, { false, 0.75 }, { false, 0.9 } })
                    {
                        const auto before = window.getBounds();
                        const auto wanted = right ? before.withWidth (juce::roundToInt (whole.getWidth() * part)) : before.withHeight (juce::roundToInt (whole.getHeight() * part));
                        limits->resizeStart();
                        limits->setBoundsForComponent (&window, wanted, false, false, ! right, right);
                        limits->resizeEnd();
                        engine.dispatchPendingMessages();
                        const auto now = window.getBounds();
                        const auto off = right ? now.getWidth() - juce::jmax (wanted.getWidth(), least (window).x) : now.getHeight() - juce::jmax (wanted.getHeight(), least (window).y);
                        if (std::abs (off) > 2 || (right ? now.getHeight() < before.getHeight() : now.getWidth() < before.getWidth()) != (part == 0.8 || part == 0.75))
                            say (juce::String (right ? "right" : "bottom") + " edge from " + before.toString() + " to " + wanted.toString() + " gives " + now.toString());
                        if (const auto fault = pageFault (window); fault.isNotEmpty())
                            say ("drawn by its edge: " + fault);
                    }
                    last = window.getBounds();
                    // FL's Captionize and back: the same window, its page as large as before
                    (void) pressChannelCaptionize (window);
                    (void) pressChannelCaptionize (window);
                    engine.dispatchPendingMessages();
                    if (window.getBounds() != last)
                        say ("after Captionize " + window.getBounds().toString() + ", before " + last.toString());
                    if (const auto fault = pageFault (window); fault.isNotEmpty())
                        say ("after Captionize: " + fault);
                    if (engine.getSong().channels[0].editorScale == 0)
                        say ("the drawn size is not in the project");
                }
                auto again = open();
                if (again->window == nullptr)
                    say ("does not open again");
                else if (const auto now = again->window->getBounds(); std::abs (now.getWidth() - last.getWidth()) > 5 || std::abs (now.getHeight() - last.getHeight()) > 5) // (whole percents)
                    say ("closed as " + last.toString() + ", opened as " + now.toString());
            }
        }
        if (docking)
        {
            setEditorDock (dockBefore);
            setEditorsDetached (detachedBefore);
        }
        const auto what = "14 " + juce::String (seen) + " instruments' windows " + (docking ? "docked" : "placed") + " at 1000 and 1400 px: whole, sized by their edges, the size kept";
        log << (bad.isEmpty() && seen > 40 ? "ok   " : "FAIL ") << what << "  [" << (int) ((juce::Time::getMillisecondCounter() - started) / 1000) << " s"
            << (bad.isEmpty() ? juce::String() : "; " + juce::String (bad.size()) + " faults: " + bad.joinIntoString ("; ")) << "]\n";
        return bad.isEmpty() && seen > 40 ? juce::String ("OK") : "ERROR " + what + ": " + bad.joinIntoString ("; ");
    }

    // Braid's page (core/PluginLayoutSynths.cpp braidLayout): every parameter has its control; looking at it changes neither
    // what is stored nor the sound; its switches and lists write what they show, one undo step each. `shots`: pictures of it
    juce::String braidPage192cCheck (juce::String& log, const juce::File& shots = {})
    {
        using namespace lynx;
        namespace b = braid;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        AudioEngine engine (false);
        // the parameters stored: none (a new channel), those alone (before the matrix), all of them with values from anywhere
        const auto load = [&engine] (const std::vector<float>& stored) {
            Song song;
            song.mixer = Song::defaultMixer (2);
            ChannelDef c;
            c.instrument = InstrumentKind::braid;
            c.name = "Braid";
            c.modelParams.assign (stored.begin(), stored.end());
            song.channels.push_back (c);
            song.patterns.emplace_back();
            song.patterns.back().toggleStep (0, 0);
            song.patterns.back().toggleStep (0, 6);
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
        };
        const auto stored = [&engine] {
            const auto& v = engine.getSong().channels[0].modelParams;
            return std::vector<float> (v.begin(), v.end());
        };
        const auto sound = [&engine] {
            juce::MemoryBlock data;
            AudioEngine player (false); // (a new one each time: Braid's random source runs on within one)
            player.setSong (engine.getSong());
            player.dispatchPendingMessages();
            if (std::unique_ptr<juce::AudioFormatWriter> writer { juce::WavAudioFormat().createWriterFor (new juce::MemoryOutputStream (data, false), 48000.0, 2, 32, {}, 0) })
                player.renderOffline (1.0, 48000.0, writer.get());
            return data;
        };
        const auto page = [] (juce::Component& root) {
            std::function<juce::Component* (juce::Component&)> look = [&look] (juce::Component& c) -> juce::Component* {
                if (dynamic_cast<demo::ParamSource*> (&c) != nullptr)
                    return &c;
                for (auto* child : c.getChildren())
                    if (auto* found = look (*child))
                        return found;
                return nullptr;
            };
            return look (root);
        };
        const auto place = [] (juce::Component& p, int index) {
            return dynamic_cast<demo::ParamSource&> (p).demoParamBounds ((int) AutomationTargetKind::channelParam, 0, 0, index);
        };

        std::vector<float> normal;
        for (const auto v : b::defaults())
            normal.push_back ((float) v);
        std::vector<std::vector<float>> patches { {}, normal, std::vector<float> (normal.begin(), normal.begin() + b::paramCount) };
        juce::Random random (192);
        for (int i = 0; i < 24; ++i)
        {
            auto v = normal;
            for (int index = 0; index < b::paramCount; ++index)
                if (const auto* p = modelparams::find (InstrumentKind::braid, index))
                {
                    const auto x = p->low + (p->high - p->low) * random.nextFloat();
                    v[(std::size_t) index] = p->stepped ? std::round (x) : x;
                }
            patches.push_back (std::move (v));
        }
        juce::StringArray changed;
        for (std::size_t i = 0; i < patches.size(); ++i)
        {
            load (patches[i]);
            const auto before = stored();
            const auto heard = sound();
            for (const int tab : { 0, 1, -1 })
                if (auto frame = makeChannelFrame (engine, 0, tab))
                {
                    frame->setVisible (true);
                    engine.dispatchPendingMessages();
                    (void) frame->createComponentSnapshot (frame->getLocalBounds());
                }
            engine.dispatchPendingMessages();
            if (stored() != before)
                changed.add (juce::String ((int) i) + " stored");
            if (sound() != heard || heard.getSize() < 100000)
                changed.add (juce::String ((int) i) + " sound");
        }
        check ("15 Braid: " + juce::String ((int) patches.size()) + " states are stored and sound the same, bit by bit, after a look at every page", changed.isEmpty(), changed.joinIntoString (", "));

        load (normal);
        auto frame = makeChannelFrame (engine, 0, 0);
        auto* p = frame != nullptr ? page (*frame) : nullptr;
        if (p == nullptr)
        {
            check ("15 Braid's page opens", false);
            return result;
        }
        frame->setVisible (true);
        juce::StringArray away, wrong;
        int drawn = 0;
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        for (int index = 0; index < b::paramCount; ++index)
        {
            const auto r = place (*p, index);
            const auto name = juce::String (b::paramName (index));
            if (r.isEmpty() || ! p->getLocalBounds().contains (r))
            {
                away.add (name);
                continue;
            }
            const auto at = r.getCentre().toFloat();
            if (p->getComponentAt (r.getCentre()) != p) // (a knob: a slider of its own, as before)
                continue;
            ++drawn;
            const auto* info = modelparams::find (InstrumentKind::braid, index);
            const auto all = stored();
            const auto was = all[(std::size_t) index];
            const auto now = juce::Time::getCurrentTime();
            const juce::MouseEvent e (source, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, p, p, now, at, now, 1, false);
            float want = was;
            if (info->high - info->low == 1.0f && ! juce::StringArray { "A Glide Mode", "B Glide Mode", "Poly" }.contains (name)) // a switch: a click
            {
                want = was >= 0.5f ? 0.0f : 1.0f;
                p->mouseDown (e);
                p->mouseUp (e);
            }
            else // a list: the wheel (a click opens its menu)
            {
                want = was < info->high ? was + 1.0f : was - 1.0f;
                juce::MouseWheelDetails wheel;
                wheel.deltaY = want > was ? 0.2f : -0.2f;
                p->mouseWheelMove (e, wheel);
            }
            engine.dispatchPendingMessages();
            const auto is = stored()[(std::size_t) index];
            engine.undo();
            engine.dispatchPendingMessages();
            const bool oneStep = stored() == all;
            if (std::abs (is - want) > 1.0e-4f || ! oneStep)
                wrong.add (name + " " + juce::String (was) + " to " + juce::String (is) + " (" + juce::String (want) + ")" + (oneStep ? "" : ", not one step"));
        }
        check ("15 Braid: all " + juce::String (b::paramCount) + " parameters have their control on the page", away.isEmpty(), away.joinIntoString (", "));
        check ("15 Braid: its " + juce::String (drawn) + " switches and lists write what they show, one undo step each", wrong.isEmpty() && drawn == 38, wrong.joinIntoString (", "));

       #if JUCE_LINUX || JUCE_WINDOWS // (these two need the system's messages: a menu that opens, the page's timer)
        {
            const auto settle = [&engine] (const std::function<bool()>& seen) {
                const auto end = juce::Time::getMillisecondCounter() + 3000;
                while (! seen() && juce::Time::getMillisecondCounter() < end)
                {
                    engine.dispatchPendingMessages();
                    if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
                        juce::Thread::sleep (2);
                }
                return seen();
            };
            const int filterOn = b::eng::filterOn, oscType = b::eng::oscType;
            // a right-click on a switch and on a list: the parameter's menu, whose "Create automation clip" makes one for it
            for (const int index : { filterOn, oscType })
            {
                load (normal);
                auto own = makeChannelFrame (engine, 0, 0);
                own->setVisible (true);
                auto* q = page (*own);
                const auto at = place (*q, index).getCentre().toFloat();
                const auto now = juce::Time::getCurrentTime();
                q->mouseDown (juce::MouseEvent (source, at, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier), 1.0f, 0, 0, 0, 0, q, q, now, at, now, 1, false));
                std::function<juce::Component* (juce::Component&)> item = [&item] (juce::Component& c) -> juce::Component* {
                    if (auto* h = c.getAccessibilityHandler(); h != nullptr && h->getRole() == juce::AccessibilityRole::menuItem && h->getTitle() == tr ("Create automation clip"))
                        return &c;
                    for (auto* child : c.getChildren())
                        if (auto* found = item (*child))
                            return found;
                    return nullptr;
                };
                juce::Component* create = nullptr;
                settle ([&] {
                    for (int i = 0; i < juce::Desktop::getInstance().getNumComponents() && create == nullptr; ++i)
                        create = item (*juce::Desktop::getInstance().getComponent (i));
                    return create != nullptr;
                });
                const bool pressed = create != nullptr && create->getAccessibilityHandler()->getActions().invoke (juce::AccessibilityActionType::press);
                const bool made = pressed && settle ([&] { return ! engine.getSong().automations.empty(); });
                const auto& all = engine.getSong().automations;
                const bool right = made && all.size() == 1 && all[0].target == AutomationTarget { AutomationTargetKind::channelParam, 0, 0, index };
                juce::PopupMenu::dismissAllActiveMenus();
                closeAutomationEditors();
                (void) settle ([] { return juce::Component::getNumCurrentlyModalComponents() == 0; });
                check ("15 Braid: right-click on " + juce::String (b::paramName (index)) + " creates its automation clip", right,
                       juce::String ((int) (create != nullptr)) + " " + juce::String ((int) pressed) + " " + juce::String ((int) all.size()));
            }
            // an automation lane on a switch and on a list: they show it while the song plays, and their own value after it
            load (normal);
            engine.editSong ([&] (Song& s) {
                for (const auto& [index, value] : { std::pair { filterOn, 0.0f }, { oscType, 1.0f } })
                {
                    Automation a;
                    a.target = { AutomationTargetKind::channelParam, 0, 0, index };
                    a.points.clear();
                    for (const std::int64_t tick : { std::int64_t { 0 }, std::int64_t { 96000 } })
                    {
                        AutomationPoint point;
                        point.tick = tick, point.value = value;
                        a.points.push_back (point);
                    }
                    s.automations.push_back (a);
                    Clip clip;
                    clip.kind = ClipKind::automation;
                    clip.automation = (int) s.automations.size() - 1;
                    clip.track = clip.automation;
                    clip.start = 0, clip.length = 96000;
                    s.playlist.push_back (clip);
                }
                s.mode = PlayMode::song;
            }, false);
            engine.dispatchPendingMessages();
            auto own = makeChannelFrame (engine, 0, 0);
            own->setTopLeftPosition (-4000, -4000);
            own->addToDesktop (0);
            own->setVisible (true);
            auto* q = page (*own);
            const auto shown = [q] (int index) { // (what the page draws: the value of the control's hidden slider)
                for (auto* child : q->getChildren())
                    if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getName() == juce::String (b::paramName (index)))
                        return juce::roundToInt (slider->getValue());
                return -1;
            };
            const auto was = stored();
            const bool before = shown (filterOn) == 1 && shown (oscType) == 0;
            engine.play();
            const bool playing = settle ([&] { return shown (filterOn) == 0 && shown (oscType) == b::oscTypeCount - 1; });
            engine.stop();
            const bool after = settle ([&] { return shown (filterOn) == 1 && shown (oscType) == 0; });
            const bool kept = stored() == was;
            // a turned knob paints its own place again, not the page (what is asked to be painted: Windows paints no window that
            // is off the screen)
            struct Asked final : juce::CachedComponentImage
            {
                explicit Asked (juce::Component& c, juce::RectangleList<int>& a) : owner (c), areas (a) {}
                void paint (juce::Graphics& g) override { owner.paintEntireComponent (g, false); }
                bool invalidateAll() override { return areas.add (owner.getLocalBounds()), true; }
                bool invalidate (const juce::Rectangle<int>& area) override { return areas.add (area.getIntersection (owner.getLocalBounds())), true; }
                void releaseResources() override {}
                juce::Component& owner;
                juce::RectangleList<int>& areas;
            };
            juce::RectangleList<int> areas;
            const auto covered = [&areas] {
                double sum = 0.0;
                for (const auto& r : areas)
                    sum += (double) r.getWidth() * (double) r.getHeight();
                return sum;
            };
            const auto all = (double) own->getWidth() * (double) own->getHeight();
            own->setCachedComponentImage (new Asked (*own, areas));
            q->repaint();
            const bool whole = covered() > 0.5 * all; // (the counter sees a page that is painted whole)
            areas.clear();
            for (auto* child : q->getChildren())
                if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getName() == juce::String (b::paramName (b::eng::filterFreq)))
                    slider->setValue (0.5 * (slider->getMinimum() + slider->getMaximum()), juce::sendNotificationSync);
            (void) settle ([until = juce::Time::getMillisecondCounter() + 200] { return juce::Time::getMillisecondCounter() > until; });
            const auto part = covered();
            own->setCachedComponentImage (nullptr);
            check ("15 Braid: a turned knob does not paint the whole page", whole && part > 0.0 && part * 10.0 < all,
                   juce::String (part / all * 100.0, 1) + " % of the window");
            own->removeFromDesktop();
            check ("15 Braid: a switch and a list show their automation while it plays, then their own value", before && playing && after && kept,
                   juce::String ((int) before) + " " + juce::String ((int) playing) + " " + juce::String ((int) after));
        }
       #endif

        if (shots != juce::File())
        {
            shots.createDirectory();
            const auto picture = [&] (const juce::String& name, juce::Rectangle<int> area) {
                if (auto window = makeChannelWindowForShot (engine, 0, 0))
                {
                    window->setBounds (dockedFit (*window, window->getBounds(), area));
                    engine.dispatchPendingMessages();
                    const auto file = shots.getChildFile (name + ".png");
                    file.deleteFile();
                    if (juce::FileOutputStream out (file); out.openedOk())
                        juce::PNGImageFormat().writeImageToStream (window->createComponentSnapshot (window->getLocalBounds()), out);
                }
            };
            picture ("braid-full", { 0, 0, 4000, 3000 });
            picture ("braid-1000x700", { 0, 0, 1000, 601 });
            picture ("braid-1400x860", { 0, 0, 1400, 761 });
            auto quiet = normal; // engine B off, engine A's filter off, LFO 1 in time
            quiet[(std::size_t) (b::engineBase (1) + b::eng::on)] = 0.0f;
            quiet[(std::size_t) b::eng::filterOn] = 0.0f;
            quiet[(std::size_t) b::eng::lfo1Sync] = 1.0f;
            load (quiet);
            picture ("braid-quiet", { 0, 0, 4000, 3000 });
            picture ("braid-quiet-1000x700", { 0, 0, 1000, 601 });
        }
        return result;
    }

    // A project with three Braid channels, every parameter moved from its default (the first with both engines on, the second
    // and the third with one), notes on each and automation on a switch, a list and two knobs: written here, opened and saved by
    // the released LYNX, then opened here again (tests/round/braid192c-old.sh)
    bool braidProject192c (const juce::File& file)
    {
        using namespace lynx;
        namespace b = braid;
        Song song;
        song.mixer = Song::defaultMixer (2);
        song.patterns.emplace_back();
        for (int channel = 0; channel < 3; ++channel)
        {
            ChannelDef c;
            c.instrument = InstrumentKind::braid;
            c.name = "Braid " + std::to_string (channel + 1);
            std::vector<float> v;
            for (const auto x : b::defaults())
                v.push_back ((float) x);
            for (int index = 0; index < b::paramCount; ++index)
                if (const auto* p = modelparams::find (InstrumentKind::braid, index))
                {
                    const auto normal = v[(std::size_t) index];
                    auto x = p->low + (p->high - p->low) * (0.3f + 0.4f * (float) ((index * 7 + channel * 3) % 11) / 11.0f);
                    if (p->stepped)
                        x = std::round (x) != std::round (normal) ? std::round (x) : normal < p->high ? normal + 1.0f : normal - 1.0f;
                    else if (std::abs (x - normal) < 1.0e-4f)
                        x = p->low + (p->high - p->low) * 0.25f;
                    v[(std::size_t) index] = x;
                }
            for (int k = 0; k < 2; ++k)
            {
                v[(std::size_t) (b::engineBase (k) + b::eng::on)] = channel == 0 || channel == k + 1 ? 1.0f : 0.0f;
                for (const int slow : { b::eng::ampAttack, b::eng::modAttack, b::eng::glideTime }) // (40 s of attack would be silence)
                    v[(std::size_t) (b::engineBase (k) + slow)] = 0.02f + 0.01f * (float) channel;
            }
            c.modelParams.assign (v.begin(), v.end());
            song.channels.push_back (c);
            for (int step = channel; step < 16; step += 5)
                song.patterns.back().toggleStep (channel, step);
        }
        const auto clip = [&song] (ClipKind kind, int automation) {
            Clip c;
            c.kind = kind;
            c.automation = automation;
            c.track = automation + 1;
            c.length = 16 * ticksPerStep * 4;
            song.playlist.push_back (c);
        };
        clip (ClipKind::pattern, -1);
        for (const int index : { (int) b::eng::filterOn, (int) b::eng::oscType, (int) b::eng::filterFreq, (int) b::eng::lfo1Synced })
        {
            Automation a;
            a.target = { AutomationTargetKind::channelParam, 0, 0, index };
            a.points.clear();
            for (int i = 0; i < 3; ++i)
            {
                AutomationPoint p;
                p.tick = i * 16 * ticksPerStep, p.value = i == 1 ? 0.9f : 0.15f;
                a.points.push_back (p);
            }
            song.automations.push_back (a);
            clip (ClipKind::automation, (int) song.automations.size() - 1);
        }
        song.mode = PlayMode::song;
        juce::String error;
        return ProjectFile::save (song, file, error);
    }

    // such a project opened: each Braid channel's page looked at; true: the project is as it was read
    bool braidOpened192c (const juce::File& file, juce::String& log)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        juce::String error;
        auto song = ProjectFile::load (file, error);
        if (! song || song->channels.size() != 3 || song->automations.size() != 4)
        {
            log << "not read: " << error << "\n";
            return false;
        }
        int moved = 0;
        const auto& normal = braid::defaults();
        for (int index = 0; index < braid::paramCount; ++index)
            for (const auto& c : song->channels)
                if (index < (int) c.modelParams.size() && std::abs (c.modelParams[(std::size_t) index] - (float) normal[(std::size_t) index]) > 1.0e-5f)
                {
                    ++moved;
                    break;
                }
        AudioEngine engine (false);
        engine.setSong (std::move (*song));
        engine.dispatchPendingMessages();
        const auto before = ProjectFile::toJson (engine.getSong(), false);
        for (int channel = 0; channel < 3; ++channel)
            for (const int tab : { 0, 1, -1 })
                if (auto frame = makeChannelFrame (engine, channel, tab))
                {
                    frame->setVisible (true);
                    engine.dispatchPendingMessages();
                    (void) frame->createComponentSnapshot (frame->getLocalBounds());
                }
        engine.dispatchPendingMessages();
        const bool same = ProjectFile::toJson (engine.getSong(), false) == before;
        log << moved << " of " << braid::paramCount << " parameters moved; after a look at every page the project is " << (same ? "the same" : "CHANGED") << "\n";
        return same && moved == braid::paramCount;
    }

    // the system's next message; false: none waits (a Mac's all go at once, platform/MacMessagePump.h)
    static bool nextMessage192c()
    {
       #if JUCE_LINUX || JUCE_WINDOWS
        return juce::detail::dispatchNextMessageOnSystemQueue (true);
       #elif JUCE_MAC
        lynx::macpump::deliverQueued();
        return false;
       #else
        return false;
       #endif
    }

    // A page painted at its place in its window, as the window paints it, over `on` (none: nothing) and only in `places` (none:
    // all of it); the picture of the page alone. A page keeps a base picture made for that place: painted anywhere else, a paint
    // with it and one without it differ (4 of 255 in one pixel of Kick's and Hat's pad), which no window ever shows
    static juce::Image pagePicture192c (juce::Component& page, const juce::Image* on, const juce::RectangleList<int>* places)
    {
        const auto* top = page.getTopLevelComponent();
        const auto at = top != &page ? top->getLocalPoint (&page, juce::Point<int>()) : juce::Point<int>();
        const juce::Point<int> off (juce::jmax (0, at.x), juce::jmax (0, at.y));
        const auto size = page.getLocalBounds();
        juce::Image window (juce::Image::ARGB, off.x + size.getWidth(), off.y + size.getHeight(), true, juce::SoftwareImageType());
        const auto copy = [size] (const juce::Image& from, juce::Point<int> start, juce::Image& to, juce::Point<int> end) {
            const juce::Image::BitmapData a (from, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData b (to, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < size.getHeight(); ++y)
                std::memcpy (b.getPixelPointer (end.x, end.y + y), a.getPixelPointer (start.x, start.y + y), (std::size_t) (size.getWidth() * a.pixelStride));
        };
        if (on != nullptr)
            copy (*on, {}, window, off);
        {
            juce::Graphics g (window);
            g.setOrigin (off);
            if (g.reduceClipRegion (size) && (places == nullptr || g.reduceClipRegion (*places)))
                page.paintEntireComponent (g, true);
        }
        juce::Image picture (juce::Image::ARGB, size.getWidth(), size.getHeight(), true, juce::SoftwareImageType());
        copy (window, off, picture, {});
        return picture;
    }

    // What a partial repaint may differ from the whole page by. JUCE's software renderer cuts a shape 1/256 of a pixel before the
    // right edge of the painted area (EdgeTable's constructor: rightLimit - 1) and gives a translucent picture's first pixel of a
    // row another opacity than the rest (TransformedImageFill): the outermost columns of a painted place differ by a few of 255,
    // more with more layers, however often it is painted. 8 of 255 there, 3 everywhere else
    struct Cut192c
    {
        int column = 0, elsewhere = 0; // the largest difference in the outermost columns, and anywhere else
        juce::Rectangle<int> where;    // of what is more than allowed
        bool wrong() const { return column > 8 || elsewhere > 3; }
        juce::String text() const { return juce::String (elsewhere) + " of 255 off, " + juce::String (column) + " in an outermost column, in " + where.toString(); }
    };
    static Cut192c cut192c (const juce::Image& partly, const juce::Image& whole, const juce::RectangleList<int>& painted)
    {
        Cut192c cut;
        const juce::Image::BitmapData a (partly, juce::Image::BitmapData::readOnly), b (whole, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < a.height; ++y)
            if (const auto *l = a.getLinePointer (y), *r = b.getLinePointer (y); std::memcmp (l, r, (std::size_t) (a.width * a.pixelStride)) != 0)
                for (int x = 0; x < a.width; ++x)
                {
                    int here = 0;
                    for (int byte = 0; byte < a.pixelStride; ++byte)
                        here = juce::jmax (here, std::abs ((int) l[x * a.pixelStride + byte] - (int) r[x * a.pixelStride + byte]));
                    if (here == 0)
                        continue;
                    const bool column = painted.containsPoint (x, y) && (! painted.containsPoint (x - 1, y) || ! painted.containsPoint (x + 1, y));
                    auto& most = column ? cut.column : cut.elsewhere;
                    most = juce::jmax (most, here);
                    if (here > (column ? 8 : 3))
                        cut.where = cut.where.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : cut.where.getUnion ({ x, y, 1, 1 });
                }
        return cut;
    }

    // A designed page paints only the places that show a value when that value changes (ChannelSettings' placesOf): the old
    // picture with those places painted again has to be the picture of the whole page. The renderer draws the edge of a painted
    // area a little differently, there and at a knob that paints only itself (measured beside it): cut192c's rule is allowed for that,
    // nothing for something left as it was. On every instrument's page; `everything`: every control,
    // two values each; else (the self-test) every switch and list and every sixth knob, one value
    juce::String pagePlaces192cCheck (juce::String& log, bool everything)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const skin::ScopedStretchPicturesFrozen frozen;
        std::function<juce::Component* (juce::Component&)> pageOf = [&pageOf] (juce::Component& c) -> juce::Component* {
            if (dynamic_cast<demo::ParamSource*> (&c) != nullptr)
                return &c;
            for (auto* child : c.getChildren())
                if (auto* found = pageOf (*child))
                    return found;
            return nullptr;
        };
        juce::StringArray bad;
        int pages = 0, tried = 0, whole = 0;
        const auto started = juce::Time::getMillisecondCounter();
        AudioEngine lister (false);
        for (const auto& entry : generators::entries (lister))
        {
            if (entry.kind == InstrumentKind::plugin)
                continue;
            const auto channel = entry.make();
            if (! channel || ! hasChannelSettings (channel->instrument) || channel->instrument == InstrumentKind::patcher)
                continue;
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.push_back (*channel);
            song.patterns.emplace_back();
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            auto frame = makeChannelFrame (engine, 0, 0);
            frame->setVisible (true);
            auto* page = pageOf (*frame);
            if (page == nullptr)
                continue;
            std::vector<juce::Slider*> sliders;
            for (auto* child : page->getChildren())
                if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getName().isNotEmpty())
                    sliders.push_back (slider);
            const auto render = [page] (const juce::Image* on, const juce::RectangleList<int>* places) { return pagePicture192c (*page, on, places); };
            render (nullptr, nullptr); // (the kept pictures are made)
            auto before = render (nullptr, nullptr);
            int pageTried = 0, pageWhole = 0, pageBad = 0, pageLeft = 0, pageMost = 0, pageOwn = 0;
            for (std::size_t i = 0; i < sliders.size(); ++i)
                for (const auto part : { 0.37, 1.0 })
                {
                    auto& slider = *sliders[i];
                    if (! everything && (part < 1.0 || (slider.isVisible() && i % 6 != 0)))
                        continue;
                    const auto was = slider.getValue();
                    slider.setValue (slider.getMinimum() + part * (slider.getMaximum() - slider.getMinimum()), juce::sendNotificationSync);
                    if (slider.getValue() == was)
                        continue;
                    ++pageTried;
                    auto places = channelPagePlaces (*page, slider.getName());
                    auto after = render (nullptr, nullptr);
                    if (! places)
                        ++pageWhole;
                    else
                    {
                        if (slider.isVisible())
                            places->add (slider.getBounds());
                        const auto patched = render (&before, &*places), again = render (&after, &*places);
                        const juce::Image::BitmapData a (again, juce::Image::BitmapData::readOnly), b (patched, juce::Image::BitmapData::readOnly),
                            c (after, juce::Image::BitmapData::readOnly);
                        juce::Rectangle<int> differs;
                        int most = 0, count = 0;
                        bool left = false; // (not only drawn differently at the edge: something else changed as well)
                        for (int y = 0; y < a.height; ++y)
                        {
                            left = left || std::memcmp (a.getLinePointer (y), b.getLinePointer (y), (std::size_t) (a.width * a.pixelStride)) != 0;
                            if (std::memcmp (c.getLinePointer (y), b.getLinePointer (y), (std::size_t) (a.width * a.pixelStride)) == 0)
                                continue;
                            for (int x = 0; x < a.width; ++x)
                            {
                                int here = 0;
                                for (int i192 = 0; i192 < a.pixelStride; ++i192)
                                    here = juce::jmax (here, std::abs ((int) b.getPixelPointer (x, y)[i192] - (int) c.getPixelPointer (x, y)[i192]));
                                if (here > 0)
                                    differs = differs.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : differs.getUnion ({ x, y, 1, 1 }), ++count;
                                most = juce::jmax (most, here);
                            }
                        }
                        pageLeft += left ? 1 : 0;
                        pageMost = juce::jmax (pageMost, most);
                        if (slider.isVisible())
                        {
                            const juce::RectangleList<int> own (slider.getBounds());
                            const auto alone = render (&after, &own);
                            const juce::Image::BitmapData d (alone, juce::Image::BitmapData::readOnly);
                            for (int y = 0; y < d.height; ++y)
                                for (int x192 = 0; x192 < d.width * d.pixelStride; ++x192)
                                    pageOwn = juce::jmax (pageOwn, std::abs ((int) d.getLinePointer (y)[x192] - (int) c.getLinePointer (y)[x192]));
                        }
                        const auto cut = cut192c (patched, after, *places);
                        if ((left || cut.wrong()) && ++pageBad <= 6)
                            bad.add (juce::String (entry.label) + " " + slider.getName() + (left ? " LEFT" : "") + " at " + differs.toString() + ", " + juce::String (count) + " pixels by up to "
                                     + juce::String (most) + " (" + cut.text() + "), painted " + places->getBounds().toString());
                    }
                    before = after;
                    engine.dispatchPendingMessages();
                    // (a control that moves others, a preset's: the page follows as a whole)
                    before = render (nullptr, nullptr);
                }
            ++pages;
            tried += pageTried;
            whole += pageWhole;
            log << "     " << entry.label << ": " << pageTried << " values, " << pageWhole << " of them paint the whole page, " << pageBad << " wrong, " << pageLeft << " left something out; edges differ by up to " << pageMost << " of 255, a knob's own by " << pageOwn << "\n";
        }
        const bool ok = bad.isEmpty() && pages >= 35 && tried > 500;
        log << (ok ? "ok   " : "FAIL ") << "16 " << pages << " pages, " << tried << " values: what is painted again gives the whole page's picture, but for the painted places' outermost columns (" << whole << " paint all of it)  [" << juce::String ((juce::Time::getMillisecondCounter() - started) / 1000.0, 1) << " s] [" << bad.joinIntoString ("; ") << "]\n";
        return ok ? "OK" : "ERROR 16 a part of a page is not painted again: " + bad.joinIntoString ("; ");
    }

    // Every item of every designed page, its own area painted alone over the finished picture: nothing may change (cut192c's
    // rule), whatever the reason would be. An item that draws with the font or the clip another one left shows here, and so
    // does a neighbour's light cut off. On each of the page's tabs (GMS's effects), and with every value that makes items come
    // and go. `everything`: once more with the fonts' rule off, where wrong words have to be seen (else the check sees nothing)
    juce::String pageItems192cCheck (juce::String& log, bool everything)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const skin::ScopedStretchPicturesFrozen frozen;
        const auto started = juce::Time::getMillisecondCounter();
        juce::StringArray bad, unseen, without;
        int pages = 0, painted = 0, views = 0, most = 0, mostColumn = 0, withoutRule = 0;
        AudioEngine lister (false);
        for (const auto& entry : generators::entries (lister))
        {
            if (entry.kind == InstrumentKind::plugin)
                continue;
            const auto channel = entry.make();
            if (! channel || ! hasChannelSettings (channel->instrument) || channel->instrument == InstrumentKind::patcher)
                continue;
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.push_back (*channel);
            song.patterns.emplace_back();
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            auto frame = makeChannelFrame (engine, 0, 0);
            frame->setVisible (true);
            auto* page = designedPage192c (*frame);
            if (page == nullptr)
                continue;
            if (channelPageItemCount (*page) == 0)
            {
                without.add (entry.label);
                continue;
            }
            ++pages;
            std::set<int> seen;
            int pageBad = 0, pageViews = 0;
            // the items not looked at yet (all of them when the tab changed)
            const auto look = [&] (const juce::String& view, bool all) {
                auto items = channelPageItems (*page);
                if (! all)
                    items.erase (std::remove_if (items.begin(), items.end(), [&seen] (const ChannelPageItem& i) { return seen.count (i.index) != 0; }), items.end());
                if (items.empty())
                    return;
                ++pageViews;
                pagePicture192c (*page, nullptr, nullptr); // (the kept pictures are made)
                const auto whole = pagePicture192c (*page, nullptr, nullptr);
                for (const auto& item : items)
                {
                    seen.insert (item.index);
                    const juce::RectangleList<int> area (item.area.getIntersection (page->getLocalBounds()));
                    if (area.isEmpty())
                        continue;
                    ++painted;
                    const auto cut = cut192c (pagePicture192c (*page, &whole, &area), whole, area);
                    most = juce::jmax (most, cut.elsewhere), mostColumn = juce::jmax (mostColumn, cut.column);
                    if (cut.wrong() && ++pageBad <= 8)
                        bad.add (juce::String (entry.label) + view + " " + item.name + ": " + cut.text());
                    if (everything)
                    {
                        channelPageSkipsFonts() = true;
                        withoutRule += cut192c (pagePicture192c (*page, &whole, &area), whole, area).wrong() ? 1 : 0;
                        channelPageSkipsFonts() = false;
                    }
                }
            };
            const auto tabs = channelPageTabs (*page);
            for (int tab = 0; tab < juce::jmax (1, tabs); ++tab)
            {
                if (tabs > 0)
                    showChannelPageTab (*page, tab);
                look (tabs > 0 ? " tab " + juce::String (tab) : juce::String(), true);
                for (const auto& [param, value] : channelPageStates (*page))
                    for (auto* child : page->getChildren())
                        if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getName() == param)
                        {
                            slider->setValue (slider->getMinimum() + (double) value * (slider->getMaximum() - slider->getMinimum()), juce::sendNotificationSync);
                            engine.dispatchPendingMessages();
                            look (" with " + param + " " + slider->getTextFromValue (slider->getValue()), false);
                            break;
                        }
            }
            if (const auto left = channelPageItemCount (*page) - (int) seen.size(); left > 0)
                unseen.add (juce::String (entry.label) + " " + juce::String (left));
            views += pageViews;
            if (everything)
                log << "     " << entry.label << ": " << (int) seen.size() << " of " << channelPageItemCount (*page) << " items in " << pageViews << " views, " << pageBad << " differ\n";
        }
        // (Pocket SuperSaw's page paints itself, whole at every change: it has no items; every other page has)
        if (without.joinIntoString (", ") != "Pocket SuperSaw")
            bad.add ("pages without items: " + without.joinIntoString (", "));
        const bool ok = bad.isEmpty() && pages >= 34 && painted > 2000 && (! everything || withoutRule > 0);
        log << (ok ? "ok   " : "FAIL ") << "20 " << pages << " pages, " << views << " views: each of " << painted << " areas painted alone gives the whole page's picture, at most " << most << " of 255, " << mostColumn
            << " in an outermost column" << (everything ? " (without the fonts' rule: " + juce::String (withoutRule) + " wrong)" : juce::String()) << "; no items: " << without.joinIntoString (", ") << "; items never shown: " << (unseen.isEmpty() ? juce::String ("none") : unseen.joinIntoString (", "))
            << "  [" << juce::String ((juce::Time::getMillisecondCounter() - started) / 1000.0, 1) << " s] [" << bad.joinIntoString ("; ") << "]\n";
        return ok ? "OK" : "ERROR 20 an item painted alone looks different: " + bad.joinIntoString ("; ");
    }

    static juce::Component* designedPage192c (juce::Component& c)
    {
        if (dynamic_cast<lynx::demo::ParamSource*> (&c) != nullptr)
            return &c;
        for (auto* child : c.getChildren())
            if (auto* found = designedPage192c (*child))
                return found;
        return nullptr;
    }
    // a knob of a designed page that paints only its places, and the one nearest to it (nullptr: the page has none)
    static std::pair<juce::Slider*, juce::Slider*> neighbours192c (juce::Component& page)
    {
        std::vector<juce::Slider*> knobs;
        for (auto* child : page.getChildren())
            if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getName().isNotEmpty() && slider->isVisible() && slider->isEnabled()
                && slider->getInterval() < 0.2 * (slider->getMaximum() - slider->getMinimum()) && lynx::channelPagePlaces (page, slider->getName()))
                knobs.push_back (slider);
        std::pair<juce::Slider*, juce::Slider*> best { nullptr, nullptr };
        auto least = 1.0e9f;
        for (std::size_t i = knobs.size() / 3; i < knobs.size(); ++i)
            for (std::size_t j = i + 1; j < knobs.size(); ++j)
                if (const auto d = knobs[i]->getBounds().getCentre().toFloat().getDistanceFrom (knobs[j]->getBounds().getCentre().toFloat()); d < least - 0.5f)
                    least = d, best = { knobs[i], knobs[j] };
        return best;
    }

    // Many partial repaints of a designed page, one over the other, at a display's scales: they must not build up. `steps` steps
    // of one knob, then of two neighbouring knobs in turn; each has to give the very picture that a single repaint of the same
    // places gives, and that one differs from the whole page's by no more than cut192c allows. What is painted is rounded outward to
    // whole pixels of the display, as JUCE does for a window; rounded inward it has to be seen here as wrong
    juce::String pageRepeats192cCheck (juce::String& log, int steps, const std::vector<double>& scales)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const skin::ScopedStretchPicturesFrozen frozen;
        const auto started = juce::Time::getMillisecondCounter();
        juce::StringArray bad;
        int pages = 0, most = 0, mostColumn = 0, inwardSeen = 0, fromOutside = 0;
        double askedMost = 0.0;
        juce::String askedMostAt;
        struct Asked final : juce::CachedComponentImage // (what is asked to be painted; painting itself stays as it is)
        {
            Asked (juce::Component& c, juce::RectangleList<int>& a) : owner (c), areas (a) {}
            void paint (juce::Graphics& g) override { owner.paintEntireComponent (g, false); }
            bool invalidateAll() override { return areas.add (owner.getLocalBounds()), true; }
            bool invalidate (const juce::Rectangle<int>& area) override { return areas.add (area.getIntersection (owner.getLocalBounds())), true; }
            void releaseResources() override {}
            juce::Component& owner;
            juce::RectangleList<int>& areas;
        };
        AudioEngine lister (false);
        for (const auto& entry : generators::entries (lister))
        {
            if (entry.kind == InstrumentKind::plugin)
                continue;
            const auto channel = entry.make();
            if (! channel || ! hasChannelSettings (channel->instrument) || channel->instrument == InstrumentKind::patcher)
                continue;
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.push_back (*channel);
            song.patterns.emplace_back();
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            auto frame = makeChannelFrame (engine, 0, 0);
            frame->setVisible (true);
            auto* page = designedPage192c (*frame);
            if (page == nullptr)
                continue;
            const auto [first, second] = neighbours192c (*page);
            if (first == nullptr)
                continue;
            ++pages;
            const auto set = [] (juce::Slider& k, double part) { k.setValue (k.getMinimum() + part * (k.getMaximum() - k.getMinimum()), juce::sendNotificationSync); };
            // while a knob moves, and when a linked controller moves it, nothing but the places that show it is asked for
            {
                const auto dispatch = [&engine] {
                    engine.dispatchPendingMessages();
                    for (int i = 0; i < 64 && nextMessage192c(); ++i) {}
                };
                const auto snapshot = [page] { return pagePicture192c (*page, nullptr, nullptr); };
                auto expected = *channelPagePlaces (*page, first->getName());
                expected.add (first->getBounds());
                const auto kind = engine.getSong().channels[0].instrument;
                const auto name = first->getName().toStdString();
                const auto* model = modelparams::findByName (kind, name);
                const auto* drum = model == nullptr ? drumcontrols::find (kind, name) : nullptr;
                set (*first, 0.2);
                dispatch();
                juce::RectangleList<int> areas;
                page->setCachedComponentImage (new Asked (*page, areas));
                for (int i = 0; i < 40; ++i)
                {
                    const auto part = 0.5 + 0.45 * std::sin (0.37 * i);
                    const bool outside = i % 2 != 0 && (model != nullptr || drum != nullptr);
                    (void) snapshot();
                    const auto before = snapshot();
                    areas.clear();
                    if (outside)
                    {
                        const auto raw = (float) (first->getMinimum() + part * (first->getMaximum() - first->getMinimum()));
                        engine.editSong ([&] (Song& s) {
                            if (model != nullptr)
                                modelparams::setRawValue (s.channels[0], model->index, raw);
                            else
                                drumcontrols::setValue (s.channels[0], *drum, raw, drumcontrols::defaultPart (s.channels[0])); // (the pad or key that the page shows)
                        }, false);
                        ++fromOutside;
                    }
                    else
                        set (*first, part);
                    dispatch();
                    double asked = 0.0;
                    auto more = areas;
                    for (const auto& r : areas)
                        asked += (double) r.getWidth() * r.getHeight() / ((double) page->getWidth() * page->getHeight());
                    if (asked > askedMost)
                        askedMost = asked, askedMostAt = juce::String (entry.label) + " " + first->getName() + (outside ? " from outside" : "");
                    for (const auto& r : expected)
                        more.subtract (r.expanded (1));
                    if (! more.isEmpty())
                    {
                        bad.add (juce::String (entry.label) + " " + first->getName() + (outside ? " from outside" : "") + ": also asks for " + more.getBounds().toString());
                        break;
                    }
                    // (the picture after it: the places asked for, over the picture before)
                    const auto patched = pagePicture192c (*page, &before, &areas);
                    const auto after = snapshot();
                    if (const auto cut = cut192c (patched, after, areas); cut.wrong())
                    {
                        bad.add (juce::String (entry.label) + " " + first->getName() + (outside ? " from outside" : "") + ": " + cut.text());
                        break;
                    }
                }
                page->setCachedComponentImage (nullptr);
            }
            for (const auto scale : scales)
            {
                const auto width = (int) std::ceil (page->getWidth() * scale), height = (int) std::ceil (page->getHeight() * scale);
                const auto paint = [&] (juce::Image& image, const juce::Slider* knob, bool outward) {
                    juce::Graphics g (image);
                    if (knob != nullptr)
                    {
                        auto places = *channelPagePlaces (*page, knob->getName());
                        places.add (knob->getBounds());
                        juce::RectangleList<int> pixels;
                        for (const auto& r : places)
                        {
                            const auto d = r.toDouble() * scale;
                            pixels.add (outward ? d.getSmallestIntegerContainer()
                                                : juce::Rectangle<int>::leftTopRightBottom ((int) std::ceil (d.getX()), (int) std::ceil (d.getY()), (int) std::floor (d.getRight()),
                                                                                            (int) std::floor (d.getBottom())));
                        }
                        if (! g.reduceClipRegion (pixels))
                            return;
                    }
                    g.addTransform (juce::AffineTransform::scale ((float) scale));
                    page->paintEntireComponent (g, true);
                };
                const auto whole = [&] {
                    juce::Image image (juce::Image::ARGB, width, height, true, juce::SoftwareImageType());
                    paint (image, nullptr, true);
                    return image;
                };
                juce::Rectangle<int> where; // (of the last comparison)
                const auto difference = [&where] (const juce::Image& x, const juce::Image& y) {
                    where = {};
                    const juce::Image::BitmapData a (x, juce::Image::BitmapData::readOnly), b (y, juce::Image::BitmapData::readOnly);
                    int m = 0;
                    for (int line = 0; line < a.height; ++line)
                        if (const auto *l = a.getLinePointer (line), *r = b.getLinePointer (line); std::memcmp (l, r, (std::size_t) (a.width * a.pixelStride)) != 0)
                            for (int at = 0; at < a.width * a.pixelStride; ++at)
                                if (const auto here = std::abs ((int) l[at] - (int) r[at]); here > 0)
                                {
                                    m = juce::jmax (m, here);
                                    const juce::Rectangle<int> pixel (at / a.pixelStride, line, 1, 1);
                                    where = where.isEmpty() ? pixel : where.getUnion (pixel);
                                }
                    return m;
                };
                const auto say = [&] (const juce::String& what) { bad.add (juce::String (entry.label) + " at " + juce::String (juce::roundToInt (scale * 100.0)) + " %: " + what); };
                (void) whole(); // (the kept pictures of this scale are made)
                for (const bool two : { false, true })
                {
                    set (*first, 0.2), set (*second, 0.2);
                    auto many = whole(), inward = many.createCopy();
                    for (int i = 0; i < steps; ++i)
                    {
                        auto& knob = two && i % 2 != 0 ? *second : *first;
                        const auto last = i >= steps - (two ? 2 : 1);
                        set (knob, last ? 0.85 : 0.5 + 0.45 * std::sin (0.37 * i));
                        paint (many, &knob, true);
                        if (last)
                            paint (inward, &knob, false);
                    }
                    const auto right = whole();
                    set (*first, 0.2), set (*second, 0.2);
                    auto once = whole();
                    set (*first, 0.85), paint (once, first, true);
                    if (two)
                        set (*second, 0.85), paint (once, second, true);
                    if (const auto d = difference (many, once); d != 0)
                        say (juce::String (steps) + (two ? " steps of two knobs" : " steps") + " differ from one by " + juce::String (d) + " in " + where.toString() + " (" + first->getName() + " at " + (first->getBounds().toDouble() * scale).getSmallestIntegerContainer().toString() + ")");
                    juce::RectangleList<int> painted;
                    for (const auto* knob : { first, second })
                        if (knob == first || two)
                        {
                            auto places = *channelPagePlaces (*page, knob->getName());
                            places.add (knob->getBounds());
                            for (const auto& r : places)
                                painted.add ((r.toDouble() * scale).getSmallestIntegerContainer());
                        }
                    const auto cut = cut192c (once, right, painted);
                    most = juce::jmax (most, cut.elsewhere), mostColumn = juce::jmax (mostColumn, cut.column);
                    if (cut.wrong())
                        say (first->getName() + (two ? " and " + second->getName() : juce::String()) + ": " + cut.text());
                    inwardSeen += cut192c (inward, right, painted).wrong() ? 1 : 0;
                }
            }
        }
        log << "     asked to be painted on " << pages << " pages, at most " << juce::String (askedMost * 100.0, 1) << " % of a page for a step (" << askedMostAt << "), " << fromOutside
            << " moved from outside\n";
        const auto fractions = std::any_of (scales.begin(), scales.end(), [] (double v) { return v != std::floor (v); });
        const bool ok = bad.isEmpty() && pages >= 30 && fromOutside >= 20 * (pages - 6) && (inwardSeen > 0 || ! fractions);
        log << (ok ? "ok   " : "FAIL ") << "17 " << pages << " pages, " << (int) scales.size() << " scales: " << steps << " partial repaints give the picture of one, at most " << most
            << " of 255 from the whole page, " << mostColumn << " in an outermost column (rounded inward: " << inwardSeen << " pictures wrong)  [" << juce::String ((juce::Time::getMillisecondCounter() - started) / 1000.0, 1) << " s] ["
            << bad.joinIntoString ("; ") << "]\n";
        return ok ? "OK" : "ERROR 17 partial repaints of a page build up or leave a seam: " + bad.joinIntoString ("; ");
    }

    // Changes that a designed page did not make itself must leave nothing stale: the picture before, with what the page asks to be
    // painted painted again, has to be the picture of the whole page. Every control from outside, one after the other, each left
    // where it was moved (curves, read-outs, controls that dim others or show others); a linked MIDI controller; undo and redo;
    // several values at once; a preset; automation on several controls; a change while the page is hidden. `everything`: every
    // control and every page; else (the self-test) the switches, the lists and every sixth knob, automation on eight pages
    juce::String pageOutside192cCheck (juce::String& log, bool everything)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const skin::ScopedStretchPicturesFrozen frozen;
        const auto motionWas = skin::artMotion();
        skin::setArtMotion (false);
        struct Asked final : juce::CachedComponentImage // (what is asked to be painted; painting itself stays as it is)
        {
            Asked (juce::Component& c, juce::RectangleList<int>& a) : owner (c), areas (a) {}
            void paint (juce::Graphics& g) override { owner.paintEntireComponent (g, false); }
            bool invalidateAll() override { return areas.add (owner.getLocalBounds()), true; }
            bool invalidate (const juce::Rectangle<int>& area) override { return areas.add (area.getIntersection (owner.getLocalBounds())), true; }
            void releaseResources() override {}
            juce::Component& owner;
            juce::RectangleList<int>& areas;
        };
        const auto started = juce::Time::getMillisecondCounter();
        juce::StringArray bad;
        std::map<juce::String, std::pair<int, int>> seen; // (what was done: how often, and how often the picture changed)
        int pages = 0, small = 0, most = 0, mostColumn = 0;
        std::map<juce::String, std::pair<int, int>> wholePaints; // (turned, automated, by a controller: how often, and how often it painted the whole page)
        juce::StringArray wholeBy;
        AudioEngine lister (false);
        for (const auto& entry : generators::entries (lister))
        {
            if (entry.kind == InstrumentKind::plugin)
                continue;
            const auto channel = entry.make();
            if (! channel || ! hasChannelSettings (channel->instrument) || channel->instrument == InstrumentKind::patcher)
                continue;
            const auto kind = channel->instrument;
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.push_back (*channel);
            song.patterns.emplace_back();
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            auto frame = makeChannelFrame (engine, 0, 0);
            frame->setVisible (true);
            auto* page = designedPage192c (*frame);
            if (page == nullptr)
                continue;
            struct Control
            {
                juce::Slider* slider = nullptr;
                const EngineParam* model = nullptr;
                const drumcontrols::Control* drum = nullptr;
                void write (ChannelDef& c, double raw) const
                {
                    if (model != nullptr)
                        modelparams::setRawValue (c, model->index, (float) raw);
                    else
                        drumcontrols::setValue (c, *drum, (float) raw, drumcontrols::defaultPart (c));
                }
                double other() const // (a value far from the present one)
                {
                    const auto low = slider->getMinimum(), high = slider->getMaximum();
                    return low + (slider->getValue() - low < 0.5 * (high - low) ? 0.85 : 0.15) * (high - low);
                }
            };
            std::vector<Control> controls;
            for (auto* child : page->getChildren())
                if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getName().isNotEmpty())
                {
                    const auto name = slider->getName().toStdString();
                    Control c { slider, modelparams::findByName (kind, name), nullptr };
                    if (c.model == nullptr)
                        c.drum = drumcontrols::find (kind, name);
                    if (c.model != nullptr || c.drum != nullptr)
                        controls.push_back (c);
                }
            if (controls.size() < 4)
            {
                // (a page whose engine has no table of parameters: does a knob go back with undo? Told, not judged: as before)
                for (auto* child : page->getChildren())
                    if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getName().isNotEmpty() && slider->isVisible() && slider->isEnabled())
                    {
                        const auto before = slider->getValue();
                        slider->setValue (before < 0.5 * (slider->getMinimum() + slider->getMaximum()) ? slider->getMaximum() : slider->getMinimum(), juce::sendNotificationSync);
                        const auto set = slider->getValue();
                        engine.dispatchPendingMessages();
                        engine.undo();
                        for (int i = 0; i < 64; ++i)
                        {
                            engine.dispatchPendingMessages();
                            nextMessage192c();
                        }
                        log << "     " << entry.label << ", no table: " << slider->getName() << " " << before << ", set to " << set << ", after undo " << slider->getValue()
                            << (std::abs (slider->getValue() - before) > 1.0e-4 * (slider->getMaximum() - slider->getMinimum()) ? ": THE KNOB DOES NOT FOLLOW" : "") << "\n";
                        break;
                    }
                continue;
            }
            ++pages;
            const auto part192 = drumcontrols::defaultPart (*channel); // (the pad or key that the page shows)
            const auto target = [kind, part192] (const Control& c) {
                return AutomationTarget { AutomationTargetKind::channelParam, 0, 0, c.model != nullptr ? c.model->index : drumcontrols::absoluteIndex (kind, *c.drum, part192) };
            };
            const auto c0Value = [part192] (const ChannelDef& c, const EngineParam* model, const drumcontrols::Control* drum) {
                return model != nullptr ? modelparams::rawValue (c, model->index) : drumcontrols::value (c, *drum, part192);
            };
            const auto dispatch = [&engine] {
                for (int again = 0; again < 2; ++again)
                {
                    engine.dispatchPendingMessages();
                    for (int i = 0; i < 64 && nextMessage192c(); ++i) {}
                }
            };
            const auto snapshot = [page] { return pagePicture192c (*page, nullptr, nullptr); };
            juce::RectangleList<int> areas;
            int faults = 0;
            const auto change = [&] (const juce::String& what, const juce::String& which, const std::function<void()>& act) {
                (void) snapshot();
                const auto before = snapshot();
                areas.clear();
                act();
                dispatch();
                const auto asked = areas;
                (void) snapshot(); // (the pictures that a page keeps are made at the second paint of a value)
                const auto after = snapshot();
                const auto patch = [&] (const juce::RectangleList<int>& clip) { return pagePicture192c (*page, &before, &clip); };
                const auto patched = patch (asked);
                const juce::Image::BitmapData b (after, juce::Image::BitmapData::readOnly), c (before, juce::Image::BitmapData::readOnly);
                const auto cut = cut192c (patched, after, asked);
                bool changed = false;
                for (int y = 0; y < b.height && ! changed; ++y)
                    changed = std::memcmp (b.getLinePointer (y), c.getLinePointer (y), (std::size_t) (b.width * b.pixelStride)) != 0;
                auto& s = seen[what];
                ++s.first;
                s.second += changed ? 1 : 0;
                small += changed && ! asked.containsRectangle (page->getLocalBounds()) ? 1 : 0;
                most = juce::jmax (most, cut.elsewhere), mostColumn = juce::jmax (mostColumn, cut.column);
                if (cut.wrong() && ++faults <= 4)
                    bad.add (juce::String (entry.label) + ", " + what + ", " + which + ": " + cut.text());
            };
            // a control with places of its own paints those, never the page
            const auto placed = [page] (const Control& c) { return channelPagePlaces (*page, c.slider->getName()).has_value(); };
            const auto countWhole = [&] (const juce::String& how, const juce::String& which) {
                auto& n = wholePaints[how];
                ++n.first;
                if (std::any_of (areas.begin(), areas.end(), [page] (const juce::Rectangle<int>& r) { return r.contains (page->getLocalBounds()); }))
                {
                    ++n.second;
                    if (wholeBy.size() < 20)
                        wholeBy.add (juce::String (entry.label) + " " + which + " " + how);
                }
            };
            const auto valuesOf = [&controls] {
                std::vector<double> v;
                for (const auto& c : controls)
                    v.push_back (c.slider->getValue());
                return v;
            };
            const auto alike = [&controls] (const std::vector<double>& a, const std::vector<double>& b, std::size_t i) {
                const auto& k = *controls[i].slider;
                return std::abs (a[i] - b[i]) <= juce::jmax (0.5 * k.getInterval(), 1.0e-5 * juce::jmax (1.0, k.getMaximum() - k.getMinimum()));
            };
            const auto apart = [&controls, &alike] (const std::vector<double>& a, const std::vector<double>& b) {
                juce::StringArray names;
                for (std::size_t i = 0; i < controls.size(); ++i)
                    if (! alike (a, b, i))
                        names.add (controls[i].slider->getName() + " " + juce::String (a[i]) + " / " + juce::String (b[i]));
                return names.joinIntoString (", ");
            };
            page->setCachedComponentImage (new Asked (*page, areas));
            // every control turned by hand, three steps, painting nothing: only what is asked for counts here
            for (const auto& c : controls)
                if (placed (c))
                    for (const auto part : { 0.31, 0.74, 0.5 })
                    {
                        areas.clear();
                        c.slider->setValue (c.slider->getMinimum() + part * (c.slider->getMaximum() - c.slider->getMinimum()), juce::sendNotificationSync);
                        dispatch();
                        countWhole ("turned", c.slider->getName());
                    }
            // every control from outside
            for (std::size_t i = 0; i < controls.size(); ++i)
                if (const auto& c = controls[i]; everything || ! c.slider->isVisible() || i % 6 == 0)
                    change ("a control from outside", c.slider->getName(), [&] { engine.editSong ([&] (Song& s) { c.write (s.channels[0], c.other()); }, false); });
            // a linked controller, on some controls
            std::vector<std::size_t> some;
            std::vector<std::size_t> shown192;
            for (std::size_t i = 0; i < controls.size(); ++i)
                if (controls[i].slider->isVisible() && controls[i].slider->isEnabled())
                    shown192.push_back (i);
            for (std::size_t i = 0; i < shown192.size() && some.size() < 5; i += juce::jmax ((std::size_t) 1, shown192.size() / 5))
                some.push_back (shown192[i]);
            if (some.size() < 2)
            {
                page->setCachedComponentImage (nullptr);
                continue;
            }
            engine.editSong ([&] (Song& s) {
                for (std::size_t n = 0; n < some.size(); ++n)
                    s.midiLinks.push_back (MidiLink (20 + (int) n, -1, target (controls[some[n]])));
            }, false);
            dispatch();
            const auto controller = [&] (std::size_t n) {
                const auto& c = *controls[some[n]].slider;
                engine.injectMidiInput (juce::MidiMessage::controllerEvent (1, 20 + (int) n, c.getValue() - c.getMinimum() < 0.5 * (c.getMaximum() - c.getMinimum()) ? 120 : 7));
            };
            // (the engine takes a controller's events a few times a second)
            const auto arrived = [&] (std::size_t n) {
                const auto end = juce::Time::getMillisecondCounter() + 1000;
                const auto stored = [&] { return c0Value (engine.getSong().channels[0], controls[some[n]].model, controls[some[n]].drum); };
                const auto first = stored();
                controller (n);
                while (stored() == first && juce::Time::getMillisecondCounter() < end)
                {
                    dispatch();
                    juce::Thread::sleep (2);
                }
            };
            for (std::size_t n = 0; n < some.size(); ++n)
            {
                const auto was = valuesOf();
                change ("a linked controller", controls[some[n]].slider->getName(), [&] { arrived (n); });
                if (placed (controls[some[n]]))
                    countWhole ("by a controller", controls[some[n]].slider->getName());
                if (alike (was, valuesOf(), some[n]))
                    bad.add (juce::String (entry.label) + ": the linked controller does not move " + controls[some[n]].slider->getName());
            }
            // undo and redo of one value, then of several at once
            for (const bool several : { false, true })
            {
                const juce::String what = several ? "several values at once" : "one value";
                const auto before = valuesOf();
                change (what, "set", [&] {
                    engine.editSong ([&] (Song& s) {
                        for (std::size_t n = 0; n < (several ? some.size() : (std::size_t) 1); ++n)
                            controls[some[n]].write (s.channels[0], controls[some[n]].other());
                    });
                });
                const auto then = valuesOf();
                change (what + ", undone", "undo", [&] { engine.undo(); });
                if (const auto names = apart (valuesOf(), before); names.isNotEmpty())
                    bad.add (juce::String (entry.label) + ": undo does not bring the values back on the page: " + names);
                change (what + ", redone", "redo", [&] { engine.redo(); });
                if (const auto names = apart (valuesOf(), then); names.isNotEmpty())
                    bad.add (juce::String (entry.label) + ": redo does not bring the values back on the page: " + names);
            }
            // presets: the engine's own, and the sound the page began with
            for (const int index : { 1, 2 })
                if (const auto preset = banks::hasBank (kind) ? banks::withPreset (engine.getSong().channels[0], index) : std::nullopt)
                    change ("a preset", juce::String (preset->name), [&] {
                        engine.editSong ([&] (Song& s) { s.channels[0].pluginState = preset->pluginState, s.channels[0].modelParams = preset->modelParams; });
                    });
            change ("the first sound again", "all values", [&] {
                engine.editSong ([&] (Song& s) { s.channels[0].pluginState = channel->pluginState, s.channels[0].modelParams = channel->modelParams; });
            });
            // a linked controller moves while the page is hidden, then the page is shown
            const auto beforeHidden = valuesOf();
            change ("a controller while hidden", controls[some.back()].slider->getName(), [&] {
                page->setVisible (false);
                arrived (some.size() - 1);
                dispatch();
                page->setVisible (true);
            });
            if (alike (beforeHidden, valuesOf(), some.back()))
                bad.add (juce::String (entry.label) + ": a controller moved while the page was hidden is not shown");
            // automation on several controls at once, and their own values after it
            if (modelparams::find (kind, target (controls[some[0]]).param) == nullptr)
                log << "     " << entry.label << ": its page does not show automation (as before)\n";
            else if (everything || kind == InstrumentKind::drumaxx || kind == InstrumentKind::toxic || kind == InstrumentKind::gms || kind == InstrumentKind::braid
                || kind == InstrumentKind::kepler || kind == InstrumentKind::sawer || kind == InstrumentKind::harmless || kind == InstrumentKind::simsynth)
            {
                engine.editSong ([&] (Song& s) {
                    for (const auto n : some)
                    {
                        const auto& k = *controls[n].slider;
                        Automation a;
                        a.target = target (controls[n]);
                        a.points.clear();
                        for (const std::int64_t tick : { std::int64_t { 0 }, std::int64_t { 96000 } })
                        {
                            AutomationPoint point;
                            point.tick = tick, point.value = k.getValue() - k.getMinimum() < 0.5 * (k.getMaximum() - k.getMinimum()) ? 1.0f : 0.0f;
                            a.points.push_back (point);
                        }
                        s.automations.push_back (a);
                        Clip clip;
                        clip.kind = ClipKind::automation;
                        clip.automation = (int) s.automations.size() - 1;
                        clip.track = clip.automation;
                        clip.start = 0, clip.length = 96000;
                        s.playlist.push_back (clip);
                    }
                    s.mode = PlayMode::song;
                }, false);
                dispatch();
                frame->setTopLeftPosition (-4000, -4000);
                frame->addToDesktop (0);
                const auto until = [&] (const std::function<bool()>& done) {
                    const auto end = juce::Time::getMillisecondCounter() + 2000;
                    while (! done() && juce::Time::getMillisecondCounter() < end)
                    {
                        dispatch();
                        juce::Thread::sleep (2);
                    }
                    for (const auto rest = juce::Time::getMillisecondCounter() + 80; juce::Time::getMillisecondCounter() < rest; juce::Thread::sleep (2))
                        dispatch();
                };
                const auto own = valuesOf();
                const auto moved = [&] {
                    int n = 0;
                    const auto now = valuesOf();
                    for (const auto i : some)
                        n += alike (now, own, i) ? 0 : 1;
                    return n;
                };
                change ("automation of several", "playing", [&] { engine.play(), until ([&] { return moved() == (int) some.size(); }); });
                if (std::all_of (some.begin(), some.end(), [&] (std::size_t n) { return placed (controls[n]); }))
                    countWhole ("automated", "several");
                if (moved() < 2)
                    bad.add (juce::String (entry.label) + ": automation moved " + juce::String (moved()) + " of " + juce::String ((int) some.size()) + " controls");
                change ("automation of several", "stopped", [&] { engine.stop(), until ([&] { return moved() == 0; }); });
                if (moved() != 0)
                    bad.add (juce::String (entry.label) + ": " + juce::String (moved()) + " controls keep their automation's value: " + apart (valuesOf(), own));
                frame->removeFromDesktop();
            }
            page->setCachedComponentImage (nullptr);
        }
        skin::setArtMotion (motionWas);
        juce::StringArray done;
        bool all = true;
        for (const auto& [what, n] : seen)
        {
            done.add (what + " " + juce::String (n.first) + " (" + juce::String (n.second) + " seen)");
            all = all && n.second * 2 >= n.first; // (a change that nobody sees proves nothing)
        }
        for (const auto& [how, n] : wholePaints)
        {
            log << "     " << how << ": " << n.first << " times, the whole page asked for " << n.second << " times\n";
            all = all && n.second == 0;
        }
        all = all && wholePaints.size() == 3;
        if (! wholeBy.isEmpty())
            bad.add ("the whole page is painted by " + wholeBy.joinIntoString (", "));
        const bool ok = bad.isEmpty() && all && pages >= 25 && seen.size() >= 11 && small > pages;
        log << (ok ? "ok   " : "FAIL ") << "18 " << pages << " pages, changed from outside: nothing is left stale, at most " << most << " of 255, " << mostColumn << " in an outermost column; " << small << " changes painted less than the page  ["
            << done.joinIntoString (", ") << "]  [" << juce::String ((juce::Time::getMillisecondCounter() - started) / 1000.0, 1) << " s] [" << bad.joinIntoString ("; ") << "]\n";
        return ok ? "OK" : "ERROR 18 a page shows something stale after a change from outside: " + bad.joinIntoString ("; ");
    }

    // The same on the screen, for scripts that photograph it: LYNX with an instrument's window docked, 500 steps of a knob, then
    // automation on it and its neighbour, each followed by a repaint of the whole window. At every stage <folder>/<n>.ask
    // (name, place on the screen) waits for <folder>/<n>.done
    int pageSeams192c (const juce::File& folder, const juce::StringArray& names)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto wait = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
                if (! nextMessage192c())
                    juce::Thread::sleep (1);
        };
        struct StandInDevice final : juce::AudioIODevice // (the machine has no sound card, and the playhead follows one)
        {
            StandInDevice() : juce::AudioIODevice ("repaints", "test") {}
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
            juce::Array<int> getAvailableBufferSizes() override { return { 512 }; }
            int getDefaultBufferSize() override { return 512; }
            juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
            void close() override {}
            bool isOpen() override { return true; }
            void start (juce::AudioIODeviceCallback*) override {}
            void stop() override {}
            bool isPlaying() override { return true; }
            juce::String getLastError() override { return {}; }
            int getCurrentBufferSizeSamples() override { return 512; }
            double getCurrentSampleRate() override { return 48000.0; }
            int getCurrentBitDepth() override { return 32; }
            juce::BigInteger getActiveOutputChannels() const override { return juce::BigInteger (3); }
            juce::BigInteger getActiveInputChannels() const override { return {}; }
            int getOutputLatencyInSamples() override { return 0; }
            int getInputLatencyInSamples() override { return 0; }
        } device;
        int stages = 0, shown = 0;
        const auto motionWas = skin::artMotion();
        skin::setArtMotion (false); // (the art moves by itself: no two photographs would be the same)
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            juce::Desktop::setMousePosition (display->totalArea.getBottomRight() - juce::Point<int> (1, 1)); // (nothing lit by the pointer)
        juce::DocumentWindow standIn ("LYNX (repaints on the screen)", juce::Colours::black, 0, true);
        Workspace desk;
        standIn.setUsingNativeTitleBar (true);
        standIn.setContentNonOwned (&desk, false);
        const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
        standIn.setBounds (area.reduced (10).withTrimmedTop (30));
        standIn.setVisible (true);
        setEditorDock (&desk);
        setEditorsDetached (false);
        AudioEngine lister (false);
        for (const auto& entry : generators::entries (lister))
        {
            if (! names.contains (entry.label) || entry.kind == InstrumentKind::plugin)
                continue;
            AudioEngine engine (false);
            Song song;
            song.mixer = Song::defaultMixer (2);
            song.channels.push_back (*entry.make());
            song.patterns.emplace_back();
            engine.setSong (std::move (song));
            engine.dispatchPendingMessages();
            const auto openedAt = juce::Time::getMillisecondCounter();
            openChannelSettings (engine, 0);
            const auto docked = dockedEditorWindows();
            auto* window = docked.empty() ? nullptr : docked.back();
            auto* page = window != nullptr ? designedPage192c (*window) : nullptr;
            const auto [first, second] = page != nullptr ? neighbours192c (*page) : std::pair<juce::Slider*, juce::Slider*> {};
            if (first == nullptr)
                return 2;
            const auto stage = [&] (const juce::String& name) {
                const auto global = (double) juce::Desktop::getInstance().getGlobalScaleFactor();
                const auto place = (page->getScreenBounds().toDouble() * global).getSmallestIntegerContainer();
                const auto file = folder.getChildFile (juce::String (stages) + ".ask"), done = folder.getChildFile (juce::String (stages) + ".done");
                ++stages;
                // (what the two knobs paint, in the picture's pixels, outward; and the milliseconds since the window was opened)
                juce::StringArray painted;
                for (auto* knob : { first, second })
                {
                    auto places = *channelPagePlaces (*page, knob->getName());
                    places.add (knob->getBounds());
                    for (const auto& r : places)
                        painted.add (((page->localAreaToGlobal (r.toFloat()).toDouble() * global).getSmallestIntegerContainer() - place.getPosition()).toString());
                }
                file.replaceWithText (juce::String (entry.label) + "\t" + name + "\t" + place.toString() + "\t" + first->getName() + "\t" + second->getName() + "\t"
                                      + painted.joinIntoString (";") + "\t" + juce::String ((int) (juce::Time::getMillisecondCounter() - openedAt)) + "\n");
                const auto end = juce::Time::getMillisecondCounter() + 30000;
                while (! done.existsAsFile() && juce::Time::getMillisecondCounter() < end)
                    wait (10);
            };
            const auto set = [] (juce::Slider& k, double part) { k.setValue (k.getMinimum() + part * (k.getMaximum() - k.getMinimum()), juce::sendNotificationSync); };
            const auto everything = [&] {
                std::function<void (juce::Component&)> all = [&all] (juce::Component& c) {
                    c.repaint();
                    for (auto* child : c.getChildren())
                        all (*child);
                };
                all (standIn), all (*window);
                wait (500);
            };
            wait (1500);
            stage ("opened");
            everything();
            stage ("opened-whole");
            for (int i = 0; i < 500; ++i)
            {
                set (*first, i == 499 ? 0.85 : 0.5 + 0.45 * std::sin (0.37 * i));
                wait (5);
            }
            wait (500);
            stage ("steps");
            everything();
            stage ("steps-whole");
            everything();
            stage ("steps-whole-again");
            set (*first, 0.2);
            everything();
            set (*first, 0.85);
            wait (500);
            stage ("one-step");
            wait (500);
            stage ("one-step-later");
            // automation on both while the song plays, then their own values again
            engine.editSong ([&] (Song& s) {
                for (auto* knob : { first, second })
                {
                    const auto kind = s.channels[0].instrument;
                    const auto name = knob->getName().toStdString();
                    const auto* model = modelparams::findByName (kind, name);
                    const auto* drum = model == nullptr ? drumcontrols::find (kind, name) : nullptr;
                    Automation a;
                    a.target = { AutomationTargetKind::channelParam, 0, 0, model != nullptr ? model->index : drum != nullptr ? drumcontrols::absoluteIndex (kind, *drum, drumcontrols::defaultPart (s.channels[0])) : -1 };
                    a.points.clear();
                    for (int i = 0; i < 200; ++i)
                    {
                        AutomationPoint point;
                        point.tick = i * 48, point.value = i % 2 != 0 ? 0.9f : 0.1f;
                        a.points.push_back (point);
                    }
                    s.automations.push_back (a);
                    Clip clip;
                    clip.kind = ClipKind::automation;
                    clip.automation = (int) s.automations.size() - 1;
                    clip.track = clip.automation;
                    clip.start = 0, clip.length = 9600;
                    s.playlist.push_back (clip);
                }
                s.mode = PlayMode::song;
            }, false);
            wait (300);
            std::set<double> values[2];
            std::vector<float> left (512), right (512);
            float* outs[] = { left.data(), right.data() };
            engine.deviceCallback().audioDeviceAboutToStart (&device);
            engine.play();
            for (int i = 0; i < 400; ++i)
            {
                engine.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, {});
                engine.dispatchPendingMessages();
                wait (10);
                values[0].insert (first->getValue()), values[1].insert (second->getValue());
            }
            engine.stop();
            for (int i = 0; i < 50; ++i)
            {
                engine.deviceCallback().audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 512, {});
                engine.dispatchPendingMessages();
                wait (10);
            }
            engine.deviceCallback().audioDeviceStopped();
            stage ("automation-" + juce::String ((int) juce::jmin (values[0].size(), values[1].size())) + "-values");
            everything();
            stage ("automation-whole");
            closeChannelSettings();
            wait (200);
            ++shown;
        }
        setEditorDock (nullptr);
        skin::setArtMotion (motionWas);
        folder.getChildFile ("end.txt").replaceWithText (juce::String (stages) + "\n");
        return shown == names.size() ? 0 : 3;
    }

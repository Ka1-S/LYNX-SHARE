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
    // 11. the frame of the new page, behind its hidden switch (HelixPage.inc): calm for a new Helix, a section opens itself
    //     for what is at work inside, no preset hides a value of its own;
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
            check ("11 without the switch the window shows today's page", named (*today, "HelixPanel") != nullptr && ! helixcards::showPage (*today, {}));
            today.reset();
            helixcards::useNewPage (true);
            card = makeCard();
            check ("11 the card does not change with the switch", differing (cardToday, shot (*card)) == 0);
            card.reset();
            loadPreset (-1);
            auto page = makePage();
            check ("11 with it the window shows the new page", named (*page, "HelixPanel") == nullptr && helixcards::showPage (*page, {}) && page->getWidth() == 1016 && page->getHeight() == 536,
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
                        bool known = p.index == w::hiQ || p.index == X (w::ext::unisonCount) || p.index == w::ext3Base + w::ext3::sampleClean // (one Voices value: step 3)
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
            helixcards::useNewPage (false);
        }
        i18n::apply (languageWas);
        return result;
    }

    // Round 192b, part K of Round192bCheck.inc (which calls it) and --basepictures192btest <report> [times]. Included in the
    // app class of Main.cpp. The base picture of the instruments' designed pages (ui/ChannelSettings.cpp, Linux only). LYNX uses
    // it at drawing scale 1 only (ModelPanel::paintBase), so every page here is painted at scale 1, whatever the interface's
    // scale is: a run in the self-test's 200 % step says nothing about a window at 200 %. How many pages ask for the picture
    // at scale 2 is printed (none, December 2026).
    //  1. no page makes and checks it inside a paint; the message loop does;
    //  2. pixels: with the choice below out of the way every page keeps its picture, but the ones named in `never`, and looks
    //     the same with it. That set is fixed: a page that stops using its picture, or starts to, is an error;
    //  3. the choice: a page with elements drawn in their turn keeps the picture only if the paint was cheaper with it. By
    //     instructions where Linux counts them: the same choice each time, and more than 5 pages use it. By the clock (GitHub's
    //     machines, a perf_event_paranoid above 2) one measurement decides, and on a busy machine about 1 choice in 11 went
    //     against the picture: there each page must only have made its choice, by its own numbers, and the numbers are printed.
    // `times`: how often each page chooses (each time in a new page). Each page's line (its costs without and with the picture,
    // and its choice) is written when K is red, or with `eachPage` (--basepictures192btest).
    // `basePictures192bLine`: the counts, which the self-test's report has on a green too: what had asked and decided before
    // part K began, how many messages were waiting, and how many pages had their picture 30 ms after asking (the old demand).
    juce::String basePictures192bLine;
    juce::String basePictures192b (juce::String& log, int times = 2, bool eachPage = false)
    {
        using namespace lynx;
        juce::String result = "OK";
       #if ! JUCE_LINUX
        juce::ignoreUnused (times, eachPage);
        log << "K skipped (the picture is used on Linux only)\n";
       #else
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        auto* lookBefore = &juce::LookAndFeel::getDefaultLookAndFeel();
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopeGuard lookBack { [lookBefore] { juce::LookAndFeel::setDefaultLookAndFeel (lookBefore); } };
        const juce::ScopedValueSetter<bool> showing (ui::showingForShots(), true);
        const auto motionBefore = skin::artMotion();
        skin::setArtMotion (false);
        const juce::ScopeGuard motionBack { [motionBefore] { skin::setArtMotion (motionBefore); } };
        const juce::ScopeGuard choiceBack { [] { channelBasePictureAlways() = false; setChannelPanelBasePicture (true); } };

        using State = ChannelBasePicture::State;
        const auto stateOf = [] (juce::Component& page) { return channelBasePicture (page).value_or (ChannelBasePicture {}); };
        // (a page here has no window, so its own timer, 30 times a second, drops the picture as a hidden page's: what counts is
        // that the check has finished and what it decided, not whether the picture is still there a moment later)
        const auto decided = [&] (juce::Component& page) { return stateOf (page).decisions > 0; };
        const auto words = [] (State s) {
            return s == ChannelBasePicture::notAsked ? "never asked" : s == ChannelBasePicture::waiting ? "not ready" : s == ChannelBasePicture::used ? "used" : s == ChannelBasePicture::differs ? "refused: its pixels differ" : "refused: not cheaper";
        };
        const auto shot = [] (juce::Component& page, float drawingScale = 1.0f) { return page.createComponentSnapshot (page.getLocalBounds(), true, drawingScale).convertedToFormat (juce::Image::ARGB); };
        const auto pump = [] (AudioEngine& e, int ms) {
            for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < (juce::uint32) ms;)
            {
                e.dispatchPendingMessages();
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        // the message loop runs until the page's picture is decided on, up to 5 s (another page or size: it asks again when
        // it is painted)
        const auto wait = [&] (AudioEngine& e, juce::Component& page) {
            for (const auto start = juce::Time::getMillisecondCounter(); juce::Time::getMillisecondCounter() - start < 5000u && ! decided (page);)
            {
                if (stateOf (page).state == ChannelBasePicture::notAsked)
                    shot (page);
                pump (e, 10);
            }
        };
        const auto cost = [] (const ChannelBasePicture& r) {
            const auto one = [&r] (long long v) { return r.instructions ? juce::String ((double) v / 1.0e6, 2) : juce::String (juce::Time::highResolutionTicksToSeconds (v) * 1000.0, 3); };
            return one (r.without) + " -> " + one (r.with) + (r.instructions ? " M" : " ms");
        };

        const auto before = channelBasePictureTotals();
        int waiting = 0;
        const auto drainFrom = juce::Time::getMillisecondCounterHiRes();
        while (waiting < 5000 && juce::Time::getMillisecondCounterHiRes() - drainFrom < 1000.0 && juce::detail::dispatchNextMessageOnSystemQueue (true))
            ++waiting;
        const auto drained = juce::Time::getMillisecondCounterHiRes() - drainFrom;
        juce::String lines; // (a line per page)
        juce::StringArray early, changed, refused, undecided, unsteady, unreasoned;
        int designed = 0, made = 0, counted = 0, atTwo = 0;
        std::vector<int> chosen ((std::size_t) juce::jmax (1, times), 0), soonUsed (chosen); // (soonUsed: the picture there 30 ms after asking)
        auto longest = 0.0; // (ms from asking to the decision)
        int late = 0, dropped = 0; // (30 ms after the paint that asked, the time this check once gave: not decided; decided, and dropped by the timer)
        for (const auto& e : natives::instrumentEngines())
        {
            auto channel = natives::makeChannel (e.kind, flStudioAccess());
            if (! channel)
                channel = banks::defaultChannel (e.kind, e.name);
            if (! channel)
                continue;
            const juce::String name (e.name);
            const auto withPage = [&] (const std::function<void (AudioEngine&, juce::Component&)>& run, float drawingScale = 1.0f) {
                AudioEngine offline (false);
                Song song;
                song.mixer = Song::defaultMixer (2);
                song.channels.push_back (*channel);
                song.patterns.emplace_back();
                offline.setSong (std::move (song));
                offline.dispatchPendingMessages();
                if (auto page = makeChannelFrame (offline, 0, 0))
                {
                    page->setVisible (true);
                    shot (*page, drawingScale), shot (*page, drawingScale); // (the second paint in a row asks for the picture)
                    run (offline, *page);
                }
            };
            juce::String line;
            channelBasePictureAlways() = true;
            withPage ([&] (AudioEngine& engine, juce::Component& page) {
                if (! channelBasePicture (page)) // (no designed page)
                    return;
                ++designed;
                if (decided (page))
                    early.add (name + " (" + words (stateOf (page).verdict) + ")");
                wait (engine, page);
                const auto now = stateOf (page);
                line << now.elements << " elements, " << now.inTurn << " in their turn; pixels: " << words (now.verdict);
                if (! decided (page))
                    undecided.add (name + " (" + words (now.state) + ")");
                else if (now.verdict != ChannelBasePicture::used)
                    refused.add (name);
                else
                {
                    ++made;
                    if (now.state != ChannelBasePicture::used) // (dropped by the timer: made again, without the message loop)
                        shot (page), shot (page), runChannelPanelBaseChecks (page);
                    const auto with = shot (page);
                    const auto drew = stateOf (page).state == ChannelBasePicture::used;
                    setChannelPanelBasePicture (false);
                    const auto without = shot (page);
                    setChannelPanelBasePicture (true);
                    int off = 0;
                    const juce::Image::BitmapData a (with, juce::Image::BitmapData::readOnly), b (without, juce::Image::BitmapData::readOnly);
                    for (int y = 0; y < a.height; ++y)
                        for (int x = 0; x < a.width; ++x)
                            off += a.getPixelColour (x, y) != b.getPixelColour (x, y) ? 1 : 0;
                    if (off > 0 || ! drew)
                        changed.add (name + (drew ? " " + juce::String (off) + " px" : juce::String (" (dropped it)")));
                    line << ", " << off << " px differ";
                }
            });
            channelBasePictureAlways() = false;
            if (line.isEmpty())
            {
                lines << "K " << name << ": no designed page here\n";
                continue;
            }
            withPage ([&] (AudioEngine&, juce::Component& page) { atTwo += stateOf (page).state == ChannelBasePicture::notAsked ? 0 : 1; }, 2.0f);
            std::optional<State> first;
            line << "; choice:";
            for (int k = 0; k < (int) chosen.size(); ++k)
                withPage ([&] (AudioEngine& engine, juce::Component& page) {
                    const auto from = juce::Time::getMillisecondCounterHiRes();
                    pump (engine, 30);
                    const auto soon = decided (page);
                    late += soon ? 0 : 1;
                    soonUsed[(std::size_t) k] += stateOf (page).state == ChannelBasePicture::used ? 1 : 0;
                    dropped += soon && stateOf (page).state == ChannelBasePicture::notAsked ? 1 : 0;
                    wait (engine, page);
                    longest = juce::jmax (longest, soon ? 0.0 : juce::Time::getMillisecondCounterHiRes() - from);
                    const auto now = stateOf (page);
                    line << (k > 0 ? "," : "") << " " << words (now.verdict) << " (" << cost (now) << (soon ? "" : ", not within 30 ms") << ")";
                    chosen[(std::size_t) k] += now.verdict == ChannelBasePicture::used ? 1 : 0;
                    counted += now.instructions ? 1 : 0;
                    if (! decided (page))
                        undecided.add (name + " (" + words (now.state) + ")");
                    if (now.verdict == ChannelBasePicture::noGain ? now.inTurn == 0 || now.with < now.without
                                                                 : now.verdict == ChannelBasePicture::used && now.inTurn > 0 && now.with >= now.without)
                        unreasoned.add (name);
                    if (first && *first != now.verdict)
                        unsteady.addIfNotAlreadyThere (name);
                    first = now.verdict;
                });
            lines << "K " << name << ": " << line << "\n";
        }

        // (the pages whose picture is refused for its pixels, and is drawn as before)
        const juce::StringArray never {}; // (none of the 30, on 20 quiet starts, December 2026)
        const auto listed = [] (const std::vector<int>& v) {
            juce::StringArray a;
            for (const auto n : v)
                a.add (juce::String (n));
            return a.joinIntoString (", ");
        };
        const auto uses = listed (chosen);
        basePictures192bLine = juce::String();
        basePictures192bLine << "K pages painted at drawing scale 1: " << designed << " designed, " << made << " can have the picture, " << uses << " chose it by "
                             << (counted > 0 ? "instructions" : "the clock") << "; 30 ms after asking: " << listed (soonUsed) << " pages have it, " << late << " not decided, " << dropped
                             << " decided and dropped by the page's timer, the longest decision " << juce::String (longest, 0) << " ms; at drawing scale 2: " << atTwo
                             << " ask for it; before K: " << before.first << " asked, " << before.second << " decided, " << waiting << " messages waiting (" << juce::String (drained, 1) << " ms)";
        log << basePictures192bLine << "\n";
        check ("K no page makes and checks its base picture inside a paint", early.isEmpty() && designed > 20, juce::String (designed) + " pages" + (early.isEmpty() ? juce::String() : ": " + early.joinIntoString (", ")));
        check ("K the message loop decides on every page's picture", undecided.isEmpty(), undecided.joinIntoString (", "));
        check ("K every page can have its picture but the known ones", refused == never && made == designed - never.size(), juce::String (made) + " of " + juce::String (designed) + ", refused: " + refused.joinIntoString (", "));
        check ("K every page keeps every pixel with its picture", changed.isEmpty(), changed.joinIntoString ("; "));
        check ("K each choice follows from its own numbers", unreasoned.isEmpty(), unreasoned.joinIntoString (", "));
        if (counted > 0)
            check ("K by instructions the choice is the same each time, and more than 5 pages use it at drawing scale 1", unsteady.isEmpty() && *std::min_element (chosen.begin(), chosen.end()) > 5, uses + " pages" + (unsteady.isEmpty() ? juce::String() : ", not the same: " + unsteady.joinIntoString (", ")));
        if (eachPage || result != "OK")
            log << lines;
       #endif
        return result;
    }

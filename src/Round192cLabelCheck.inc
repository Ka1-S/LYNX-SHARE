    // Round 192c: no button of LYNX's own pages covers a section's title or a label (Sawer: "Cutoff" lay on the last letter of
    // FILTER ENVELOPE). Read from the pages' layouts at their own size, with the fonts and the words they are drawn with, in every
    // language; two items count only when they can be shown together. A finder of places, not of pixels: the pictures are the
    // proof. --round192clabeltest <report> [<layout name>]; --selftest runs it over all pages.
    juce::String round192cLabelCheck (juce::String& log, const juce::String& only = {})
    {
        using namespace lynx;
        using namespace lynx::plugui;
        using Box = juce::Rectangle<float>;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
        const auto has = [] (const LayoutItem& i, std::uint32_t style) { return (i.style & style) != 0; };
        const auto together = [] (const LayoutItem& a, const LayoutItem& b) {
            if (a.page >= 0 && b.page >= 0 && a.page != b.page && a.pageModulo == b.pageModulo && a.pageStride == b.pageStride)
                return false;
            struct When { const char* param; float lo, hi; };
            const auto whens = [] (const LayoutItem& i) { return std::array<When, 3> { { { i.whenParam, i.whenMin, i.whenMax }, { i.when2Param, i.when2Min, i.when2Max }, { i.when3Param, i.when3Min, i.when3Max } } }; };
            for (const auto& p : whens (a))
                for (const auto& q : whens (b))
                    if (p.param != nullptr && q.param != nullptr && juce::String (p.param) == q.param && (p.hi <= q.lo || q.hi <= p.lo))
                        return false;
            return true;
        };
        // the buttons an item draws; `page`: an instrument's page (ModelPanel), else an effect's (NativeEffectEditor)
        const auto buttons = [&has] (const LayoutItem& i, bool page) {
            std::vector<Box> list;
            const Box r (i.x, i.y, i.w, i.h);
            if (i.type == Item::radio && (page || i.columns > 0))
            {
                const auto n = juce::jmax (1, (int) optionLabels (i).size());
                const auto columns = juce::jmax (1, i.columns), rows = (n + columns - 1) / columns;
                const auto w = r.getWidth() / (float) columns, h = r.getHeight() / (float) rows;
                for (int o = 0; o < n; ++o)
                    list.push_back (Box (r.getX() + w * (float) (o % columns), r.getY() + h * (float) (o / columns), w, h).reduced (page ? 3.0f : 0.5f, page ? 2.0f : 0.5f));
            }
            else if (i.type == Item::tabs || i.type == Item::stepper || (i.type == Item::menu && ! has (i, plainMenu)))
                list.push_back (page && i.type != Item::tabs && i.label != nullptr && ! has (i, noCaption) ? r.withTrimmedTop (12.0f) : r.reduced (0.5f));
            else if (i.type == Item::toggle && has (i, boxed))
                list.push_back (r.reduced (page ? 3.0f : 0.5f, 1.0f));
            return list;
        };
        // the letters of a title or a label (capitals: 0.7 of the em, which is 0.73 of the font's height)
        const auto letters = [&has] (const LayoutItem& i) -> Box {
            if (i.label == nullptr || *i.label == 0)
                return {};
            const auto text = theme::caps (tr (i.label));
            const auto height = i.type == Item::section ? 10.0f : 9.5f;
            const auto font = i.type == Item::section ? juce::Font (theme::font (height, true)).withExtraKerningFactor (0.12f) : theme::font (height, true);
            const auto w = textcache::stringWidth (font, text);
            const auto size = juce::Point<float> (w, height * 0.52f);
            if (i.type == Item::section && ! has (i, boxed))
                return Box (juce::jmin (size.x, i.w), size.y).withCentre ({ i.x + i.w * 0.5f, i.y + 9.0f });
            if (i.type == Item::label && ! has (i, bigCaption | wordmark | boxed) && ! (has (i, dim) && i.h > 30.0f))
            {
                const auto b = Box (juce::jmin (size.x, i.w), size.y).withCentre ({ i.x + i.w * 0.5f, i.y + i.h * 0.5f });
                return has (i, alignLeft | captionLeft) ? b.withX (i.x) : b;
            }
            return {};
        };
        const auto covered = [&] (const Layout& layout, bool page) {
            juce::StringArray list;
            for (const auto& i : layout.items)
                if (const auto text = letters (i); ! text.isEmpty())
                    for (const auto& other : layout.items)
                        if (&other != &i && together (i, other))
                            for (const auto& b : buttons (other, page))
                                if (const auto cut = b.getIntersection (text); cut.getWidth() > 0.5f && cut.getHeight() > 0.5f)
                                {
                                    list.addIfNotAlreadyThere (juce::String (i.label) + " under " + (other.param != nullptr ? other.param : other.label != nullptr ? other.label : "?") + " by " + juce::String (cut.getHeight(), 1));
                                    break;
                                }
            return list;
        };
        struct Page { juce::String name; const Layout* layout; bool instrument; };
        std::vector<Page> pages;
        for (const auto kind : instrumentLayoutKinds())
            if (const auto* l = instrumentLayout (kind))
                pages.push_back ({ genpresets::engineName (kind), l, true });
        if (const auto* l = transistorBassFlmLayout())
            pages.push_back ({ "Transistor Bass (Mobile)", l, true });
        for (const auto* kinds : { &flLayoutKinds(), &ownLayoutKinds() })
            for (const auto kind : *kinds)
                if (! ProEditorWindows::handles (kind)) // (those draw a page of their own, not this layout)
                    pages.push_back ({ effectInfo (kind).name, &layoutFor (kind), false });

        const auto languageBefore = lynx::i18n::current();
        // left as it is (decided): the Feedback / Feedforward tabs stand in this section's title line, no letter shows beside them
        const juce::StringArray known { "LuxeVerb: Pitch under Pitch type" };
        std::map<juce::String, juce::StringArray> found;
        juce::StringArray bad;
        int seen = 0;
        for (const auto& language : lynx::i18n::languages())
        {
            lynx::i18n::apply (language.id);
            for (const auto& p : pages)
                if (only.isEmpty() || p.name.equalsIgnoreCase (only))
                {
                    ++seen;
                    for (const auto& s : covered (*p.layout, p.instrument))
                        found[p.name + ": " + s].add (language.id);
                }
        }
        lynx::i18n::apply (languageBefore);
        for (const auto& entry : found)
        {
            const auto& what = entry.first;
            const auto text = what + " (" + entry.second.joinIntoString (" ") + ")";
            const auto left = std::any_of (known.begin(), known.end(), [&what] (const auto& k) { return what.startsWith (k); });
            log << (left ? "     known: " : "     ") << text << "\n";
            if (! left)
                bad.add (text);
        }
        check (juce::String (seen) + " pages (every language): no button on a title or a label", bad.isEmpty() && seen > 0, bad.joinIntoString ("; "));
        // red: Sawer's page as it was, its Cutoff / Sync / Sub phase / Pitch 9 higher
        if (const auto* sawer = instrumentLayout (InstrumentKind::sawer))
        {
            auto before = *sawer;
            for (auto& i : before.items)
                if (i.type == Item::radio && i.param != nullptr && juce::String (i.param) == "EGF destination")
                    i.y -= 9.0f;
            const auto old = covered (before, true);
            check ("Sawer's page as it was: found", old.size() == 1 && old[0].startsWith ("Filter envelope under EGF destination"), old.joinIntoString ("; "));
        }
        else
            check ("Sawer has a page", false);
        return result;
    }

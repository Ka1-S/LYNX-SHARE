    // Round 190vy: #437 scrolling Settings > Theme with the wheel must not turn the Adjustments knobs the pointer passes over;
    // a knob in a scrolling view takes the wheel only when the gesture started on it (events < 300 ms apart are one gesture).
    // Real wheel events through the Desktop's mouse listeners (the slider contract). Included in the app class of Main.cpp;
    // --round190vytest <report> and --selftest "round190vy". Opens no modal window.
    juce::String round190vyCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        ui::installSliderContract();
        auto page = themeui::makeThemePage();
        page->setSize (560, 1400);
        std::vector<juce::Slider*> knobs;
        std::function<void (juce::Component&)> collect = [&] (juce::Component& c) {
            for (auto* child : c.getChildren())
            {
                if (auto* s = dynamic_cast<juce::Slider*> (child); s != nullptr && s->getTitle().isNotEmpty())
                    knobs.push_back (s);
                collect (*child);
            }
        };
        collect (*page);
        check ("437 the Theme page has its five Adjustments knobs", knobs.size() >= 5, juce::String ((int) knobs.size()));

        if (knobs.size() < 5)
            return result;

        auto& hue = *knobs[0];
        auto& sat = *knobs[1];
        const auto wheelEvent = [] (juce::Component& c, juce::Point<float> p, juce::int64 ms) {
            ui::sendWheelForTests (c, p, ms, juce::MouseWheelDetails { 0.0f, -0.05f, false, false, false });
        };
        const auto centre = [] (juce::Component& c) { return c.getLocalBounds().getCentre().toFloat(); };

        // the page's own list is a Viewport; the knobs live in it
        auto* list = hue.findParentComponentOfClass<juce::Viewport>();
        check ("437 the Adjustments knobs sit in the Theme page's scrolling list", list != nullptr);

        if (list == nullptr)
            return result;

        // 1. in a scrolling view: a gesture that starts on blank page keeps scrolling over the knobs
        {
            page->setSize (560, 320);
            check ("437 the Theme page scrolls", list->canScrollVertically());
            list->setViewPosition (0, 0);
            hue.setValue (0.0, juce::dontSendNotification);
            sat.setValue (0.0, juce::dontSendNotification);
            const auto base = 100000;
            auto& blank = *list->getViewedComponent();

            wheelEvent (blank, { 3.0f, 3.0f }, base);         // the gesture starts on blank page
            const auto y1 = list->getViewPositionY();
            check ("437 the page scrolled under it", y1 > 0, juce::String (y1));
            wheelEvent (hue, centre (hue), base + 40);        // ... and passes over Hue
            const auto y2 = list->getViewPositionY();
            wheelEvent (sat, centre (sat), base + 80);        // ... and Saturation
            check ("437 a gesture started on blank page leaves the knobs alone", hue.getValue() == 0.0 && sat.getValue() == 0.0,
                   juce::String (hue.getValue()) + "/" + juce::String (sat.getValue()));
            check ("437 ... and keeps scrolling the page", y2 > y1 && list->getViewPositionY() > y2,
                   juce::String (y1) + "->" + juce::String (y2) + "->" + juce::String (list->getViewPositionY()));

            wheelEvent (hue, centre (hue), base + 1000);      // a new gesture, started on Hue: Hue turns (FL)
            check ("437 a gesture that starts on a knob turns it", hue.getValue() != 0.0, juce::String (hue.getValue()));
            const auto hueNow = hue.getValue();
            wheelEvent (sat, centre (sat), base + 1040);      // the same gesture reaches Saturation: not its gesture
            check ("437 ... and does not go on into the next knob", sat.getValue() == 0.0 && hue.getValue() == hueNow);
        }

        // 2. not in a scrolling view (all of it fits): the wheel on a knob changes it (FL)
        {
            page->setSize (560, 6000);
            const auto fits = ! list->canScrollVertically() && ! list->canScrollHorizontally();
            check ("437 the page can be made to fit its list", fits);
            hue.setValue (0.0, juce::dontSendNotification);
            wheelEvent (*list->getViewedComponent(), { 3.0f, 3.0f }, 300000);
            wheelEvent (hue, centre (hue), 300040);
            check ("437 outside a scrolling view the knob takes the wheel as before", hue.getValue() != 0.0 || ! fits, juce::String (hue.getValue()));
        }

        return result;
    }

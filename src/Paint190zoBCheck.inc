    // Round 190zo-B (audit 190zl finding 5): the Pro editors' paint shortcuts give the same pixels. Each Pro editor (every
    // effect kind ProEditorWindows handles, with its demo signal) in every forced style (and the automatic one at 1.5x):
    //   - the whole editor painted with the shortcuts == the reference paint without them (the canvas left out under an
    //     opaque body);
    //   - the live refresh's area painted alone with the shortcuts (header and help line left out) == the reference's
    //     pixels there (a header or help line drawing into the live area would show here).
    // Included in the app class of Main.cpp; --paint190zobtest <report> and --selftest "paint190zoB".
    juce::String paint190zoBCheck (juce::String& log)
    {
        using namespace lynx;
       #if JUCE_MAC
        // (macOS: the shortcuts are off, ProEditor::paintShortcuts: CoreGraphics' clipped redraw of Crest Compressor's live
        // area differed by a few edge pixels in CI; nothing to compare, and the flag is left as it is)
        log << "macOS: the paint shortcuts are off\n";
        return "OK";
       #endif
        juce::String result = "OK";
        int editors = 0, paints = 0, failures = 0;
        const auto paintAt = [] (juce::Component& c, float scale, std::optional<juce::Rectangle<int>> clip) {
            juce::Image image (juce::Image::ARGB, (int) std::ceil ((float) c.getWidth() * scale), (int) std::ceil ((float) c.getHeight() * scale), true);
            {
                juce::Graphics g (image);
                g.addTransform (juce::AffineTransform::scale (scale));
                if (clip.has_value())
                    g.reduceClipRegion (*clip);
                c.paintEntireComponent (g, false);
            }
            return image;
        };
        // the first pixel that differs inside `area` (image pixels) by more than `tolerance` in a channel, or none
        // (round 190zo: the live area's clipped paint may round one anti-aliased edge pixel of a long stroked path 1-2
        // levels apart at a fractional scale, as CI's Windows build did for Pocket Wow & Flutter at 1.5x; a missing or
        // overhanging paint differs by far more)
        const auto firstDiff = [] (const juce::Image& a, const juce::Image& b, juce::Rectangle<int> area, int tolerance) -> std::optional<juce::Point<int>> {
            const juce::Image::BitmapData pa (a, juce::Image::BitmapData::readOnly), pb (b, juce::Image::BitmapData::readOnly);
            area = area.getIntersection ({ 0, 0, juce::jmin (pa.width, pb.width), juce::jmin (pa.height, pb.height) });
            for (int y = area.getY(); y < area.getBottom(); ++y)
                for (int x = area.getX(); x < area.getRight(); ++x)
                {
                    const auto ca = pa.getPixelColour (x, y), cb = pb.getPixelColour (x, y);
                    if (ca == cb)
                        continue;
                    const auto far = [tolerance] (juce::uint8 u, juce::uint8 w) { return std::abs ((int) u - (int) w) > tolerance; };
                    if (far (ca.getRed(), cb.getRed()) || far (ca.getGreen(), cb.getGreen()) || far (ca.getBlue(), cb.getBlue())
                        || far (ca.getAlpha(), cb.getAlpha()))
                        return juce::Point<int> { x, y };
                }
            return std::nullopt;
        };
        const auto forcedBefore = skin::forcedStyle();
        for (int k = 0; k <= (int) lastEffectKind; ++k)
        {
            const auto kind = (EffectKind) k;
            if (! ProEditorWindows::handles (kind))
                continue;
            auto slot = natives::newEffect (kind, flStudioAccess());
            if (! slot)
                continue;
            AudioEngine offline (false);
            auto song = Song::makeDefault();
            song.mixer.resize (2);
            song.mixer[1].effects.assign (1, *slot);
            offline.setSong (std::move (song));
            offline.dispatchPendingMessages();
            const auto name = juce::String::fromUTF8 (effectInfo (kind).name != nullptr ? effectInfo (kind).name : "?");
            for (const auto& [style, scale] : std::vector<std::pair<int, float>> { { -1, 1.0f }, { 0, 1.0f }, { 1, 1.0f }, { 2, 1.0f }, { 3, 1.0f }, { 4, 1.0f }, { -1, 1.5f } })
            {
                skin::setForcedStyle (style);
                auto editor = makeProEditor (offline, 1, 0, true);
                if (editor == nullptr)
                    break;
                editor->setVisible (true);
                const auto live = ProEditorWindows::liveRepaintArea (*editor);
                if (live.isEmpty())
                    break;
                if (style == -1 && scale == 1.0f)
                    ++editors;
                // (round 191t: the stretched sprites' placed pictures, made at a sprite's 2nd paint and within a level of
                // the direct stretch, are neither made nor asked for here: the three paints draw each sprite the same way)
                const skin::ScopedStretchPicturesFrozen frozen;
                ProEditorWindows::setPaintShortcuts (false);
                const auto reference = paintAt (*editor, scale, std::nullopt);
                ProEditorWindows::setPaintShortcuts (true);
                const auto whole = paintAt (*editor, scale, std::nullopt);
                const auto liveOnly = paintAt (*editor, scale, live);
                paints += 3;
                const auto all = reference.getBounds();
                // (the live area in image pixels, one pixel in from its edges: the clip's edge rows at a fractional scale)
                const auto liveImage = (live.toFloat() * scale).getSmallestIntegerContainer().reduced (1);
                const auto where = name + " style " + juce::String (style) + " scale " + juce::String (scale, 1);
                if (const auto d = firstDiff (reference, whole, all, 0))
                {
                    log << "FAIL whole editor differs: " << where << " at " << d->x << "," << d->y << "\n";
                    ++failures;
                }
                if (const auto d = firstDiff (reference, liveOnly, liveImage, 2))
                {
                    log << "FAIL live area differs: " << where << " at " << d->x << "," << d->y << "\n";
                    ++failures;
                }
            }
        }
        skin::setForcedStyle (forcedBefore);
        ProEditorWindows::setPaintShortcuts (true);
        log << "Pro editors " << editors << ", paints " << paints << ", differences " << failures << "\n";
        if (editors < 8)
            result = "ERROR only " + juce::String (editors) + " Pro editors made";
        else if (failures > 0)
            result = "ERROR " + juce::String (failures) + " paints differ";
        return result;
    }

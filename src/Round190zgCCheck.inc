    // Round 190zg-c (0.1.35 UX part 3, the look; audit B7): the icon sheet against its reference hashes (K-icons 09d681),
    // the accent-alpha scale and the High contrast lift (K-consistency adb1b3 / K-theme 5a2caf), Text size for sizes
    // written as numbers (K-a11yVision 224258 / K-typography 2ff189), every built-in theme applied live (issue #454) and
    // the Theme page's chosen dot / preset frame drawn whole (issue #237; K-theme f7931f), the Help links of notices and
    // error boxes (K-errors 992535), the Interface size hint (K-scaling 599de9) and the Export summary's reflow (K-scaling
    // d811da). Included in the app class of Main.cpp; --round190zgctest <report> [<shot prefix>] and --selftest
    // "round190zgc". Opens nothing on screen and leaves no modal behind. Shots (with a prefix): <prefix>-<name>.png and
    // @150.png. LYNX_ICON_HASHES_OUT=<file>: writes the icon sheet's hashes as tests/IconHashes190zg.inc wants them.
    juce::String zgcShots;
    void zgcSnap (juce::Component& c, const juce::String& name)
    {
        if (zgcShots.isEmpty())
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
            const juce::File file (zgcShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    static std::uint64_t zgcFnv (std::uint64_t h, const void* data, std::size_t size) noexcept
    {
        const auto* p = static_cast<const unsigned char*> (data);
        for (std::size_t i = 0; i < size; ++i)
            h = (h ^ p[i]) * 0x100000001b3ull;
        return h;
    }
    // a path's geometry, its points rounded to 1/32 of the 24-unit grid (the same on every platform)
    static std::uint64_t zgcPathHash (std::uint64_t h, const juce::Path& path)
    {
        juce::Path::Iterator it (path);
        while (it.next())
        {
            const std::int32_t v[7] = { (std::int32_t) it.elementType,
                                        (std::int32_t) std::lround (it.x1 * 32.0f), (std::int32_t) std::lround (it.y1 * 32.0f),
                                        (std::int32_t) std::lround (it.x2 * 32.0f), (std::int32_t) std::lround (it.y2 * 32.0f),
                                        (std::int32_t) std::lround (it.x3 * 32.0f), (std::int32_t) std::lround (it.y3 * 32.0f) };
            const auto used = it.elementType == juce::Path::Iterator::startNewSubPath || it.elementType == juce::Path::Iterator::lineTo ? 3
                              : it.elementType == juce::Path::Iterator::quadraticTo ? 5
                              : it.elementType == juce::Path::Iterator::cubicTo ? 7 : 1;
            h = zgcFnv (h, v, sizeof (std::int32_t) * (std::size_t) used);
        }
        return h;
    }
    // the pixels of a drawing at `size` px (the software renderer, white on transparent)
    template <typename Draw>
    static std::uint64_t zgcPixelHash (int size, Draw&& draw)
    {
        juce::Image im (juce::Image::ARGB, size, size, true, juce::SoftwareImageType());
        {
            juce::Graphics g (im);
            draw (g, juce::Rectangle<float> (0.0f, 0.0f, (float) size, (float) size));
        }
        juce::Image::BitmapData bits (im, juce::Image::BitmapData::readOnly);
        auto h = 0xcbf29ce484222325ull;
        for (int y = 0; y < size; ++y)
            h = zgcFnv (h, bits.getLinePointer (y), (std::size_t) (size * bits.pixelStride));
        return h;
    }

    juce::String round190zgcCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zgcShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopedValueSetter<bool> shown (ui::showingForShots(), true);
        const auto hex = [] (std::uint64_t v) { return juce::String::toHexString ((juce::int64) v).paddedLeft ('0', 16); };

        // ---- K-icons 09d681: every icon of the sheet against tests/IconHashes190zg.inc (geometry everywhere; the
        // software renderer's pixels at 16 / 24 px on Linux, where the reference was made)
        {
            struct Ref
            {
                const char* kind;
                int index;
                const char* geometry;
                const char* px16;
                const char* px24;
            };
            static const Ref refs[] {
               #include "../tests/IconHashes190zg.inc"
                { "", -1, "", "", "" }
            };
            const auto findRef = [] (const char* kind, int index) -> const Ref* {
                for (const auto& r : refs)
                    if (r.index == index && juce::String (r.kind) == kind)
                        return &r;
                return nullptr;
            };
            juce::String out;
            int compared = 0, missing = 0, geometryDiffers = 0, pixelsDiffer = 0;
            juce::StringArray changed;
            const auto compare = [&] (const char* kind, int index, const juce::String& geometry, const juce::String& p16, const juce::String& p24) {
                out << "{ \"" << kind << "\", " << index << ", \"" << geometry << "\", \"" << p16 << "\", \"" << p24 << "\" },\n";
                const auto* r = findRef (kind, index);
                if (r == nullptr)
                {
                    ++missing;
                    return;
                }
                ++compared;
                if (geometry != r->geometry)
                {
                    ++geometryDiffers;
                    changed.add (juce::String (kind) + " " + juce::String (index) + " geometry");
                }
               #if JUCE_LINUX
                if ((juce::String (r->px16) != "-" && p16 != r->px16) || (juce::String (r->px24) != "-" && p24 != r->px24))
                {
                    ++pixelsDiffer;
                    changed.add (juce::String (kind) + " " + juce::String (index) + " pixels");
                }
               #endif
            };
            for (int i = 1; i < iconCount; ++i)
            {
                const auto icon = (Icon) i;
                const auto& shape = icons::get (icon);
                const auto geometry = hex (zgcPathHash (zgcPathHash (0xcbf29ce484222325ull, shape.stroke), shape.fill));
                const auto drawAt = [icon] (juce::Graphics& g, juce::Rectangle<float> r) { icons::draw (g, icon, r, juce::Colours::white); };
                compare ("icon", i, geometry, hex (zgcPixelHash (16, drawAt)), hex (zgcPixelHash (24, drawAt)));
            }
            for (int i = 1; i < trackicons::iconCount; ++i)
            {
                const auto icon = (trackicons::Icon) i;
                const auto drawAt = [icon] (juce::Graphics& g, juce::Rectangle<float> r) { ui::drawTrackIcon (g, icon, r, juce::Colours::white); };
                // the number icons draw their digit in the Interface font (Settings, the language's font): no pixel
                // reference for them, the rest of the sheet is paths only
                const auto digit = icon >= trackicons::Icon::number1 && icon <= trackicons::Icon::number9;
                compare ("track", i, "-", digit ? juce::String ("-") : hex (zgcPixelHash (16, drawAt)), digit ? juce::String ("-") : hex (zgcPixelHash (24, drawAt)));
            }
            if (const auto path = juce::SystemStats::getEnvironmentVariable ("LYNX_ICON_HASHES_OUT", {}); path.isNotEmpty())
            {
                juce::File (path).replaceWithText ("// Round 190zg-c (audit K-icons 09d681): the icon sheet's reference, made by LYNX_ICON_HASHES_OUT=<this file>\n"
                                                   "// LYNX --round190zgctest <report> on Linux. kind, index, geometry (FNV-1a of the paths at 1/32 unit), pixels at\n"
                                                   "// 16 px and 24 px (FNV-1a of the software renderer's ARGB). An icon change shows in --selftest round190zgc:\n"
                                                   "// regenerate this file in the same commit when the change is meant.\n"
                                                   + out);
                log << "note icon hashes written to " << path << "\n";
            }
            check ("K-icons 09d681: every icon of the sheet has a reference (" + juce::String (compared) + " compared)", missing == 0,
                   juce::String (missing) + " without one");
           #if JUCE_LINUX
            const juce::String what = "geometry and pixels at 16 / 24 px";
           #else
            const juce::String what = "geometry";
           #endif
            check ("K-icons 09d681: the icons are the reference's (" + what + ")",
                   geometryDiffers == 0 && pixelsDiffer == 0, changed.joinIntoString (", ").substring (0, 300));
        }

        // ---- adb1b3 / 5a2caf: the accent-alpha scale; the High contrast preset lifts its faint steps, the others keep them
        {
            check ("adb1b3: the accent-alpha scale's steps rise (faint < wash < ... < strong)",
                   theme::alpha::base::faint < theme::alpha::base::wash && theme::alpha::base::wash < theme::alpha::base::tint
                       && theme::alpha::base::tint < theme::alpha::base::fill && theme::alpha::base::fill < theme::alpha::base::half
                       && theme::alpha::base::half < theme::alpha::base::line && theme::alpha::base::line < theme::alpha::base::bold
                       && theme::alpha::base::bold < theme::alpha::base::strong);
            check ("adb1b3: the default theme draws with the base steps", theme::alpha::faint == theme::alpha::base::faint && theme::alpha::wash == theme::alpha::base::wash);
            // wash = the selection fill's own alpha (0x2e / 255)
            check ("adb1b3: wash is the selection fill's alpha", std::abs (theme::alpha::wash - theme::colour::selectionFill.getFloatAlpha()) < 0.01f,
                   juce::String (theme::colour::selectionFill.getFloatAlpha(), 3));
        }

        // ---- #454 / f7931f: every built-in theme applied live: the accent roles follow, High contrast lifts the faint steps,
        // the state colours are the core's fixed ones; then the default look again
        {
            const auto before = themeui::current();
            const auto onRole = theme::LiveColour::of (theme::colour::accent);
            const auto faded = theme::LiveColour::of (theme::colour::accent.withAlpha (theme::alpha::fill));
            bool follows = true, lifts = true, keeps = true;
            juce::String detail;
            for (const auto& spec : themes::builtInThemes())
            {
                themeui::apply (spec, false);
                const auto p = themes::adjustedPalette (spec);
                if (onRole.get().getARGB() != p.accent || (faded.get().getARGB() & 0x00ffffffu) != (p.accent & 0x00ffffffu))
                {
                    follows = false;
                    detail << spec.name << " ";
                }
                const auto hc = themes::relativeLuminance (p.bg1) < themes::highContrastLuminance;
                if (hc != (theme::alpha::faint > theme::alpha::base::faint))
                    (hc ? lifts : keeps) = false;
            }
            themeui::apply (before, false);
            check ("#454 / f7931f: a button's accent (and a faded copy) follows every built-in theme applied live", follows, detail);
            check ("f7931f: High contrast lifts the faint accent alphas", lifts);
            check ("f7931f: the other themes keep the base alphas, and the default look is back after", keeps && theme::alpha::faint == theme::alpha::base::faint
                                                                                                     && theme::colour::accent.getARGB() == themes::adjustedPalette (before).accent);
            check ("c72a4f: the state colours drawn are the core's (record, meter clip, LED)",
                   theme::colour::record.getARGB() == themes::fixed::record && theme::colour::meterClip.getARGB() == themes::fixed::meterClip
                       && theme::colour::ledOn.getARGB() == themes::fixed::ledOn && theme::colour::meterMid.getARGB() == themes::fixed::meterMid);
        }

        // ---- 224258 / 2ff189: theme::px follows Text size and is the number itself at 100 %
        {
            const auto was = theme::textSize();
            theme::setTextSize (100);
            const auto at100 = theme::px (9.0f) == 9.0f && theme::px (15.0f) == 15.0f && theme::px (22.0f) == 22.0f;
            theme::setTextSize (150);
            const auto at150 = std::abs (theme::px (13.0f) - 19.5f) < 0.01f && std::abs (theme::px (9.0f) - 11.25f) < 0.01f;
            theme::setTextSize (was);
            check ("224258: a size written as a number is itself at 100 % Text size", at100);
            check ("224258: and grows with Text size (13 -> 19.5 at 150 %; a 9 px fixed-box size stops at 125 %)", at150);
        }

        // ---- #237 / f7931f: the Theme page's chosen preset frame and chosen dot ring are drawn whole
        {
            // (the default look, whatever an earlier check applied: the LYNX preset is then the first, chosen one)
            const auto lookBefore = themeui::current();
            themeui::apply (themes::builtInThemes().front(), false);
            auto page = themeui::makeThemePage();
            page->setSize (720, 900);
            std::function<juce::Component* (juce::Component&, const juce::String&)> find = [&find] (juce::Component& c, const juce::String& id) -> juce::Component* {
                if (c.getComponentID() == id)
                    return &c;
                for (auto* child : c.getChildren())
                    if (auto* hit = find (*child, id))
                        return hit;
                return nullptr;
            };
            auto* grid = find (*page, "theme.presets");
            check ("#237: the Theme page has its preset grid", grid != nullptr && grid->getWidth() > 100);
            if (grid != nullptr && grid->getWidth() > 100)
            {
                const auto im = grid->createComponentSnapshot (grid->getLocalBounds(), true, 1.0f);
                const auto accent = theme::colour::accent;
                const auto near = [&accent] (juce::Colour c) {
                    return std::abs (c.getRed() - accent.getRed()) < 24 && std::abs (c.getGreen() - accent.getGreen()) < 24 && std::abs (c.getBlue() - accent.getBlue()) < 24;
                };
                const auto thumbH = (grid->getWidth() - 4 - 24) / 3 * 104 / 184;
                int leftEdge = 0;
                for (int y = 2; y < 2 + thumbH; ++y)
                    leftEdge += near (im.getPixelAt (0, y)) ? 1 : 0;
                check ("#237: the chosen preset's frame is whole at the grid's left edge", leftEdge > thumbH / 2, juce::String (leftEdge) + " of " + juce::String (thumbH));
            }
            auto* dot = find (*page, "theme.dot.selection");
            if (auto* b = dynamic_cast<juce::Button*> (dot))
            {
                b->setToggleState (true, juce::dontSendNotification);
                const auto im = b->createComponentSnapshot (b->getLocalBounds(), true, 1.0f);
                const auto x = b->getWidth() / 2;
                const auto accentAt = [&im, x] (int y) {
                    const auto c = im.getPixelAt (x, y);
                    return c.getRed() > 150 && c.getGreen() < 120;
                };
                check ("#237: the chosen dot's ring is whole at its top (row 0 clear, the ring in rows 1-3)", ! accentAt (0) && (accentAt (1) || accentAt (2) || accentAt (3)));
            }
            else
                check ("#237: the Theme page has its Selection dot", false);
            page.reset();
            themeui::apply (lookBefore, false);
        }

        // ---- K-errors 992535: Help links
        {
            check ("992535: notice ids name existing wiki pages", ui::helpPageFor ("audio.deviceLost") == "audio-setup" && ui::helpPageFor ("plugin.notLoaded") == "plugins"
                                                                     && ui::helpPageFor ("file.saved").isEmpty() && ui::helpPageFor ({}).isEmpty(),
                   ui::helpPageTableForChecks());
            ui::Notice lost;
            lost.kind = ui::Notice::Kind::problem;
            lost.id = "audio.deviceLost";
            lost.text = tr ("Could not open the audio device {0}", { "USB Audio" });
            lost.actionText = tr ("Plugin manager...");
            lost.action = [] {};
            auto card = ui::makeNoticeCard (lost);
            auto* help = card->findChildWithID ("notice.help");
            auto* action = card->findChildWithID ("notice.action");
            check ("992535: a notice with a wiki page shows a Help link inside the card", help != nullptr && help->isVisible() && card->getLocalBounds().contains (help->getBounds()));
            check ("992535: the Help link and the notice's button do not overlap", help != nullptr && action != nullptr && ! help->getBounds().intersects (action->getBounds()));
            if (help != nullptr)
                check ("992535: the Help link's text fits it", juce::GlyphArrangement::getStringWidth (lookAndFeel.getTextButtonFont (*dynamic_cast<juce::TextButton*> (help), 24), tr ("Help")) <= help->getWidth() - 8);
            zgcSnap (*card, "992535-notice-help");
            // round 191p: nothing on a card is cut in any language, by the text-fit check itself (it never saw a card: the
            // Help link was a fraction of a pixel short in Russian and Indonesian)
            {
                const auto before = i18n::current();
                const auto logged = textFitLog();
                juce::StringArray cuts;
                for (const auto& language : i18n::languages())
                {
                    const juce::String lang (language.id);
                    i18n::apply (lang);
                    ui::Notice wait;
                    wait.id = "plugin.stateWait";
                    wait.text = tr ("Waiting for the settings of {0}...", { "LYNX Test Slow" });
                    ui::Notice device = lost;
                    device.text = tr ("Could not open the audio device {0}", { "USB Audio" });
                    device.actionText = tr ("Plugin manager...");
                    for (const auto& n : { wait, device })
                    {
                        auto one = ui::makeNoticeCard (n);
                        one->setVisible (true);
                        textFitLog().clear();
                        checkTextFit (*one, "notice " + lang);
                        cuts.addArray (textFitLog());
                    }
                }
                i18n::apply (before);
                textFitLog() = logged;
                check ("992535: a notice's texts and Help link are not cut in any language", cuts.isEmpty(), cuts.joinIntoString ("; "));
            }
            ui::Notice saved;
            saved.id = "file.saved";
            saved.text = "Saved";
            auto plain = ui::makeNoticeCard (saved);
            check ("992535: a notice without a page has no Help link", plain->findChildWithID ("notice.help") == nullptr);

            std::unique_ptr<juce::AlertWindow> box (lookAndFeel.createAlertWindow (tr ("Could not export: see the reason below, then try again"), "The disk is full.", tr ("OK"), {}, {},
                                                                                  juce::MessageBoxIconType::WarningIcon, 1, nullptr));
            auto* alert = dynamic_cast<ui::dialog::Alert*> (box.get());
            auto* link = alert != nullptr ? alert->helpLinkForChecks() : nullptr;
            const auto* ok = box->getNumButtons() > 0 ? box->getButton (0) : nullptr;
            check ("992535: an export failure box has a Help link left of its buttons", link != nullptr && ok != nullptr && link->getRight() <= ok->getX()
                                                                                            && box->getLocalBounds().contains (link->getBounds()));
            if (box != nullptr)
                zgcSnap (*box, "992535-box-help");
            std::unique_ptr<juce::AlertWindow> other (lookAndFeel.createAlertWindow ("Score logger", "Nothing to log.", tr ("OK"), {}, {}, juce::MessageBoxIconType::InfoIcon, 1, nullptr));
            auto* otherAlert = dynamic_cast<ui::dialog::Alert*> (other.get());
            check ("992535: another box has none", otherAlert != nullptr && otherAlert->helpLinkForChecks() == nullptr);
        }

        // ---- 599de9: the Interface size hint (the rule is in the unit tests): its card, its button applies
        {
            bool used = false;
            auto card = ui::makeNoticeCard (ui::interfaceSizeNotice (150, [&used] { used = true; }));
            auto* use = dynamic_cast<juce::Button*> (card->findChildWithID ("notice.action"));
            check ("599de9: the hint offers 'Use 150 %'", use != nullptr && use->getButtonText() == tr ("Use {0} %", { "150" }));
            zgcSnap (*card, "599de9-scale-hint");
            auto small = ui::makeNoticeCard (ui::interfaceSizeNotice (90, [] {}));
            zgcSnap (*small, "599de9-scale-hint-small");
           #if JUCE_LINUX || JUCE_WINDOWS
            if (use != nullptr)
                use->triggerClick();
            for (int i = 0; i < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
           #else
            // (integration 5: macOS has no such pump, and turning the CFRunLoop here did not deliver the click's message on
            // the App macOS self-test either; the button's own handler runs at once, the code a click runs)
            if (use != nullptr && use->onClick)
                use->onClick();
           #endif
            check ("599de9: its button applies the size", used);
        }

        // ---- d811da: the Export summary reflows instead of being cut (at 150 % Text size too)
        for (const auto percent : { 100, 150 })
        {
            const auto was = theme::textSize();
            theme::setTextSize (percent);
            {
                AudioEngine engine (false);
                auto panel = makeExportPanel (engine);
                panel->setSize (panel->getWidth(), panel->getHeight()); // (laid out)
                std::function<juce::Component* (juce::Component&)> find = [&find] (juce::Component& c) -> juce::Component* {
                    if (c.getComponentID() == "export.summary")
                        return &c;
                    for (auto* child : c.getChildren())
                        if (auto* hit = find (*child))
                            return hit;
                    return nullptr;
                };
                auto* label = dynamic_cast<juce::Label*> (find (*panel));
                if (label == nullptr)
                    check ("d811da: the Export dialog has its summary", false);
                else
                {
                    juce::GlyphArrangement glyphs;
                    const auto font = label->getFont();
                    const auto width = (float) (label->getWidth() - label->getBorderSize().getLeftAndRight());
                    glyphs.addJustifiedText (font, label->getText(), 0.0f, 0.0f, width, juce::Justification::left);
                    const auto need = glyphs.getBoundingBox (0, -1, true).getHeight();
                    const auto room = (float) (label->getHeight() - label->getBorderSize().getTopAndBottom());
                    check ("d811da: the Export summary fits its box at " + juce::String (percent) + " % Text size (" + juce::String (need, 1) + " of " + juce::String (room, 1) + " px)",
                           need <= room + 1.0f && label->getRight() <= panel->getWidth(), label->getText().substring (0, 120));
                    if (percent == 150)
                        zgcSnap (*panel, "d811da-export-summary-150text");
                }
            }
            theme::setTextSize (was);
        }

        // ---- ff9458: the motion tokens (the Project picker's fade is fastMs now, as the Plugin picker's)
        check ("ff9458: the motion tokens are 110 / 220 ms", ui::motion::fastMs == 110 && ui::motion::slowMs == 220);
        return result;
    }

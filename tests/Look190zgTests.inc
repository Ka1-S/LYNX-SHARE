// Round 190zg-c (0.1.35 UX part 3, the look): Text size for sizes written as numbers (audits K-a11yVision 224258 /
// K-typography 2ff189), the colour-vision checks of the theme's state colours (K-a11yVision c72a4f / 432f83) and the
// theme fixes users found that had no test (K-theme f7931f).

#include "core/ColourVision.h"
#include "core/ScaleAdvice.h"
#include "core/TextSize.h"

TEST (look190zg_text_size_reaches_literal_sizes)
{
    using namespace lynx::textsize;
    // 100 %: exactly the number written (the default look keeps its pixels)
    for (const auto px : { 7.0f, 9.0f, 10.5f, 13.0f, 15.0f, 22.0f, 64.0f })
        CHECK (scaledLiteral (px, 100) == px);
    // a body-sized literal goes the whole way, as the body role does
    CHECK (std::abs (scaledLiteral (13.0f, 150) - 19.5f) < 1e-4f);
    CHECK (std::abs (scaledLiteral (15.0f, 110) - 16.5f) < 1e-4f);
    // a small (meter scale) or a big (figure) literal sits in a fixed box: it stops at 125 %, as caption / display do
    CHECK (std::abs (scaledLiteral (9.0f, 150) - 9.0f * 1.25f) < 1e-4f);
    CHECK (std::abs (scaledLiteral (64.0f, 150) - 80.0f) < 1e-4f);
    // smaller settings shrink every literal
    CHECK (scaledLiteral (9.0f, 90) < 9.0f && scaledLiteral (22.0f, 90) < 22.0f);
    // the base sizes are ui/Theme.h's type::base (caption small body title display)
    CHECK (baseSizes[0] == 11.0f && baseSizes[2] == 13.0f && baseSizes[4] == 20.0f);
}

TEST (look190zg_ciede2000_reference_pairs)
{
    // Sharma, Wu & Dalal (2005) test data, pairs 1, 7 and 17
    using lynx::themes::deltaE2000;
    CHECK (std::abs (deltaE2000 ({ 50.0, 2.6772, -79.7751 }, { 50.0, 0.0, -82.7485 }) - 2.0425) < 1e-3);
    CHECK (std::abs (deltaE2000 ({ 50.0, 0.0, 0.0 }, { 50.0, -1.0, 2.0 }) - 2.3669) < 1e-3);
    CHECK (std::abs (deltaE2000 ({ 50.0, 2.5, 0.0 }, { 73.0, 25.0, -18.0 }) - 27.1492) < 1e-3);
    // a colour is its own simulation's twin, and grey stays grey under every simulation
    for (const auto v : lynx::themes::visions)
    {
        CHECK (lynx::themes::visionDifference (0xff808080, 0xff808080, v) < 1e-9);
    }
    // the classic confusion: red and green merge for a deuteranope far more than for normal vision
    using lynx::themes::Vision;
    CHECK (lynx::themes::visionDifference (0xffd03030, 0xff5a9a2a, Vision::deutan) < 0.5 * lynx::themes::visionDifference (0xffd03030, 0xff5a9a2a, Vision::normal));
}

TEST (look190zg_state_colours_stay_apart_under_colour_blind_vision)
{
    using namespace lynx::themes;
    int colourOnly = 0;
    for (const auto& spec : builtInThemes())
    {
        const auto palette = adjustedPalette (spec);
        int mergedWithCue = 0;
        for (const auto v : visions)
            for (const auto& pair : mergedPairs (palette, v))
            {
                // a pair told by colour alone never merges (it did in Graphite, Light and High contrast before 190zg-c)
                CHECK (pair.secondCue != nullptr);
                if (pair.secondCue == nullptr)
                    std::printf ("  merged colour-only pair: %s, %s, %s\n", spec.name.c_str(), visionName (v), pair.name);
                ++mergedWithCue;
            }
        // what may merge has a second cue: armed / selected (record red stays red, owner decision C4; the record button's
        // circle tells them apart) and the meter's safe / hot zones under protanopia (their height in the meter)
        CHECK (mergedWithCue <= 5);
        if (spec.name == "LYNX")
            for (const auto& pair : statePairs (palette))
                colourOnly += pair.secondCue == nullptr ? 1 : 0;
    }
    // the colour-only state information of the Pattern layout, counted (audit 432f83): the mute LED, the four step
    // pairs and the muted note. Each is FL's own look (FL tells them by colour too) and stays >= mergedBelow apart.
    CHECK (colourOnly == 6);
    // the fix moves only the themes that needed it: LYNX's own palette keeps its note-only step
    CHECK (adjustedPalette (Spec {}).stepNote == 0xffe8a3a6u);
    CHECK (derivePalette (defaultAccent, defaultBackground).stepNote == 0xffe8a3a6u);
}

TEST (look190zg_theme_fixes_found_by_users_keep_their_test)
{
    using namespace lynx::themes;
    // issue #238 (round 190qj): tracks without a colour take a muted accent only for an accent other than LYNX's own
    {
        Spec s;
        CHECK (defaultTrackColour (s) == flTrackGrey);
        s.accent = 0xff3d8bfd;
        CHECK (defaultTrackColour (s) != flTrackGrey);
        s.tracksFromAccent = false;
        CHECK (defaultTrackColour (s) == flTrackGrey);
    }
    // the High contrast preset (190yv): the accent is no longer the record red (owner decision C4: record stays red)
    for (const auto& spec : builtInThemes())
        if (spec.name == "High contrast")
        {
            const auto p = adjustedPalette (spec);
            CHECK (visionDifference (p.accent, fixed::record, Vision::normal) >= mergedBelow);
            CHECK (relativeLuminance (p.bg1) < highContrastLuminance);
        }
    // every built-in theme: the accent family follows the theme's accent (issue #454: a live accent change reaches
    // everything drawn in it), and the selection fill is the accent at the selection alpha
    for (const auto& spec : builtInThemes())
    {
        const auto p = adjustedPalette (spec);
        CHECK ((p.selectionFill & 0x00ffffffu) == (p.accent & 0x00ffffffu));
        CHECK ((p.selectionFill >> 24) == 0x2eu);
    }
    // #189 Text size: the caption and display roles stop at 125 %, the others go to 150 %
    CHECK (lynx::textsize::forRole (150, lynx::textsize::Role::caption) == 125);
    CHECK (lynx::textsize::forRole (150, lynx::textsize::Role::body) == 150);
    CHECK (lynx::textsize::parse ("abc") == 100 && lynx::textsize::parse ("125") == 125);
}

TEST (look190zg_interface_size_hint_rule)
{
    using lynx::scaleadvice::suggested;
    CHECK (suggested (3840, 1.0, 100) == 150);  // 4K, not scaled by the system
    CHECK (suggested (5120, 1.0, 100) == 150);
    CHECK (suggested (3840, 1.5, 100) == 0);    // the system scales it already (2560 px of room)
    CHECK (suggested (3840, 2.0, 100) == 0);    // 1920 px of room
    CHECK (suggested (1920, 1.0, 100) == 0);    // the size LYNX is laid out for
    CHECK (suggested (1366, 1.0, 100) == 0);
    CHECK (suggested (1280, 1.0, 100) == 90);   // 1280 / 0.9 = 1422 px of room
    CHECK (suggested (1024, 1.0, 100) == 80);   // too small even at 80 %: the smallest step
    CHECK (suggested (1920, 1.5, 100) == 90);   // a laptop at 150 %: 1280 px of room
    CHECK (suggested (3840, 1.0, 125) == 0);    // the user has chosen a size: no hint
    CHECK (suggested (1280, 1.0, 90) == 0);
    CHECK (suggested (0, 1.0, 100) == 0);
}

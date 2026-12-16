#pragma once

// Interface animations (round 179a): one switch, Settings › General › Animations, for the motion that is only there to
// look smooth: panels fading in and out, the hover fade of the buttons, the wheel glide of the Playlist and the Piano
// Roll. FL Studio gates the same kind of motion with its General › Animations level (FLEngine `Fancy animations`,
// REA_rodada179a.md part D). Off: every one of them snaps at once and starts no timer. The playhead, the meters and the
// scopes are live views, not animations: they keep moving (their rate is Settings › General › Animation rate).
// Message thread only.

namespace lynx::ui::motion
{
inline bool& enabled()
{
    static bool on = true;
    return on;
}

// Issue #520 (round 190zp): Settings › General › "Reduce motion": Follow system (the default: Windows' "Animation effects",
// macOS's "Reduce motion", the Linux desktop portal's reduced-motion), On (no interface animation) or Off (animations
// whatever the system says). enabled() above is the result the code reads; the main window sets it from these two.
// ("reduceMotion" in ui-options.txt: 0 / 1 / 2; an older file's "uiAnimations=0" reads as On, "=1" as Follow system,
// as older versions wrote it whatever the user had chosen.)
enum class Reduce : int { followSystem = 0, on = 1, off = 2 };
inline Reduce& reduce()
{
    static Reduce mode = Reduce::followSystem;
    return mode;
}
inline bool animationsFor (Reduce mode, bool systemReduces) noexcept
{
    return mode == Reduce::on ? false : mode == Reduce::off ? true : ! systemReduces;
}

// round 190yl (K-animation C9: six different durations, target two): the interface's two motion lengths. Every fade
// that is there to look smooth takes one of them; live indicators (the clip grid's launch blink, Live's 400 ms and FL's
// 150 ms phase) keep their apps' own rates and are not motion.
constexpr int fastMs = 110; // a panel, a hover, a picker: small things that should not keep the hand waiting
constexpr int slowMs = 220; // a whole card or window going away (the start-up card's fade)

constexpr int panelFadeMs = fastMs; // a docked panel opening or closing

// round 190yl (K-animation: the panel fade is LYNX's own, FL shows a panel at once): Settings › LYNX extras ›
// "Panels fade in and out (LYNX)" ("panelFade" in ui-options.txt). On by default (visual only); the Animations switch
// above still turns every fade off
inline bool& panelFade()
{
    static bool on = true;
    return on;
}

// Issue #501 (round 190yr): Settings › LYNX extras › "The wheel's zoom and scroll glide into place" ("smoothView" in
// ui-options.txt): the Playlist's and the Piano roll's wheel scroll and Ctrl+wheel zoom ease out over a few frames instead of
// jumping, as FL Studio's animations do (on by default and in FL-exact). Off: they jump, whatever the Animations switch
// says. The glides draw only while they move (vertical blanks stop when they land): nothing runs when the view is still
inline bool& smoothView()
{
    static bool on = true;
    return on;
}
} // namespace lynx::ui::motion

#include "core/OsKeys.h"
#include "core/KeyMap.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <optional>
#include <cstdlib>
#include <cstring>

namespace lynx::oskeys
{
namespace
{
using namespace lynx::keys;

constexpr std::uint8_t bit (Desktop d) noexcept { return (std::uint8_t) (1u << (unsigned) d); }
constexpr std::uint8_t allLinux = bit (Desktop::gnome) | bit (Desktop::kde) | bit (Desktop::other);
constexpr std::uint8_t gnome = bit (Desktop::gnome), kde = bit (Desktop::kde);

// key + modifiers, written as the platform's keys
constexpr Raw k (int key, bool command = false, bool shift = false, bool alt = false, bool control = false, bool fn = false) noexcept
{
    return { key, shift, control, alt, command, fn };
}
// Windows / Linux: Ctrl is `control`
constexpr Raw w (int key, bool ctrlKey = false, bool shift = false, bool alt = false) noexcept
{
    return { key, shift, ctrlKey, alt, false, false };
}

std::vector<Reserved> macKeys()
{
    using J = Job;
    std::vector<Reserved> out {
        // the app menu and the window keys (Apple, "Mac keyboard shortcuts")
        { k ('Q', true), J::quit, TR_NOOP ("Quit"), nullptr, 0 },
        { k ('H', true), J::hide, TR_NOOP ("Hide"), nullptr, 0 },
        { k ('H', true, false, true), J::hideOthers, TR_NOOP ("Hide others"), nullptr, 0 },
        { k ('M', true), J::minimise, TR_NOOP ("Minimize"), nullptr, 0 },
        { k ('M', true, false, true), J::minimiseAll, TR_NOOP ("Minimize all"), nullptr, 0 },
        { k ('W', true), J::closeWindow, TR_NOOP ("Close the window"), nullptr, 0 },
        { k ('W', true, false, true), J::closeAllWindows, TR_NOOP ("Close all windows"), nullptr, 0 },
        { k ('`', true), J::cycleWindows, TR_NOOP ("Switch windows"), nullptr, 0 },
        { k ('`', true, true), J::cycleWindows, TR_NOOP ("Switch windows"), nullptr, 0 },
        { k ('F', true, false, false, true), J::fullScreen, TR_NOOP ("Full screen"), nullptr, 0 },
        { k ('F', false, false, false, false, true), J::fullScreen, TR_NOOP ("Full screen"), nullptr, 0 },
        { k (',', true), J::settings, TR_NOOP ("Settings"), "view.settings", 0 },
        // the system takes these before any app
        { k (tab, true), J::system, TR_NOOP ("Switch apps"), nullptr, 0 },
        { k (tab, true, true), J::system, TR_NOOP ("Switch apps"), nullptr, 0 },
        { k (space, true), J::system, TR_NOOP ("Spotlight"), nullptr, 0 },
        { k (space, true, false, true), J::system, TR_NOOP ("Spotlight"), nullptr, 0 },
        { k (space, true, false, false, true), J::system, TR_NOOP ("Emoji & symbols"), nullptr, 0 },
        { k (space, false, false, false, true), J::system, TR_NOOP ("Input source"), nullptr, 0 },
        { k (escape, true, false, true), J::system, TR_NOOP ("Force quit"), nullptr, 0 },
        { k ('Q', true, false, false, true), J::system, TR_NOOP ("Lock screen"), nullptr, 0 },
        { k ('Q', true, true), J::system, TR_NOOP ("Log out"), nullptr, 0 },
        { k ('Q', true, true, true), J::system, TR_NOOP ("Log out"), nullptr, 0 },
        { k ('3', true, true), J::system, TR_NOOP ("Screenshot"), nullptr, 0 },
        { k ('4', true, true), J::system, TR_NOOP ("Screenshot"), nullptr, 0 },
        { k ('5', true, true), J::system, TR_NOOP ("Screenshot"), nullptr, 0 },
        { k ('D', true, false, true), J::system, TR_NOOP ("Show or hide the Dock"), nullptr, 0 },
        { k (up, false, false, false, true), J::system, TR_NOOP ("Mission Control"), nullptr, 0 },
        { k (down, false, false, false, true), J::system, TR_NOOP ("Mission Control"), nullptr, 0 },
        { k (left, false, false, false, true), J::system, TR_NOOP ("Switch desktops"), nullptr, 0 },
        { k (right, false, false, false, true), J::system, TR_NOOP ("Switch desktops"), nullptr, 0 },
        // Mission Control's Show Desktop (System Settings › Keyboard › Shortcuts): FL Studio for Mac keeps F11 (Project info)
        { k (f11), J::system, TR_NOOP ("Show desktop"), nullptr, 0, true },
    };
    return out;
}

std::vector<Reserved> windowsKeys()
{
    using J = Job;
    return {
        // FL's own Alt+F4 is "Close FL Studio" (FL manual, Window navigation): LYNX's Exit, through the save question
        { w (f4, false, false, true), J::closeWindow, TR_NOOP ("Close the window"), "file.exit", 0 },
        { w (tab, false, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, 0 },
        { w (tab, false, true, true), J::system, TR_NOOP ("Switch windows"), nullptr, 0 },
        { w (tab, true, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, 0 },
        { w (escape, false, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, 0 },
        { w (space, false, false, true), J::system, TR_NOOP ("Window menu"), nullptr, 0 },
        { w (escape, true), J::system, TR_NOOP ("Start menu"), nullptr, 0 },
        { w (escape, true, true), J::system, TR_NOOP ("Task Manager"), nullptr, 0 },
        { w (del, true, false, true), J::system, TR_NOOP ("Security screen"), nullptr, 0 },
    };
}

std::vector<Reserved> linuxKeys()
{
    using J = Job;
    std::vector<Reserved> out {
        // every desktop
        { w (f4, false, false, true), J::closeWindow, TR_NOOP ("Close the window"), "file.exit", allLinux },
        { w (tab, false, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, allLinux },
        { w (tab, false, true, true), J::system, TR_NOOP ("Switch windows"), nullptr, allLinux },
        { w (del, true, false, true), J::system, TR_NOOP ("Log out"), nullptr, allLinux },
        // GNOME (mutter / gnome-shell defaults)
        { w ('`', false, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, (std::uint8_t) (gnome | kde) },
        { w ('`', false, true, true), J::system, TR_NOOP ("Switch windows"), nullptr, (std::uint8_t) (gnome | kde) },
        { w (escape, false, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, gnome },
        { w (escape, false, true, true), J::system, TR_NOOP ("Switch windows"), nullptr, gnome },
        { w (tab, true, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, gnome },
        { w (tab, true, true, true), J::system, TR_NOOP ("Switch windows"), nullptr, gnome },
        { w (escape, true, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, gnome },
        { w (escape, true, true, true), J::system, TR_NOOP ("Switch windows"), nullptr, gnome },
        { w (f2, false, false, true), J::system, TR_NOOP ("Run a command"), nullptr, (std::uint8_t) (gnome | kde) },
        // round 197d: GNOME's Activities overview (org.gnome.desktop.wm.keybindings panel-main-menu) and KDE's application
        // launcher both answer Alt+F1
        { w (f1, false, false, true), J::system, TR_NOOP ("Show the overview"), nullptr, gnome },
        { w (f1, false, false, true), J::system, TR_NOOP ("Application launcher"), nullptr, kde },
        { w (space, false, false, true), J::system, TR_NOOP ("Window menu"), nullptr, gnome },
        { w (f5, false, false, true), J::system, TR_NOOP ("Restore the window"), nullptr, gnome },
        { w (f6, false, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, gnome },
        { w (f6, false, true, true), J::system, TR_NOOP ("Switch windows"), nullptr, gnome },
        { w (f7, false, false, true), J::system, TR_NOOP ("Move the window"), nullptr, gnome },
        { w (f8, false, false, true), J::system, TR_NOOP ("Resize the window"), nullptr, gnome },
        { w (f10, false, false, true), J::system, TR_NOOP ("Maximize or restore"), nullptr, gnome },
        { w (left, true, false, true), J::system, TR_NOOP ("Switch desktops"), nullptr, gnome },
        { w (right, true, false, true), J::system, TR_NOOP ("Switch desktops"), nullptr, gnome },
        { w (up, true, false, true), J::system, TR_NOOP ("Switch desktops"), nullptr, gnome },
        { w (down, true, false, true), J::system, TR_NOOP ("Switch desktops"), nullptr, gnome },
        { w (left, true, true, true), J::system, TR_NOOP ("Switch desktops"), nullptr, gnome },
        { w (right, true, true, true), J::system, TR_NOOP ("Switch desktops"), nullptr, gnome },
        { w (up, true, true, true), J::system, TR_NOOP ("Switch desktops"), nullptr, gnome },
        { w (down, true, true, true), J::system, TR_NOOP ("Switch desktops"), nullptr, gnome },
        { w ('R', true, true, true), J::system, TR_NOOP ("Screen recording"), nullptr, gnome },
        // KDE Plasma (KWin, KRunner, docs.kde.org)
        { w (f3, false, false, true), J::system, TR_NOOP ("Window menu"), nullptr, kde },
        { w (space, false, false, true), J::system, TR_NOOP ("Run a command"), nullptr, kde },
        { w (escape, true, false, true), J::system, TR_NOOP ("Force quit"), nullptr, kde },
        { w (f1, true), J::system, TR_NOOP ("Switch desktops"), nullptr, kde },
        { w (f2, true), J::system, TR_NOOP ("Switch desktops"), nullptr, kde },
        { w (f3, true), J::system, TR_NOOP ("Switch desktops"), nullptr, kde },
        { w (f4, true), J::system, TR_NOOP ("Switch desktops"), nullptr, kde },
        { w (f7, true), J::system, TR_NOOP ("Switch windows"), nullptr, kde },
        { w (f9, true), J::system, TR_NOOP ("Switch windows"), nullptr, kde },
        { w (f10, true), J::system, TR_NOOP ("Switch windows"), nullptr, kde },
        { w (f12, true), J::system, TR_NOOP ("Show desktop"), nullptr, kde },
        { w (escape, true), J::system, TR_NOOP ("System activity"), nullptr, kde },
        { w ('L', true, false, true), J::system, TR_NOOP ("Lock screen"), nullptr, kde },
        { w ('A', true, false, true), J::system, TR_NOOP ("Switch windows"), nullptr, kde },
    };
    // the virtual terminals (the kernel / display server: every desktop)
    for (int f = f1; f <= f12; ++f)
        out.push_back ({ w (f, true, false, true), J::system, TR_NOOP ("Switch to a text console"), nullptr, allLinux });
    return out;
}

// FL Studio for Mac's own keys where Windows' collide with macOS (FL manual, "Shortcuts": "Ctrl+Q/Cmd+Opt+Q Quick
// quantize"; the Playlist's quantize follows the Piano roll's)
struct FlMacKey
{
    const char* id;
    Chord from, to;
};
const FlMacKey flMacKeys[] = {
    { "pianoRoll.quickQuantize", { 'Q', ctrl }, { 'Q', (std::uint8_t) (ctrl | alt) } },
    { "playlist.quantizeStarts", { 'Q', ctrl }, { 'Q', (std::uint8_t) (ctrl | alt) } },
};

std::atomic<std::uint16_t> platformBits { 0 };

std::uint16_t pack (Platform p) noexcept { return (std::uint16_t) (((unsigned) p.os << 8) | (unsigned) p.desktop); }
Platform unpack (std::uint16_t v) noexcept { return { (Os) (v >> 8), (Desktop) (v & 0xff) }; }

std::string upper (std::string s)
{
    for (auto& c : s)
        c = (char) std::toupper ((unsigned char) c);
    return s;
}
} // namespace

Desktop desktopOf (const std::string& xdg)
{
    const auto u = upper (xdg);
    auto has = [&] (const char* name) {
        // colon-separated names ("ubuntu:GNOME", "Budgie:GNOME")
        std::size_t at = 0;
        while (at <= u.size())
        {
            const auto end = std::min (u.find (':', at), u.size());
            if (u.compare (at, end - at, name) == 0)
                return true;
            at = end + 1;
        }
        return false;
    };
    if (has ("KDE"))
        return Desktop::kde;
    for (const auto* g : { "GNOME", "UNITY", "PANTHEON", "BUDGIE", "X-CINNAMON", "CINNAMON", "MATE", "XFCE" })
        if (has (g))
            return Desktop::gnome;
    return Desktop::other;
}

const char* platformName (Platform p)
{
    if (p.os == Os::mac)
        return "macOS";
    if (p.os == Os::windows)
        return "Windows";
    switch (p.desktop)
    {
        case Desktop::gnome: return "Linux (GNOME)";
        case Desktop::kde: return "Linux (KDE Plasma)";
        default: return "Linux";
    }
}

Platform keymapPlatform() noexcept { return unpack (platformBits.load (std::memory_order_relaxed)); }
void setKeymapPlatform (Platform p) noexcept { platformBits.store (pack (p), std::memory_order_relaxed); }

Platform hostPlatform()
{
    const auto os = modmap::hostOs();
    if (os != Os::linuxOs)
        return { os, Desktop::none };
    const auto* xdg = std::getenv ("XDG_CURRENT_DESKTOP");
    return { os, desktopOf (xdg != nullptr ? xdg : "") };
}

std::vector<Reserved> reservedKeys (Platform p)
{
    if (p.os == Os::mac)
        return macKeys();
    if (p.os == Os::windows)
        return windowsKeys();
    const auto d = p.desktop == Desktop::none ? Desktop::other : p.desktop;
    std::vector<Reserved> out;
    for (const auto& r : linuxKeys())
        if (r.desktops & bit (d))
            out.push_back (r);
    return out;
}

const Reserved* reserved (const Raw& key, Platform p)
{
    // (one table per platform, built once: the key handlers ask on every key)
    static const std::vector<Reserved> mac = reservedKeys ({ Os::mac, Desktop::none }), win = reservedKeys ({ Os::windows, Desktop::none }),
                                       linGnome = reservedKeys ({ Os::linuxOs, Desktop::gnome }), linKde = reservedKeys ({ Os::linuxOs, Desktop::kde }),
                                       linOther = reservedKeys ({ Os::linuxOs, Desktop::other });
    const auto& table = p.os == Os::mac ? mac
                        : p.os == Os::windows ? win
                        : p.desktop == Desktop::gnome ? linGnome
                        : p.desktop == Desktop::kde ? linKde
                                                    : linOther;
    auto probe = key;
    if (p.os == Os::mac && ! (probe.key >= 'A' && probe.key <= 'Z'))
        probe.fn = false; // (macOS reports Fn with the arrows and F-keys)
    for (const auto& r : table)
        if (r.key == probe)
            return &r;
    return nullptr;
}

Raw rawOf (const keys::Chord& c, Os os) noexcept
{
    Raw r;
    r.key = c.key;
    r.shift = (c.mods & shift) != 0;
    r.alt = (c.mods & alt) != 0;
    if (os == Os::mac)
        r.command = (c.mods & ctrl) != 0;
    else
        r.control = (c.mods & ctrl) != 0;
    return r;
}

const Reserved* reservedChord (const keys::Chord& c, Platform p)
{
    return c.isValid() ? reserved (rawOf (c, p.os), p) : nullptr;
}

keys::Chord chordOf (const Raw& r, Os os) noexcept
{
    if (os == Os::mac && (r.control || (r.fn && r.key >= 'A' && r.key <= 'Z')))
        return {};
    if (os != Os::mac && r.command)
        return {};
    keys::Chord c;
    c.key = r.key;
    c.mods = (std::uint8_t) ((r.shift ? shift : 0) | (r.alt ? alt : 0) | ((os == Os::mac ? r.command : r.control) ? ctrl : 0));
    return c;
}

std::string rawText (const Raw& r, Os os)
{
    keys::Chord plain { r.key, none };
    const auto keyName = toString (plain);
    if (os == Os::mac)
    {
        // Apple's order: Control, Option, Shift, Command
        std::string out;
        if (r.fn && r.key >= 'A' && r.key <= 'Z')
            out += "Fn+";
        if (r.control)
            out += "\xe2\x8c\x83"; // ⌃
        if (r.alt)
            out += "\xe2\x8c\xa5"; // ⌥
        if (r.shift)
            out += "\xe2\x87\xa7"; // ⇧
        if (r.command)
            out += "\xe2\x8c\x98"; // ⌘
        return out + keyName;
    }
    std::string out;
    if (r.control)
        out += "Ctrl+";
    if (r.shift)
        out += "Shift+";
    if (r.alt)
        out += "Alt+";
    if (r.command)
        out += os == Os::windows ? "Win+" : "Super+";
    return out + keyName;
}

std::vector<std::vector<keys::Chord>> platformDefaults (const std::vector<ActionKeys>& all, Platform p)
{
    std::vector<std::vector<Chord>> out;
    out.reserve (all.size());
    for (const auto& a : all)
        out.push_back (*a.chords);
    if (p == Platform::flReference())
        return out;

    // a chord is free for action `self` when no other action whose place meets its own (the same panel, or one of the two
    // global) holds it, in FL's defaults or as a key moved here
    const auto taken = [&] (const Chord& c, std::size_t self) {
        for (std::size_t i = 0; i < all.size(); ++i)
            if (i != self && (all[i].context == all[self].context || all[i].context == 0 || all[self].context == 0)
                && std::find (out[i].begin(), out[i].end(), c) != out[i].end())
                return true;
        return false;
    };

    for (std::size_t i = 0; i < all.size(); ++i)
    {
        std::vector<Chord> kept;
        for (const auto& c : *all[i].chords)
        {
            const auto* r = reservedChord (c, p);
            if (r == nullptr || r->flKeeps || (r->lynxAction != nullptr && std::strcmp (r->lynxAction, all[i].id) == 0))
            {
                kept.push_back (c);
                continue;
            }
            std::optional<Chord> to;
            if (p.os == Os::mac)
                for (const auto& m : flMacKeys)
                    if (std::strcmp (m.id, all[i].id) == 0 && m.from == c)
                        to = m.to;
            if (! to.has_value() && (c.mods & shift) == 0)
                to = Chord { c.key, (std::uint8_t) (c.mods | shift) };
            if (to.has_value() && reservedChord (*to, p) == nullptr && ! taken (*to, i)
                && std::find (kept.begin(), kept.end(), *to) == kept.end())
                kept.push_back (*to);
        }
        out[i] = std::move (kept);
    }
    return out;
}
} // namespace lynx::oskeys

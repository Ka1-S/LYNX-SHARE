#pragma once
// Issue #320 (round 190sr): the LYNX extra "mixer.altClickDeletes" (Settings › LYNX extras, ui-options.txt
// "slotAltClickDeletes", off by default): Alt+click on a filled insert slot (the Mixer's slot list, a linked Playlist
// track's effects list) deletes its effect, with FL's "The selected plugin is about to be deleted." confirmation
// (unless "Remember my choice" was ticked). FL Studio 2026 opens the plugin on an Alt+click as on a click (checked
// live: shots/320-fl2026-alt-click-slot.png of round 190sr), so it stays off in FL-exact. Alt+click on a slot's mix knob
// still resets the knob, and on its LED nothing changes.

namespace lynx::slotaltclick
{
inline bool& deletes() noexcept
{
    static bool on = false;
    return on;
}
} // namespace lynx::slotaltclick

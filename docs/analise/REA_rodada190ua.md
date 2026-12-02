# Round 190ua: copying a mixer effect onto another insert by dragging it (issue #370)

Issue #370 (esiowry): "in FL Studio you can drag an effect from a Mixer slot onto another insert; it duplicates the
effect, with its exact state, into the target insert's next free slot."

## FL Studio 2026 live check (2026-12-02, 07:56-08:10)

Sessions on copies of FL's demo "Ookay - Thief" (`C:\Users\kauan\lynx-test\p190ua\thief.flp`) and of round 187a's
`kb.flp` (`vst.flp`: Valhalla Supermassive, a VST2 effect, in the Master's slot 1). GUI lock, FL lock, idle gate and
safeinput before every input batch. Both closed with Alt+F4 › "Save changes?" › **No**, by their own PIDs. FL's audio
settings were not touched; the Mixer layout was set to Extra large and back to Wide. No licence box. Raw frames:
`/mnt/e/lynx-work/slotdrag370_190ua/raw/f*.png` (Thief) and `v*.png` (Supermassive).

| What | FL 2026 | Frame |
|---|---|---|
| The drag source | The slot ▸ menu's **"Save preset as..."** item (it has a small drag icon left of its text). FL's manual: "click + drag the 'Save preset as...' menu item to the destination Mixer track". The menu closes as the drag starts; a ghost of the item follows the mouse. The hint bar: **"Dragging Fruity Soft Clipper.fst"**. No highlight on the target. | f07c, f08a, f14h |
| Drop on another strip (Wide) | A **copy** in the insert's **lowest empty slot** (Insert 27 had slots 1, 3, 5, 6 free: slot 1). The target insert is selected, the copy's window opens. History: **"Insert effect plugin"**. | f08p, f08h |
| Drop on an empty slot of the Effects panel | The copy lands **in that slot** (slot 3). "Insert effect plugin". | f11p |
| Drop on a filled slot of the panel | The slot's effect is **replaced** (Vocodex → the copy). History: **"Replace effect plugin"**. | f12p, f12h |
| Drop on the source's own strip | A second copy in its first free slot (slot 5). | f14p |
| Drop on the Master | Its first free slot (slot 1); the Master selected. | f15p |
| Target full (10 slots) | Box **"Error" / "There are no available effect slots on the mixer track."** [Ok]; nothing changes, but FL adds an (empty) History row "Insert effect plugin". | f17e, f18h |
| Ctrl / Shift / Alt held while dropping | No difference: always a copy into the first free slot. | f19p, f20p, f21p |
| The slot's mix knob and LED | Source at a lower mix and switched off: the copy has **mix 100 % and its LED on** (FL's preset carries the plugin, not the slot). | f22p, f23p |
| The slot's name | Renamed "ClipX": the copy is "ClipX"; the hint "Dragging ClipX.fst". | f25c, f26p |
| A hosted plugin's state | Supermassive (VST 2.4, 64 bit) with Feedback 64.8 % on the Master: the copy on Insert 3 shows Feedback 64.8 %; its window opens. | v02c, v05p |
| Undo | Ctrl+Z removes the copy (one step, its window closes). | v06 |
| Extra large | A press on a slot's name in a strip's list opens the effect (no drag). "Save preset as..." dropped on a strip's list, on its empty part or on a filled name (the Master's "Emphasizer"): the **first free slot** (no replace on a strip). | v09p, v10p, v11p, v12p |
| The slot name dragged in the panel | Driven by injected input, a press on a slot's name opened its window and no drag happened (relative and absolute moves, slow and fast). FL's manual says a name can be dragged within the list to reorder; LYNX already does (round 170b: onto an empty slot moves, onto a filled one swaps). Not reproduced here. | f02, f04p, f05p |
| Colour | "Random color" on the source slot: the Mixer shows no slot colour; LYNX's slot menu has FL's colour items greyed (no slot colour in LYNX), so nothing to carry. | f22p |

## Follow-up: the whole mixer track (esiowry's picture, the coordinator 12-02 10:20)

FL's insert right-click menu › File › **"Save mixer track state as..."** (Shift+Ctrl+S) has the same drag icon. Checked
live 10:22-10:26 on a second copy of Thief (`thief2.flp`), raw `m*.png`:

| What | FL 2026 | Frame |
|---|---|---|
| The drag | From the File submenu's item; the menus close, the ghost is the item with its key; hint "Dragging Main Vox.fst". | m03c, m04a |
| Drop on another strip | The target takes the **whole state**: its effect chain is **replaced** (Insert 27's six effects gone, Main Vox's nine in their slot places, empty slots 2 and 9 too), its **fader level**, its **name** ("Main Vox") and **colour** (green); the target is selected. The source is unchanged. | m04z, m05z |
| History | **"Load mixer state"** | m04z |
| Undo | One Ctrl+Z restores the target (its name, colour, fader, effects). | m06z |
| Drop on the Effects panel | Loads onto the panel's track (dropped on Main Vox's own panel: one more "Load mixer state" row, nothing visible changes). | m07z |
| The File submenu | Open mixer track state..., Save mixer track state as... (Shift+Ctrl+S, drag icon), Browse states, the States list, and a ticked **Tree display** at the end. LYNX had all of them but Tree display (plus its own Copy / Paste mixer track state); LYNX now shows Tree display ticked and greyed (its States list is flat). | issue picture, m03c |

LYNX: the File submenu's "Save mixer track state as..." is the same draggable item (`slotdrag::trackPayloadFor`); a drop
on a strip (every layout), on the Effects panel (its track), on a Playlist mixer row or a Session mixer strip loads the
source's state now (every plugin's running settings, `liveEffectSlot` per slot; new instances) with
`ProjectFile::applyMixerTrackState (…, takeName = true)`: effects, level, pan, stereo separation, phase / swap, EQ, name and
colour; the routing, input and arm stay. One undo step `undonames::Action::insertState` ("load mixer state"; Live layout:
"Paste"). FL records a step for a drop onto the track itself; LYNX records none when nothing changes.

## What LYNX does (round 190ua)

- `core/SlotCopy.h` (no JUCE): `firstFreeRow` (the lowest empty row among those shown), `copyOf` (a new device: a new
  running instance, the side input dropped when it would be its own insert; FL mode: mix 100 %, LED on, no lock, no
  spare state), `put` (a row: empty → there, filled → replaced; −1 → the first free; full → nothing; onto itself →
  nothing). Automations of the target's other effects follow them (`applyRows` / `swapEffectSlots`).
- `AudioEngine::liveEffectSlot` captures the one slot's running plugin state into a copy of the mixer (shared until a
  state differs), as a save would; the song is not touched. `capturePluginStatesInto` takes an optional slot filter.
  Hosted plugins in a separate process answer through the sandbox's state call, so the same code covers every mode.
- `ui/SlotCopyDrag`: the drag follows the mouse with a 60 Hz timer only while it runs (the menu it starts from is gone
  at once, so JUCE's drag and drop can't carry it); a ghost of the dragged item; the hint "Dragging <name>"; Escape
  cancels. Targets: the Mixer strips (every layout; Extra large's list too: the first free slot), the Effects panel
  (a slot: that slot, empty or replaced; elsewhere: the first free), the Playlist's mixer rows and the Clip-launch
  Session mixer strips. `slotdrag::apply`: one undo step named as FL's ("insert effect plugin" / "replace effect
  plugin"), FL's error box on a full insert (no History step: FL's empty row is not copied), a frozen insert refused with
  the panel's notice. After a drop on a strip the insert is selected and the copy's window opens (FL).
- The slot ▸ menu's "Save preset as..." is the draggable item for every effect; a click still saves a preset (a hosted
  plugin's, round 190rz; a built-in effect's through its editor's preset bar box, new: it was greyed).
- LYNX extra **"mixer.slotDragCopy"** (on by default; Settings › LYNX extras; off with "FL-exact"): a slot's name dragged
  out of the Effects panel sideways becomes the same drag with the slot's **exact** state (mix, LED, lock, A/B). FL does
  nothing there; inside the panel the name drag still reorders.

## Not done / differences left

- FL adds an empty History row for a drop on a full insert; LYNX adds none (recommended: an undo step that changes
  nothing is a bug-like row; reversible).
- FL's ghost is its own menu item picture; LYNX's is LYNX's item picture (the same idea). FL's hint ends in ".fst" (FL
  drags a preset file); LYNX says "Dragging <name>" (no file is made).
- Slot colours: LYNX has none (FL's colour items stay greyed), so none is copied.

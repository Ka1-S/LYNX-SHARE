# Round 190tn — issue #363: the preset box of FL's native effects

Behavioural check of FL Studio 2026 (live, 2026-12-01 10:25–10:28, FL 26 on Windows 11, FL's own render-test projects
`Fruity Filter.flp` and `Fruity Compressor.flp`, real mouse input under the GUI / FL locks; FL closed without saving).
Clean-room: what FL does, described in our own words; no Image-Line code, preset file or preset value is used by LYNX.
The order of FL's list and its ◀ ▶ wrap were already read in round 167o (`REA_rodada167o.md`, `NextPrevPreset`).

## FL 2026's wrapper preset box

| What | FL 2026 |
|---|---|
| Box text with no preset loaded | **"Presets"** (grey), e.g. a native opened from a project (shot f01) |
| ▶ with no preset | loads the **first** preset of the list ("Default"); the hint bar shows "Default 1 / 4" (f02) |
| ▶ again | the next one ("Party next door", hint "2 / 4") (f03); ◀ from the first wraps to the last (167o) |
| Undo | each ◀ ▶ is one undo step, Edit menu: **"Undo next/previous preset"** (f04) |
| Click on the box | a menu: the plugin's presets (Fruity Filter: 4, flat), a separator, **Randomize**, **Hybridize**, **✓ Tree display** (f05). No tick on the loaded preset |
| Folders | with Tree display on, each sub-folder of the plugin's preset folder is a submenu (Fruity Compressor: "External ›", "Internal ›") (g02) |
| A pick from the list | loads it, one undo step **"Undo select preset"** (f10) |
| Project | a preset change marks the project modified (closing asks "Save changes to Fruity Filter.flp?") (f11); opening the list alone does not |

## FL's preset files (where LYNX reads them when FL is installed)

`<FL install>\Data\Patches\Plugin presets\Effects\<plugin>\…\*.fst` (factory) merged with
`<user data>\FL Studio\Presets\Plugin presets\Effects\<plugin>\` (the user's), in FL's order (167o).
On macOS FL's install root is the app bundle's `Contents/Resources/FL` (FL's manual, "FL Studio installation files":
"Navigate to /Contents/Resources/FL. This will place you in the root of the FL Studio installation folder"); LYNX looks for
`/Applications/FL Studio*.app/Contents/Resources/FL` with a `Data` folder (engine/FlStudio.cpp), so the same
`Data/Patches/Plugin presets/Effects/<plugin>` folders are read there. The user data folder on macOS is
`~/Documents/Image-Line/FL Studio` (same manual page).

## LYNX after round 190tn

- Every native effect has a bank of LYNX's own presets (core/EffectBanks190tn.inc, …State.inc): 55 effects, 4–29 each
  (Fruity Center 2 and Fruity Phase Inverter 3: their only control has that many states). Designed from each effect's
  own controls, named after the sound; FL's creative preset names are not reused.
- The box lists FL's presets first (FL's folders as submenus), then a "LYNX" group, then the user's own; FL's Randomize
  and Hybridize follow; ◀ ▶ run through the same list and wrap, with "<name> <n> / <N>" in the hint bar.
- With no preset loaded the box reads "Presets", as FL's.
- Undo steps are named as FL's ("next/previous preset", "select preset"); each pick marks the project modified, and the
  slot keeps the preset's name, parameters and state in the project.
- Not copied from FL: "Tree display" (LYNX always shows folders as submenus, FL's default), the hybridize of a LYNX preset
  (Hybridize applies to FL's presets).

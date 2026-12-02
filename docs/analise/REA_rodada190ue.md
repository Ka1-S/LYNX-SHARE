# REA round 190ue: FL Studio 2026's Save as window (PR #373)

PR #373 (DERALKERAL) replaced the native file panel with a LYNX window for the first save, File › Save as... and File ›
Save to new project folder... This round checked FL Studio 2026 live on 2026-12-02 (GUI and FL locks, idle gate and
safeinput before every batch, nothing saved, FL closed by its own PID; no licence box) and read the window's DFM and
strings. Frames: `/mnt/e/lynx-work/pr373_190ue/raw/` (f01–f24, crops c03–c23).

Evidence tags: [RUN] seen live, [DFM] FL's form resource (dump `edscr167/dfmall/TNewProjForm.dfm.txt`), [STR] UTF-16
strings of FLEngine_x64.dll, [REG] FL's registry values on this PC.

## Which save opens which window

| Action in FL 2026 | Window | Evidence |
|---|---|---|
| Ctrl+S on a project never saved | FL's own "Save as" window (`TNewProjForm`) | [RUN] f03 |
| File › Save as... on a project never saved | the same window | [RUN] f17 |
| Ctrl+N (Save new version) on a project never saved | the same window | [PRIOR REA 190qc] |
| Shift+Ctrl+S / File › Save as... on a saved project | the **native Windows save dialog** ("Salvar como"): the project's folder, its name, type "FL Studio song file (*.flp)" | [RUN] f21, c21 |
| File › Save to new project folder... (saved project) | the **native folder dialog** "Create a new project folder" (Select folder) | [RUN] f23, c23 |
| File › Save to new project folder... (never saved) | greyed in the File menu | [RUN] c16 |

So the PR's window is FL-exact for the first save only. For a saved project FL keeps the file dialog; in LYNX the window
there is a LYNX extra ("file.saveWindowAlways", off).

## The window (TNewProjForm, caption "Save as")

At 100 %: 485 × 404 px with the title bar, 614 with Information open [RUN].

| Part | FL 2026 | Evidence |
|---|---|---|
| Panel "Name and location" | label "Name" above the field; the name selected on open | [RUN] c03 |
| Name | `Project_1`; `Project_2` when a `Project_1` folder exists (even empty) | [RUN] c03, c13 |
| A typed name that is taken | shown as typed (`...\Project_1\`), no `_2` | [RUN] c14 |
| Location | the folder the project goes in, with a trailing `\` (`...\Projects\Project_1\`; without a project folder `...\Projects\`) | [RUN] c03, c07 |
| Auto | "Set to default project root folder" | [RUN] hint bar h-all; [DFM] |
| Folder button | "Select a project folder..." | [RUN]; [DFM] |
| Create new project folder | on; hint "Select to create a new project folder" | [RUN]; [DFM] Checked = True |
| Copy used samples to the project folder | DFM default on; **off on this PC** because FL's global Settings › Project › Data folder › "Copy used samples to the project folder" is off here (`GlobalCopyImportedProjectSamples=0`); greyed without a project folder | [DFM] Checked = True; [REG]; [RUN] c03, c07 |
| `[Move ▾] files created for this project to the folder` | Move / Copy / Don't move or copy; Move default; greyed without a project folder | [RUN] c05; [DFM] |
| Back up to FL Cloud storage | off | [RUN] (FL Cloud: not applicable to LYNX) |
| Information... (folded) | Title, Author, Web link, Genre (+ a genre list button) | [RUN] c04; [DFM] |
| Don't show this in the future | off; FL's way back is Settings › Project › Data folder › "Ask for data folder" | [RUN]; [DFM] AskProjFoldersCombo |
| Skip / Save / Cancel | Skip = "Skip to regular file browser" | [RUN]; [DFM] SkipBtn hint |
| Esc | Cancel (the window closes, nothing saved) | [RUN] f12 |
| Enter | the Name field has an OnKeyDown handler (Save); not pressed live (it would save) | [DFM] ProjNameEditKeyDown |
| Name taken on Save | "Warning: The selected project file already exists. Do you want to replace it?"; a project folder that is not empty: "Warning: The selected project folder is not empty. Do you want to use this folder as your project folder?"; "Error: The selected project folder couldn't be created." | [STR] 0xacd440–0xacd606 |
| Illegal name | "Forbidden filename" | [STR] 0xaccb94 |
| Save to new project folder | "The new project folder is not empty" (error); after it: "The project and its data have been saved to the new project folder." | [STR] 0xb1c640–0xb1c740 |

## What LYNX does now (round 190ue on top of PR #373)

- The first save of a project never saved (Ctrl+S, File › Save as..., Save new version, "Save changes?" → Yes) opens the
  window, in FL's arrangement and LYNX's look: Name (Project_N, or the project's own name: an imported or templated
  project), Location (the project folder with a trailing separator), Auto (`Documents/LYNX/Projects`), folder button,
  Create new project folder (on), Copy used samples to the project folder (on: FL's factory default; into
  `Samples/Imported`), Move / Copy / Don't move or copy (this session's takes in the global recordings folder go to
  `<project>/Audio/Recorded`; Move leaves the originals to the "unused recordings" offer, Copy keeps them), both greyed
  without a project folder; Information... (title, author, web link, genre); Don't show this in the future; Skip (the
  file dialog), Save, Cancel. Enter saves from any field, Esc cancels.
- A typed name that is taken asks FL's two questions; No keeps the window open.
- A saved project's Save as... is the file dialog (with the zipped loop package type, and the backup-folder warning), as
  before; File › Save to new project folder... is LYNX's existing chooser. The LYNX extra "Save as and Save to new project
  folder use the Save as window (LYNX)" (Settings › LYNX extras › Files, off) opens the window for both.
- "Don't show this in the future" turns the window off; Settings › General › Backup › "Ask for a name and location when
  saving a new project (FL's Save as window)" turns it back on (FL's own way back is its Project settings).
- Names are made legal as before (`<>:"/\|?*` → `_`), and Windows' device names (CON, NUL, COM1...) get a `_`.

## Differences kept (LYNX)

- FL Cloud backup: none. Genre list button: none (the genre is typed).
- The copy goes into `Samples/Imported` (LYNX's Collect folder) and the takes into `Audio/Recorded`; FL's own subfolders
  were not checked (that needs a save in FL).
- Illegal characters become `_` in the preview instead of FL's "Forbidden filename" box.
- The copy default follows FL's factory default (on); LYNX has no global "Copy used samples" setting yet (REA 168c O10).

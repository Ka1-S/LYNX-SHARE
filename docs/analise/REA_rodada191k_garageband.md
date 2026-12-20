# REA round 191k-B — the GarageBand 6–11 (Logic-7-era) song block of a `.band` package

Ledger row: **G-band:0.75:cec8a6** (23 corpus `.band` files refused as `legacyFormat`). Docs-only format study, clean-room:
no code from any other project was read or copied. Everything below comes from the corpus files themselves, from
LYNX's own GarageBand 10 reader (`src/core/BandFormat.{h,cpp}`, read only for its vocabulary), from the arrange
screenshots GarageBand stored inside each package, and from the one bounce a package carries. Date: 2026-12-19.

**Result in one paragraph.** The legacy song block uses the **same event records as GarageBand 10**: 16-byte event
words, notes as 32-byte records (status 0x9n, position `38400 + tick`, velocity `+0x0B`, key `+0x0C`, length `+0x1C`,
960 PPQ, little-endian), 80-byte arrange placements (`34560 + tick`, track `+0x14`, transpose `+0x35`). What differs is
the **container**. GarageBand 10 wraps every object in a 36-byte tagged record (`gnoS`, `qeSM`, `qSvE`, `karT` …).
The legacy block has no record headers at all. It is a heap image: fixed-layout *sequence objects* sit at varying
offsets, with uninitialised heap bytes between and inside them. An importer finds the sequence objects by their name
field and a fixed marker byte. It then reads the arrange root (the one sequence with 60-byte track rows), its
placements, and each placement's region object. A prototype doing this matches **194 of 194 MIDI placements** in the
corpus and decodes **1 057 sounding notes (plus 93 hidden ones) in 10 files**: every file that has MIDI regions. On
four files the notes and regions were checked against GarageBand's own screenshots, and on one against its own
bounce (62 of 64 bass notes). Audio regions (24) are located, but their recordings are not in the packages.

---

## 1. Sources and corpus

| Source | Used for |
|---|---|
| The 23 corpus packages (`tests/corpus/baseline-local.tsv`, rows `band REFUSED`, paths under `/mnt/e/lynx-work/band190ic/samples/…`) | Every fact below. Each package's `projectData` was parsed with Python's `plistlib`. |
| `Output/arrange_screenshot.tiff` inside each package (GarageBand's own capture of the arrange window when it saved the song) | Visual ground truth for track names and order, region positions, lengths, loops and transposition, plus three editor views. Mendelssohn shows the score editor; Alarm Ding and background show the piano roll. |
| `Output/metadata.plist` inside each package | Tempo, key, track counts (all tracks, SI tracks, RI tracks), song version. |
| `Pizarro-Bass1.band/Output/Output.aif` (38.6 s, 44.1 kHz, the package's own GarageBand bounce) | Pitch and timing check of the decoded notes against real GarageBand audio. |
| Three GarageBand 10 packages from the same corpus (CC Jingle, Ocean, Summer) | Vocabulary only: modern record walk, modern `qeSM` payload and note layout, for side-by-side comparison. |
| `src/core/BandFormat.cpp` (LYNX, read only, not edited) | The modern layout that LYNX already reads: origins 34560 / 38400, note and placement offsets, tempo and signature events. |
| `/mnt/e/lynx-work/io2035_191h/B/HANDOFF.md` §"G-band cec8a6 evidence", `/mnt/e/lynx-work/notes035_191d/HANDOFF.md` (C31, B18) | Starting point. B18's 4 M-note budget applies here too. |

No public description of the pre-GarageBand-10 song layout was needed. The local copies of the public GarageBand 10
format notes (LogicProFormatWriter, band2flp, in `/mnt/e/lynx-work/band190ic/dl`) say nothing about it, apart from
band2flp's remark that modern Trak rows are 58 bytes. That remark agrees with the 60-byte legacy track row in §3.4.

Short names used below (all `.band`): **AD** Alarm Ding, **AS** Alarm Song, **MH** MendelssohnHochzeitsmarsch,
**bg** background (bvssvni_ld31), **BG** Background (SpaceInvaders, no tracks), **MT** MainTheme, **P1–P4**
Pizarro-Bass1–4, **lo** loops, **pi** piano, **AT** Angeline The Baker. The other SpaceInvaders files are AlienDie,
AlienMove, AlienMove1, AlienMove2, AlienSpeedChanged, CannonLoseLife, CannonShoot, GameOver, OvniDie and OvniMove.

**Corrections to the 191h handoff.** The blob is 321–515 KB, not 354–409 KB. The archive `Version` is 30000, 35000,
40000, 45000 or 50000, not only 35000 (table §2). And 11 files have Software Instrument tracks, not 10: P3 mixes SI
and RI tracks, and pi has 7 empty SI tracks. Of the rest, 11 are Real-Instrument only and BG has no tracks. The
"0xF1 FF FF FF markers" are the tails of event lists (§3.5).

## 2. Container: package → keyed archive → song blob (high)

| Step | Fact | Checked on | Confidence |
|---|---|---|---|
| `projectData` | An XML NSKeyedArchiver plist. `$top` holds `DfDocument logic model`, `DfDocument arrange model`, `DfDocumentFrame` and `Version`. Files at Version ≥ 45000 also hold `DfDocumentMachine` and `DfDocumentSystem`. | 23/23 | high |
| song bytes | `$top["DfDocument logic model"]` → a dict whose `DfLogicModelLogicSong` UID points at a **plain `<data>` object**. GarageBand 10's archives use an `NS.data` dict instead, so a reader must accept both. LYNX's `readPlist` already collects every `<data>`, so `songFromProjectData` reaches these bytes today. | 23/23 | high |
| `Version` → song version | 30000 → song version u16 `0x0590` (AT); 35000 → `0x05DB` (the 13 SpaceInvaders files); 40000 → `0x05DB` (MT, P1–P3); 45000 / 50000 → `0x0672` (P4, AD, AS, MH, bg). `metadata.plist` `songVersionNumber` reads 4 / 5 / 6 / 7 / 8 for these. GarageBand 10 writes `0x06AF`. Which GarageBand release wrote which value is a likely mapping, not a checked one. | 23/23 | high (values), low (release mapping) |
| blob | 321 466–514 490 bytes. Byte entropy is 1.68 bits/byte on AD (REA `inspect_byte_entropy`), with no high-entropy run: nothing is compressed. About 84 % of the bytes are zero. | AD (entropy), 23/23 (size) | high |
| heap residue | The blob holds leftover heap and stack bytes: `autoreleas`, `stringWith`, `NSBitmapImage`, pieces of unrelated XML plists, 32-bit stack addresses such as `0xBFFFE214`, and stale copies of objects (TRASH, Undo, clipboard). Any byte not listed in §3 must be treated as undefined. | 23/23 | high |

## 3. Song block layout

### 3.1 Header (the first 0x92 bytes that matter)

| Offset | Size | Value / meaning | Method | Checked on | Conf. |
|---|---|---|---|---|---|
| 0x00 | 4 | magic `23 47 C0 AB` (as in GarageBand 10) | hexdump | 23/23 | high |
| 0x04 | u16 | song version (§2 table) | hexdump + archive Version | 23/23 | high |
| 0x06 | u16 | `0x10` (`0x15` on AT) | hexdump | 23/23 | low (meaning) |
| 0x08 | u16 | 8 (7 on AT) | hexdump | 23/23 | low (meaning) |
| 0x0A | u16 | `0x24` | hexdump | 23/23 | low (meaning) |
| 0x0C | u32 | `0xC64` on 9 files, other values on the rest (probably residue) | hexdump | 23/23 | low |
| 0x10 | u32 | **always 4**. GarageBand 10 stores `size − 24` here, so this is the legacy discriminator LYNX already uses. | hexdump | 23/23 | high |
| 0x8A | u32 | **song tempo × 10000**, equal to `metadata.plist` `songTempo` | compare with metadata | 23/23 (102 / 110 / 120 BPM) | high |
| 0x8E | u32 | a second tempo × 10000 (120 on AD, 100 on AT; otherwise equal to 0x8A), perhaps the template's original tempo | compare | 23/23 | low |

GarageBand 10's `gnoS` record payload begins with the same magic, version and fields (`23 47 C0 AB AF 06 10 00 0F 00
…`). The legacy blob is that song structure **without any record framing**: there is no record walk to follow.
Confidence medium, based on comparison with CC Jingle.

### 3.2 Sequence objects (the unit an importer reads)

Every sequence (tempo map, signature, arrange root, MIDI region, automation folder, the TRASH and Undo buffers) is a
fixed-layout object. There is no length prefix and no tag. The reliable anchor is its **name field N**:

| Offset from N | Size | Meaning | Method | Checked on | Conf. |
|---|---|---|---|---|---|
| N+0x00 | char[32] | name. First byte `0x20` (a space); the visible name starts at N+1 and ends at the NUL. Bytes after the NUL are residue. | screenshots: AD "Grand Piano", AS "Solo Star"/"Grand Piano", P1 "Walking Upright Bass 02", MT "Trumpet Section", bg "Classical Acoustic" … | 23/23, 194 regions | high |
| N−0x18…N−0x01 | 24 | residue plus a short fixed part (`… 3C 00 00 00 00 00`) | hexdump | 23/23 | low |
| N+0x28 | u32 | **the sequence's own length in ticks**. A region's visible length when it is not looped. 7 680 000 is the default of unused / global sequences. | MH 30720 = 8 bars, score ends at bar 9; AD 3840 = 1 bar; AS 3840 for each 1-bar loop | AD, AS, MH, MT, P1, bg | high |
| N+0x8E | 1 | usually `0x06`, but `0x00` on several SpaceInvaders files (rejected as an anchor) | scan | 23/23 | — |
| N+0x8F | 1 | **`0x8A`**: object marker used as the anchor (the same `06 8A` pair sits at name+0x8E in GarageBand 10's `qeSM`) | scan + modern comparison | 23/23 | high |
| N+0x98 | u32 | often equals the placement's child handle (AD, AS, MH), but duplicates and zeros are common (P1: 80 objects share `0x0C`). Not an id. | comparison | 23/23 | rejected as id |
| N+0xB8 | u32 | **channel (environment object) id** of the track the region sits on; equals the track row and placement channel | match | 194/194 MIDI placements | high |
| N+0xC0 | s16 | **−(track row number)** for regions (−1 … −n); automation folders use −20 and below | match | 194/194 | high |
| N+0xC4 | u32 | **kind**: 4 = MIDI sequence (region, arrange root, global); 8 = automation folder | comparison | 23/23 | medium-high |
| N+0xCC | u32 | **region start in ticks** (a copy of the placement's start) | match | 194/194 | high |
| N+0xEE…N+0x101 | 20 | unknown. Mostly residue: the same 20 bytes repeat across unrelated objects of one file. | hexdump | — | low |
| N+0x102 | — | **content** (§3.3) | | 23/23 | high |

The first four sequence objects of every file are the global ones, always in this order:

1. `*recording` (empty);
2. the **tempo map**: 32-byte `0x60` events, u32 position at +4 = `38400 + tick`, **BPM × 10000 at +0x10**. The first
   event equals the metadata tempo, 23/23. The corpus has no tempo changes, so later events are untested;
3. the **key**: one 48-byte `0x70` event. Byte +0x15 = 12 + root pitch class and +0x16 = 60 + root: C → `0C 3C`, D →
   `0E 3E` (AT, metadata key D). Only C and D major occur in the corpus. Confidence medium for the root; the mode is
   unknown;
4. the **signature**: a 32-byte `0x32` event plus 48-byte `0x30` events, with the **denominator exponent at +0x0B and
   the numerator at +0x0C** (GarageBand 10's layout). It reads 4/4 on 23/23 and every file is 4/4, so offsets are
   verified only for 4/4. Confidence medium.

### 3.3 Content after N+0x102

The bytes at N+0x102 are one of the following:

* **Arrange root**: *n* × 60-byte **track rows** (§3.4), then the root's event list (the placements, §3.6). Exactly
  one object per file has rows: 23/23. Its name field holds residue, usually "Undo"; do not show it.
* **Region**: an optional **0x5E-byte block** (u16 `0x5E`, then `01 02`, then MIDI-instrument-like bytes such as
  `7F 00 7F 07 00 3C 00 32 …`), then the event list. The block appears on AS, MH, P1/P2 piano regions and some
  automation folders, and is absent on AD, MT and the Apple-loop regions. Its meaning is unknown; skip it. It can be
  recognised because 0x5E is never a status byte.
* **Other objects**: an event list directly.

After an event list's tail come zero or more small trailer records (their header carries `62 00 00 00 <u16> 00 00
1x 00 00 01`). Some trailers hold XML plists (Apple Loop metadata) or track names (§3.7). Their framing is not
decoded.

### 3.4 Track row (60 bytes)

| Offset | Size | Meaning | Method | Checked on | Conf. |
|---|---|---|---|---|---|
| +0x00 | u16 | 1 | hexdump | 23/23 | high (as marker) |
| +0x02 | u16 | flags: `0x01` selected; `0x10` the track has regions; `0x80` automation lane open; **`0x100` muted** | screenshots: AS, pi, P1, P3, bg (green selected header, blue mute button, empty tracks, bg's open "Track Volume" lane) | 5 files, 25 rows | medium-high (`0x01`, `0x10`, `0x100`), medium (`0x80`) |
| +0x04 | u32 | non-zero for user tracks, 0 for the last two rows (global rows on channels `0x8C` / `0x84`) | count vs metadata | 23/23: user rows = `numberOfArrangeTracks` | high |
| +0x08 | u32 | channel id (equals placement +0x10 and region N+0xB8) | match | 23/23 | high |
| +0x20 | 16 | a UUID | hexdump | 23/23 | medium |
| +0x3B | 1 | `0x07` (end marker) | hexdump | 23/23 | high (as marker) |

The **track number** used by placements and regions is the 1-based row index. The row order is the arrange order
from top to bottom (AS, MT, P1, P3, bg, pi screenshots).

### 3.5 Event lists (same records as GarageBand 10)

* A list is a run of **16-byte words starting at any even offset**: 0x…0, 0x…2 and 0x…4 all occur, so a scan aligned
  to 16 bytes misses lists.
* The **head word** of an event has byte +7 = the top byte of its u32 position at +4, always ≤ `0x3F`.
* **Continuation words** have **bit 7 set in byte +7** and belong to the event before them. This rule holds for all
  1 150 notes and 194 placements. It also covers GarageBand 10's `0x89`, `0x88`, `0x8A` and `0xA3`–`0xA7` words.
* The **tail** is a word with u32 `0x3FFFFFFF` at +4, normally `F1 00 FF FF FF FF FF 3F` + 8 × `00`. These are the
  "F1 FF FF FF markers" of round 191h.
* Event kinds seen in live regions: notes `0x90` (all on channel 0 in the corpus) and controllers `0xB0` (16 bytes, 2
  events in P2). Kinds in the global sequences: `0x60` tempo, `0x70` key, `0x30` / `0x32` signature. Kinds in the
  root: `0x20` / `0x24` placements.

### 3.6 Placement (80 bytes, in the root's event list)

| Offset | Size | Meaning | Method | Checked on | Conf. |
|---|---|---|---|---|---|
| +0x00 | 1 | `0x20` MIDI region, `0x24` audio region | GarageBand 10 vocabulary + screenshots | 23/23 | high |
| +0x04 | u32 | start = **34560 + tick** | screenshots: AS bars 1/3/5/9, MT bars 1/9/10/14, P1 1-beat grid, bg 2400 = bar 1 + 2½ beats | 6 files | high |
| +0x08 | u32 | increments by 4 per placement (placement index × 4?) | P1 | 4 files | low |
| +0x0C | u32 | flags. **Bit `0x1000` = looped** (set exactly when +0x1C is finite: 194/194). Other bits unknown (`0x80000000`, `0x4000`, `0x10`, `0x200`). | correlation + screenshots (AS tracks 1–3, P1 drums, MT bass/drums show loop segments) | 23/23 | high (loop bit) |
| +0x10 | u32 | channel id of the track (equals row +0x08) | match | 194/194 | high |
| +0x14 | u16 | **track row number** (1-based) | screenshots | 194/194 | high |
| +0x17 | 1 | `0x89` (continuation marker) | | 23/23 | high |
| +0x1C | u32 | **loop extent in ticks** from the start when looped (always a whole multiple of the region length, 11/11), else `0x3FFFFFFF` | AS: 46080 / 38400 / 30720 all end at bar 13; P1 drums 61440 = 4 × 15360 | 11 looped placements | high |
| +0x20 | u32 | **child handle** of the region's sequence (multiples of 4; `0xFFFFFFFF` on audio placements) | | 194/194 | high (value), see §4 for why it is not used |
| +0x28 / +0x2C | u32 | audio: region / file references (as in GarageBand 10) | hexdump | 24 audio placements | low |
| +0x35 | s8 | **transpose in semitones** | screenshots: AS track 3 "−12", P1 "+5 / +7 / +5" badges; bounce check (§5) | AS, P1, P2, P3 | high |
| +0x37 | 1 | `0x8A` | | 23/23 | high (marker) |

### 3.7 Track names (partly solved)

GarageBand shows the instrument patch name as the track name. Two sources were found:

* For tracks 2…n (and track 1 of lo), the name is a C string **0x62 bytes after the event-list tail of the track's
  automation-folder object** (kind 8, same channel id). Script: `tracknames.py`. It matches the screenshots exactly on
  pi (6 names, including "Classic Organ"), bg, P1–P4, MT and lo.
* Track 1's name, and every name on AS, sits after other objects at offsets that vary (+0x83A after a "MIDI Region"
  object, +0x62 after an automation object of another channel …). No rule was found.
* Channel-strip setting records (magic `34 12`, `"<patch>.cst"`) list the patches in track order for SI tracks (AS:
  Solo Star, Martian Lounge, Rotuma Bells, Sequence Element 3; pi: 7 names). Tracks made from Apple Loops have no
  `.cst` record.

Confidence: medium for the kind-8 rule, low for track 1 and for the `.cst` order.

## 4. Note record and the region ↔ placement link

### 4.1 Note (32 bytes + optional 16-byte words)

| Offset | Size | Meaning | Values seen (1 150 notes, 10 files) | Method | Conf. |
|---|---|---|---|---|---|
| +0x00 | 1 | status `0x90` + channel | `0x90` only | census | high |
| +0x01–0x03 | 3 | 0 | 0 only (GarageBand 10 puts `0x40` at +1 for extended notes) | census | high |
| +0x04 | u32 LE | position = **38400 + tick**, tick relative to the region start, **960 PPQ** | MH: half note 1920, dotted eighth 720, sixteenth 240; bg eighths 480 | screenshots (score, piano roll) | high |
| +0x08–0x0A | 3 | 0 | 0 only | census | high |
| +0x0B | 1 | **velocity** 1–127 | MH all 80; P1 loops 49–124; AD 63 | census + GarageBand 10 vocabulary | medium-high (no visual check of velocity) |
| +0x0C | 1 | **key** (MIDI note; GarageBand's "C3" = 60, "C4" = 72, "C5" = 84) | AD 84 on the C5 row; bg C = 72 on the C4 row; MH score pitches; P1 bass pitches in the bounce | screenshots + bounce | high |
| +0x0D–0x0F | 3 | 0 | 0 only | census | high |
| +0x10 | 1 | second word byte 0: release velocity or `0x80` (none?) | 60 values, `0x80` ×436 | census | low |
| +0x14 | s16 | unknown (−33 on 17 notes, 0 on the rest; GarageBand 10 has small signed values here) | | census | low |
| +0x17 | 1 | continuation marker `0x80` / `0x88` / `0x89`. `0x88` ⇔ a third word follows (80/80). | | census | high (as marker) |
| +0x1C | u32 LE | **length in ticks** | MH quarter 960 / half 1920; AD 3840 (1 bar) | screenshots | high |
| +0x20 | 16 | optional third word, byte +7 `0x81`, bytes +2…+3 `0x0020` (80 notes on MH and AS; probably score/notation data) | | census | low (meaning); skip it |

Byte order is little-endian throughout: u32 positions such as `00 96 00 00` = 38400. No big-endian or 480 / 3840 PPQ
variant appears anywhere. The note is the GarageBand 10 note; `readEvents` in BandFormat.cpp reads it unchanged,
except that it detects extension words by +1 = `0x40`, which is never set here (use the bit-7 rule of §3.5).

**Hidden notes.** Apple Loop regions and trimmed regions hold notes at `tick ≥ region length`; 93 in total, for
example the walking-bass loop's note at tick 7680 in a 7680-tick region. They do not sound, the same rule as
GarageBand 10's `hiddenNotes`. The bounce check skips them and still matches.

### 4.2 Linking a placement to its region object

The child handle at placement +0x20 is a slot number in a table that the block does not appear to store. It is
**not** the file order of sequence objects (MT: handles 12/20/28/36/104 → objects 10/12/14/16/17), and it is **not**
N+0x98. The link that works on every file is a content match:

> a region object with **kind (N+0xC4) = 4**, a **clean tail**, **start (N+0xCC) = placement start**,
> **channel (N+0xB8) = placement channel** and **−s16 (N+0xC0) = placement track**; first unused one in file order.

This rule matched **194/194 MIDI placements on 23/23 files**. No placement matches two candidates, and no region
object with notes is left unused, except one stale "MIDI Region" in bg. Without the track test, MH's placement also
matched an empty default "MIDI Region" (track 0, length 7 680 000), and automation folders took MT and P1 placements
(notes fell from 210 to 144). Without the kind test the same collisions occur.

## 5. Evidence that the notes decode correctly

| File | Check | Result |
|---|---|---|
| MH | Score editor in its screenshot, bars 6–8 (pitch names here in standard MIDI naming, 72 = C5) | Decoded F5 D5 / **C5 half, E5 quarter, D5 dotted eighth, E5 sixteenth / D5 half, C5 quarter, rest** = the score note for note. 31 notes in an 8-bar region, region end at bar 9. |
| AD | Piano roll in its screenshot | One note, key 84 (row "C5"), tick 0, length 3840 = 1 bar ≈ 2.35 s at 102 BPM, as drawn. |
| bg | Piano roll ("Classical Acoustic") | Region starts at 2400; G Bb B C(960) C Bb G G Bb B C(960) … in eighths. The drawn rows and widths agree (C on the "C4" row = 72). |
| AS | Arrange screenshot | 4 tracks with regions at bars 1/3/5/9; tracks 1–3 are 1-bar loops repeated to bar 13; "−12" badge on track 3; track 4 not looped. All as decoded. |
| P1 | Arrange screenshot | 80 placements: 1-beat "G" regions on track 1, 2-bar bass loops with +5/+7/+5 badges at bars 5/9/11, drums looped 4 × 4 bars, track 1 muted (flag `0x100`, blue mute button). |
| MT | Arrange screenshot | Bass at bar 1 (8-bar region, looped), piano at bar 9, drums at bar 1 (4-bar loop, looped), trumpet at bars 10 and 14. Rows 1–4 in the shown order. |
| P1 | The package's own bounce (`Output/Output.aif`) | For each decoded bass note ≥ 480 ticks (key + placement transpose), the strongest spectral peak just after its onset is at the fundamental or its octave: **62/64**. Control on the 32 transposed notes: 30/32 with the transpose applied, **6/32** without it. Timing (onsets at `tick / 960 × 0.5 s`) and the transpose field are confirmed. Script: `bouncecheck.py`, `bouncecontrol.py`. |
| all 23 | `metadata.plist` | Tempo 23/23; user track rows = `numberOfArrangeTracks` 23/23; files with MIDI placements = files with `numberOfSITracks` > 0 and regions (10/10; pi has SI tracks but no regions, as its screenshot shows); key root C/D 23/23. |

Per file (the prototype's output, saved as `out/legacy-import.{txt,json}`):

| File | tracks | MIDI regions | audio regions | looped | transposed | sounding notes | hidden |
|---|---|---|---|---|---|---|---|
| AD | 1 | 1 | 0 | 0 | 0 | 1 | 0 |
| AS | 4 | 4 | 0 | 3 | 1 | 89 | 0 |
| MH | 1 | 1 | 0 | 0 | 0 | 31 | 0 |
| bg | 4 | 17 | 0 | 0 | 0 | 119 | 0 |
| MT | 4 | 5 | 0 | 3 | 0 | 167 | 40 |
| P1 | 3 | 80 | 0 | 1 | 75 | 203 | 7 |
| P2 | 3 | 74 | 0 | 1 | 67 | 219 | 14 |
| P3 | 5 | 9 | 11 | 1 | 4 | 135 | 32 |
| P4 | 2 | 2 | 0 | 2 | 0 | 75 | 0 |
| lo | 1 | 1 | 0 | 0 | 0 | 18 | 0 |
| pi | 7 | 0 | 0 | 0 | 0 | 0 | 0 |
| AT, OvniMove (2 tracks), AlienDie, AlienMove, AlienMove1, AlienMove2 (2 regions), AlienSpeedChanged, CannonLoseLife, CannonShoot, GameOver, OvniDie | 1–2 | 0 | 1–2 each (13 total) | — | — | 0 | 0 |
| BG | 0 | 0 | 0 | — | — | 0 | 0 |

Audio regions reference files that are **not in the packages**: an Apple Loop `Booming Reverse 01.caf` in AlienDie,
the recording `No Effects#09.aif` in AT. They can only become empty or "missing media" regions.

## 6. Method log: what was tried, what was rejected

1. **The modern record walk** (36-byte headers, size at +0x1C) from offset 24: fails at once. Rejected; §3.1 explains
   why.
2. **Island map** (`islands.py`): non-zero runs, fixed strides (0x25A, 0x284), heap strings. This showed that the
   block is a heap image and that the four global sequences come first.
3. **Region name → hexdump** on the smallest musical file (AD, one note in the screenshot), with the tempo found as
   102 × 10000 at 0x8A. The note record `90 00 00 00 00 96 00 00 00 00 00 3F 54 …` turned out to be GarageBand 10's
   note: origin 38400, key 84 = "C5". It sits at a 4-mod-16 offset, which explains why earlier 16-aligned or
   record-start pattern scans found nothing.
4. **Tail-anchored list scan** (`evscan.py`): find u32 `0x3FFFFFFF`, walk back over plausible words. Found the MH
   melody (31 notes), which was then compared with the score screenshot. Rejected as an importer method: it also
   "decodes" TRASH / Undo residue (one TRASH object yields 15 593 junk words).
5. **Placement scan** (`placements.py`, GarageBand 10 vocabulary `0x20`/`0x24`, `0x89` @+0x17, `0x8A` @+0x37): found
   the arrange placements of AS that match its screenshot. It also found automation-folder placements (track ≥ 4,
   infinite length) in a second list; those are not regions.
6. **Sequence-object anchor**: `06 8A` at name+0x8E was rejected (AlienMove has `00 8A`); `0x8A` at N+0x8F was kept.
7. **Object id at N+0x98**: rejected (duplicates and zeros). **Child handle = file order of objects**: rejected (MT).
   **File order = placement order**: holds on P1, rejected on MT.
8. **Match by (start, channel) only**: rejected (automation folders and default sequences collide). Adding kind
   (N+0xC4) and track (N+0xC0) gives the rule of §4.2.
9. **Track count = rows with flags ≠ 0**: rejected (pi, bg, P3, BG). **Rows with +0x04 ≠ 0** = metadata 23/23: kept.
10. **Sibling byte diff** (P1 vs P2 vs P3 vs P4, as suggested): not decisive. The siblings use different Apple Loops
    and differ in size by 10–120 KB, so every later object shifts. The decisive evidence was screenshot-anchored
    decoding and, for P1, the bounce.
11. **Endianness / PPQ alternatives** (big-endian, 480 and 3840 PPQ): never needed. Little-endian with 960 PPQ
    reproduced every screenshot, and the alternatives give note values off by factors of 2 or 4 against the score.

## 7. What an importer needs

### 7.1 Steps (all facts above are enough for MIDI)

1. Get the song bytes from `projectData` (plain `<data>` or `NS.data`). Accept the block when the magic matches and
   **u32 @0x10 = 4**. Keep refusing anything else that has the magic but not the modern header.
2. Read the tempo from 0x8A (or from the first `0x60` event of the second global sequence) and the signature from the
   fourth global sequence. Take title, key and the tempo cross-check from `Output/metadata.plist` (already in
   `applyMetadata`).
3. Find the sequence objects. For each `0x8A` byte at offset k, set N = k − 0x8F and keep it when `d[N] = 0x20`, N+1
   is printable and the object is in bounds. Parse its content at N+0x102 (rows → optional 0x5E block → event list
   with the bit-7 continuation rule → tail). Bound every loop: B18's 4 M-note budget, plus a cap on objects and words.
4. The **root** is the single object with 60-byte track rows. If zero or several such objects exist, refuse with the
   legacy message. Tracks are the rows with +0x04 ≠ 0, in order; mute = flags `0x100`.
5. For each `0x20` placement of the root: find the region object (§4.2 rule). The region starts at `+4 − 34560`. Its
   length is N+0x28; when the loop bit (`+0x0C & 0x1000`) is set, repeat it up to `+0x1C` ticks. Apply transpose
   `+0x35`. Its name is N+1. Its notes are the `0x9n` events with `0 ≤ tick < length`; count the rest as hidden.
   Count `0xBn`/`0xDn`/`0xEn` events as controller events, the way GarageBand 10 import does.
6. For each `0x24` placement: create an audio region placeholder on its track and add a report line "GarageBand 6–11
   recording / Apple Loop audio not in the package".
7. Track names: use the kind-8 rule of §3.7 when it yields a name for the track's channel; otherwise the `.cst` patch
   name; otherwise the first region's name; otherwise "Track n".

Most of this reuses BandFormat.cpp's `readEvents` and placement reading. The new code is the object scan and the
link rule; the record walk is not used.

### 7.2 Still unknown or weak

* **Track 1 names** and the general name rule (§3.7); the instrument / patch per track (the `.cst` order is weak).
  Fader, pan, sends and channel-strip settings are not located; the environment objects (0x25A-byte stride area)
  are not decoded.
* **Velocity** is only checked by consistency with GarageBand 10 and by plausible values, not against a picture.
  **Note-off velocity** (+0x10) and **+0x14** are unknown.
* **Tempo changes, signature changes, key mode, markers**: absent from the corpus, so their offsets are borrowed from
  GarageBand 10 without a check.
* The **0x5E block**, the **third note word**, placement +0x08 and most +0x0C bits, the header fields 0x06–0x0C,
  and the 20 bytes at N+0xEE.
* **Robustness**: the object scan is heuristic over a heap image with residue. All 23 files work, but a song whose
  stale copies (Undo, clipboard) happen to match a placement's start, channel, track and kind would be linked wrong.
  The fix would be the handle table behind placement +0x20, which was not found.
* Audio regions: trim, length and fades, and resolving files when the user has them next to the package.
* Region names that do not start with the 0x20 byte (renamed regions?) are untested. All 194 started with it.

### 7.3 Render reference (owner-only, Mac)

Only P1 carries a bounce. For a level and timing reference the owner would need, from GarageBand 6–11 or GarageBand
10 opening the file (note which one was used):

* full-mix bounces at the song's tempo, **plus one bounce per track solo**, of **MH, AS, bg, MT, lo, P2, P3, P4**:
  pitch and timing per track, as `bouncecheck.py` does for P1;
* if possible, **File → Export as MIDI** from GarageBand 10 after opening each file, as an exact note-list reference
  (velocity included);
* one **made-to-measure legacy project**: 3/4 with a tempo change and a minor key; track 1 renamed; a region renamed;
  notes at velocities 1/64/127; a CC and a pitch bend; one muted and one solo track; fader and pan moved; a looped
  and a trimmed region. That file would settle most of §7.2.

## 8. Helper scripts and outputs

Scratch: `/home/kauan/lynx-scratch191k/b/band/` (17 MB). Scripts in `scripts/`, all `python3 -I`, read-only on the
corpus:

| Script | Purpose |
|---|---|
| `extract.py` | `projectData` → `blobs/<name>.song` + `blobs/<name>.meta.json` |
| `islands.py` | non-zero island map of a blob |
| `modernwalk.py` | GarageBand 10 record walk (vocabulary reference) |
| `evscan.py` | tail-anchored event-list scan (exploration, rejected as a method) |
| `placements.py` | 80-byte placement scan |
| `seqobjs.py` | first sequence-object lister (name, length) |
| `legacyseq.py` | **sequence-object parser** (anchor, fields, rows, 0x5E block, event walk) |
| `legacyimport.py` | **prototype import**: root, placements, region link (§4.2), notes |
| `verify.py` | tempo, track count, SI/RI cross-check against `metadata.plist` |
| `globals.py` | header fields, tempo, signature and key events |
| `notebytes.py` | byte census of all live note records |
| `textrecs.py`, `tracknames.py` | trailer records; track-name rule |
| `bouncecheck.py`, `bouncecontrol.py` | P1 bounce pitch check and its transpose control |

Outputs: `out/verify.txt`, `out/legacy-import.txt` (every placement → region → note count),
`out/legacy-import.json` (all decoded regions and notes: usable as expected values for unit tests), `shots/*.png`
(the 23 arrange screenshots converted from TIFF), `render/bass1.f32` (P1 bounce, mono 11 025 Hz).

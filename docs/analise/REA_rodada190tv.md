# REA round 190tv: FL Studio 2026's tempo display and target mixer track box under drag and wheel (issue #364)

Queue 0.1.33 item 99 (issue #364, "Make Tempo scrolling like fl studio ... also the channel rack target mixer track").
Clean-room: behaviour only, measured live, no code or data copied. Two FL 2026 sessions on 12-02 (02:22-02:36 and
02:39-02:41; GUI lock + FL lock, idle gate and safeinput before every input batch, input wall only per batch, wall log
unchanged; FL closed with "Save changes?" -> No by its own PID; FL's audio settings untouched; no licence box). Template
"Default (Basic with limiter)": 130 BPM, mixer Master + inserts 1-16. Input: one absolute jump after the press (or
relative jumps), the value read from a screenshot after each gesture. Tag: **[LIVE]**. Raw material and the full tables:
`/mnt/e/lynx-work/tempo364_190tv/MEASUREMENTS.md`, `raw/` (frames) and `raw/c_*.png` (crops).

## 1. Tempo display, left drag [LIVE]
- The digit under the press picks the unit: the whole number (any of its digits, and the '.') moves 1 BPM, the tenths
  0.1, the hundredths 0.01, the thousandths (and the space to their right) 0.001. Boundaries at 100 % scale, "132.500":
  whole <= x 504 ('.' ink at 504), tenths 505-509, hundredths 510-515, thousandths from 516 (b501-b528).
- One unit every 4 px, counted from the press and cut toward zero: 1-3 px nothing, 4-6 px one, 8 and 10 two, 15 three,
  20 five, 40 ten, 80 twenty, 200 fifty; up the same (18 px +4). Four jumps of 3 px = +3: the distance from the press
  counts, not each move. Linear up to 480 px (no acceleration).
- **Ctrl:** one unit every 16 px (15 nothing, 16 one, 31 one, 32 two, 47 two, 48 three, 100 six), still whole units.
  **Shift:** no effect.
- The other digits keep their value (130.530 dragged 4 px on the whole number = 129.530; 134.602 on the tenths 8 px =
  134.402): no snap.
- The pointer is hidden and wraps at the screen's edge (y=17 -> 1033); the count goes on across the wrap. Hint while
  dragging `Tempo: 128.000 BPM`; on hover `Tempo`.

## 2. Tempo wheel [LIVE] (round 190td's steps re-checked)
- One unit of the digit under the pointer a notch: whole number +1 (on every digit), Shift +2, Ctrl +1; tenths +0.1
  (Shift +0.2); hundredths +0.01 (Shift +0.02, Ctrl +0.01); thousandths +0.001 (Shift +0.002). Round 190tb's "decimals
  0.001" was measured at x=522, on the thousandths; round 190td built 0.001 for all three decimals.

## 3. Channel rack's target mixer track box [LIVE]
- Wheel: +1 a notch, Shift +2, Ctrl +1. **Alt** jumps to the next stop: up to the last insert (8 -> 16, 15 -> 16, 16
  stays), down to the Master ("---").
- The range ends at the project's last existing insert (16 here; the mixer shows 1-16 and "+"): the wheel and a drag
  stop there, no insert is added. Below "---" (the Master) nothing: wheel, Shift and Alt down stay.
- Drag: value = RoundHalfToEven(start + pixels / 8) (Ctrl: / 32), clamped; from the press, the whole distance (up 100
  then down 40 from 14 = 16; down 200 then up 24 from 16 = "---"). From 16: 4 px 16, 6-8 px 15, 13-16 px 14, 30 px 12,
  60-63 px 8, 69-70 px 7, 104-105 px 3, 111-112 px 2. From 15: 4 px 14 (14.5 -> 14), 12 px 14, 20 px 12, 36 px 10.
  Round 168s' 7.5 px a step came from one 30 px drag (3.75 -> 4 fits both).
- Hint: hover `Target mixer track`, after a change `Target mixer track: Insert 2` / `Target mixer track: Master`; right
  side `(double-click)` with the record dot and the mouse glyph.

## 4. Undo [LIVE]
- A drag is one step. Wheel notches of one control less than ~400 ms apart are ONE step (gaps of 270 / 320 / 370 ms
  merge, 420 ms and more do not); the wait restarts at every notch (six notches 350 ms apart, 2 s in all = one step).
  The same on the tempo, the box and the channel's volume and panning knobs (so FL's knobs in general).
- A notch that changes nothing (the box at "---") makes no step.
- Names: History `Knob tweak (tempo)`, `Knob tweak (target mixer track)`, `Knob tweak (..el panning)`: the History
  lower-cases the whole name and capitalises its first letter (190tb: `Knob tweak (..k - volume)` for the Edit menu's
  `knob tweak (KICK - Volume)`). Edit menu: `knob tweak (Tempo)`, `knob tweak (Target mixer track)` (190tb / 190td).

## 5. LYNX before -> now
| | LYNX 0.1.32 / rollup s37 | Now (Pattern layout / FL look) |
|---|---|---|
| tempo drag, whole number | 1 BPM / 4 px (matched) | unchanged law; the decimals kept (it rounded them to 0.01) |
| tempo drag, Ctrl | 0.1 BPM / 4 px | 1 BPM / 16 px |
| tempo drag, decimals | 0.01 BPM / px, Ctrl 0.001 / px | the pressed digit's unit / 4 px, Ctrl / 16 px |
| tempo wheel, decimals | 0.001 everywhere right of the '.' | the digit's unit (0.1 / 0.01 / 0.001), Shift x2 |
| box drag | 7.5 px a step, rounded half away from zero, Ctrl 75 px | 8 px a step, half to even, Ctrl 32 px |
| box wheel | Shift +1, Alt +1 | Shift +2, Alt the next stop (Master / last insert) |
| wheel undo | one step a notch | a spin's notches = one step (400 ms, restarting), every Pattern-layout knob |
| History rows | `Knob tweak (Tempo)` | `Knob tweak (tempo)` (FL's lower case) |

Code: `core/ValueMath.h` (`flTempoUnitAt`, `flTempoDrag`, `flTempoWheelStep (unit, shift)`, `roundHalfEven`,
`digitWheelDrag`, `flDigitWheelValue`), `ui/ValueControl.*` (`ValueSpec::digitWheel`, the drag law in `ValueDrag`, the
Pattern-layout wheel, `ui::onWheelStep`), `engine/AudioEngine.*` (`wheelStepForUndo`, the merge in `saveUndoStep`),
`ui/MainComponent.cpp` (the tempo display's digit cells, drag, wheel, hint), `ui/ChannelRackComponent.cpp` and
`ui/ChannelSettings.cpp` (the Alt stop = `mixerops::lastInsert`), `core/UndoNames.h` (History rows). The Live and
BandLab looks of the tempo and the Clip-launch / Simple layouts keep LYNX's steps and one step a notch.

## 6. Kept different (owner decision, recommended: keep)
- **Past the last insert.** FL 2026's box stops at the project's last insert; LYNX's goes on to 500 and adds the inserts
  (round 162c, issue #9: "Unable to assign a channel past insert 16"). Kept, so #9's request stays answered; Alt+wheel
  stops at the last insert as FL's does. FL-exact alternative: stop at the last insert (a user then adds inserts with the
  Mixer's "+", as in FL).
- The box's hint keeps LYNX's form (`<channel> - Target mixer track: Insert N · name` plus the gestures) where FL shows
  `Target mixer track` / `(double-click)`.

## 7. Checks
`--round190tvtest` / `--selftest "round190tv"` (`src/Round190tvCheck.inc`): the laws above, the tempo display and the
rack box through their own mouse handlers (digit cells, drags, wheel steps, Alt stops, a spin = one undo step and a
pause = a new one, no step below the Master, the History rows). Unit tests `tests/Tempo190tvTests.inc`.

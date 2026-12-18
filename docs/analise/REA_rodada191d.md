# REA round 191d: Slicex's tempo guess when a sample is loaded (NOTES-SWEEP B5)

Target: FL Studio 2026's Slicex (`Slicex_x64.dll`, sha256 401b5ece…857b), static analysis with Ghidra through REA. No
code or tables were copied; the law is written here in our own words.

## What FL does [STATIC]

When a sample is loaded on a deck (the deck handler's "sample loaded" event, round 190wr), and the sample lasts 1 to 30
seconds and has no tempo of its own, Slicex makes a "quick guess" of its tempo before it auto-slices it:

1. One bar is taken as four beats at the **project tempo** T (the host's tempo message, which Slicex keeps for both
   decks): a bar lasts 240 / T seconds.
2. The sample's length is counted in those bars (`ratio = length / bar`).
   - an empty sample: 4 beats;
   - `ratio ≥ 0.75`: the nearest whole number of bars (round to nearest), times 4 beats, at most 256 beats;
   - `ratio < 0.75`: 2 beats.
3. The tempo is `beats × 60 / length in seconds`. It is kept only when it lies in 30 … 240 BPM (the deck then counts as
   having a tempo); otherwise the deck stays without one.
4. Then, if the deck has no regions, the Medium auto-slice runs (round 190aj / 190wr).

## LYNX today

`slicex::guessBeats` (round 190ac) gives the power of two that puts the tempo in 80 < BPM ≤ 160. It matches FL's
three measured files at 120 BPM (3.000 s → 8 beats, 2.981 s → 4, 1.370 s → 2: the same counts the law above gives),
but not in general:

| length at T = 120 | FL (law above) | LYNX guessBeats |
|---|---|---|
| 6.0 s (3 bars) | 12 beats = 120 BPM | 16 beats = 160 BPM |
| 10.0 s (5 bars) | 20 beats = 120 BPM | 16 beats = 96 BPM |
| any length at T = 90 | bars of 2.667 s | unchanged (no tempo input) |

## Plan (not built in round 191d)

The guess depends on the project tempo at the moment of the load, so it must be kept with the deck (FL keeps it in the
deck's sample). A deck by reference has no place for it in Slicex's state today, and LYNX re-derives the beat count from
the file each time a project opens. So: new channels at a new ChannelDef revision use FL's law at load and save the
guessed beat count with the deck (optional field, written only when set); older channels keep `guessBeats`, so every
saved project plays as before.

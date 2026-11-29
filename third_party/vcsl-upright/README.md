# Upright piano samples (VCSL / VSCO 2 CE, CC0)

`upright.inc` holds 26 short Ogg Vorbis streams cut from the **Versilian Community Sample Library (VCSL)** instrument
"Upright Piano, Yamaha" (https://github.com/sgossner/VCSL, folder `Chordophones/Zithers/Upright Piano, Yamaha/Sustains`).
VCSL's note on that folder: "This is a cleaned, recut, and remastered version of the samples found in 'Upright No. 1' and
under the same name in VSCO 2 CE" — VSCO 2 Community Edition by Versilian Studios (https://github.com/sgossner/VSCO-2-CE,
`Keys/Upright Nr1`). Both are released under **CC0 1.0 Universal** (`LICENSE.txt`, VCSL's licence file; VSCO 2 CE carries the
same CC0 text and its page, https://versilian-studios.com/vsco-community/, says "The library is under a Creative Commons 0
(i.e. public domain) license"). No credit is required; this note gives it anyway. It is an upright piano, not a grand.

Files used: `Upright1_Sus_<note>_vl2_rr1.wav` and `_vl3_rr1.wav` for the notes C0, G0 … C6 (VCSL's C3 is middle C, MIDI 60):
13 notes, two velocity layers. Processing (`tools/make_vcsl_piano.py`): mixed to mono, the silence before the attack
removed, cut to 6 s (up to G1), 4 s (up to G3) or 2.5 s (above), faded over the last 0.3 s, 44.1 kHz, Ogg Vorbis (quality 5).

Use in LYNX SHARE (round 190sn): FL Keys' "Grand Piano" wavetable when FL Studio is not installed (`src/core/NativeKeys.cpp`).
The Ivy Audio "Upright Piano" of VSCO 2 CE (a different instrument with its own redistribution note) is not used.

# mda ePiano sample data (Paul Kellett)

`mdaEPianoData.h` is the sample data of the **mda ePiano** plug-in by Paul Kellett, unmodified, from the mda VST source
release `mda-vst-src-2015-06-18.zip` (https://sourceforge.net/projects/mda-vst/, sha256
88c8c9924cac8fd6bca6e1e82e71c38acec46491a5e53d47b193637c11288885), file `mda-vst/src/mdaEPianoData.h`
(sha256 e10551392de4d5dcd4dd6349254d2ef7655d0d4e8852f3a3662e15c30d6fc102).

Licence: the release's `readme.license` (copied here) says "The mda VST plug-ins are released under the MIT license or under
the GPL 'either version 2 of the License, or (at your option) any later version'". LYNX SHARE uses this file under the
**MIT licence** (`LICENSE-MIT.txt`, the release's `MIT License.txt`: Copyright (c) 2008 Paul Kellett).

Use in LYNX SHARE (round 190sn): FL Keys' "Rhodes" wavetable when FL Studio is not installed (`src/core/NativeKeys.cpp`).
The keygroups (root, top key, start, end and loop length of each of the 33 parts), the three velocity layers and the 32 kHz
rate are those of the release's `mdaEPiano.cpp` constructor and note-on code. Nothing was taken from FL Studio's files.

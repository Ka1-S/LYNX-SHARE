# ysfx in LYNX SHARE

ysfx 0.0.47 from https://github.com/JoepVanlier/ysfx at commit 5c3452fee62583aa3d1b7e877d0c758c4024af89 (2026-08-19), with
its submodule dr_libs at f13cbcfd. Licence: Apache-2.0 (`LICENSE`); the bundled parts keep their own (`thirdparty/WDL/LICENSE.txt`,
`sources/eel2-gas/LICENSE.txt`, `thirdparty/dr_libs/LICENSE`, `thirdparty/stb/LICENSE`).

Kept: `include/`, `sources/`, `thirdparty/WDL/source/WDL` without `eel2/asm-nseel-x64-sse.asm` (the nasm original of
`sources/eel2-gas`, used by MSVC builds only) and, of `swell/`, only the headers `swell.h`, `swell-types.h` and
`swell-functions.h` (LICE uses their types), `dr_wav.h`, `dr_flac.h` of dr_libs and `stb_image.h`, `stb_image_write.h` of stb.
`stb_image.h` is stb's own v2.34 instead of ysfx's v2.27, which wrote past its Huffman tables on a damaged JPEG, with one change:
v2.34 stopped a progressive JPEG's scan as soon as it had seen the marker behind it and lost the last blocks (of 500 good files it
refused 88 and drew 215 wrong; with the change every one is as v2.27 and libjpeg draw it).
Left out: the JUCE plugin, the rest of SWELL, tests, tools, nlohmann json, clap-juce-extensions.

Scripts' displays (@gfx, issue #568): LICE draws into memory, the same way on every system. Nothing of SWELL is compiled, so no
Cocoa, GDI, GTK, fontconfig or FreeType is needed; the one thing LICE took from them, text, comes from the host. Built with
`LYNX_LICE_HOST_FONT LICE_TEXT_NONATIVE _LICE_NO_SYSBITMAPS_ SWELL_FORCE_GENERIC` (CMakeLists.txt target `lynx_ysfx`,
scripts/build-windows-zig.sh).

LYNX's changes (marked "LYNX" in the files):
- `include/ysfx.h`, `sources/ysfx.hpp`, `sources/ysfx.cpp`: `ysfx_lynx_set_path_filter`, a host filter consulted by
  `ysfx_find_data_file` (what `file_open`, file sliders and `gfx_loadimg` open). LYNX lets scripts read only inside the JSFX
  folders, their Data folders and the open project's folder (src/engine/JsfxFormat.cpp). Without a filter ysfx behaves as
  upstream.
- `sources/ysfx.cpp`: `ysfx_lynx_fp_guard` (rollup 0.1.31 step 7). EEL2's code left the calling thread's floating-point
  control register changed on aarch64 (FPCR 0 -> 0x2800000: rounding toward minus infinity, default NaN; found by LYNX's
  Linux arm64 self-test, whose float round trips, renders and paint tiles after a script ran differed). `ysfx_compile`,
  `ysfx_unload_code`, `ysfx_init`, the process functions and `ysfx_serialize` put the caller's floating-point environment
  back when they return (`std::fegetenv` / `std::fesetenv`; once per call, i.e. once per audio block).
- `sources/ysfx_preprocess.cpp` (rollup 0.1.33 step 40): the first `EEL2_PreProcessor` is made under a function-local static.
  EEL2's preprocessor fills a static function table the first time one is made, with no lock; LYNX's JSFX scan thread and a JSFX
  load on another thread could do it at once and corrupt the table (an access violation in `functable_lowerbound` / `stricmp`,
  seen once in a Windows export, 2026-12-01).
- `sources/ysfx_api_reaper.cpp` (issue #568): `slider_show` takes a mask of sliders too (`slider_show(5, 1)`), as REAPER's does;
  upstream passed over it.
- The path filter also gets the config's user data, so the host can allow one file to one effect (a file dropped on its display).
- The displays (issue #568, round 193a):
  - `WDL/eel2/ns-eel.h`, `ns-eel-int.h`, `nseel-compiler.c`: `NSEEL_CODE_COMPILE_FLAG_LYNX_STOPPABLE` compiles a section with
    `lynx_loops_run && ...` around the body of every `loop` and `while`; `NSEEL_VM_lynx_set_loops_run (vm, 0)` from another thread
    then ends a run that would last for hours (EEL2 ends one loop after a million turns, not loops inside each other). Only
    @gfx is compiled so (`compile_section` in `sources/ysfx.cpp`); EEL2 generates a user function anew for each section, so the
    code of @sample, @block, @slider, @init and @serialize is what upstream makes. The change is in the tree the code generators
    read, so it holds for all of them. `ysfx_lynx_stop_gfx` is its switch.
  - `WDL/lice/lice_text.h`, `lice_textnew.cpp`, `sources/ysfx_api_gfx.cpp`, `ysfx_api_gfx_lice.hpp`: fonts from the host
    (`ysfx_lynx_set_font_host`: create, destroy, draw one character's mask). No static bitmap: two displays may draw on two threads.
  - `sources/ysfx_api_gfx_lice.hpp`, `sources/lice_stb/lice_stb_generic.hpp`: a script's pictures take at most 512 MB together,
    a file's at most 64 million pixels, read from its header first; a picture made much smaller gives its memory back.
  - `sources/ysfx_api_gfx_lice.hpp`: the numbers of a drawing call are cleaned first (NaN is 0, at most 1,048,576 either way).
  - `WDL/lice/lice.cpp`, `LICE_ScaledBlit`: a mirrored source rectangle past the picture's edge read the memory in front of the
    picture. Both found by `tests/fuzz/fuzz_jsfxdraw.cpp`; the drawing files are compiled with `-fwrapv`.
  - `WDL/lice/lice.cpp` (`LICE_MemBitmap::__resize`), `gfx_setimgdim`: a new picture, or one of a new size, is empty. It held what
    other plugins' pictures had left in memory; scripts that expect black drew it (REAPER calls the contents undefined).
  - `WDL/eel2/eel_strings.h`, `GetStringForIndex`: a negative string number is no string before the bases are taken from it (an
    int overflow, without a wild access; found by `fuzz_jsfxdraw`).
  - `ysfx_lynx_set_panel_colour` (`gfx_getsyscol`), `ysfx_lynx_gfx_reads_keys` (whether the script asks for typed keys).

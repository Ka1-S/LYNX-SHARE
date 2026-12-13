"""Clears IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA (0x20) in a 64-bit PE file's optional header and checks that ASLR
(DYNAMIC_BASE, 0x40) and DEP (NX_COMPAT, 0x100) stay on (issue #450, round 190wm: LYNX.exe).
Why: FL Studio's FL64.exe is linked without high-entropy VA, so its heap sits below 4 GB. Some legacy 64-bit VST2 plugins
(Synth1) keep a heap pointer in 32 bits; that works in FL and crashed in LYNX, whose heap sat above 4 GB. Without the
flag Windows keeps the 64-bit ASLR of older systems (DYNAMIC_BASE), with the heap low as in FL.
usage: pe_no_heva.py <exe>   (exit 1 when the file is not a PE32+ image or ASLR / NX is off)"""
import struct, sys

HIGH_ENTROPY_VA, DYNAMIC_BASE, NX_COMPAT = 0x20, 0x40, 0x100

with open(sys.argv[1], "r+b") as f:
    f.seek(0x3C)
    pe = struct.unpack("<I", f.read(4))[0]
    f.seek(pe)
    if f.read(4) != b"PE\0\0":
        sys.exit("pe_no_heva: not a PE file")
    optional = pe + 24
    f.seek(optional)
    if struct.unpack("<H", f.read(2))[0] != 0x20B:
        sys.exit("pe_no_heva: not a 64-bit (PE32+) image")
    f.seek(optional + 70) # DllCharacteristics
    flags = struct.unpack("<H", f.read(2))[0]
    if (flags & DYNAMIC_BASE) == 0 or (flags & NX_COMPAT) == 0:
        sys.exit(f"pe_no_heva: ASLR or NX is off (DllCharacteristics 0x{flags:04x})")
    f.seek(optional + 70)
    f.write(struct.pack("<H", flags & ~HIGH_ENTROPY_VA))
    print(f"pe_no_heva: {sys.argv[1]}: DllCharacteristics 0x{flags:04x} -> 0x{flags & ~HIGH_ENTROPY_VA:04x}")

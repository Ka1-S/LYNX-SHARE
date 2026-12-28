#!/usr/bin/env python3
"""make_cjk_subset.py (round 190zp-a, audit K-typography e4efdd): the CJK face LYNX brings on Linux.

Linux has no CJK font by default: with none installed, ja / ko / zh-Hans / zh-Hant showed boxes (ui/Theme.cpp's
uiFontForLanguage finds nothing). LYNX now carries Noto Sans CJK SC (SIL OFL 1.1, notofonts/noto-cjk) cut down to the
characters its four CJK tables use, plus Latin, punctuation and the symbols the interface draws; ui/Theme.cpp uses it
when no installed font has a language's characters, and per character for names in any language of LYNX (round 192f: so also
the 2350 everyday Korean syllables of KS X 1001, for 0.15 MB a weight). One regional shape set (SC) serves all four languages.

usage: make_cjk_subset.py <NotoSansCJKsc-Regular.otf> <NotoSansCJKsc-Bold.otf>
  (pip install fonttools; the fonts: https://github.com/notofonts/noto-cjk Sans/OTF/SimplifiedChinese)
writes resources/fonts/LynxCJK-Regular.otf and LynxCJK-Bold.otf.
Run it again after the CJK tables change (the check round190zpA tells when a table has a character the face lacks).
"""
import os
import sys

from fontTools import subset

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLES = ["ja", "ko", "zh-Hans", "zh-Hant"]
RANGES = [(0x20, 0x7E), (0xA0, 0x17F), (0x2000, 0x206F), (0x2190, 0x21FF), (0x2500, 0x25FF), (0x2600, 0x26FF),
          (0x3000, 0x303F), (0x3040, 0x30FF), (0xFF00, 0xFFEF)]


def wanted():
    chars = set()
    for lo, hi in RANGES:
        chars.update(range(lo, hi + 1))
    for t in TABLES:
        with open(os.path.join(ROOT, "resources", "i18n", t + ".txt"), encoding="utf-8") as f:
            for line in f:
                chars.update(ord(c) for c in line if ord(c) >= 0x20)
    for lead in range(0xB0, 0xC9):  # KS X 1001's syllables
        for trail in range(0xA1, 0xFF):
            chars.add(ord(bytes([lead, trail]).decode("euc_kr")))
    return sorted(chars)


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    chars = wanted()
    out = os.path.join(ROOT, "resources", "fonts")
    for src, name in ((sys.argv[1], "LynxCJK-Regular.otf"), (sys.argv[2], "LynxCJK-Bold.otf")):
        opts = subset.Options()
        opts.layout_features = ["*"]
        opts.hinting = False
        opts.name_IDs = ["*"]
        opts.name_languages = ["*"]
        opts.notdef_outline = True
        opts.drop_tables += ["VORG", "vhea", "vmtx"]
        font = subset.load_font(src, opts)
        sub = subset.Subsetter(opts)
        sub.populate(unicodes=chars)
        sub.subset(font)
        # (a cut-down copy is a Modified Version under the OFL: its own family name, which also never shadows a real
        # Noto Sans CJK the system may have)
        weight = "Bold" if "Bold" in name else "Regular"
        for rec in font["name"].names:
            if rec.nameID in (1, 16):
                rec.string = "LYNX CJK"
            elif rec.nameID in (4,):
                rec.string = "LYNX CJK " + weight
            elif rec.nameID in (6, 20):
                rec.string = "LYNXCJK-" + weight
            elif rec.nameID == 3:
                rec.string = "LYNXCJK-" + weight + " (subset of Noto Sans CJK SC)"
        if "CFF " in font:
            cff = font["CFF "].cff
            cff.fontNames = ["LYNXCJK-" + weight]
            top = cff.topDictIndex[0]
            for attr in ("FullName", "FamilyName"):
                if hasattr(top, attr):
                    setattr(top, attr, "LYNX CJK" + (" " + weight if attr == "FullName" else ""))
        subset.save_font(font, os.path.join(out, name), opts)
        print(name, os.path.getsize(os.path.join(out, name)), "bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())

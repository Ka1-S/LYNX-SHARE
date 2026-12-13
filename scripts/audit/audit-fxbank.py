#!/usr/bin/env python3
"""audit-fxbank.py: an effect's FL factory presets, rendered by FL and by LYNX, scored (B.md §4.1 / §6).

Audit 0.1.35, round 190wi (lane A1). Card dimension 2 (output quality) of FL-port effects; dimension 7 (the preset
loads). The same pipeline as audit-presetbank.py (shared code there and in flplib.py), for a mixer slot:

  plan         stratified sample of Patches/Plugin presets/Effects/<plugin>/**.fst (read-only) → manifest.tsv
  make-fl      one .flp per preset: FL's render test of the effect (Data/System/Render tests/<plugin>.flp: a 3x Osc
               line through the effect on insert 1, or --template) with the SLOT's plugin-state event (0xD5)
               replaced by the preset's → <work>/flp/<key>.flp + fl-list.txt; prints the scripts/flref-fl.sh command
               (the FL render queue round runs it under the FL lock; FL is never started here)
  render-lynx  renderwav on the same .flp (default: scored against FL), or --lynx-mode fxrender
               (fxrender <plugin> --fst <preset> programme.wav out.wav: the preset load check only)
  score        flref_compare + fxparity 0-10 per pair; the bank → dimension 2 with A.md §4.1's table. Reverbs and
               other time-variant classes: use scripts/taillab.py / fxparity verb on the same renders (B.md §4.1)

Outputs: <tools-data>/fxbank/<ID>/…, <root>/evidence/B/<ID>/fxbank.jsonl and fxbank.json; --card-lines prints the
card's evidence lines and the dimension-2 score.

Examples:
  audit-fxbank.py run --plugin "Fruity Limiter" --item B-fruityLimiter --n 0 --renderwav <build>/renderwav
  audit-fxbank.py score --plugin "Fruity Limiter" --card-lines
  audit-fxbank.py --selftest
"""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("audit_presetbank", os.path.join(HERE, "audit-presetbank.py"))
pb = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(pb)

pb.KIND, pb.DOMAIN, pb.TOOL, pb.WORKNAME, pb.WHERE = "fx", "B", "audit-fxbank.py", "fxbank", "slot"
pb.__doc__ = __doc__


def _programme(work):
    """A 4-second programme for fxrender mode: noise bursts, a 220 Hz tone, a chord, silence tail (44.1 kHz)."""
    import numpy as np
    p = os.path.join(work, "programme.wav")
    if not os.path.exists(p):
        sr = 44100
        t = np.arange(sr) / sr
        rng = np.random.default_rng(35)
        burst = rng.standard_normal(sr) * np.exp(-t * 8) * 0.3
        tone = 0.4 * np.sin(2 * np.pi * 220 * t)
        chord = sum(0.15 * np.sin(2 * np.pi * f * t) for f in (261.6, 329.6, 392.0))
        x = np.concatenate([burst, tone, chord, np.zeros(sr)])
        pb.al.write_wav(p, np.stack([x, x], axis=1), sr, 32)
    return p


def _fx_cmd(binp, a, r, out):
    work = os.path.join(a.tools_data, pb.WORKNAME, a.item)
    return [binp, a.plugin, "--fst", r["preset"], _programme(work), out]


pb._lynx_preset_cmd = _fx_cmd


def _render(a):
    if a.lynx_mode == "fxrender":
        a.genrender = a.fxrender or pb.al.find_binary("fxrender", "AUDIT_FXRENDER")
        if not a.genrender:
            raise SystemExit("fxrender not found: --fxrender <path> or $AUDIT_BIN_DIR")
        a.lynx_mode = "genrender"  # (the shared code's "LYNX-only binary" branch)
        try:
            return _orig_render(a)
        finally:
            a.lynx_mode = "fxrender"
    return _orig_render(a)


_orig_render = pb.cmd_render_lynx
pb.cmd_render_lynx = _render


def selftest():
    return pb.selftest_bank("audit-fxbank", "Fruity Limiter", "fx", "slot")


pb.selftest = selftest

if __name__ == "__main__":
    sys.exit(pb.main())

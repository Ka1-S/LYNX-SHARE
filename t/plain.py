#!/usr/bin/env python3
"""plain.py: the real program, Play and nothing else, old and new: what they play, compared sample for sample"""
import sys, os, re
S=os.path.dirname(os.path.abspath(__file__))
s=open(S+'/clipedits192e.py').read()
i=s.index("    for name, edit, want in CASES:"); j=s.index("finally:")
s=s[:i]+"    press(*PLAY); time.sleep(24); press(*STOP); time.sleep(1); shot('played')\n"+s[j:]
s=s[:s.index("# --- what was heard")]
exec(compile(s, S+'/clipedits192e.py', 'exec'))

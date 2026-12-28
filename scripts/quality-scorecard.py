#!/usr/bin/env python3
"""quality-scorecard.py: re-measure LYNX SHARE's quality scorecard every release (round 190we, MASTER-0.1.35 0b).

The scorecard has seven blocks. This script recomputes the numbers that can be read from files or cheap commands; the
blocks that need a render or a GUI run say which command produces their input, and read its output when it is there.

Usage:
  quality-scorecard.py parity  [--ledger L] [--overrides O]   block 1: % FL/Live-exact, different, missing per area
  quality-scorecard.py all     [--out DIR] [--version V]      every block; writes scorecard-V.json/.md
  quality-scorecard.py thirdparty                             block 8 alone (docs/data/parity-3p.json, round 191d)
      [--renderwav B]     re-run FL's 82 render tests with this renderwav first (block 2, ~3 min, light)
      [--corpus-app APP]  re-run the headless corpus import pass (block 4, ~25 min, <= 1.2 GB)
      [--crash "V1 V2"]   re-fetch crash-service stats and i18n/a11y counts (blocks 6-7; key read from its file)
  Without those flags, blocks 2-7 are recomputed from the newest saved outputs and the TSV inputs in --tools
  (b3-cells.tsv, b4-dims.tsv, b5-areas.tsv, b6-parts.tsv, b7-parts.tsv, b2-manual.tsv): edit a row when a round
  re-measures it, with its source. The method of every block is in docs/analise/AUDIT_quality_190we.md.

Inputs (defaults are 0.1.35's paths below $LYNX_WORK, the machine's work folder; pass newer ones as the ledgers move):
  --ledger     the REA obligation ledger JSON (rows with group / area / value / item / <status column>)
  --status     the ledger column to judge (default: ta, the newest judgement of 190ta)
  --overrides  JSON {"covered": [keys], "partial": [keys], "missing": [keys], "excluded": [keys]} for rows judged after
               the ledger (e.g. the gap-hunt round of the version, or the CHANGELOG's named items)

Definitions (block 1):
  exact     = row covered with no "FL-parity bug" class (the function exists and behaves as the reference)
  different = row partial, or covered but classed "FL-parity bug" (exists, behaves or looks different)
  missing   = row missing;  unknown = not settled from source (counts as not covered)
  score     = (covered + 1/2 partial) / rows not excluded  (190og/190ta's "percent", so numbers line up with COVERAGE-*.md)
  v3+       = the same score on rows of value >= 3 (used weekly or more)
"""
import argparse
import collections
import datetime
import json
import os
import re
import subprocess
import sys

WORK = os.environ.get('LYNX_WORK', '$LYNX_WORK')
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEF_LEDGER = f'{WORK}/rea033_190ta/ledger-rows-190ta.json'
DEF_OVR = f'{WORK}/audit035_190we/overrides-v034.json'

# ---------------------------------------------------------------- block 1: parity per area
FL_AREAS = {
    'Playlist': ['FL Playlist'],
    'Channel rack (+ channel settings)': ['FL Channel rack', 'FL Channel settings window'],
    'Piano roll (+ tools)': ['FL Piano roll'],
    'Mixer': ['FL Mixer'],
    'Browser (+ plugin picker)': ['FL Browser', 'FL Plugin picker / database'],
    'Export': ['FL Export'],
    'Audio tools (Edison, sample editor)': ['FL Edison tool dialogs', 'FL Sample editor / Edison window'],
    'Menus, toolbar, keys, Settings': ['FL Main menu, toolbar, shortcuts (extra)', 'FL Settings',
                                       'FL Wheel (control right-click) menu'],
    'Plugin wrapper menu': ['FL Plugin wrapper menu'],
    'MIDI link / controllers': ['FL MIDI link / remote control'],
    'Event editor': ['FL Event editor'],
    'Native plugin forms (UI rows)': ['FL native generators/effects'],
    'FL 2025/2026 change log': ['FL 2025/2026 change log'],
}
# cross-cutting slices by item text over the FL groups (a row can be in an area and a slice)
SLICES = {
    'Automation (all FL windows)': r'(?i)automat|envelope|target link|\bLFO\b|event editor|init song',
    'Recording (all FL windows)': r'(?i)\brecord|\brec\b|punch|count.?down|metronome|\btake|loop record|input monitor',
}
LAYOUTS = {
    'Pattern layout = FL 2026 (all FL rows, change log excluded)': ('group', ['FL']),
    'Clip-launch layout = Ableton Live 12': ('group', ['Live']),
    'Live native devices': ('group', ['Live natives']),
    'Simple layout = FL Studio Mobile': ('group', ['FLM']),
    'Simple layout = BandLab': ('group', ['BandLab']),
    'GarageBand (yardstick only)': ('group', ['GarageBand']),
    'Online sessions = BandLab collaboration (local part)': ('area', ['BandLab Collaboration and revisions (local part)']),
}


def load_ledger(path, status, overrides):
    rows = json.load(open(path))
    ovr = {}
    if overrides and os.path.exists(overrides):
        try:
            o = json.load(open(overrides))
        except ValueError:
            o = {}
        for st in ('covered', 'partial', 'missing', 'excluded', 'unknown'):
            for k in o.get(st, []):
                ovr[k] = st
    out = []
    for r in rows:
        st = ovr.get(r['key'], r.get(status, 'unknown'))
        if st == 'excluded':
            continue
        cls = r.get('ta_gap_class', '') if r['key'] not in ovr else ''
        out.append(dict(key=r['key'], group=r['group'], area=r['area'], value=int(r.get('value') or 1),
                        item=r.get('item', ''), st=st, cls=cls))
    return out, len(ovr)


def tally(rows):
    n = len(rows)
    if not n:
        return None
    c = collections.Counter()
    for r in rows:
        if r['st'] == 'covered':
            c['different' if r['cls'] == 'FL-parity bug' else 'exact'] += 1
        elif r['st'] == 'partial':
            c['different'] += 1
        else:
            c[r['st']] += 1
    cov = sum(1 for r in rows if r['st'] == 'covered')
    par = sum(1 for r in rows if r['st'] == 'partial')
    v3 = [r for r in rows if r['value'] >= 3]
    v3s = (sum(1 for r in v3 if r['st'] == 'covered') + 0.5 * sum(1 for r in v3 if r['st'] == 'partial')) / len(v3) \
        if v3 else None
    pct = lambda x: round(100.0 * x / n, 1)  # noqa: E731
    return dict(rows=n, exact=pct(c['exact']), different=pct(c['different']), missing=pct(c['missing']),
                unknown=pct(c['unknown']), score=round(100.0 * (cov + 0.5 * par) / n, 1),
                v3_rows=len(v3), v3_score=None if v3s is None else round(100 * v3s, 1))


def parity(ledger, status, overrides):
    rows, nov = load_ledger(ledger, status, overrides)
    res = collections.OrderedDict()
    fl = [r for r in rows if r['group'] in ('FL', 'FL changes')]
    res['areas'] = collections.OrderedDict(
        (name, tally([r for r in rows if r['area'] in areas])) for name, areas in FL_AREAS.items())
    res['slices'] = collections.OrderedDict(
        (name, tally([r for r in fl if r['group'] == 'FL' and re.search(rx, r['item'])])) for name, rx in SLICES.items())
    res['layouts'] = collections.OrderedDict(
        (name, tally([r for r in rows if r[kind] in vals])) for name, (kind, vals) in LAYOUTS.items())
    for grp in ('Live', 'FLM', 'BandLab'):
        res[f'{grp} areas'] = collections.OrderedDict(
            (a, tally([r for r in rows if r['area'] == a])) for a in sorted({r['area'] for r in rows if r['group'] == grp}))
    res['_inputs'] = dict(ledger=ledger, status=status, overrides=overrides, overridden_rows=nov)
    return res


def parity_md(res):
    L = ['| Area | Rows | Exact % | Different % | Missing % | Unknown % | Score % | v≥3 rows | v≥3 score % |',
         '|---|---:|---:|---:|---:|---:|---:|---:|---:|']
    for sect in [k for k in res if not k.startswith('_')]:
        L.append(f'| *{sect}* | | | | | | | | |')
        for name, t in res[sect].items():
            if not t:
                continue
            L.append(f"| {name} | {t['rows']} | {t['exact']} | {t['different']} | {t['missing']} | {t['unknown']} | "
                     f"**{t['score']}** | {t['v3_rows']} | {t['v3_score'] if t['v3_score'] is not None else '-'} |")
    return '\n'.join(L)


# ---------------------------------------------------------------- blocks 2-7: the block tools of round 190we
TOOLS = f'{WORK}/audit035_190we/tools'
DATA = f'{WORK}/audit035_190we/blocks/data'


def run(cmd, cwd=None, timeout=3600):
    try:
        p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=timeout)
        return p.returncode, p.stdout + p.stderr
    except Exception as e:  # noqa: BLE001
        return -1, str(e)


def tsv(path):
    return [l.rstrip('\n').split('\t') for l in open(path) if l.strip() and not l.startswith('#')]


def weighted(path):
    rows = tsv(path)
    return round(sum(float(r[1]) * float(r[2]) for r in rows) / sum(float(r[2]) for r in rows), 1), rows


def block2(tools, rt_jsonl, ledger):
    out = os.path.join(os.path.dirname(rt_jsonl), 'b2-scorecard.json')
    rc, log = run([sys.executable, '-I', f'{tools}/b2_score_table.py', '--rt', rt_jsonl, '--ledger', ledger, '--json', out])
    if rc != 0 or not os.path.exists(out):
        return dict(error=log[-500:])
    j = json.load(open(out))
    fl = j['fl_natives']
    dev = [v for k, v in j['live_natives'].items() if k in ('Live native MIDI effects', 'Live native audio effects',
                                                             'Live native instruments')]
    live_cov = sum(d['covered'] + 0.5 * d['partial'] for d in dev) / max(1, sum(d['rows'] for d in dev)) * 10
    manual = {r[0]: float(r[1]) for r in tsv(f'{tools}/b2-manual.tsv')}
    parts = dict(fl_sound=fl['mean'], fl_gate_coverage=round(fl['fresh_pct'] / 10, 2),
                 fl_ui=round(j['ui_fl_native_forms']['pct'] / 10, 2),
                 live_device_sound=manual['live_device_sound'], live_device_coverage=round(live_cov, 2),
                 )
    # the inspired-by pairs vs third-party originals (docs/PARITY.md) are scored by the third-party parity audit
    # (round 190wf), so they are reported here but not part of block 2's score
    return dict(score=round(10 * sum(parts.values()) / len(parts), 1), parts=parts, fl_natives=fl,
                inspired_by_reference_only=j['lynx_own_parity'])


def grab(rx, text):
    m = re.search(rx, text)
    return float(m.group(1)) if m else None


def block3(tools):
    rc, log = run([sys.executable, '-I', f'{tools}/b3_score.py', f'{tools}/b3-cells.tsv'])
    return dict(score=grab(r'usage-weighted[^:]*:\s*([\d.]+)', log), unweighted=grab(r'five briefed formats:\s*([\d.]+)', log),
                detail=log.strip().splitlines())


def block4(tools):
    rc, log = run([sys.executable, '-I', f'{tools}/b4_score.py', f'{tools}/b4-dims.tsv'])
    return dict(score=grab(r'usage-weighted:\s*([\d.]+)', log), unweighted=grab(r'unweighted mean:\s*([\d.]+)', log),
                detail=log.strip().splitlines())


def block_parts(path, scale=1.0):
    sc, rows = weighted(path)
    return dict(score=round(sc * scale, 1), parts={r[0]: float(r[1]) for r in rows})


def i18n_auto(repo):
    """0 lint problems in every language = 100; each language with problems costs 100/14."""
    bad = 0
    langs = ['pt-BR', 'es', 'fr', 'de', 'it', 'ru', 'pl', 'tr', 'ja', 'ko', 'zh-Hans', 'zh-Hant', 'id', 'nl']
    for l in langs:
        rc, log = run([sys.executable, 'tools/i18n_tool.py', 'lint', l], cwd=repo, timeout=300)
        last = log.strip().splitlines()[-1] if log.strip() else ''
        if rc != 0 or re.search(r'[1-9]\d* (problem|missing|error)', last):
            bad += 1
    return round(100 - 100 * bad / len(langs), 1), bad


def block_3p(repo):
    """Round 191d (NOTES-SWEEP C24): the third-party parity table as data (docs/data/parity-3p.json, scripts/parity-3p.py):
    the mean fxparity of the measured originals (0-10 -> /100), how many are measured, the vendor means."""
    path = os.path.join(repo, 'docs', 'data', 'parity-3p.json')
    if not os.path.exists(path):
        return dict(error=f'{path} missing (scripts/parity-3p.py build)')
    d = json.load(open(path, encoding='utf-8'))
    al = d['summary']['all']
    vend = {k: v['mean'] for k, v in d['summary'].items() if k != 'all' and v['mean'] is not None}
    low = sorted(vend.items(), key=lambda kv: kv[1])[:3]
    return dict(score=round(10 * al['mean'], 1) if al['mean'] is not None else None,
                parts=dict(measured=al['measured'], plugins=al['plugins'], lowest_vendors=', '.join(f'{k} {v}' for k, v in low)),
                vendors=vend, made=d.get('made'))


def scorecard(a):
    res = collections.OrderedDict(version=a.version, date=datetime.date.today().isoformat())
    p = parity(a.ledger, a.status, a.overrides)
    res['B1_parity'] = dict(score=p['layouts']['Pattern layout = FL 2026 (all FL rows, change log excluded)']['score'],
                            live=p['layouts']['Clip-launch layout = Ableton Live 12']['score'], table=p)
    if a.renderwav:
        rc, log = run(['bash', f'{a.tools}/b2_rendertests.sh', a.renderwav, a.rt], timeout=3 * 3600)
        res['B2_run'] = log[-300:]
    res['B2_native_plugins'] = block2(a.tools, a.rt, a.ledger)
    res['B3_hosting'] = block3(a.tools)
    if a.corpus_app:
        lst = os.path.join(a.out, 'corpus-list.txt')
        env = dict(os.environ, APP=a.corpus_app)
        subprocess.run(f'bash {a.tools}/make_list.sh > {lst}', shell=True, env=env)
        subprocess.run(['bash', f'{a.tools}/corpus_pass.sh', lst, os.path.join(a.out, f'corpus-{a.version}.tsv')], env=env)
        rc, log = run([sys.executable, '-I', f'{a.tools}/pass_summary.py', os.path.join(a.out, f'corpus-{a.version}.tsv')])
        res['B4_corpus_pass'] = log.strip().splitlines()
    res['B4_formats'] = block4(a.tools)
    res['B5_daw_sound'] = block_parts(f'{a.tools}/b5-areas.tsv', 10.0)
    b6 = block_parts(f'{a.tools}/b6-parts.tsv')
    if not a.no_lint:
        auto, bad = i18n_auto(a.repo)
        b6['parts']['app_i18n_completeness'] = auto
        b6['i18n_languages_with_problems'] = bad
        rows = tsv(f'{a.tools}/b6-parts.tsv')
        b6['score'] = round(sum((auto if r[0] == 'app_i18n_completeness' else float(r[1])) * float(r[2]) for r in rows)
                            / sum(float(r[2]) for r in rows), 1)
    res['B6_design'] = b6
    if a.crash:
        rc, log = run(['bash', f'{a.tools}/remeasure.sh', os.path.join(a.out, 'remeasure')] + a.crash.split(), timeout=2 * 3600)
        res['B7_remeasure_log'] = log[-500:]
    res['B7_stability'] = block_parts(f'{a.tools}/b7-parts.tsv')
    res['B8_third_party'] = block_3p(a.repo)
    return res


def scorecard_md(res):
    L = [f"# LYNX SHARE quality scorecard {res['version']} ({res['date']})", '',
         '| Block | Score | Note |', '|---|---:|---|']
    b1 = res['B1_parity']
    L.append(f"| 1 Parity (FL 2026 rows, Pattern layout) | {b1['score']} % | Live 12 rows (Clip-launch): {b1['live']} % |")
    for key, name, unit in (('B2_native_plugins', '2 Native plugins', '/100'), ('B3_hosting', '3 Third-party hosting', '% proven'),
                            ('B4_formats', '4 Formats', '% proven fidelity'), ('B5_daw_sound', '5 DAW sound', '/100'),
                            ('B6_design', '6 Design', '/100'), ('B7_stability', '7 Stability', '/100'),
                            ('B8_third_party', '8 Third-party parity (mean fxparity of the measured originals)', '/100')):
        b = res.get(key, {})
        L.append(f"| {name} | {b.get('score')} {unit} | {json.dumps(b.get('parts', ''))[:160] if b.get('parts') else ''} |")
    L += ['', '## Block 1 per area', '', parity_md(b1['table'])]
    return '\n'.join(L)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('cmd', choices=['parity', 'all', 'thirdparty'])
    ap.add_argument('--tools', default=TOOLS, help='folder of the block tools and their TSV inputs')
    ap.add_argument('--repo', default=REPO)
    ap.add_argument('--rt', default=f'{DATA}/b2-rendertests-r033.jsonl', help='FL render-test scores (JSONL) to read / write')
    ap.add_argument('--renderwav', help='re-run the 82 FL render tests with this renderwav first (~3 min)')
    ap.add_argument('--corpus-app', help='re-run the corpus import pass with this LYNX binary (~25 min, 1.2 GB)')
    ap.add_argument('--crash', help='re-fetch crash-service stats for these versions, e.g. "0.1.34 0.1.35"')
    ap.add_argument('--no-lint', action='store_true', help='skip the 14 i18n lints')
    ap.add_argument('--ledger', default=DEF_LEDGER)
    ap.add_argument('--status', default='ta')
    ap.add_argument('--overrides', default=DEF_OVR)
    ap.add_argument('--json', action='store_true')
    ap.add_argument('--out', default='.')
    ap.add_argument('--version', default=datetime.date.today().isoformat())
    a = ap.parse_args()
    if a.cmd == 'thirdparty':
        print(json.dumps(block_3p(a.repo), indent=1))
        return 0
    for what, path in [('ledger', a.ledger)] + ([('tools', a.tools)] if a.cmd == 'all' else []):
        if not os.path.exists(path):
            ap.error(f'no {path}: set LYNX_WORK to the work folder, or give --{what}')
    if a.overrides and not os.path.exists(a.overrides):
        ap.error(f"no {a.overrides}: set LYNX_WORK to the work folder, or give --overrides ('' = none)")
    if a.cmd == 'parity':
        res = parity(a.ledger, a.status, a.overrides)
        print(json.dumps(res, indent=1) if a.json else parity_md(res))
        return 0
    os.makedirs(a.out, exist_ok=True)
    res = scorecard(a)
    base = os.path.join(a.out, f'scorecard-{a.version}')
    json.dump(res, open(base + '.json', 'w'), indent=1)
    md = scorecard_md(res)
    open(base + '.md', 'w').write(md + '\n')
    print(md)
    return 0


if __name__ == '__main__':
    sys.exit(main())

#!/usr/bin/env python3
"""audit-inventory.py: the item inventory of the complete audit (0.1.35 audit framework, Phase 1; round 190wh).

One row per user-facing item of LYNX SHARE, in the 13 domains of tracker/AUDIT-0.1.35-FRAMEWORK.md (A instruments,
B effects, C windows and editors, D tools and smart features, E engine and sound, F recording and I/O, G formats,
H third-party hosting, I online, J project lifecycle, K design / UX / i18n, L stability, M performance). Every card of
the audit is one row here, and this script is re-run every release so the inventory follows the code.

Usage:
  audit-inventory.py [--out DIR] [--work /mnt/e/lynx-work] [--no-usage-scan] [--quiet]
    --out            output folder (default /mnt/e/lynx-work/audit035)
    --work           the work folder with the ledgers and the measurements of earlier rounds
    --no-usage-scan  reuse DIR/usage-cache.json instead of scanning FL's demo projects and Live's sets again
    --fl-root / --live-root   the reference installs (read only; default: this PC's FL Studio 2026 and Live 12)

Outputs (DIR):
  INVENTORY.tsv           one row per item (columns below)
  INVENTORY-SUBROWS.tsv   the raw parts of each item: key-map actions, menu entries, LYNX extras, Tools guide rows,
                          editing tools, Settings pages, controller profiles (parent id, type, id, text, where, keys)
  INVENTORY-LEDGER.tsv    every REA ledger row (190ta) with the item it was attributed to (cards pull their rows here)
  INVENTORY-SUMMARY.md    counts per domain and tier, blind spots, how each source was read
  inventory.json          the same rows, machine-readable, plus the sources' counts
  usage-cache.json        plugin / device use counted in FL's demo projects and Live's sets (reused with --no-usage-scan)

Where the items come from (generated from the code wherever a registry exists; curated tables below otherwise):
  A / B   the enums InstrumentKind / EffectKind (src/core/Song.h), their display names (ChannelRackComponent's switch,
          core/NativeEngines.cpp, the EffectInfo tables), the site catalogue website/_src/catalog.json (category,
          FL name), the REA ledger's "FL native generators/effects" and "Live native ..." rows (FL plugins and Live
          devices, including the ones LYNX has no engine for), the .als device map (core/AlsDevices.cpp: Live
          device -> LYNX engine), the third-party table (src/core/PluginSubstitutes.cpp + 190wf's PARITY-3P.tsv)
  C ... M curated tables in this file (windows, tools, engine features, devices, formats, hosting formats, online,
          lifecycle, UX, stability, performance scenarios), each with its code anchors; a missing anchor is reported
  sub-rows the key map (core/KeyMap.cpp, ~420 actions), the menus (tr() texts on addItem / addSubMenu lines of every
          ui/*.cpp), the LYNX extras (core/LynxExtras.h), the Tools guide (core/ToolsGuide.h), the editing tools
          (ui/EditorTools.cpp), the Settings pages, the controller profiles (resources/controllers)

Evidence columns (all computed, nothing typed by hand):
  tests      unit TEST blocks of tests/ that name the item (its enum, its name in quotes, its code files' namespaces) or
             live in a test file that includes its header; selftest checks (src/*Check*.inc, *Test*.inc,
             src/engine/*Test.cpp); snapshot shots (src/*Shot*.inc); the gold renders (rollup034/gold-033.txt); FL's
             render tests scored by 190we; nativebench rows (nativeperf_190pz)
  rea        docs/analise/*.md files that name the item (count + the three with most mentions)
  measured   190we's FL sound score (b2-fl-native-scores.json), FL render-test scores, nativebench instructions per
             sample and heap per instance at 48 kHz / 128, third-party pair scores (190wf PARITY-3P.tsv), the 0.1.34
             corpus pass per format, the perf table of 0.1.34
  ledger     the 190ta REA ledger rows attributed to the item: rows, % exact (covered + half partial), rows of value >= 3
  usage      projects among FL's demo / template projects and Live's sets that use the plugin or device

Tier (usage) and depth:
  A / B: v = max(ledger value of the item's FL / Live / FLM row, use in FL demos: >= 40 % -> 5, >= 20 % -> 4, >= 5 % -> 3,
         >= 1 project -> 2, Live sets: >= 30 % -> 5, >= 10 % -> 4, >= 1 -> 3); top = v 5, common = v 3-4, rare = v <= 2.
         LYNX's own engines take the value of the Live device or third-party product they stand in for.
  C ... M: the curated tier, raised to top when the item owns >= 25 ledger rows of value >= 4.
  depth: top -> deep, common -> standard, rare -> light; an item with no tests and no REA note is at least standard
  when it is common or top (a blind spot deserves a real card); placeholders / visual-only items stay light.

No JUCE, no build, no GUI: it reads files only (FL's and Live's project files read-only). ~20 s, < 300 MB.
"""
import argparse
import bisect
import collections
import datetime
import glob
import gzip
import json
import os
import re
import struct
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = '/mnt/e/lynx-work'
FL_ROOT = '/mnt/c/Program Files/Image-Line/FL Studio 2026'
LIVE_ROOT = '/mnt/c/ProgramData/Ableton'

COLUMNS = ['id', 'domain', 'name', 'kind', 'layouts', 'fl_equivalent', 'best_in_class', 'code', 'tests', 'rea_notes',
           'measured', 'ledger', 'usage', 'tier', 'depth', 'subrows', 'flags']
DOMAINS = {
    'A': 'Instruments', 'B': 'Effects', 'C': 'Windows and editors', 'D': 'Tools and smart features',
    'E': 'Engine and sound', 'F': 'Recording and I/O', 'G': 'Formats and interop', 'H': 'Third-party hosting',
    'I': 'Collaboration and online', 'J': 'Project lifecycle', 'K': 'Design, UX, accessibility, i18n',
    'L': 'Stability and reliability', 'M': 'Performance (scenarios)',
}
WARN = []


def warn(msg):
    WARN.append(msg)


def rd(path, binary=False):
    try:
        with open(path, 'rb' if binary else 'r', encoding=None if binary else 'utf-8', errors=None if binary else 'replace') as f:
            return f.read()
    except OSError:
        return b'' if binary else ''


def src(rel):
    return rd(os.path.join(REPO, rel))


def norm(s):
    return re.sub(r'[^a-z0-9]', '', s.lower())


def slug(name):
    parts = re.findall(r'[A-Za-z0-9]+', name.replace('&', ' and '))
    out = ''.join(p if p[0].isdigit() or p.isupper() else p[0].upper() + p[1:] for p in parts)
    return out or 'X'


def camel_words(ident):
    return re.sub(r'(?<=[a-z0-9])(?=[A-Z])', ' ', ident).strip()


# ======================================================================================================== item model
class Inventory:
    def __init__(self):
        self.items = collections.OrderedDict()
        self.subrows = []
        self.file_owner = {}   # 'src/ui/PlaylistComponent.cpp' -> item id (first claim wins)
        self.seen = set()

    def add(self, domain, key, name, kind, **kw):
        iid = f'{domain}-{key}'
        if iid in self.items:
            base, n = iid, 2
            while f'{base}-{n}' in self.items:
                n += 1
            iid = f'{base}-{n}'
        it = {'id': iid, 'domain': domain, 'name': name, 'kind': kind, 'layouts': kw.get('layouts', ''),
              'fl_equivalent': kw.get('fl', ''), 'best_in_class': kw.get('best', ''), 'files': list(kw.get('files', [])),
              'kws': [k.lower() for k in kw.get('kws', []) if k], 'areas': list(kw.get('areas', [])),
              'ledger_re': kw.get('ledger_re', ''), 'tier0': kw.get('tier', ''), 'depth0': kw.get('depth', ''),
              'notes': list(kw.get('notes', [])), 'enum': kw.get('enum', ''), 'value': kw.get('value', 0),
              'tests': {}, 'rea': {}, 'measured': [], 'ledger': {}, 'usage': {}, 'subrows': 0, 'flags': []}
        for f in it['files']:
            f = f.lstrip('!')
            path = f if f.startswith(('src/', 'tools/', 'scripts/', 'server/', 'resources/', 'website/', 'tests/', '.github/', 'docs/', 'CMakeLists')) else 'src/' + f
            hits = [p for p in glob.glob(os.path.join(REPO, path)) if os.path.isfile(p)]
            if not hits and not glob.glob(os.path.join(REPO, path + '.*')):
                warn(f'{iid}: code anchor not found: {path}')
            for p in hits or glob.glob(os.path.join(REPO, path + '.*')):
                rel = os.path.relpath(p, REPO)
                self.file_owner.setdefault(rel, iid)
        self.items[iid] = it
        return it

    def sub(self, parent, typ, sid, text, where='', keys=''):
        key = (parent, typ, sid, text)
        if key in self.seen:
            return
        self.seen.add(key)
        if parent not in self.items:
            warn(f'sub-row for unknown item {parent}: {typ} {sid}')
            return
        self.subrows.append((parent, typ, sid, text, where, keys))
        self.items[parent]['subrows'] += 1


# ======================================================================================================== code readers
def parse_enum(text, name):
    m = re.search(r'enum class ' + name + r'\s*:\s*[\w:]+\s*\{(.*?)\n\};', text, re.S)
    if not m:
        return []
    body = re.sub(r'//[^\n]*', '', m.group(1))
    return [x.strip().split('=')[0].strip() for x in body.split(',') if x.strip()]


def switch_strings(text, func_re, enum):
    """case Enum::x: return "text"; inside the first function whose head matches func_re"""
    m = re.search(func_re, text)
    if not m:
        return {}
    body = text[m.end(): m.end() + 40000]
    end = re.search(r'\n\}', body)
    body = body[: end.start()] if end else body
    return dict(re.findall(r'case ' + enum + r'::(\w+):\s*return\s*"([^"]*)"', body))


def effect_names(effects_cpp, core_texts):
    """EffectKind -> display name, from effectInfoOf's switch and the EffectInfo tables it returns"""
    m = re.search(r'const EffectInfo& effectInfoOf \(EffectKind kind\)\s*\{', effects_cpp)
    if not m:
        return {}
    head = effects_cpp[m.end(): m.end() + 120000]
    sw = head.find('switch (kind)')
    cases = re.findall(r'case EffectKind::(\w+):\s*return\s*([\w:]+)(\s*\(\))?;', head[sw:])
    var_names = {}
    for v, n in re.findall(r'static const EffectInfo (\w+)\s*\{\s*"([^"]+)"', head[:sw]):
        var_names[v] = n
    for v, n in re.findall(r'static const EffectInfo (\w+)\s*=\s*\[[^\]]*\]\s*\{[^"]{0,400}?EffectInfo \w+\s*\{\s*"([^"]+)"', head[:sw], re.S):
        var_names.setdefault(v, n)
    out = {}
    for kind, ret, call in cases:
        if not call:
            if ret in var_names:
                out[kind] = var_names[ret]
            continue
        parts = ret.split('::')
        fn, ns = parts[-1], parts[-2] if len(parts) > 1 else ''
        for t in core_texts:
            spans = [(0, len(t))]
            if ns:
                spans = []
                for nsm in re.finditer(r'namespace (?:\w+::)*' + re.escape(ns) + r'\b[^;{]*\{', t):
                    close = t.find('} // namespace', nsm.end())
                    spans.append((nsm.end(), close if close > 0 else len(t)))
            hit = None
            for a, b in spans:
                mm = re.search(r'EffectInfo&\s+' + re.escape(fn) + r'\s*\(\s*\)\s*\{', t[a:b])
                if mm:
                    nm = re.search(r'EffectInfo\s+\w+\s*\{\s*"([^"]+)"', t[a + mm.end(): a + mm.end() + 3000])
                    if nm:
                        hit = nm.group(1)
                        break
            if hit:
                out[kind] = hit
                break
    return out


def substitutes_table(text):
    """[key] / product = / vendor = / lynx = blocks of the embedded third-party table"""
    out = []
    cur = None
    for line in text.splitlines():
        s = line.strip()
        mm = re.match(r'^\[([a-z0-9][a-z0-9._-]+)\]$', s)
        if mm:
            cur = {'key': mm.group(1)}
            out.append(cur)
            continue
        if cur is not None:
            kv = re.match(r'^(product|vendor|lynx)\s*=\s*(.+)$', s)
            if kv:
                cur[kv.group(1)] = kv.group(2).strip()
    return [e for e in out if 'product' in e and 'lynx' in e]


def als_device_map(text):
    out = []
    for m in re.finditer(r'(?:else )?if \(tag == "(\w+)"(?: \|\| tag == "(\w+)")?\)\s*\{(.{0,6000}?)\n    \}', text, re.S):
        body = m.group(3)
        fr = re.search(r't\.from = (?:tag == "\w+" \? )?"([^"]+)"', body)
        to = re.findall(r't\.to = "([^"]+)"', body)
        if fr and to:
            out.append({'tags': [t for t in (m.group(1), m.group(2)) if t], 'from': fr.group(1), 'to': to})
    return out


def keymap_actions(text):
    out = []
    for m in re.finditer(r'\{ "([a-zA-Z0-9]+\.[a-zA-Z0-9.]+)", TR_NOOP \("((?:[^"\\]|\\.)*)"\), Context::(\w+), \{([^}]*)\}', text):
        out.append({'id': m.group(1), 'text': m.group(2), 'context': m.group(3), 'keys': ' '.join(re.findall(r'chord \(([^)]*)\)', m.group(4)))})
    return out


def toolsguide_items(text):
    out = []
    starts = [m.start() for m in re.finditer(r'\{ "[a-zA-Z]+\.[a-zA-Z0-9.]+", G::', text)]
    for i, s in enumerate(starts):
        chunk = text[s: starts[i + 1] if i + 1 < len(starts) else s + 3000]
        m = re.match(r'\{ "([\w.]+)", G::(\w+), TR_NOOP \("([^"]+)"\), TR_NOOP \("([^"]*)"\)', chunk)
        if not m:
            continue
        lay = re.search(r',\s*((?:every|pattern|clipLaunch|simple)(?:\s*\|\s*(?:pattern|clipLaunch|simple))*)\s*(?:,\s*howtowin::\w+\s*)?\}', chunk)
        out.append({'id': m.group(1), 'group': m.group(2), 'name': m.group(3), 'what': m.group(4), 'layouts': lay.group(1) if lay else ''})
    return out


def menu_texts(text):
    """tr() / trc() texts on the lines that build menu entries"""
    out = []
    for line in text.splitlines():
        if re.search(r'\badd(Item|SubMenu|CommandItem|SectionHeader|ColouredItem)\s*\(', line):
            m = re.search(r'\btrc?\s*\(\s*"((?:[^"\\]|\\.)+)"', line) or re.search(r'TRANS\s*\(\s*"((?:[^"\\]|\\.)+)"', line)
            if m:
                t = m.group(1)
                t = re.sub(r'^@[^:]*:\s*', '', t)
                out.append(t)
    return out


# ======================================================================================================== evidence indexes
class TextIndex:
    """Many documents joined into one lower-case string; keyword -> the documents that contain it"""

    def __init__(self, docs):
        self.names = [d[0] for d in docs]
        self.meta = [d[2] if len(d) > 2 else None for d in docs]
        parts, self.starts, pos = [], [], 0
        for _, text, *_ in docs:
            self.starts.append(pos)
            t = text.lower() + '\x00'
            parts.append(t)
            pos += len(t)
        self.blob = ''.join(parts)
        self.cache = {}

    def find(self, kw):
        kw = kw.lower()
        if kw in self.cache:
            return self.cache[kw]
        hits = collections.Counter()
        i = self.blob.find(kw)
        while i >= 0:
            hits[bisect.bisect_right(self.starts, i) - 1] += 1
            i = self.blob.find(kw, i + len(kw))
        self.cache[kw] = hits
        return hits


def load_tests():
    blocks, includes_of_file = [], {}
    for path in sorted(glob.glob(os.path.join(REPO, 'tests', '*.inc')) + glob.glob(os.path.join(REPO, 'tests', '*.cpp'))):
        rel = os.path.relpath(path, REPO)
        text = rd(path)
        includes_of_file[rel] = set(re.findall(r'#include "((?:core|ui|engine|platform|plugin|flp)/[\w/]+)\.h"', text)) if rel.endswith('.inc') else set()
        idx = [m.start() for m in re.finditer(r'^TEST \((\w+)\)', text, re.M)]
        for i, s in enumerate(idx):
            body = text[s: idx[i + 1] if i + 1 < len(idx) else len(text)]
            name = re.match(r'TEST \((\w+)\)', body).group(1)
            blocks.append((f'{rel}:{name}', body, rel))
    return blocks, includes_of_file


def load_selftests():
    docs, shots = [], []
    for path in sorted(glob.glob(os.path.join(REPO, 'src', '*.inc')) + glob.glob(os.path.join(REPO, 'src', 'engine', '*Test.cpp'))
                       + glob.glob(os.path.join(REPO, 'src', 'ui', '*Test.cpp')) + glob.glob(os.path.join(REPO, 'src', 'ui', '*Check*.cpp'))):
        rel = os.path.relpath(path, REPO)
        base = os.path.basename(path)
        text = rd(path)
        if 'Shot' in base:
            shots.append((rel, text))
        elif re.search(r'Check|Test|Sweep|Hotfix|Wf', base):
            docs.append((rel, text))
    return docs, shots


def load_docs():
    docs = []
    for path in sorted(glob.glob(os.path.join(REPO, 'docs', 'analise', '*.md'))):
        docs.append((os.path.relpath(path, REPO), rd(path)))
    return docs


# ======================================================================================================== measurements
def load_measurements(work):
    m = {}
    j = os.path.join(work, 'audit035_190we/blocks/data/b2-fl-native-scores.json')
    if os.path.exists(j):
        d = json.load(open(j))
        m['fl_score'] = {norm(k): (v, d.get('src', {}).get(k, '')) for k, v in d.get('scores', {}).items()}
    m['rendertests'] = {}
    j = os.path.join(work, 'audit035_190we/blocks/data/b2-rendertests-r033.jsonl')
    for line in rd(j).splitlines():
        try:
            r = json.loads(line)
            m['rendertests'][norm(r['test'])] = r
        except (ValueError, KeyError):
            pass
    m['nativebench'] = {}
    nb = os.path.join(work, 'nativeperf_190pz/perf/nb-new1.tsv')
    heap = {}
    for line in rd(nb).splitlines()[1:]:
        f = line.split('\t')
        if len(f) > 13 and f[3] == '44100' and f[4] == '128' and f[5] == 'signal':
            heap[(f[0], int(f[2]), f[1])] = f[12]   # nativebench measures the heap on its first configuration only
    for line in rd(nb).splitlines()[1:]:
        f = line.split('\t')
        if len(f) > 13 and f[3] == '48000' and f[4] == '128' and f[5] == 'signal':
            m['nativebench'][(f[0], int(f[2]), f[1])] = (float(f[6]), heap.get((f[0], int(f[2]), f[1]), '?'))
    m['gold'] = set()
    for line in rd(os.path.join(work, 'rollup034/gold-033.txt')).splitlines():
        p = line.split(' ', 1)
        if len(p) == 2:
            m['gold'].add(norm(os.path.splitext(p[1])[0]))
    m['p3'] = collections.defaultdict(list)
    t = os.path.join(work, 'audit035_190wf/PARITY-3P.tsv')
    rows = rd(t).splitlines()
    if rows:
        head = rows[0].split('\t')
        for line in rows[1:]:
            f = dict(zip(head, line.split('\t')))
            for c in re.split(r'[;/,+]| and ', f.get('lynx_counterpart', '')):
                c = re.sub(r'\(.*?\)', '', c).strip()
                if c:
                    sc = re.match(r'\s*([0-9]+(?:\.[0-9]+)?)\b', f.get('score', ''))
                    val = float(sc.group(1)) if sc and float(sc.group(1)) <= 10 else None
                    m['p3'][norm(c)].append((f.get('vendor', '') + ' ' + f.get('plugin', ''), val, f.get('rea_status', '')))
    m['corpus'] = collections.defaultdict(lambda: [0, 0])
    for line in rd(os.path.join(work, 'audit035_190we/corpus/results-0.1.34.tsv')).splitlines()[1:]:
        f = line.split('\t')
        if len(f) > 2:
            m['corpus'][f[0]][1] += 1
            m['corpus'][f[0]][0] += f[2].startswith('OK')
    m['perf034'] = rd(os.path.join(work, 'tracker/perf-lynx-vs-fl-0.1.34.md'))
    return m


# ======================================================================================================== usage scan
def flp_plugins(path):
    b = rd(path, binary=True)
    if b[:4] != b'FLhd':
        return set()
    hl = struct.unpack('<I', b[4:8])[0]
    p = 8 + hl + 8
    names = set()
    n = len(b)
    while p < n:
        i = b[p]
        p += 1
        if i < 64:
            p += 1
            continue
        if i < 128:
            p += 2
            continue
        if i < 192:
            p += 4
            continue
        ln, s = 0, 0
        while p < n:
            c = b[p]
            p += 1
            ln |= (c & 0x7f) << s
            s += 7
            if not c & 0x80:
                break
        v = b[p: p + ln]
        p += ln
        if i == 201:
            try:
                t = v.decode('utf-16-le') if len(v) > 1 and v[1] == 0 else v.decode('latin-1')
            except UnicodeDecodeError:
                t = v.decode('latin-1')
            names.add(t.rstrip('\x00') or 'Sampler')
    return names


def als_devices(path):
    try:
        data = gzip.open(path).read().decode('utf-8', 'replace')
    except (OSError, EOFError):
        return set()
    tags = set()
    for m in re.finditer(r'<Devices>(.*?)</Devices>', data, re.S):
        tags.update(re.findall(r'^\s*<(\w+) Id="\d+"', m.group(1), re.M))
    return tags


def usage_scan(fl_root, live_root, cache, rescan):
    if not rescan and os.path.exists(cache):
        return json.load(open(cache))
    out = {'fl': {}, 'fl_projects': 0, 'live': {}, 'live_sets': 0, 'when': datetime.date.today().isoformat()}
    flc, livec = collections.Counter(), collections.Counter()
    files = []
    for sub in ('Data/Demo projects', 'Data/Templates'):
        for dp, _, fs in os.walk(os.path.join(fl_root, sub)):
            files += [os.path.join(dp, f) for f in fs if f.lower().endswith('.flp')]
    for f in files:
        flc.update(flp_plugins(f))
    out['fl_projects'] = len(files)
    sets = []
    for dp, _, fs in os.walk(live_root):
        sets += [os.path.join(dp, f) for f in fs if f.lower().endswith('.als')]
    for f in sets:
        livec.update(als_devices(f))
    out['live_sets'] = len(sets)
    out['fl'], out['live'] = dict(flc), dict(livec)
    if files or sets:
        json.dump(out, open(cache, 'w'), indent=1, sort_keys=True)
    elif os.path.exists(cache):
        return json.load(open(cache))
    return out


# ======================================================================================================== A / B: plugins
BASIC_FX = {'eq', 'compressor', 'delay', 'reverb', 'limiter', 'filter', 'distortion', 'chorus', 'utility',
            'volumeGate', 'pitchShift', 'freqShift', 'lofi', 'crossover', 'rhythmGain', 'autoPan'}
OWN_SUITE = {'anvilBus', 'corrode', 'soundboard', 'platter', 'timeprism', 'harmonia', 'diptych', 'strikeShaper', 'facetEq',
             'apexLimiter', 'ridgeStrip', 'glowLeveler', 'hushDeEsser', 'aether', 'ember', 'lynxTune', 'epochVerb', 'atrium',
             'foilPlate', 'nebula', 'halo', 'horizon', 'echoform', 'spiralEcho', 'orbit', 'latticeMod', 'crestCompressor',
             'prismMultiband', 'sentryGate', 'quellDenoiser', 'geminiDoubler', 'voiceShift', 'kilnChannel', 'fretChannel',
             'shellChannel', 'hardwareInsert', 'xyzController'}
INTERNAL_FX = {'plugin', 'parallel', 'rackMixer'}
CAT_BEST = {
    'synth': 'Serum 2; Vital; Arturia Pigments', 'drums': 'NI Battery 4; XLN XO; Live Drum Sampler', 'sampler': 'Kontakt 8; Live Sampler; Logic Sampler',
    'eq': 'FabFilter Pro-Q 4', 'dynamics': 'FabFilter Pro-C 2 / Pro-L 2 / Pro-MB', 'reverb': 'Valhalla VintageVerb; FabFilter Pro-R 2; LiquidSonics Seventh Heaven',
    'delay': 'Soundtoys EchoBoy; FabFilter Timeless 3', 'modulation': 'Valhalla SpaceModulator; Soundtoys Crystallizer; Kilohearts Chorus',
    'distortion': 'FabFilter Saturn 2; Soundtoys Decapitator', 'pitch': 'Melodyne 5; Auto-Tune Pro; Soundtoys Little AlterBoy',
    'stereo': 'iZotope Ozone Imager; Waves S1', 'controller': 'Bitwig modulators; Live LFO / Envelope Follower (M4L)',
    'visual': 'Voxengo SPAN; Youlean Loudness Meter; Live Spectrum', 'routing': 'Bitwig Grid; Live Racks',
}
NO_SOUND = {'fruitydance', 'videoplayer', 'wasp', 'bigClock', 'htmlNotebook', 'waveCandy', 'visualizer', 'tuner'}


def build_plugins(inv, ctx):
    song = src('src/core/Song.h')
    ikinds = parse_enum(song, 'InstrumentKind')
    ekinds = parse_enum(song, 'EffectKind')
    rack = src('src/ui/ChannelRackComponent.cpp')
    iname = switch_strings(rack, r'(?:juce::String|const char\*)\s+\w+\s*\(InstrumentKind \w+\)[^{]*\{', 'InstrumentKind')
    native = src('src/core/NativeEngines.cpp')
    ie = native[native.find('const std::vector<InstrumentEngine>& instrumentEngines()'):]
    ie = ie[: ie.find('\n}\n')]
    for k, n in re.findall(r'\{ InstrumentKind::(\w+), "([^"]+)"', ie):
        iname[k] = n
    pf = src('src/engine/ProjectFile.cpp')
    iid = switch_strings(pf, r'instrumentId \(InstrumentKind \w+\)\s*\{', 'InstrumentKind')
    eid = switch_strings(pf, r'const char\* effectId \(EffectKind \w+\)\s*\{', 'EffectKind')
    core_texts = [rd(p) for p in glob.glob(os.path.join(REPO, 'src/core/*.cpp'))]
    ename = effect_names(src('src/core/Effects.cpp'), core_texts)
    catalog = json.loads(src('website/_src/catalog.json') or '[]')
    cat_by = {}
    for e in catalog:
        cat_by.setdefault(norm(e['name']), e)
    nb_names = {(g, k): n for (g, k, n) in ctx['meas']['nativebench']}
    beta = {k for k, b in re.findall(r'\{ InstrumentKind::(\w+), "[^"]+", "[^"]*", \w+, (true)\s*\}', native)}
    needs_fl = {k for k in re.findall(r'\{ InstrumentKind::(\w+), "[^"]+", "[^"]*", fl,', native)}
    corefiles = {norm(os.path.splitext(os.path.basename(p))[0]): os.path.relpath(p, REPO)
                 for p in glob.glob(os.path.join(REPO, 'src/core/*.h'))}
    inspired = json.loads(src('docs/inspired-by.json') or '{}').get('engines', {})
    subs = substitutes_table(src('src/core/PluginSubstitutes.cpp'))
    subs_by = collections.defaultdict(list)
    for s in subs:
        subs_by[norm(s['lynx'])].append(f"{s.get('vendor', '')} {s['product']}".strip())
    ctx['subs'] = subs

    def impl_files(enum, name):
        out = []
        for key in {norm(enum), norm(name), norm(name) + 'fx', norm(enum) + 'fx', norm(name).replace('fruity', ''), norm(enum).replace('fruity', '')}:
            if key in corefiles and corefiles[key] not in out:
                out.append(corefiles[key])
        return out

    def p3_refs(name):
        refs = ctx['meas']['p3'].get(norm(name), [])
        prod = sorted({r[0] for r in refs})
        extra = [p for p in subs_by.get(norm(name), []) if p not in prod]
        return prod + extra

    # ---- instruments
    for idx, k in enumerate(ikinds):
        if k in ('plugin',):
            continue
        if k == 'vfx':
            for e in catalog:
                if e['id'].startswith('gen-vfx-'):
                    inv_plugin(inv, ctx, 'A', e['name'], 'FL port (note processor, no sound)', k, idx, 'inst', e, [f'instrumentkind::vfx', 'vfx'],
                               impl_files('vfx', 'Vfx'), fl=e.get('flp', ''), best=CAT_BEST['controller'])
            continue
        if k == 'controller':
            for nm, fl in (('Envelope Controller', 'Fruity Envelope Controller'), ('Keyboard Controller', 'Fruity Keyboard Controller')):
                e = cat_by.get(norm(nm), {})
                inv_plugin(inv, ctx, 'A', nm, 'FL port (controller, no sound)', k, idx, 'inst', e, ['instrumentkind::controller', nm],
                           impl_files('MidiControls', 'MidiControls'), fl=fl, best=CAT_BEST['controller'])
            continue
        name = iname.get(k) or camel_words(k)
        e = cat_by.get(norm(name), {})
        if k in ('kick', 'snare', 'hat', 'clap', 'synth'):
            kind, fl = 'LYNX built-in (basic)', ''
        elif k in ('tetra', 'helix', 'braid', 'lynxModel'):
            kind, fl = 'LYNX own engine', ''
        elif k == 'pocketSuperSaw':
            kind, fl = 'FL Studio Mobile port', 'FL Studio Mobile SuperSaw'
        elif k in ('sampler', 'audioClip'):
            kind, fl = 'channel type', {'sampler': 'Sampler channel', 'audioClip': 'Audio clip channel'}[k]
        elif k == 'soundfont':
            kind, fl = 'LYNX own (FL role)', 'Fruity Soundfont Player'
        elif k in ('patcher', 'layer', 'midiOut', 'dashboard', 'voltage'):
            kind, fl = 'FL port (routing / control)', e.get('flp') or name
        elif k == 'wasp':
            kind, fl = 'FL placeholder (state kept, no sound)', 'Wasp / Wasp XT'
        elif k in ('fruitydance', 'videoplayer'):
            kind, fl = 'FL port (visual, no sound)', name
        else:
            kind, fl = 'FL port', e.get('flp') or name
        if k in beta:
            kind += ', beta'
        if k in needs_fl:
            kind += ', needs FL data'
        best = CAT_BEST.get(e.get('cat', 'synth'), CAT_BEST['synth'])
        refs = p3_refs(name)
        if refs:
            best = '; '.join(refs[:4])
        inv_plugin(inv, ctx, 'A', name, kind, k, idx, 'inst', e, [f'instrumentkind::{k}'.lower(), f'"{name}"'], impl_files(k, name),
                   fl=fl, best=best, ident=iid.get(k, ''))
    # the rack variants of the Patcher generator are items of their own (Live's racks)
    for nm, best in (('Instrument Rack', 'Live Instrument Rack; Bitwig Instrument Layer'), ('Drum Rack', 'Live Drum Rack; Battery 4'),
                     ('MIDI Effect Rack', 'Live MIDI Effect Rack')):
        e = cat_by.get(norm(nm), {})
        inv_plugin(inv, ctx, 'A', nm, 'LYNX own (Live role, Patcher rack)', 'patcher', ikinds.index('patcher'), 'inst', e,
                   [f'"{nm.lower()}"', 'makerack', 'drumrack' if 'Drum' in nm else 'rackdoc::kind'], ['src/core/Rack.h', 'src/ui/RackEditor.cpp'],
                   fl='', best=best, nobench=True)
    gm = cat_by.get(norm('GMSynth (FLM)'), {})
    if gm:
        inv_plugin(inv, ctx, 'A', 'GMSynth (FLM)', 'FL Studio Mobile port', 'gms', ikinds.index('gms'), 'inst', gm, ['gmsmobile', '"gmsynth'],
                   ['src/core/GmsMobile.h'], fl='FL Studio Mobile GMSynth', best=CAT_BEST['synth'], nobench=True)

    # ---- effects
    for idx, k in enumerate(ekinds):
        if k in INTERNAL_FX:
            continue
        name = ename.get(k) or nb_names.get(('fx', idx)) or camel_words(k)
        e = cat_by.get(norm(name), {})
        if not e:
            for c in catalog:
                if c['id'] == 'fx-' + re.sub(r'[^a-z0-9]+', '-', name.lower()).strip('-'):
                    e = c
        cat = e.get('cat', '')
        flp = e.get('flp', '')
        if k in BASIC_FX:
            kind = 'LYNX built-in (basic)'
        elif k.startswith('pocket'):
            kind = 'FL Studio Mobile port'
        elif k in OWN_SUITE or (not flp and name in inspired and inspired[name].get('own')):
            kind = 'LYNX own engine'
        elif k in ('edison',):
            kind = 'FL port (recorder / editor slot)'
        elif k in ('waveCandy', 'visualizer', 'bigClock', 'htmlNotebook', 'tuner'):
            kind = 'FL port (visual, no sound)'
        elif k in ('controlSurface', 'xyController', 'formulaController', 'peakController'):
            kind = 'FL port (controller)'
        elif k in ('patcher', 'fruitySend'):
            kind = 'FL port (routing)'
        else:
            kind = 'FL port'
        role = ''
        if kind.startswith('FL port'):
            fl = flp or name
        elif kind == 'FL Studio Mobile port':
            fl = 'FL Studio Mobile ' + name.replace('Pocket ', '')
        else:
            fl, role = '', flp
        refs = p3_refs(name)
        best = '; '.join(refs[:4]) if refs else CAT_BEST.get(cat, '')
        it = inv_plugin(inv, ctx, 'B', name, kind, k, idx, 'fx', e, [f'effectkind::{k}'.lower(), f'"{name}"'], impl_files(k, name),
                        fl=fl, best=best, ident=eid.get(k, ''))
        if role:
            it['notes'].append('stands in for ' + role)
    for nm in ('Audio Effect Rack',):
        e = cat_by.get(norm(nm), {})
        inv_plugin(inv, ctx, 'B', nm, 'LYNX own (Live role, Patcher rack)', 'patcher', ekinds.index('patcher'), 'fx', e,
                   ['"audio effect rack"', 'rackdoc::kind::audioeffect'], ['src/core/Rack.h', 'src/ui/RackEditor.cpp'], fl='', best='Live Audio Effect Rack; Bitwig FX Layer', nobench=True)


def inv_plugin(inv, ctx, dom, name, kind, enum, idx, group, cat_entry, kws, files, fl='', best='', ident='', nobench=False):
    key = slug(name)
    if f'{dom}-{key}' in inv.items:
        key = key + '-' + enum
    it = inv.add(dom, key, name, kind, layouts='FL,Live,Simple (picker)', fl=fl, best=best, files=files, kws=kws, enum=enum)
    it['catalog'] = cat_entry.get('id', '')
    it['cat'] = cat_entry.get('cat', '')
    it['bench'] = None if nobench else (group, idx, name)
    if ident:
        it['notes'].append(f'save id "{ident}"')
    if not cat_entry:
        it['flags'].append('not-in-site-catalogue')
    if enum in NO_SOUND or 'no sound' in kind:
        it['flags'].append('no-sound')
    return it


def build_reference_plugins(inv, ctx):
    """FL natives and Live devices from the REA ledger: mapped onto LYNX items, or items of their own when LYNX has none"""
    by_norm = {}
    for it in inv.items.values():
        if it['domain'] in 'AB':
            by_norm.setdefault(norm(it['name']), it['id'])
            for f in re.split(r',\s*', it['fl_equivalent']):
                if f:
                    by_norm.setdefault(norm(f), it['id'])
    alias = {'minisynth': 'A-MiniSynth', 'fruitydrumsynthlive': 'A-DrumSynthLive', 'soundfontplayer': 'A-LYNXSoundfont',
             'luxeverb': 'B-LuxeVerb', 'fruityparametriceq2': 'B-ParametricEQ', 'fruityparametriceq': 'B-ParametricEQ',
             'pitcher': 'B-PitchCorrection', 'soundgoodizer': 'B-Maximus', 'fruityreeverb': 'B-Reeverb', 'fruityreeverb2': 'B-Reeverb2',
             'fruityvocoder': 'B-Vocoder', 'fruitysqueeze': 'B-Squeeze', 'fruitypeakcontroller': 'B-PeakController',
             'fruityformulacontroller': 'B-FormulaController', 'fruityxycontroller': 'B-XYController', 'fruityxyzcontroller': 'B-XYZController',
             'fruitystereoenhancer': 'B-StereoEnhancer', 'fruitystereoshaper': 'B-StereoShaper', 'zgameeditorvisualizer': 'B-Visualizer',
             'fruityenvelopecontroller': 'A-EnvelopeController', 'fruitykeyboardcontroller': 'A-KeyboardController',
             'fruityvoltagecontroller': 'A-VoltageController', 'fruitywrapper': 'H-vst3', 'pitchshifter': 'B-PitchShifter',
             'frequencyshifter': 'B-FrequencyShifter-flFrequencyShifter', 'fruitylimiter': 'B-FruityLimiter', 'fruitycompressor': 'B-FruityCompressor'}
    ctx['ref_alias'] = alias
    rows = ctx['ledger']
    made = {}
    for r in rows:
        area = r['area']
        if area not in ('FL native generators/effects', 'Live native instruments', 'Live native audio effects', 'Live native MIDI effects'):
            continue
        raw = re.sub(r'\s*\((generator|effect)\)$', '', r['item']).strip()
        top = raw.split(':')[0].strip()
        n = norm(top)
        target = alias.get(n) if area.startswith('FL') else None
        if target not in inv.items:
            target = None
        if area.startswith('FL') and not target:
            target = by_norm.get(n)
        if target and target in inv.items:
            r['_item'] = target
            continue
        if area.startswith('FL') and r['ta'] == 'excluded':
            continue
        dom = 'A' if ('generator' in r['item'] or 'instruments' in area) else 'B'
        if area.startswith('Live'):
            key = 'Live' + slug(top)
            if area == 'Live native MIDI effects':
                key = 'LiveMidi' + slug(top)
        else:
            key = 'FL' + slug(top)
        iid = f'{dom}-{key}'
        if iid not in inv.items:
            if area.startswith('Live'):
                kind = 'Live device' + (' (MIDI effect)' if 'MIDI effects' in area else '')
                mapped = ctx['als_map'].get(norm(top), '')
                tags = [t for t, n in LIVE_TAGS.items() if norm(n) == norm(top)]
                it = inv.add(dom, key, top + ' (Live)', kind, layouts='Live (.als import; Clip-launch)', fl='',
                             best=f'Ableton Live 12 {top} (own capture)', kws=[f'"{top.lower()}"'] + [f'"{t.lower()}"' for t in tags] + [f'<{t.lower()} ' for t in tags], files=[])
                it['live_tags'] = tags
                it['flags'].append('excluded-by-ledger' if r['ta'] == 'excluded' else '')
                it['live_tag'] = top
                if mapped:
                    it['notes'].append('imports as ' + mapped)
                    it['kind'] += ' -> LYNX ' + mapped
            else:
                it = inv.add(dom, key, top, 'FL native, no LYNX engine', layouts='FL (.flp import)', fl=top,
                             best=f'FL Studio 2026 {top}', kws=[f'"{top.lower()}"'], files=[])
                it['flags'].append('no-lynx-engine')
            made[iid] = it
        r['_item'] = iid
        inv.items[iid]['value'] = max(inv.items[iid]['value'], int(r['value']))
    # drop the Live rows that are only excluded (Max for Live, Drum Synth sub-devices...)
    for iid, it in list(made.items()):
        if 'excluded-by-ledger' in it['flags']:
            keep = any(r.get('_item') == iid and r['ta'] != 'excluded' for r in rows)
            if not keep:
                del inv.items[iid]
                for r in rows:
                    if r.get('_item') == iid:
                        r['_item'] = 'excluded'
        it['flags'] = [f for f in it['flags'] if f]


# ======================================================================================================== curated domains
def T(dom, key, name, kind, layouts, fl, best, files, kws='', areas='', ledger_re='', tier='common', depth='', notes=''):
    return dict(dom=dom, key=key, name=name, kind=kind, layouts=layouts, fl=fl, best=best, files=files.split() if files else [],
                kws=[k for k in kws.split('|') if k] if kws else [], areas=[a for a in areas.split('|') if a] if areas else [],
                ledger_re=ledger_re, tier=tier, depth=depth, notes=[notes] if notes else [])


ALL3 = 'FL,Live,Simple'
CURATED = [
    # ---------------------------------------------------------------- C windows, editors, panels
    T('C', 'playlist', 'Playlist (song arrangement)', 'main window', 'FL,Live', 'Playlist', 'Live Arrangement; Bitwig Arranger; REAPER; Studio One',
      'ui/PlaylistComponent.cpp ui/PlaylistPoints190lw ui/PlaylistRange190pa ui/PlaylistStretch190st core/PlaylistOps core/PlaylistTrackOps core/PlaylistViewOptions core/RulerGestures core/TrackHeaderGestures core/TrackHeaderLayout core/PickerSelection core/PickerDrop core/MagicLasso core/TrackMoveDrag core/PinnedTracks core/MixerRows core/TempTool core/ClipOps core/ClipHandle',
      'playlistcomponent|playlistops|playlisttrackops|"playlist', 'FL Playlist', tier='top'),
    T('C', 'channelRack', 'Channel rack + step sequencer', 'main window', 'FL', 'Channel rack', 'FL 2026 Channel rack; Bitwig Drum Machine; Maschine',
      'ui/ChannelRackComponent.cpp core/RackOps core/RackLayout core/RackFilter core/RackGroup core/RackSelection190ta core/ActivityLight core/ChannelLoops core/RackZip',
      'channelrackcomponent|rackops|rackfilter|"channel rack', 'FL Channel rack', tier='top'),
    T('C', 'channelSettings', 'Channel settings window (Sampler / Misc / Arp / Envelope tabs)', 'window', 'FL', 'Channel settings window',
      'FL 2026 Channel settings; Live Simpler', 'ui/ChannelSettings.cpp core/SamplerPage core/ChannelMiscFx core/ChannelPoly core/SamplePrecompute core/Spectrogram core/VoiceLimit',
      'channelsettings|samplerpage|channelmiscfx|channelpoly', 'FL Channel settings window', tier='top'),
    T('C', 'patterns', 'Patterns (pattern list, selector, clone / rename / insert)', 'feature', 'FL', 'Patterns menu + pattern selector', 'FL 2026',
      'core/PatternBlocks', '"pattern.|patternblocks', '', r'(?i)\bpattern(s)?\b', tier='top'),
    T('C', 'pianoRoll', 'Piano roll', 'main window', ALL3, 'Piano roll', 'FL 2026 Piano roll; Live MIDI editor; Cubase Key Editor; Bitwig',
      'ui/PianoRollComponent.cpp core/NoteEdit core/EditorGestures core/EditorPolish core/EditorFeel core/PianoKeys core/RowBands core/KeyRegions core/StackedLanes core/EventPaneSplit core/NoteNames core/NoLength',
      'pianorollcomponent|noteedit|editorgestures|"piano roll', 'FL Piano roll|FLM Piano roll', tier='top'),
    T('C', 'mixer', 'Mixer', 'main window', ALL3, 'Mixer', 'FL 2026 Mixer; Live Mixer; Studio One Console; Pro Tools Mix',
      'ui/MixerComponent.cpp ui/MixerRowsView ui/MixerBasicsCheck ui/RoutingCablesView core/MixerOps core/MixerLayout core/StripInserts core/SlotCopy core/SlotAltClick core/SecondClick core/MixSnapshots core/RoutingCables core/TrackInserts',
      'mixercomponent|mixerops|mixerlayout|"mixer', 'FL Mixer|FLM Mixer', tier='top'),
    T('C', 'browser', 'Browser (samples, presets, plugins, projects, search)', 'main window', ALL3, 'Browser',
      'FL 2026 Browser; Live Browser; Bitwig Browser; ADSR Sample Manager',
      'ui/BrowserComponent.cpp ui/BrowserQol190qi ui/BrowserQol190qiParts ui/BrowserTagsLive core/BrowserView core/BrowserCollections core/BrowserTags core/BrowserSend core/BrowserDoubleClick core/SearchIndex core/SearchQuery core/SearchService core/ProjectContents core/PreviewTempo core/UserFolders core/FolderWatcher core/SampleSimilarity',
      'browsercomponent|browserview|searchindex|searchquery|"browser', 'FL Browser|Live Browser', tier='top'),
    T('C', 'pluginPicker', 'Plugin picker + plugin database', 'window', ALL3, 'Plugin picker (F8) + Plugin database', 'FL 2026; Live browser Plugins; Bitwig',
      'ui/PluginPicker.cpp ui/PluginPickerView ui/QuickAddPalette ui/QuickPick core/PickerView core/PluginCatalog core/PluginDbFolder core/PluginDrop',
      'pluginpicker|pickerview|plugincatalog|plugindbfolder', 'FL Plugin picker / database', tier='common'),
    T('C', 'pluginWrapper', 'Plugin window and wrapper (header, presets, wrapper menu, docking)', 'window', ALL3, 'Plugin wrapper window + menu',
      'FL 2026 wrapper; Bitwig / Live device header', 'ui/PluginWindow.cpp ui/PluginHeader ui/WrapperMenu ui/PluginPresetMenu ui/GeneratorPresetMenu core/PresetCycle core/PresetMix core/PluginPresets core/EditorScale core/PinOnTop core/EditorLimit core/PluginHelp core/FixedBlock',
      'pluginwindow|pluginheader|wrappermenu|presetcycle', 'FL Plugin wrapper menu', tier='top'),
    T('C', 'nativeEditorKit', 'Native plugin editor kit (knobs, value boxes, skins, plugin art)', 'UI framework', ALL3, 'FL plugin UI conventions',
      'FabFilter / Kilohearts editor conventions', 'ui/PluginSkin.cpp ui/PluginEditors.cpp ui/PluginEditorsFx ui/ProEditorBase ui/ProEditors.cpp ui/PluginStyles ui/ControllerKnob ui/NumBox ui/InlineTypeIn ui/ModRing ui/PluginArt.inc core/ShownEffectSlot core/EffectResponse',
      'pluginskin|plugineditors|proeditor|controllerknob', '', tier='top'),
    T('C', 'controlMenu', 'Control right-click menu (link to controller, automation clip, type in value...)', 'menu', ALL3, 'Wheel / control right-click menu',
      'FL 2026; Live parameter context menu', 'ui/ValueControl.cpp core/TypedValue core/TypedNumber core/KnobWheel core/ValueMath core/LastTweaked',
      'valuecontrol|typedvalue|typednumber|knobwheel', 'FL Wheel (control right-click) menu', tier='common'),
    T('C', 'audioEditor', 'Audio editor (Edison window)', 'window', ALL3, 'Edison / sample editor', 'FL Edison; iZotope RX; Audacity; Live Sample view',
      'ui/AudioEditor.cpp ui/WaveformView ui/AudioClipboard ui/SampleProperties core/AudioEdit core/EdisonView core/SampleProps core/AudioCapture core/WarpView',
      'audioeditor|audioedit::|edisonview|sampleprops', 'FL Sample editor / Edison window', tier='common'),
    T('C', 'automation', 'Automation clips, lanes and point editing', 'editor', ALL3, 'Automation clips + event editor', 'FL 2026; Live envelopes; Bitwig; Pro Tools automation',
      'ui/AutomationUi.cpp ui/AutoLookEditor core/AutoPointEdit core/AutomationDisplay core/LaneView core/ClipLinks core/CaptureAutomation core/AutomationModes core/FlCurve core/FlCurves core/FlCurves',
      'automationui|autopointedit|automationdisplay|laneview|"automation', 'FLM Automation|BandLab Mix editor core (editing, automation, tempo/key)',
      r'(?i)automat|envelope|\bLFO\b', tier='top'),
    T('C', 'eventEditor', 'Event editor', 'window', 'FL', 'Event editor', 'FL 2026', 'ui/EventEditor.cpp core/EventEdit', 'eventeditor|eventedit', 'FL Event editor', tier='rare'),
    T('C', 'clipGrid', 'Clip grid (Session view: clips, scenes, follow actions)', 'main window', 'Live', 'Performance mode (closest)', 'Live Session view; Bitwig Clip launcher',
      'ui/ClipGridComponent.cpp core/ClipLauncher core/SessionOps core/SessionRing core/Crossfader core/SessionParts core/SessionKeys core/ClipLoopOps',
      'clipgridcomponent|cliplauncher|sessionops|"clip grid', 'Live Session view', tier='common'),
    T('C', 'detailView', 'Clip view and Device view (Live Detail View)', 'panel', 'Live', '', 'Live 12 Detail View',
      'ui/DetailView.cpp ui/ClipAudioPanel ui/ClipProperties core/DetailChain core/ClipSample core/ClipBrace core/WarpModes core/MpeTab',
      'detailview|detailchain|clipsample|clipbrace', 'Live Detail View|Live Device view (generic)', tier='common'),
    T('C', 'sessionMixer', 'Session mixer (under the clip grid)', 'panel', 'Live', '', 'Live Session mixer', 'ui/SessionMixer.cpp core/SessionMixer core/LiveFader',
      'sessionmixer|livefader', '', tier='rare'),
    T('C', 'liveArrangement', 'Clip-launch arrangement (Live-look Playlist)', 'main window', 'Live', '', 'Live 12 Arrangement view',
      'ui/LiveLook ui/LiveClipLook core/ArrangeOps core/FollowPause core/DrawMode core/LiveKeys core/LiveGrid', 'livelook|arrangeops|followpause|drawmode',
      'Live Arrangement view', tier='common'),
    T('C', 'simpleTimeline', 'Simple layout timeline and tracks', 'main window', 'Simple', 'FL Studio Mobile', 'BandLab Studio; GarageBand; FL Studio Mobile',
      'ui/SimpleWorkflow.cpp ui/SimpleLook core/SimpleTracks core/RegionLoop core/SongFade core/SignatureEdit', 'simpleworkflow|simplelook|simpletracks',
      'BandLab Mix editor core (editing, automation, tempo/key)|BandLab Tracks and track headers|FLM Audio tracks|FLM App features', tier='common'),
    T('C', 'simpleDock', 'Simple dock (instrument, keyboard, editor, effects, controls)', 'panel', 'Simple', '', 'BandLab instrument dock; GarageBand Smart Controls',
      'ui/SimpleDock.cpp ui/SimpleControlsPage core/SmartControls core/SimpleHeaderTarget core/SoundLibrary', 'simpledock|smartcontrols|soundlibrary',
      'BandLab Instruments|FLM Instruments', tier='common'),
    T('C', 'simpleDrumMachine', 'Simple Drum Machine page', 'panel', 'Simple', 'Channel rack (role)', 'BandLab Drum Machine; GarageBand Beat Sequencer',
      'ui/SimpleStepsPage core/SimpleSteps', 'simplesteps', 'BandLab Drum machine|FLM Step sequencer', tier='common'),
    T('C', 'simpleSampler', 'Simple Sampler track (pads)', 'panel', 'Simple', '', 'BandLab Sampler', 'core/SimplePads', 'simplepads', 'BandLab Sampler', tier='rare'),
    T('C', 'finishDock', 'Finish dock (one-click mastering looks, export)', 'panel', 'Simple', '', 'BandLab Mastering; LANDR', 'ui/FinishDock core/MasterLooks',
      'finishdock|masterlooks', 'BandLab Mastering', tier='rare'),
    T('C', 'tracker', 'Tracker', 'window', 'FL', '', 'Renoise; OpenMPT', 'ui/TrackerComponent.cpp core/TrackerGrid', 'trackercomponent|trackergrid', '', tier='rare'),
    T('C', 'exportDialog', 'Export window (audio, stems, MIDI, options)', 'dialog', ALL3, 'WAV rendering window', 'FL 2026 export; Live Export Audio/Video; REAPER Render',
      'ui/ExportDialog.cpp core/ExportOptions core/ExportNaming core/ExportDone core/ExportSilence core/TailSilence core/SaveExtras', 'exportdialog|exportoptions|exportnaming',
      'FL Export|Live Export|BandLab Import and export', tier='top'),
    T('C', 'settings', 'Settings window (Audio, MIDI, General, Files, Theme, Project, Info, Link, LYNX extras)', 'window', ALL3, 'Settings (F10)',
      'FL 2026 Settings; Live Preferences', 'ui/SettingsDialog.cpp ui/SettingsPages.cpp core/Preferences core/LynxExtras core/ExtrasDefaults', 'settingsdialog|settingspages|preferences|lynxextras',
      'FL Settings', tier='common'),
    T('C', 'customize', 'Customize (menus, toolbar, track headers)', 'window', ALL3, '', 'REAPER customise menus / toolbars; Cubase',
      'ui/Customise190ss ui/MenuCustomUi ui/MenuEditorPage core/MenuCustom core/ToolbarLayout', 'menucustom|toolbarlayout|customise', '', tier='rare'),
    T('C', 'toolbar', 'Main menus and toolbar (transport, tempo, time, CPU, pattern, snap)', 'main window', ALL3, 'Main menu + toolbar',
      'FL 2026; Live control bar', 'ui/Toolbar.cpp ui/ToolbarLooks.inc ui/ToolbarOverflow ui/MainComponent.cpp ui/Menus190tr.inc core/MenuMnemonic core/MenuPlacement core/Timecode core/SongStats core/MacMenuBar ui/TempoTapper',
      'toolbar|menumnemonic|timecode|"toolbar', 'FL Main menu, toolbar, shortcuts (extra)', tier='top'),
    T('C', 'workspace', 'Workspace and window management (docking, detached windows, layouts, multi-window)', 'framework', ALL3, 'FL window docking / layouts',
      'Bitwig panels; Live single window; FL 2026', 'ui/Workspace.cpp ui/WindowOwner ui/WindowPlaces ui/ToolWindow ui/LynxWindows ui/NativeChild core/Workspace core/DockingPolicy core/DockStack core/WindowFit core/EscClose',
      'workspace|windowowner|dockingpolicy|dockstack|windowfit', '', tier='top'),
    T('C', 'palette', 'Command palette / action search', 'window', ALL3, '(none; FL has Gopher chat)', 'REAPER Actions list; VS Code palette; Bitwig command palette',
      'ui/ActionSearch core/ActionSearch', 'actionsearch|"command palette', '', tier='common'),
    T('C', 'shortcuts', 'Shortcut sheet (F1) and shortcut editor', 'window', ALL3, 'Help > keyboard shortcuts', 'FL 2026; Cubase Key Commands; REAPER',
      'ui/ShortcutManager core/KeyMap core/KeyText core/OsKeys core/ModifierMap core/UndoKeys', 'shortcutmanager|keymap|keytext', '', tier='common'),
    T('C', 'toolsGuide', 'Tools guide and tour', 'window', ALL3, '(none)', 'Logic Quick Help; Live Info View + Lessons',
      'ui/ToolsGuide.cpp ui/MainToolsGuide core/ToolsGuide core/ToolsGuideCatalog ui/CoachFind ui/HowTo', 'toolsguide|coachfind|howto', '', tier='common'),
    T('C', 'startPage', 'Start page (recent projects, templates)', 'window', ALL3, 'FL start screen', 'Bitwig dashboard; Studio One start page',
      'ui/StartPage core/StartPage ui/StartFromPanel ui/ProjectPickerView', 'startpage|startfrompanel', '', tier='common'),
    T('C', 'newProject', 'New project dialog and templates picker', 'dialog', ALL3, 'File > New from template', 'Studio One; Bitwig',
      'ui/NewProjectDialog ui/SaveProjectDialog core/Templates', 'newprojectdialog|templates', 'BandLab Templates', tier='common'),
    T('C', 'hintBar', 'Hint bar and extended hints', 'panel', ALL3, 'Hint bar', 'FL 2026 hint bar; Live Info View', 'ui/HintBar ui/ExtendedHintPanel core/HintMarkup ui/Notices',
      'hintbar|hintmarkup', '', tier='common'),
    T('C', 'history', 'Undo history panel', 'window', ALL3, 'Edit > History', 'Photoshop history; Studio One history', 'ui/HistoryPanel core/History core/UndoNames ui/UndoNameText',
      'historypanel|undonames', '', tier='common'),
    T('C', 'notes', 'Notes window (project, track, insert, marker, clip notes)', 'window', ALL3, '(none)', 'REAPER SWS Notes', 'ui/NotesPanel core/ItemNotes', 'notespanel|itemnotes', '', tier='rare'),
    T('C', 'lyrics', 'Lyrics and notes panel', 'panel', 'Simple', '', 'BandLab Lyrics', 'ui/LyricsPanel core/Lyrics', 'lyricspanel|lyrics::', 'BandLab Lyrics and notes', tier='rare'),
    T('C', 'pluginManager', 'Plugin manager (folders, scan, verify)', 'window', ALL3, 'Plugin manager', 'FL 2026; Bitwig plug-in locations; REAPER',
      'ui/PluginManager ui/PluginsOffPanel ui/PluginOffTag', 'pluginmanager|pluginsoff', '', tier='common'),
    T('C', 'pluginMonitor', 'Plugin performance monitor', 'window', ALL3, 'Plugin performance monitor', 'FL 2026; REAPER Performance meter',
      'ui/PluginMonitorWindow core/PluginMonitor', 'pluginmonitor', '', tier='rare'),
    T('C', 'videoTracks', 'Video tracks and video window', 'window', 'FL', 'Fruity Video Player', 'Logic / Cubase video track; REAPER video',
      'ui/VideoTracks ui/VideoPlayerView ui/VideoMedia core/VideoTrack core/VideoTime', 'videotrack|videotime|videoplayerview', '', tier='rare'),
    T('C', 'touchKeyboard', 'Touch keyboard', 'window', ALL3, 'Touch keyboard', 'FL 2026', 'ui/TouchKeyboard core/TouchKeyboard', 'touchkeyboard', '', tier='rare'),
    T('C', 'loopBrowser', 'Loop browser and loop starter', 'panel', ALL3, 'Loop starter', 'BandLab Looper / loop packs; GarageBand Apple Loops',
      'ui/LoopBrowserPanel ui/LoopBrowserParts ui/LoopStarterWindow ui/LoopInfo core/LoopKeywords core/LoopStarter core/FactoryLoops', 'loopbrowser|loopstarter|loopkeywords',
      'BandLab Looper', tier='common'),
    T('C', 'recentDownloads', 'Recent downloads panel', 'panel', ALL3, '(none)', 'Splice desktop', 'ui/RecentDownloads', 'recentdownloads', '', tier='rare'),
    T('C', 'demoMode', 'Demo mode', 'mode', ALL3, '(none)', '', 'ui/DemoMode', 'demomode', '', tier='rare'),
    T('C', 'scriptPanel', 'Script panel (Python scripts for the Piano roll and Edison)', 'window', 'FL', 'Piano roll / Edison scripts', 'FL 2026 scripting; REAPER ReaScript',
      'ui/ScriptPanel ui/PianoRollScripts core/PianoRollScript core/EdisonScript core/Python core/ScriptDialog core/ScriptDialogPy', 'scriptpanel|pianorollscript|edisonscript|pocketpy', '', tier='rare'),
    # ---------------------------------------------------------------- D tools and smart features
    T('D', 'stems', 'Stem separation (extract stems)', 'smart tool', ALL3, 'Stem separator (FL 2025+)',
      'HT-Demucs v4 (ft); BS-RoFormer / Mel-Band RoFormer; RipX DAW; Logic Stem Splitter; Live 12.3 stems; UVR5',
      'core/StemSplit ui/StemExtract ui/OnnxRuntime', 'stemsplit|stemextract|"extract stems', '', r'(?i)\bstem', tier='top', depth='deep'),
    T('D', 'audioToMidi', 'Audio to MIDI (melody, harmony, drums)', 'smart tool', ALL3, 'Edison convert to score (partial)', 'Melodyne 5; Spotify Basic Pitch; Live Convert to MIDI',
      'core/AudioToMidi ui/AudioToMidi ui/BasicPitchSession', 'audiotomidi|basicpitch|"convert to midi', '', r'(?i)convert (melody|harmony|drums)', tier='common', depth='deep'),
    T('D', 'analyseSample', 'Analyse sample (BPM, key, length, loudness, audio from a link)', 'smart tool', ALL3, '(none)', 'Mixed In Key; Essentia; KeyFinder; Youlean',
      'core/SampleAnalysis ui/AnalyseSample', 'sampleanalysis|analysesample', '', tier='common'),
    T('D', 'tempoDetect', 'Tempo detection (audio clip / sample)', 'smart tool', ALL3, 'Detect tempo', 'Live auto-warp tempo; Logic Smart Tempo; librosa / madmom beat trackers',
      'core/TempoDetect core/TempoDialog ui/TempoDetectionDialog', 'tempodetect|tempodialog', '', r'(?i)detect tempo|tempo detect', tier='common'),
    T('D', 'keyDetect', 'Key and scale detection', 'smart tool', ALL3, 'Scale highlighting > Automatic', 'Mixed In Key; Live 12 scale detection; Essentia key',
      'core/KeyGuess core/ScaleDetect core/LoopAnalysis core/KeyFollow', 'keyguess|scaledetect|loopanalysis|keyfollow', '', tier='common'),
    T('D', 'warp', 'Warp markers, auto-warp and stretch from the Playlist', 'smart tool', 'FL,Live', 'Newtime / audio clip stretch', 'Live warping; Logic Flex Time; Melodyne tempo',
      'core/AutoWarp core/WarpEdit core/WarpTools core/ClipWarp core/StretchGrip', 'autowarp|warpedit|warptools|clipwarp', 'Live Tempo and warp markers', r'(?i)\bwarp', tier='common', depth='deep'),
    T('D', 'smartTempo', 'Smart Tempo (tempo follows a recording)', 'smart tool', ALL3, '(none)', 'Logic Smart Tempo; Live Tempo Follower', 'core/SmartTempo ui/SmartTempo190pf',
      'smarttempo', '', tier='rare'),
    T('D', 'quantize', 'Quantize (quick quantize, templates, live quantize)', 'note tool', ALL3, 'Quantizer', 'FL 2026; Live Quantize; Cubase iQ',
      'core/TransportEdit core/PianoRollTools', 'quantiz', '', r'(?i)quanti[sz]', tier='top'),
    T('D', 'arpeggiate', 'Arpeggiator tool (Piano roll)', 'note tool', ALL3, 'Arpeggiator (Piano roll tool)', 'FL 2026; Live Arpeggiate tool', 'core/NoteTools ui/NoteToolDialogs.cpp',
      '"arpeggiat|pianoroll.arpeggiate', '', r'(?i)arpeggi', tier='common'),
    T('D', 'channelArp', 'Channel arpeggiator (Channel settings)', 'note processor', 'FL', 'Channel settings > Arp', 'FL 2026; Live Arpeggiator; Cubase Arpache',
      'core/Arpeggiator core/FlArpeggiator', 'arpeggiator', '', tier='common'),
    T('D', 'chop', 'Chopper', 'note tool', ALL3, 'Chopper', 'FL 2026', 'core/PianoRollTools', 'chopper|pianoroll.chop', '', r'(?i)\bchop', tier='common'),
    T('D', 'strum', 'Strumizer', 'note tool', ALL3, 'Strumizer', 'FL 2026; Live Strum', 'core/NoteTools', 'strumiz|pianoroll.strum|"strum', '', r'(?i)\bstrum', tier='common'),
    T('D', 'randomize', 'Randomizer', 'note tool', ALL3, 'Randomizer', 'FL 2026; Live Seed / Rhythm generators', 'core/NoteTools', 'randomi', '', r'(?i)randomi[sz]', tier='common'),
    T('D', 'riffMachine', 'Riff machine', 'note tool', 'FL', 'Riff machine', 'FL 2026', 'core/PianoRollTools', 'riffmachine|riff machine', '', r'(?i)riff', tier='rare'),
    T('D', 'flam', 'Flam', 'note tool', 'FL', 'Flam', 'FL 2026', 'core/PianoRollTools', 'flam', '', r'(?i)\bflam', tier='rare'),
    T('D', 'clawMachine', 'Claw machine', 'note tool', 'FL', 'Claw machine', 'FL 2026', 'core/PianoRollTools', 'claw', '', r'(?i)\bclaw', tier='rare'),
    T('D', 'lfoTool', 'LFO tool (Piano roll)', 'note tool', 'FL', 'LFO tool', 'FL 2026', 'core/PianoRollTools', 'pianoroll.lfo|lfo tool', '', r'(?i)\bLFO tool', tier='rare'),
    T('D', 'articulator', 'Articulator', 'note tool', 'FL', 'Articulator', 'FL 2026', 'ui/ArticulatorTools', 'articulat', '', r'(?i)articulat', tier='rare'),
    T('D', 'limitTool', 'Limit tool', 'note tool', 'FL', 'Limit', 'FL 2026', 'core/NoteTools', 'pianoroll.limit|"limit', '', r'(?i)^limit\b', tier='rare'),
    T('D', 'scaleLevels', 'Scale levels', 'note tool', 'FL', 'Scale levels', 'FL 2026; Live Velocity Shaper', 'core/NoteTools', 'scalelevels|scale levels', '', r'(?i)scale levels', tier='rare'),
    T('D', 'flip', 'Flip', 'note tool', 'FL', 'Flip', 'FL 2026', 'core/NoteTools', 'pianoroll.flip|"flip', '', r'(?i)\bflip', tier='rare'),
    T('D', 'chordTools', 'Chord tools (Chord progression, Chord helper, Chord lane, chord detection)', 'smart tool', ALL3, 'Chord progression tool + chord detection',
      'Scaler 3; Captain Chords; Cubase Chord Track; Logic Chord Track', 'core/ChordLane core/ChordLaneOps core/ChordStrip core/ChordReadout core/ModalHelper ui/ChordHelper ui/ChordStripView ui/ChordLane190pf',
      'chordlane|chordstrip|chordreadout|chordhelper|modalhelper', '', r'(?i)\bchord', tier='common'),
    T('D', 'scaleTools', 'Scale highlighting, snap to scale, key regions', 'smart tool', ALL3, 'Scale highlighting', 'Live 12 Scale Mode; Cubase; Logic',
      'core/ScaleSnap core/LiveScales core/LiveScaleControl core/ScaleKeys', 'scalesnap|livescales|scalekeys', '', r'(?i)\bscale\b(?! levels)', tier='common'),
    T('D', 'midiTools', 'MIDI Tools (generators and transformations, Euclidean)', 'smart tool', 'Live,FL', '(none)', 'Live 12 MIDI Tools; Bitwig Operators',
      'core/MidiTools core/MidiGenerate core/MidiGenerateOptions ui/MidiToolsPanel', 'miditools|midigenerate', 'Live MIDI Tools', tier='common'),
    T('D', 'noteProbability', 'Note chance, conditions and repeats', 'smart tool', ALL3, 'Note repeat (graph lane)', 'Live 12 probability; Bitwig operators; Logic chance',
      'core/NoteChance core/NoteConditions core/NoteRepeat', 'notechance|noteconditions|noterepeat', '', r'(?i)probabil|chance|repeat', tier='common'),
    T('D', 'groove', 'Groove pool and swing', 'smart tool', 'FL,Live', 'Swing (mixer / channel)', 'Live Groove Pool; Logic groove templates',
      'core/Groove core/GrooveAudio ui/GroovePoolComponent', 'groove', 'Live Groove pool', r'(?i)groove|swing', tier='common'),
    T('D', 'consolidate', 'Consolidate, render to audio, burn MIDI', 'smart tool', ALL3, 'Consolidate / Render to audio / Burn MIDI',
      'Live Freeze & Flatten / Bounce to new track; Pro Tools commit', 'core/QuickRender core/ChannelBurn', 'quickrender|channelburn|consolidat', '', r'(?i)consolidat|render to|burn', tier='common'),
    T('D', 'freeze', 'Freeze and flatten', 'smart tool', 'Live,FL', '(none: FL has none)', 'Live Freeze; Cubase / REAPER freeze', '!core/QuickRender', 'freezetrack|"freeze|flatten', 'Live Freeze', r'(?i)freez|flatten', tier='common'),
    T('D', 'edisonTools', 'Audio editor tools (Edison tool forms: amp, EQ, normalize, declick, noise, blur, stretch, convolve...)', 'smart tool', ALL3,
      'Edison tools', 'iZotope RX 11; Audacity; Sound Forge', 'core/AudioEditTools ui/AudioEditorTools', 'audioedittools|audioeditortools', 'FL Edison tool dialogs', tier='common'),
    T('D', 'slicing', 'Slicing and transients (auto-slicer, slice tool, split at silence, tab to transient)', 'smart tool', ALL3, 'Auto-slicer / Slice tool',
      'Live Slice to MIDI; Pro Tools Beat Detective; Logic Flex', 'core/Slicer core/FlAutoSlicer core/SliceExtras core/StripSilence core/TransientNav', 'slicer|autoslicer|sliceextras|stripsilence|transientnav',
      '', r'(?i)slic|transient|silence', tier='common'),
    T('D', 'autoSampler', 'Create DirectWave instrument (auto-sampler)', 'smart tool', 'FL', 'Create DirectWave instrument', 'Logic Auto Sampler; SampleRobot',
      'core/AutoSampler ui/AutoSamplerDialog', 'autosampler', '', tier='rare'),
    T('D', 'patcherize', 'Patcherize (channel / slots to a Patcher)', 'smart tool', 'FL', 'Patcherize', 'FL 2026', 'core/Patcherize', 'patcherize', '', tier='rare'),
    T('D', 'polyEdit', 'Edit notes (polyphonic) of chords and audio', 'smart tool', ALL3, '(none)', 'Melodyne 5 DNA; RipX', 'core/PolyEdit ui/PolyEditor.cpp',
      'polyedit|polyeditor', '', tier='rare', depth='standard', notes='polyphonic audio only where patents clear (owner rule)'),
    T('D', 'cleanVoice', 'Clean voice (one-button vocal clean-up)', 'smart tool', ALL3, '(none)', 'iZotope RX Voice De-noise; Adobe Enhance Speech', 'core/CleanVoice ui/CleanVoiceMenu',
      'cleanvoice', '', tier='rare'),
    T('D', 'mastering', 'Master / reference match (mastering assistant)', 'smart tool', ALL3, 'File > Export > Master (FL 2026)', 'iZotope Ozone 11; LANDR; BandLab Mastering',
      'core/Mastering core/ReferenceMatch ui/ReferenceMatchPanel', 'mastering|referencematch', 'BandLab Mastering', r'(?i)master', tier='common'),
    T('D', 'adr', 'ADR and dialogue alignment', 'smart tool', 'FL', '(none)', 'Synchro Arts VocAlign; Pro Tools ADR', 'core/Adr core/DialogueAlign ui/AdrWindow',
      'dialoguealign|adrwindow|adr::', '', tier='rare'),
    T('D', 'speech', 'Speech synthesizer', 'smart tool', 'FL', 'Edison speech synthesizer', 'FL 2026 Edison TTS', 'core/Speech core/SpeechRules ui/SpeechDialog',
      'speechdialog|speech::|speechrules', '', tier='rare'),
    T('D', 'sections', 'Sections lane (arrangement sections)', 'smart tool', 'Simple,FL', '(none)', 'Studio One Arranger; Bitwig Arranger; Cubase Arranger',
      'core/Sections core/SectionOps ui/SectionsLane190ol', 'sectionops|sectionslane|sections::', '', tier='common'),
    T('D', 'trackVersions', 'Track versions', 'smart tool', 'FL', '(none)', 'Pro Tools playlists; Studio One track versions', 'core/TrackVersions ui/VersionsPanel',
      'trackversions|versionspanel', '', tier='rare'),
    T('D', 'rangeEdit', 'Range edits on chosen tracks', 'smart tool', 'FL', '(none)', 'REAPER razor edits', 'core/RangeEdit', 'rangeedit', '', tier='rare'),
    T('D', 'performanceMode', 'Performance mode', 'smart tool', 'FL', 'Performance mode', 'FL 2026; Live Session view', 'core/Performance', 'performance::|performancemode', '', r'(?i)performance mode', tier='rare'),
    T('D', 'hotSwap', 'Hot-swap', 'smart tool', 'Live', '(none)', 'Live Hot-Swap', 'core/HotSwap', 'hotswap', '', tier='rare'),
    T('D', 'autoLook', 'Auto colour / icon rules', 'smart tool', ALL3, '(none)', 'REAPER SWS Auto Color', 'core/AutoLook ui/AutoLookEditor', 'autolook', '', tier='rare'),
    T('D', 'tempoTapper', 'Tempo tapper', 'tool window', ALL3, 'Tempo tapper', 'FL 2026', 'ui/TempoTapper', 'tempotapper', '', tier='rare'),
    T('D', 'ara', 'ARA 2 editing on audio clips (Melodyne etc.)', 'hosting feature', 'FL', '(none in FL 2026)', 'Studio One / Cubase / Logic ARA 2',
      'core/AraLink core/AraRegions engine/AraHost ui/AraMenu', 'aralink|araregions|arahost', '', tier='rare', depth='standard'),
    # ---------------------------------------------------------------- E engine and sound
    T('E', 'summing', 'Summing, gain staging and headroom (float path, master soft clip)', 'engine', ALL3, 'FL mixer summing', 'FL 2026 render (null); Live; REAPER (64-bit mix)',
      'core/RackRenderer core/SoftClip engine/ChannelRackProcessor', 'rackrenderer|softclip|channelrackprocessor', '', tier='top', depth='deep'),
    T('E', 'panLaws', 'Pan laws (FL circular / triangular, wrapper, Live constant power)', 'engine', ALL3, 'FL pan law settings', 'FL 2026; Live 12; Pro Tools -3 dB',
      'core/LiveFader core/StereoFx', 'panlaw|pan law', '', r'(?i)pan law', tier='common'),
    T('E', 'resampling', 'Resampling and interpolation (sampler pitch, sample-rate conversion, HQ export)', 'engine', ALL3, 'Resampling quality (export / live)',
      'FL sinc kernels; r8brain / SoX VHQ; Live HQ', 'core/FlResampler engine/SamplerPitch190udTest.cpp', 'flresampler|resampl|interpolat', '', r'(?i)resampl|interpolat', tier='top', depth='deep'),
    T('E', 'timeStretch', 'Time-stretch and warp algorithms', 'engine', ALL3, 'Audio clip stretch modes (e2, Resample, ...)', 'Live Complex Pro; zplane élastique Pro; Melodyne; Rubber Band R3',
      'core/TimeStretch core/WarpEngines core/WarpModes core/StretchDefer engine/TempoStretch190unTest.cpp', 'timestretch|warpengines|warpmodes|stretchdefer|signalsmith', '',
      r'(?i)stretch|warp mode', tier='top', depth='deep'),
    T('E', 'pdc', 'Latency compensation (PDC) and latency-aware transport', 'engine', ALL3, 'PDC', 'FL 2026; REAPER; Live (with sends)', 'core/Pdc core/LatencyTransport core/FixedBlock',
      'pdc::|latencytransport|"pdc|delay compensation', '', r'(?i)latenc|PDC|compensat', tier='top', depth='deep'),
    T('E', 'automationEngine', 'Automation playback (smoothing, sample accuracy, write modes)', 'engine', ALL3, 'FL automation playback', 'FL 2026; Bitwig sample-accurate modulation',
      'core/AutomationModes core/RackAutomation engine/TimedParameters core/EngineParams', 'automationmodes|rackautomation|timedparameters', '', tier='top', depth='deep'),
    T('E', 'exportParity', 'Export = playback (offline vs real-time, warm-up, tails)', 'engine', ALL3, 'FL export', 'FL 2026 / Live render nulls',
      'engine/Exporter engine/ExportParityTest.cpp engine/RenderAgainTest.cpp engine/RenderStream core/PluginWarmup', 'exporter|exportparity|renderagain|pluginwarmup', '', tier='top', depth='deep'),
    T('E', 'dither', 'Dither and noise shaping', 'engine', ALL3, 'Export dither', 'iZotope MBIT+; POW-r', 'core/Dither', 'dither', '', r'(?i)dither', tier='common'),
    T('E', 'determinism', 'Determinism (bit-identical renders, block-size and thread independence)', 'engine', ALL3, '', 'REAPER render determinism',
      'engine/Determinism190poTest.cpp', 'determinism|bit-identical|hash', '', tier='common'),
    T('E', 'renderAhead', 'Render-ahead (anticipative processing)', 'engine', ALL3, '(none)', 'REAPER anticipative FX; Bitwig', 'core/RenderAhead core/HostTimelineScope',
      'renderahead', '', tier='common'),
    T('E', 'threading', 'Threading and scheduling (worker pool, audio thread, background jobs)', 'engine', ALL3, 'FL multi-core', 'REAPER; Bitwig; Live',
      'core/WorkerPool core/Scheduler core/SerialJobs core/SnapshotExchange core/StateHandoff', 'workerpool|scheduler|serialjobs|snapshotexchange', '', tier='top'),
    T('E', 'smartDisable', 'Smart disable (idle effects and generators sleep)', 'engine', ALL3, 'Smart disable', 'FL 2026; Bitwig sleep', 'core/GeneratorSmartDisable core/SmartDisableTip',
      'smartdisable|smart disable', '', r'(?i)smart disable', tier='common'),
    T('E', 'denormals', 'Denormal and NaN safety', 'engine', ALL3, '', 'every DAW', 'core/Denormals', 'denormal|flushtozero|nan', '', tier='common'),
    T('E', 'voices', 'Voices: polyphony, mono / porta / slide, held notes', 'engine', ALL3, 'Channel polyphony / slide notes', 'FL 2026; Live voice handling',
      'core/VoiceLimit core/ChannelPoly core/HeldNotes core/HostSlide core/StepSlide', 'voicelimit|channelpoly|heldnotes|hostslide', '', r'(?i)polyphon|porta|slide', tier='common'),
    T('E', 'noteTiming', 'Note timing and scheduling accuracy (sample offsets, swing, tempo changes)', 'engine', ALL3, 'FL PPQ timing', 'every DAW (sample-accurate)',
      'core/Scheduler core/TempoMap', 'scheduler|tempomap', '', tier='top', depth='deep'),
    T('E', 'tempoMap', 'Tempo map, tempo markers and time signatures', 'engine', ALL3, 'Tempo automation / time signatures', 'Live; Cubase tempo track',
      'core/TempoMap core/TempoMarkers core/SignatureEdit core/SongWrap', 'tempomap|tempomarkers|signatureedit', '', r'(?i)tempo|time signature', tier='common'),
    T('E', 'routing', 'Routing: sends, sidechain, hardware outputs, audio input through the mixer', 'engine', ALL3, 'Mixer routing / sidechain', 'FL 2026; Live; Bitwig',
      'core/HardwareOutput core/LiveInput core/MixerOps', 'hardwareoutput|liveinput|sidechain', '', r'(?i)route|routing|sidechain|send', tier='top'),
    T('E', 'meters', 'Meters and loudness (peak, RMS, LUFS, true peak, correlation)', 'engine', ALL3, 'Mixer meters / Wave Candy', 'Youlean; iZotope Insight; EBU R128 test set',
      'core/Meters core/MeterBallistics core/MeterScale core/Loudness core/MasterLoudness', 'meterballistics|meterscale|loudness|lufs', '', r'(?i)meter|loudness|LUFS', tier='top', depth='deep'),
    T('E', 'overload', 'Overload protection, dropouts and real-time health', 'engine', ALL3, 'Safe overloads', 'FL 2026; REAPER', 'core/OverloadGuard core/Dropouts core/RtStats',
      'overloadguard|dropouts|rtstats', '', r'(?i)overload|underrun|dropout', tier='common'),
    T('E', 'streaming', 'Sample streaming, caches and prefetch', 'engine', ALL3, 'FL disk streaming', 'Kontakt DFD; Live', 'engine/StreamPrefetcher core/WaveAnalysis core/CacheBudget core/SampleFiles',
      'streamprefetcher|waveanalysis|cachebudget', '', tier='common'),
    T('E', 'mpe', 'MPE and per-note expression', 'engine', ALL3, 'FL MPE (wrapper)', 'Bitwig; Live 12 MPE', 'core/Mpe core/NoteCurves core/MpeTab engine/Vst3NoteTuning core/HostNotePitch',
      'mpe|notecurves|notetuning', '', r'(?i)\bMPE', tier='rare'),
    T('E', 'fades', 'Clip fades, crossfades and declick', 'engine', ALL3, 'Audio clip fades / declick', 'Pro Tools fades; REAPER', 'core/FadeDefaults ui/DeleteFade', 'fadedefaults|crossfade|declick', '',
      r'(?i)fade', tier='common'),
    T('E', 'oversampling', 'Oversampling building blocks (half-band, per effect)', 'engine', ALL3, '', 'FabFilter oversampling; JUCE dsp', 'core/HalfBandBlock', 'halfband|oversampl', '', tier='rare'),
    T('E', 'contentShare', 'Shared loaded content (samples shared between instances)', 'engine', ALL3, '', 'Kontakt purge', 'core/ContentShare engine/ShareMemoryTest.cpp', 'contentshare|sharememory', '', tier='rare'),
    # ---------------------------------------------------------------- F recording and I/O
    T('F', 'asio', 'ASIO (Windows)', 'audio backend', ALL3, 'FL Studio ASIO / ASIO drivers', 'FL ASIO; ASIO4ALL; Live', 'engine/DllAsioDevice scripts/build-lynx-asio.sh', 'asio', '', tier='top', depth='deep'),
    T('F', 'wasapi', 'WASAPI (Windows)', 'audio backend', ALL3, 'Primary sound driver / WASAPI', 'Live; REAPER', '', 'wasapi', '', tier='common'),
    T('F', 'coreAudio', 'Core Audio (macOS)', 'audio backend', ALL3, 'FL for Mac Core Audio', 'Logic; Live', '', 'coreaudio', '', tier='common'),
    T('F', 'pipewire', 'PipeWire (Linux)', 'audio backend', ALL3, '(none: no Linux FL)', 'Bitwig Linux; REAPER Linux', 'engine/PipeWireDevice core/PipeWireOrder', 'pipewire', '', tier='common'),
    T('F', 'jackAlsa', 'JACK and ALSA (Linux)', 'audio backend', ALL3, '(none)', 'Bitwig; REAPER; Ardour', '', 'jack|alsa', '', tier='rare'),
    T('F', 'deviceSetup', 'Audio device setup, first-start check, device loss and hot-plug', 'I/O', ALL3, 'Settings > Audio', 'Live / FL device handling',
      'core/AudioCheck ui/AudioCheck ui/SetupWizard core/DeviceLoss engine/DeviceGuard engine/StandInAudioDevice engine/DeviceChangeTest.cpp ui/WindowAudio', 'audiocheck|deviceloss|deviceguard|setupwizard',
      '', r'(?i)audio device|driver|buffer', tier='top'),
    T('F', 'audioRecording', 'Audio recording (inputs, armed inserts, takes)', 'recording', ALL3, 'Recording to Playlist / Edison', 'Pro Tools; Live; Logic',
      'core/TakeRecording engine/InsertRecord190ubTest.cpp core/LiveRecordView core/OneClickRec', 'takerecording|insertrecord|liverecordview|oneclickrec', 'BandLab Recording|GarageBand Recording',
      r'(?i)\brecord|\brec\b', tier='top', depth='deep'),
    T('F', 'punchLoop', 'Punch in/out and loop recording', 'recording', ALL3, 'Punch / loop record', 'Pro Tools; Cubase cycle record', 'core/RecordLoop', 'recordloop|punch', '',
      r'(?i)punch|loop record', tier='common'),
    T('F', 'comping', 'Take lanes and comping', 'recording', 'FL,Live', 'Take lanes (FL 2024+)', 'Logic Quick Swipe Comping; Live 12 comping; Cubase', 'core/Comping core/TakeCleanup',
      'comping|takecleanup|take lane', '', r'(?i)\bcomp(ing)?\b|take', tier='common'),
    T('F', 'countIn', 'Count-in, wait for input, blend', 'recording', ALL3, 'Countdown before recording', 'every DAW', 'core/CountIn', 'countin|count-in', '', tier='common'),
    T('F', 'monitoring', 'Input monitoring and low-latency recording', 'recording', ALL3, 'Mixer input monitoring', 'Pro Tools low latency; Logic', 'core/LowLatency',
      'lowlatency|inputmonitoring|monitoring', '', r'(?i)monitor', tier='common'),
    T('F', 'midiInput', 'MIDI input and note recording', 'I/O', ALL3, 'MIDI settings + recording notes', 'every DAW', 'core/Recorder core/LiveNote core/PedalHold engine/ControllerIo engine/MidiHotplugTest.cpp',
      'recorder|livenote|pedalhold|controllerio|midihotplug', '', r'(?i)\bMIDI (input|in)\b', tier='top'),
    T('F', 'midiOutPort', 'MIDI output ports', 'I/O', ALL3, 'MIDI output', 'every DAW', 'engine/MidiOutPortTest.cpp core/MidiOut', 'midioutport', '', tier='rare'),
    T('F', 'stepEdit', 'Step edit', 'recording', 'FL', 'Step edit', 'FL 2026; Cubase step input', 'core/StepEdit', 'stepedit', '', tier='rare'),
    T('F', 'captureMidi', 'Capture MIDI / capture automation', 'recording', ALL3, '(none)', 'Live Capture MIDI; Logic capture', 'core/CaptureAutomation', 'capturemidi|captureautomation', '', tier='common'),
    T('F', 'controllers', 'MIDI controllers (profiles, control surfaces, session ring)', 'I/O', ALL3, 'MIDI scripting / controller support', 'Live control surfaces; Bitwig controller API',
      'core/ControllerProfile core/ControllerSession core/ControllerProfilesData ui/ControllerBridge ui/Controllers164.cpp', 'controllerprofile|controllersession|lynxctl', '', tier='common'),
    T('F', 'midiLearn', 'MIDI learn / link to controller / multilink / map mode', 'I/O', ALL3, 'Link to controller, Multilink', 'Live MIDI Map Mode; Bitwig',
      'core/LinkFormula core/Multilink core/RemoteMap ui/MapMode', 'linkformula|multilink|remotemap|mapmode', 'FL MIDI link / remote control|Live MIDI / key mapping', tier='top'),
    T('F', 'midiSync', 'MIDI clock / MTC sync', 'I/O', ALL3, 'MIDI sync', 'Live; Logic', 'core/MidiSync engine/MidiSyncIo', 'midisync', '', tier='rare'),
    T('F', 'abletonLink', 'Ableton Link', 'I/O', ALL3, 'Ableton Link (FL 2024+)', 'Live Link', 'engine/AbletonLink core/LinkSync', 'abletonlink|linksync', 'Live Link', tier='common'),
    T('F', 'metronome', 'Metronome', 'I/O', ALL3, 'Metronome', 'every DAW', 'engine/Metronome core/MetronomeVoice', 'metronome', 'BandLab Tuner and metronome', tier='top'),
    T('F', 'typingKeyboard', 'Typing keyboard to piano', 'I/O', ALL3, 'Typing keyboard to piano', 'Live computer MIDI keyboard; FL', '!core/KeyMap', 'typingpiano|typing keyboard|typingpianonote|typinglayout', '', tier='top'),
    T('F', 'touchGamepad', 'Touch input and gamepad', 'I/O', ALL3, 'Touch keyboard', 'FL Studio Mobile; BandLab', 'core/TouchGestures core/GamepadMap ui/TouchInput ui/GamepadInput',
      'touchgestures|gamepad', '', tier='rare'),
    T('F', 'hardwareIO', 'Hardware outputs and hardware insert', 'I/O', ALL3, 'Audio output target', 'Pro Tools H/W Insert; Live External Audio Effect',
      'core/HardwareOutput core/HardwareInsert', 'hardwareinsert|hardwareoutput', '', tier='rare'),
    T('F', 'dvs', 'Digital vinyl control (DVS)', 'I/O', 'FL', 'Fruity Scratcher (role)', 'Serato DVS', 'core/Dvs', 'dvs', '', tier='rare'),
    T('F', 'tuner', 'Tuner (Simple top bar)', 'I/O', 'Simple', 'Tuner plugin', 'BandLab tuner', 'core/SimpleTuner ui/SimpleTuner', 'simpletuner', 'BandLab Tuner and metronome', tier='rare'),
    # ---------------------------------------------------------------- G formats
    T('G', 'lynx', 'LYNX project (.lynx) save / load', 'native format', ALL3, '.flp (role)', 'every DAW (round trip, forward compatibility)',
      'engine/ProjectFile engine/SafeWrite', 'projectfile|".lynx|safewrite', '', tier='top', depth='deep'),
    T('G', 'lynxDowngrade', 'Save a copy for an older LYNX', 'native format', ALL3, '(none)', '', 'engine/ProjectDowngrade', 'projectdowngrade|downgrade', '', tier='rare'),
    T('G', 'flpImport', 'FL Studio project import (.flp)', 'import', 'FL', '.flp', 'FL 2026 itself (render match)', 'core/FlpImport flp/Flp.cpp core/FlPluginDb core/FlWrapper',
      'flpimport|flp::parseproject|importflp', '', tier='top', depth='deep'),
    T('G', 'flpExport', 'FL Studio project export (.flp)', 'export', 'FL', '.flp', 'FL 2026 itself (opens and sounds the same)', 'core/FlpExport flp/FlpWrite.cpp core/FlStateWrite engine/FlStudioExport ui/FlStudioExportDialog',
      'flpexport|flpwrite|flstudioexport', '', tier='common', depth='standard'),
    T('G', 'alsImport', 'Ableton Live set import (.als)', 'import', 'Live', '.als', 'Live 12 itself (render match)', 'core/AlsImport core/AlsDevices core/Gzip core/XmlLite core/AlsSkeleton',
      'alsimport|importals', 'Live own technologies and formats', r'(?i)\.als read', tier='common', depth='deep'),
    T('G', 'alsExport', 'Ableton Live set export (.als)', 'export', 'Live', '.als', 'Live 12 itself', 'core/AlsExport ui/AlsExportDialog', 'alsexport', '', r'(?i)\.als write', tier='common'),
    T('G', 'dawproject', 'DAWproject import / export', 'import/export', ALL3, '(none)', 'Bitwig / Studio One / Cubase DAWproject', 'core/DawProject core/ZipLite ui/DawProjectExport',
      'dawproject', '', tier='common'),
    T('G', 'flm', 'FL Studio Mobile project (.flm) import / save a copy', 'import/export', 'Simple,FL', '.flm', 'FL Studio Mobile itself', 'core/FlmImport core/FlmExport core/FlmFormat ui/FlmExportDialog',
      'flmimport|flmexport|flmformat', 'FLM .flm format fields', tier='common'),
    T('G', 'lmms', 'LMMS project import (.mmp / .mmpz)', 'import', ALL3, '(none)', 'LMMS itself', 'core/LmmsImport', 'lmmsimport|".mmp', '', tier='rare'),
    T('G', 'band', 'GarageBand project import (.band)', 'import', ALL3, '(none)', 'GarageBand itself', 'core/BandImport core/BandFormat', 'bandimport|bandformat', 'GarageBand file interop', tier='rare'),
    T('G', 'blx', 'BandLab project import (.blx)', 'import', 'Simple', '(none)', 'BandLab itself', 'core/BlxImport', 'blximport', 'BandLab Import and export', tier='rare'),
    T('G', 'modules', 'Tracker modules import (.mod / .xm / .it / .s3m)', 'import', 'FL', 'FL module import', 'OpenMPT', 'core/ModuleImport', 'moduleimport', '', tier='rare'),
    T('G', 'midiImport', 'MIDI file import', 'import', ALL3, 'Import MIDI file', 'every DAW', 'core/MidiImport engine/MidiFileIo core/MidiDrop', 'midiimport|midifileio|mididrop', '', tier='top'),
    T('G', 'midiExport', 'MIDI file export and MIDI clipboard', 'export', ALL3, 'Export MIDI file', 'every DAW', 'engine/MidiFileIo ui/MidiClipboard engine/CrossClipboard core/CrossPaste core/OsPaste',
      'midiclipboard|crossclipboard|crosspaste|ospaste|exportmidi', '', tier='common'),
    T('G', 'trackImport', 'Import tracks from another project', 'import', ALL3, '(none)', 'Pro Tools Import Session Data; Cubase', 'core/TrackImport ui/TrackImportDialog', 'trackimport', '', tier='rare'),
    T('G', 'audioDecode', 'Audio file decoding (WAV, AIFF, FLAC, MP3, OGG, M4A/AAC, WavPack, NCW)', 'import', ALL3, 'FL sample formats', 'every DAW; libsndfile',
      'core/Mp3Decoder core/OggVorbis core/WavPack core/Ncw engine/Mp3Format engine/WavPackFormat engine/NcwFormat engine/MediaPack', 'mp3decoder|oggvorbis|wavpack|ncw', '', tier='top'),
    T('G', 'audioExport', 'Audio export formats (WAV, MP3, FLAC, OGG, AAC) and stems', 'export', ALL3, 'WAV / MP3 / FLAC / OGG export, split mixer tracks', 'FL 2026; REAPER render',
      'core/Mp3Encoder engine/AacEncoder core/ExportBundle', 'mp3encoder|aacencoder|exportbundle|stems', '', r'(?i)split mixer|stems?\b|mp3|flac|ogg', tier='top', depth='deep'),
    T('G', 'samplerFormats', 'Sampler instruments (SF2/SF3, SFZ, GIG, NKI, DirectWave programs)', 'import', ALL3, 'Fruity Soundfont Player / DirectWave import', 'Kontakt; Sforzando; Decent Sampler',
      'core/SoundFont core/SoundFontProgram core/Sfz core/GigFile core/KontaktFile core/SamplerImport ui/SamplerImportUi', 'soundfontprogram|sfz|gigfile|kontaktfile|samplerimport', '', tier='common'),
    T('G', 'presets', 'Presets (.fst, .lynxpreset, Live .adg / .adv, VST .fxp / .fxb / .vstpreset)', 'import/export', ALL3, '.fst presets', 'every DAW',
      'core/GeneratorPresets core/EffectPresets core/ChainPresets core/PluginPresets', 'generatorpresets|effectpresets|chainpresets|".fst|.adg|.adv', '', r'(?i)\.ad[gv]|preset', tier='common'),
    T('G', 'grooveFiles', 'Groove files (.agr) and typing keyboard layouts (.scr)', 'import', 'Live,FL', '.scr layouts', 'Live grooves', '!core/Groove !core/KeyMap', '".agr|.agr"|scrlayout|".scr', '', r'(?i)\.agr', tier='rare'),
    T('G', 'packages', 'Project packages (zip with samples)', 'import/export', ALL3, 'Export project data files / zipped loop package', 'Live Collect All and Save',
      'engine/ProjectPackage engine/SessionPack core/RackZip', 'projectpackage|sessionpack', '', tier='common'),
    T('G', 'fileMarkers', 'WAV cue points and regions on audio clips', 'import', ALL3, '(FL reads slices)', 'REAPER; Pro Tools', 'core/FileMarkers', 'filemarkers|cue point', '', tier='rare'),
    # ---------------------------------------------------------------- H third-party hosting
    T('H', 'vst3', 'VST3 hosting', 'plugin format', ALL3, 'Fruity Wrapper (VST3)', 'Bitwig; REAPER; Cubase', 'engine/PluginHost engine/HostingTests.cpp', 'vst3', '', tier='top', depth='deep'),
    T('H', 'clap', 'CLAP hosting', 'plugin format', ALL3, 'Fruity Wrapper (CLAP, FL 2024+)', 'Bitwig; REAPER', 'engine/ClapFormat engine/ClapTeardownTest.cpp', 'clap', '', tier='common'),
    T('H', 'vst2', 'VST2 hosting', 'plugin format', ALL3, 'Fruity Wrapper (VST2)', 'REAPER; FL 2026', 'engine/Vst2Format', 'vst2', '', tier='common'),
    T('H', 'au', 'Audio Unit hosting (macOS)', 'plugin format', ALL3, 'FL for Mac AU', 'Logic; Live', '', 'audiounit|"au"', '', tier='common'),
    T('H', 'lv2', 'LV2 hosting (Linux)', 'plugin format', ALL3, '(none)', 'Ardour; Carla', 'plugin/Lv2Entry.cpp plugin/lv2/*', 'lv2', '', tier='rare'),
    T('H', 'jsfx', 'JSFX hosting', 'plugin format', ALL3, '(none)', 'REAPER JSFX', 'engine/JsfxFormat engine/JsfxReference core/Jsfx ui/JsfxPanel', 'jsfx', '', tier='rare'),
    T('H', 'scan', 'Plugin scan (out of process, policy, timeouts, shells)', 'hosting', ALL3, 'Plugin manager scan', 'FL 2026; Bitwig; REAPER',
      'core/PluginScanPolicy core/AutoScanPolicy core/ModuleWarmup', 'pluginscanpolicy|autoscanpolicy|scan', '', r'(?i)\bscan', tier='top'),
    T('H', 'sandbox', 'Plugin sandbox / crash isolation', 'hosting', ALL3, '(none: FL bridges only)', 'Bitwig sandbox; REAPER bridge', 'engine/PluginSandbox engine/SandboxWorker engine/SandboxShared',
      'pluginsandbox|sandboxworker', '', tier='common', depth='deep'),
    T('H', 'bridge32', '32-bit plugin bridge', 'hosting', ALL3, 'FL bridge', 'jBridge; REAPER bridge', 'bridge/Bridge32Main.cpp engine/Bridge32Test.cpp scripts/build-bridge32.sh', 'bridge32', '', tier='rare'),
    T('H', 'pluginState', 'Plugin state, programs, automation and editors (cross-format behaviour)', 'hosting', ALL3, 'Wrapper state / programs', 'Bitwig; REAPER',
      'core/MidiControls core/StateParams core/HostKeyGate core/ResizeStorm core/OwnNotes', 'midicontrols|stateparams|hostkeygate|resizestorm|ownnotes', '', tier='top', depth='deep'),
    T('H', 'substitutes', 'Third-party plugin substitutes (inspired-by stand-ins on import)', 'hosting', ALL3, '(none)', 'the original plugins (190wf PARITY-3P)', 'core/PluginSubstitutes',
      'pluginsubstitutes|substitute', '', tier='common', notes='per-pair parity cards: 190wf PARITY-3P.tsv (517 rows)'),
    T('H', 'pluginExport', 'LYNX plugins for other hosts (VST3 / CLAP / LV2 builds of the natives)', 'plugin export', ALL3, '(none)', 'FL plugins in other DAWs (FL Studio VST)',
      'plugin/Vst3Entry.cpp plugin/ClapEntry.cpp plugin/Lv2Entry.cpp plugin/ExportProcessor tools/plugexporttest.cpp', 'exportprocessor|plugexport|vst3entry|clapentry', '', tier='rare'),
    # ---------------------------------------------------------------- I online
    T('I', 'onlineSessions', 'Online sessions (shared project, relay, encryption, history)', 'online', ALL3, '(none)', 'BandLab collaboration; Avid Cloud Collaboration; Soundtrap',
      'engine/LiveSessions core/LiveCrypto core/LiveRekey core/SessionIds core/LiveHistory ui/LiveSessionUi ui/SessionDialogs server/*', 'livesession|livecrypto|liverekey|sessionids',
      'BandLab Collaboration and revisions (local part)', tier='common', depth='deep'),
    T('I', 'liveChat', 'Session chat', 'online', ALL3, '(none)', 'BandLab chat', 'ui/LiveChat', 'livechat', '', tier='rare'),
    T('I', 'remotePlugins', 'Remote plugins in sessions', 'online', ALL3, '(none)', '', 'engine/LiveRemotePlugins core/RemotePlugins ui/LiveRemoteUi', 'remoteplugins|liveremote', '', tier='rare'),
    T('I', 'remoteControl', 'Remote control API (local web / app control)', 'online', ALL3, 'FL Studio Remote', 'FL Studio Remote; TouchOSC', 'engine/RemoteControl engine/RemoteAuthentication ui/RemoteControl ui/RemoteControlSettings',
      'remotecontrol|remoteauthentication|remoteproject|remoteplaylist', '', tier='rare'),
    T('I', 'updateCheck', 'Update check and version notices', 'online', ALL3, 'FL update check', 'every app', 'core/UpdateCheck', 'updatecheck', '', tier='common'),
    T('I', 'offline', 'Offline mode and outside links', 'online', ALL3, '', '', 'core/Offline core/Links', 'lynx_offline|offline mode|offline::|links::', '', tier='rare'),
    T('I', 'support', 'Support note / donate', 'online', ALL3, '(none)', '', 'core/SupportNote ui/SupportLynx', 'supportnote|supportlynx', '', tier='rare'),
    # ---------------------------------------------------------------- J lifecycle
    T('J', 'saveSafety', 'Save, autosave, backups, save new version', 'lifecycle', ALL3, 'Backup / autosave / save new version', 'FL 2026; Studio One; Logic autosave',
      'core/ProjectSafety engine/SafeWrite', 'projectsafety|autosave|backup', '', r'(?i)autosave|backup|save new version', tier='top', depth='deep'),
    T('J', 'undo', 'Undo / redo model', 'lifecycle', ALL3, 'Undo history', 'every DAW', 'core/History core/CowVector core/SelectionKeep core/UndoKeys core/SongBytes', 'history::|cowvector|selectionkeep|undo', '',
      r'(?i)\bundo', tier='top', depth='deep'),
    T('J', 'templates', 'Templates (new from template, default template)', 'lifecycle', ALL3, 'Templates', 'every DAW', 'core/Templates', 'templates::|template', 'BandLab Templates', tier='common'),
    T('J', 'missingFiles', 'Missing files and plugins on open', 'lifecycle', ALL3, 'Missing samples / plugins', 'Live / Pro Tools relink', 'core/MissingFiles ui/MissingFilesDialog ui/CouldNotOpen',
      'missingfiles|couldnotopen', '', tier='common'),
    T('J', 'safeStart', 'Safe start (start-up guard, open without third-party plugins)', 'lifecycle', ALL3, 'Safe mode (hold Shift)', 'Live safe mode', 'core/StartupGuard core/PluginHold',
      'startupguard|pluginhold', '', tier='common'),
    T('J', 'crashReports', 'Crash and freeze reports', 'lifecycle', ALL3, '(FL crash dialog)', 'Sentry / Crashpad', 'core/CrashReport ui/CrashReporter platform/CrashGuard', 'crashreport|crashguard', '', tier='common'),
    T('J', 'updater', 'Updater and packages (installer, AppImage update, MSIX store)', 'lifecycle', ALL3, 'FL installer', '', 'ui/Updater core/StorePackage platform/Package scripts/make-installer.sh scripts/publish-appimage-update.sh',
      'updater|storepackage|appimage', '', tier='common'),
    T('J', 'profile', 'Settings storage and profiles (ui-options, reset, test profile)', 'lifecycle', ALL3, 'FL settings registry', '', 'core/Preferences core/TestProfile core/ExtrasDefaults', 'preferences|testprofile', '', tier='common'),
    T('J', 'loading', 'Project opening (progress, load trace, warm-up)', 'lifecycle', ALL3, 'FL project load', 'every DAW', 'ui/ProjectLoading core/LoadTrace core/ModuleWarmup', 'projectloading|loadtrace', '', tier='top'),
    T('J', 'cleanup', 'Clean-up (unused recordings, purge unused audio, caches)', 'lifecycle', ALL3, 'Purge unused audio clips', 'Pro Tools clean-up', 'core/TakeCleanup core/CacheCheck core/CacheBudget',
      'takecleanup|cachecheck|purge', '', tier='rare'),
    T('J', 'multiWindow', 'Several projects open (open in new window, window audio)', 'lifecycle', ALL3, '(one project per FL instance)', 'Live / Bitwig tabs', 'ui/LynxWindows ui/WindowAudio',
      'lynxwindows|windowaudio', '', tier='rare'),
    T('J', 'fileAssociation', 'File associations, desktop entries, paths', 'lifecycle', ALL3, '', '', 'platform/FileTypes core/DesktopEntries platform/Paths core/Utf8Path', 'filetypes|desktopentries|utf8path', '', tier='rare'),
    T('J', 'content', 'Factory content, demo songs and sound library', 'lifecycle', ALL3, 'FL factory content', 'Live packs; BandLab sounds', 'core/FactoryContent core/DemoSongs core/ShowcaseSong core/SoundLibrary',
      'factorycontent|demosongs|showcasesong|soundlibrary', '', tier='common'),
    # ---------------------------------------------------------------- K design, UX, a11y, i18n (languages are added from resources/i18n)
    T('K', 'layoutPattern', 'Pattern layout (FL workflow)', 'layout', 'FL', 'FL Studio 2026', 'FL Studio 2026', 'core/LayoutStyle core/EngineLayouts', 'layoutstyle', '', tier='top', depth='deep'),
    T('K', 'layoutClipLaunch', 'Clip-launch layout (Live workflow)', 'layout', 'Live', '', 'Ableton Live 12', 'ui/LiveLook core/LayoutStyle', 'livelook|cliplaunch', '', tier='common', depth='deep'),
    T('K', 'layoutSimple', 'Simple layout (FL Mobile / BandLab workflow)', 'layout', 'Simple', 'FL Studio Mobile', 'BandLab; GarageBand; FL Studio Mobile', 'ui/SimpleLook ui/SimpleWorkflow.cpp',
      'simplelook|simpleworkflow', 'GarageBand Projects + tracks|BandLab Tutorials and onboarding', tier='common', depth='deep'),
    T('K', 'theme', 'Theme and colours (accent, palettes, user themes)', 'design', ALL3, 'Theme settings', 'FL 2026 themes; Bitwig', 'ui/Theme.cpp ui/ThemeSettings core/ThemePalette core/NewClipColours',
      'themepalette|themesettings', '', tier='common'),
    T('K', 'typography', 'Typography (text size, interface font, CJK fallback)', 'design', ALL3, '', '', 'core/TextSize core/UiFontChoice core/FontMetrics core/FontPreview ui/LabelFont ui/CondensedFontData',
      'textsize|uifontchoice|fontmetrics', '', tier='common'),
    T('K', 'scaling', 'UI scale, HiDPI and window fit', 'design', ALL3, 'FL UI scaling', '', 'core/EditorScale core/WindowFit ui/ShotScale core/TrackIconScale', 'editorscale|windowfit|uiscale', '', tier='common'),
    T('K', 'animation', 'Motion and animations (Animations off)', 'design', ALL3, '', '', 'ui/Motion core/FramePacing ui/FrameTicker', 'motion::|framepacing|frameticker', '', tier='rare'),
    T('K', 'consistency', 'Consistency of look and gestures across windows (menus, ticks, key captions, hover, timing)', 'design', ALL3, 'FL conventions', 'Apple HIG; Live consistency',
      'ui/Icons.cpp core/DialogRules ui/DialogFrame', 'dialogrules|iconbutton', '', tier='top', depth='deep', notes='190wd consistency findings C1-C17'),
    T('K', 'icons', 'Icons, track icons and plugin art', 'design', ALL3, 'FL icons', '', 'ui/Icons.cpp ui/TrackIcons core/TrackIcons ui/PluginArt.inc ui/PluginThumbs', 'trackicons|pluginart|pluginthumbs', '', tier='common'),
    T('K', 'feedback', 'Visual feedback (hover / press states, value readouts, hints, tooltips)', 'UX', ALL3, 'FL hint bar + value readouts', 'Live Info View', 'core/HoverReadout core/ParamHelp',
      'hoverreadout|paramhelp|tooltip', '', tier='top', depth='deep'),
    T('K', 'errors', 'Error messages and recovery guidance', 'UX', ALL3, '', 'Nielsen H9', 'ui/Notices ui/Dialogs.cpp', 'notices|errormessage', '', tier='common'),
    T('K', 'onboarding', 'Onboarding (first run, setup wizard, first-song tour, how-to)', 'UX', ALL3, 'FL welcome', 'BandLab "Welcome to Studio"; Live Lessons', 'ui/Onboarding ui/MainOnboarding ui/SetupWizard core/Onboarding core/FirstSongTour ui/FirstSongTour',
      'onboarding|firstsongtour|setupwizard', 'BandLab Tutorials and onboarding', tier='common'),
    T('K', 'a11yScreenReader', 'Accessibility: screen reader', 'accessibility', ALL3, '(FL: little)', 'REAPER + OSARA; Logic VoiceOver', '', 'accessib|setaccessible|accessibilityhandler', '', tier='common',
      depth='standard', notes='190we B6: 46 titles in 24 files, 0 custom handlers'),
    T('K', 'a11yKeyboard', 'Accessibility: keyboard-only use, focus, type-ahead', 'accessibility', ALL3, '', 'REAPER; Logic', 'ui/KeyFocus core/TypeAhead ui/TypeAhead core/ArrowKeys', 'keyfocus|typeahead|arrowkeys', '', tier='common'),
    T('K', 'a11yVision', 'Accessibility: contrast, colour-blind safety, text size', 'accessibility', ALL3, '', 'WCAG 2.2', 'ui/Theme.cpp core/TextSize', 'contrast|colourblind|wcag', '', tier='common'),
    T('K', 'platformConventions', 'Platform conventions (macOS menu bar and keys, Linux desktop, Windows)', 'UX', ALL3, 'FL for Mac', '', 'core/MacMenuBar core/OsKeys core/KeyText core/ModifierMap platform/HelperDockMac.mm',
      'macmenubar|oskeys|keytext|modifiermap', '', tier='common'),
    T('K', 'lynxExtras', 'LYNX extras policy (defaults, FL-exact switch)', 'UX', ALL3, '(FL-exact = all off)', '', 'core/LynxExtras core/ExtrasDefaults', 'lynxextras|extrasdefaults', '', tier='common'),
    T('K', 'startupSound', 'Start-up sound and splash', 'design', ALL3, 'FL splash', '', 'core/StartupSound ui/Splash', 'startupsound|splash', '', tier='rare'),
    T('K', 'docs', 'Docs, wiki, site and in-app help texts', 'docs', ALL3, 'FL manual', 'Live manual; Bitwig manual', 'website/_src/catalog.json docs/USER_GUIDE.md core/PluginHelp', 'pluginhelp|wiki', '', tier='common'),
    # ---------------------------------------------------------------- L stability
    T('L', 'crashWindows', 'Crash / hang rate: Windows', 'field rate', ALL3, '', 'industry crash-free sessions (>= 99.5 %)', 'core/CrashReport', '', '', tier='top', depth='deep'),
    T('L', 'crashLinux', 'Crash / hang rate: Linux', 'field rate', ALL3, '', '', 'core/CrashReport', '', '', tier='common'),
    T('L', 'crashMac', 'Crash / hang rate: macOS', 'field rate', ALL3, '', '', 'core/CrashReport', '', '', tier='common'),
    T('L', 'unitSuite', 'Unit test suite (tests/, 8.2 M checks)', 'gate', '', '', '', 'tests/tests.cpp scripts/run-tests.sh scripts/split-tests.py', '', '', tier='top'),
    T('L', 'selftest', 'Hosted selftests (--selftest on every OS, CI)', 'gate', '', '', '', '.github/workflows/*', '', '', tier='top'),
    T('L', 'fuzz', 'Fuzzing (effects, generators, project files)', 'gate', '', '', 'libFuzzer / OSS-Fuzz practice', 'tools/fxfuzz.cpp tools/genfuzz.cpp scripts/fxfuzz-asan.sh scripts/genfuzz-asan.sh', 'fuzz', '', tier='common'),
    T('L', 'sanitizers', 'Sanitizer builds (ASan / UBSan / TSan)', 'gate', '', '', '', 'scripts/build-sanitize.sh tests/sanitizers/*', 'sanitiz', '', tier='common'),
    T('L', 'corpusGate', 'Corpus import gate (.flp / .als / .flm / .dawproject / MIDI / .band)', 'gate', '', '', '', '', 'convert190rm', '', tier='top', depth='deep',
      notes='no automatic corpus gate today (190we B4-1 reached 0.1.34)'),
    T('L', 'goldRenders', 'Gold renders (32 projects, bit-identical per release)', 'gate', '', '', '', '', 'gold', '', tier='top'),
    T('L', 'perfGates', 'Perf and paint gates', 'gate', '', '', '', 'scripts/perf-gate.sh scripts/perf_gate.py scripts/paint-gate.sh scripts/paint-callgrind.sh', 'perf_gate|paint-gate', '', tier='common'),
    T('L', 'uiMonkey', 'UI monkey / random gesture runs', 'gate', '', '', '', 'scripts/ui-monkey.sh tools/ui_monkey.py', 'ui_monkey|uimonkey', '', tier='rare'),
    T('L', 'hostingGate', 'Plugin hosting checks (check-plugins, test plugins)', 'gate', '', '', '', 'scripts/check-plugins.sh tools/testplugin/*', 'check-plugins|testplugin', '', tier='common'),
    T('L', 'releaseProcess', 'Release gates and checklist (catch rate before release)', 'process', '', '', '', 'docs/RELEASE.md', '', '', tier='top'),
    T('L', 'observability', 'Observability (crash symbols, logs, audio logger)', 'process', '', 'Audio logger', 'Sentry symbol upload', 'engine/AudioLogger core/RollingAudioLog', 'audiologger|rollingaudiolog', '', tier='common',
      notes='no Windows / macOS symbols stored for 0.1.32+ (190we B7)'),
    # ---------------------------------------------------------------- M performance scenarios
    T('M', 'startup', 'Start-up (cold / warm, empty project)', 'scenario', ALL3, 'FL start-up', 'FL 2026 1.44 s cold; Live', '', 'startup', '', tier='top', depth='deep'),
    T('M', 'idle', 'Idle cost (stopped, empty and heavy project)', 'scenario', ALL3, 'FL idle', 'FL 2026 13.3 % empty', '', 'idle', '', tier='top', depth='deep'),
    T('M', 'openHeavy', 'Open heavy projects (Thief, Exoplanet, Patience, 52 MB FLP #423, big .als)', 'scenario', ALL3, 'FL open', 'FL 2026 6.7 s Thief', 'core/LoadTrace', 'opentime', '', tier='top', depth='deep'),
    T('M', 'playHeavy', 'Playing heavy projects (CPU cycles, RAM)', 'scenario', ALL3, 'FL playing', 'FL 2026 91.9 % Thief', 'tools/perfbench.cpp', 'perfbench', '', tier='top', depth='deep'),
    T('M', 'thirdPartyLoad', 'Third-party plugin load (8x Surge XT, big plugin sets)', 'scenario', ALL3, 'FL with VSTs', 'FL 2026 53.2 % playing', 'tools/pluginbench/*', 'pluginbench', '', tier='top'),
    T('M', 'lowBuffer', 'Small buffers and dropouts (64 / 128 samples)', 'scenario', ALL3, 'FL at 64 samples', 'REAPER; Live', 'core/Dropouts engine/ChannelRackProcessor', 'dropout|paced', '', tier='common', depth='deep'),
    T('M', 'pdcReplan', 'Edits while playing (PDC re-plan, rack rebuild on the message thread, #427)', 'scenario', ALL3, '', 'Bitwig / REAPER (no glitch on insert)', 'core/Pdc', 'rebuild|replan', '', tier='top', depth='deep'),
    T('M', 'uiPlaylist', 'Playlist fluidity (scroll, zoom, drag, playing)', 'scenario', 'FL,Live', 'FL Playlist', 'FL 2026 144 fps; Live 65-72 fps', 'ui/PlaylistComponent.cpp', 'uiperf', '', tier='top', depth='deep'),
    T('M', 'uiPianoRoll', 'Piano roll fluidity (dense notes, zoom, drag)', 'scenario', ALL3, 'FL Piano roll', 'FL 2026', 'ui/PianoRollComponent.cpp', 'uiperf', '', tier='top'),
    T('M', 'uiMixer', 'Mixer fluidity (meters, many inserts, playing)', 'scenario', ALL3, 'FL Mixer', 'FL 2026', 'ui/MixerComponent.cpp', 'meter', '', tier='top'),
    T('M', 'uiChannelRack', 'Channel rack fluidity (many channels, playing)', 'scenario', 'FL', 'FL Channel rack', 'FL 2026', 'ui/ChannelRackComponent.cpp', '', '', tier='common'),
    T('M', 'uiBrowser', 'Browser responsiveness (big libraries, search latency)', 'scenario', ALL3, 'FL Browser', 'FL 2026; Live', 'core/SearchService', 'searchservice', '', tier='common'),
    T('M', 'uiPluginEditors', 'Plugin editors (open time, paint, many windows)', 'scenario', ALL3, 'FL plugin windows', 'FL 2026', 'ui/PluginWindow.cpp', 'paintbench', '', tier='common'),
    T('M', 'uiClipLaunch', 'Clip-launch layout fluidity', 'scenario', 'Live', '', 'Live 12', 'ui/ClipGridComponent.cpp', '', '', tier='common'),
    T('M', 'uiSimple', 'Simple layout fluidity', 'scenario', 'Simple', '', 'BandLab web', 'ui/SimpleWorkflow.cpp', '', '', tier='common'),
    T('M', 'memory', 'Memory (private working set, per-instance heap, leaks over time)', 'scenario', ALL3, 'FL RAM', 'FL 2026 910 MB Thief', 'core/LazyFloats core/CowVector', 'heap|memory', '', tier='top'),
    T('M', 'exportSpeed', 'Export speed (offline render, stems)', 'scenario', ALL3, 'FL export time', 'FL 2026', 'engine/Exporter', 'export', '', tier='common'),
    T('M', 'saveLoad', '.lynx save / load time', 'scenario', ALL3, 'FL save', '', 'engine/ProjectFile', 'perfgen', '', tier='common'),
    T('M', 'scanTime', 'Plugin scan time', 'scenario', ALL3, 'FL scan', 'FL 2026; Bitwig', 'core/PluginScanPolicy', 'scan', '', tier='common'),
    T('M', 'smartToolsSpeed', 'Smart tools speed and RAM (stems, audio-to-MIDI, analysis)', 'scenario', ALL3, 'FL stem separator', 'Demucs CPU; Live 12.3', 'core/StemSplit', 'stemsplit', '', tier='common'),
    T('M', 'nativeCpu', 'Native plugin CPU (all engines, cycles per sample)', 'scenario', ALL3, 'FL plugin CPU', 'FL 2026 DLLs', 'tools/nativebench.cpp', 'nativebench', '', tier='top',
      notes='per-engine numbers live on the A / B cards'),
    T('M', 'buildTime', 'Build time and RAM (developer loop)', 'scenario', '', '', '', 'CMakeLists.txt', '', '', tier='rare'),
]


def build_curated(inv):
    for t in CURATED:
        inv.add(t['dom'], t['key'], t['name'], t['kind'], layouts=t['layouts'], fl=t['fl'], best=t['best'], files=t['files'],
                kws=t['kws'], areas=t['areas'], ledger_re=t['ledger_re'], tier=t['tier'], depth=t['depth'], notes=t['notes'])
    # K: one item per UI language (English + the translation tables)
    names = {'en': 'English', 'pt-BR': 'Portuguese (Brazil)', 'es': 'Spanish', 'fr': 'French', 'de': 'German', 'it': 'Italian', 'ru': 'Russian',
             'pl': 'Polish', 'tr': 'Turkish', 'ja': 'Japanese', 'ko': 'Korean', 'zh-Hans': 'Chinese (Simplified)', 'zh-Hant': 'Chinese (Traditional)',
             'id': 'Indonesian', 'nl': 'Dutch'}
    langs = ['en'] + sorted(os.path.splitext(os.path.basename(p))[0] for p in glob.glob(os.path.join(REPO, 'resources/i18n/*.txt')))
    for code in langs:
        tier = 'top' if code in ('en', 'pt-BR') else 'common' if code in ('es', 'de', 'fr', 'ru', 'ja', 'zh-Hans') else 'rare'
        inv.add('K', 'lang-' + code, f'UI language: {names.get(code, code)}', 'i18n', layouts=ALL3, fl='FL languages (en + 9)',
                best='native-speaker review; Live / Bitwig localisation', files=['src/ui/I18n.cpp'] + ([f'resources/i18n/{code}.txt'] if code != 'en' else []),
                kws=[], tier=tier, depth='light' if tier == 'rare' else 'standard')


# ======================================================================================================== sub-rows
ACTION_ROUTES = [
    (r'^pianoRoll\.(arpeggiate)$', 'D-arpeggiate'), (r'^pianoRoll\.(strum)$', 'D-strum'), (r'^pianoRoll\.flip$', 'D-flip'),
    (r'^pianoRoll\.randomise$', 'D-randomize'), (r'^pianoRoll\.scaleLevels$', 'D-scaleLevels'), (r'^pianoRoll\.limit$', 'D-limitTool'),
    (r'^pianoRoll\.(quantize|quickQuantize|quantizeStarts|quantizeHalf|liveQuantize.*)$', 'D-quantize'), (r'^pianoRoll\.chop$', 'D-chop'),
    (r'^pianoRoll\.flam$', 'D-flam'), (r'^pianoRoll\.claw$', 'D-clawMachine'), (r'^pianoRoll\.lfo$', 'D-lfoTool'), (r'^pianoRoll\.articulate$', 'D-articulator'),
    (r'^pianoRoll\.riffMachine$', 'D-riffMachine'), (r'^pianoRoll\.(chordProgression|chordHelper|showChordName)$', 'D-chordTools'),
    (r'^pianoRoll\.runLastScript$', 'C-scriptPanel'), (r'^pianoRoll\.scaleSnap$', 'D-scaleTools'), (r'^pianoRoll\.(openScore|saveScore|browseScores|importMidi|exportMidi|pasteMidiClipboard|copyMidiClipboard)$', 'G-midiExport'),
    (r'^pianoRoll\.', 'C-pianoRoll'),
    (r'^playlist\.(quantizeStarts|quantizeHalf)$', 'D-quantize'), (r'^playlist\.(addStretchMarker|stretch.*)$', 'D-warp'),
    (r'^playlist\.(performanceMode|zoomPerformance|perfClipProgress|perfTrackProgress)$', 'D-performanceMode'),
    (r'^playlist\.(nextTransient|prevTransient|extendTo.*Transient|sliceAtMouse)$', 'D-slicing'), (r'^playlist\.(swipeSelectionToComp|clipLanes|clipsToLanes|lanesToClips|selectedClipsToLanes|laneRangeToClip)$', 'F-comping'),
    (r'^playlist\.(automationLanes|automationFollowsClips|mergeAutomationClips)$', 'C-automation'), (r'^playlist\.(autoCrossfades|manualFades|snapFadeHandles)$', 'E-fades'),
    (r'^playlist\.purgeUnusedAudio$', 'J-cleanup'), (r'^playlist\.', 'C-playlist'), (r'^layout\.', 'C-playlist'), (r'^editing\.', 'C-playlist'),
    (r'^audioEditor\.', 'C-audioEditor'), (r'^rack\.', 'C-channelRack'), (r'^channel\.', 'C-channelRack'), (r'^mixer\.(audioEditorRecord|inputMonitoring)$', 'F-monitoring'),
    (r'^mixer\.(renderArmed|renderSelected)$', 'D-consolidate'), (r'^mixer\.', 'C-mixer'), (r'^browser\.', 'C-browser'), (r'^pattern\.', 'C-patterns'),
    (r'^transport\.metronome$', 'F-metronome'), (r'^transport\.record$', 'F-audioRecording'), (r'^transport\.', 'C-toolbar'), (r'^snap\.', 'C-toolbar'),
    (r'^record\.countIn$', 'F-countIn'), (r'^record\.(waitForInput|blend)$', 'F-countIn'), (r'^record\.(loop|punch)$', 'F-punchLoop'), (r'^record\.stepEdit$', 'F-stepEdit'),
    (r'^record\.(captureMidi|captureAutomation)$', 'F-captureMidi'), (r'^record\.quickAudio$', 'F-audioRecording'),
    (r'^file\.(export|exportMp3)$', 'C-exportDialog'), (r'^file\.exportMidi$', 'G-midiExport'), (r'^file\.exportMaster$', 'D-mastering'), (r'^file\.importAudio$', 'G-audioDecode'),
    (r'^file\.(save|saveAs|saveNewVersion)$', 'J-saveSafety'), (r'^file\.', 'C-startPage'), (r'^edit\.history$', 'C-history'), (r'^edit\.', 'J-undo'),
    (r'^help\.shortcuts$', 'C-shortcuts'), (r'^help\.searchActions$', 'C-palette'), (r'^help\.toolsGuide$', 'C-toolsGuide'), (r'^view\.commandPalette$', 'C-palette'),
    (r'^tools\.(consolidate.*)$', 'D-consolidate'), (r'^tools\.analyseSample$', 'D-analyseSample'), (r'^tools\.', 'C-toolbar'), (r'^automation\.', 'C-automation'),
    (r'^options\.multilink$', 'F-midiLearn'), (r'^view\.typingPiano$', 'F-typingKeyboard'), (r'^view\.audioEditor$', 'C-audioEditor'), (r'^view\.tempoTapper$', 'D-tempoTapper'),
    (r'^view\.sampleBrowser$', 'C-browser'), (r'^view\.notes$', 'C-notes'), (r'^view\.(pluginPicker|pluginDatabase)$', 'C-pluginPicker'), (r'^view\.projectPicker$', 'C-startPage'),
    (r'^view\.(midiSettings|settings)$', 'C-settings'), (r'^view\.projectInfo$', 'J-profile'), (r'^view\.detail', 'C-detailView'), (r'^view\.hotSwap$', 'D-hotSwap'),
    (r'^view\.touchKeyboard$', 'C-touchKeyboard'), (r'^view\.tracker$', 'C-tracker'), (r'^view\.', 'C-workspace'), (r'^panel\.playlist$', 'C-playlist'),
    (r'^panel\.channelRack$', 'C-channelRack'), (r'^panel\.pianoRoll$', 'C-pianoRoll'), (r'^panel\.browser$', 'C-browser'), (r'^panel\.mixer$', 'C-mixer'),
    (r'^panel\.quickAdd$', 'C-pluginPicker'), (r'^panel\.', 'C-workspace'),
]
EXTRA_SECTIONS = {'mixer': 'C-mixer', 'playlist': 'C-playlist', 'piano roll': 'C-pianoRoll', 'channel rack': 'C-channelRack', 'browser': 'C-browser',
                  'simple': 'K-layoutSimple', 'clip-launch': 'K-layoutClipLaunch', 'plugins': 'C-pluginWrapper', 'recording': 'F-audioRecording',
                  'export': 'C-exportDialog', 'general': 'C-settings', 'look': 'K-theme', 'project': 'J-saveSafety', 'keys': 'C-shortcuts'}
MENU_FILE_ROUTES = {}


def build_subrows(inv):
    for a in keymap_actions(src('src/core/KeyMap.cpp')):
        target = next((t for r, t in ACTION_ROUTES if re.search(r, a['id'])), 'C-workspace')
        inv.sub(target, 'action', a['id'], a['text'], a['context'], a['keys'])
    for t in toolsguide_items(src('src/core/ToolsGuide.h')):
        tid = t['id']
        target = {'win.browser': 'C-browser', 'win.channelRack': 'C-channelRack', 'win.pianoRoll': 'C-pianoRoll', 'win.playlist': 'C-playlist',
                  'win.mixer': 'C-mixer', 'win.clipGrid': 'C-clipGrid', 'win.detail': 'C-detailView', 'win.tracker': 'C-tracker', 'win.audioEditor': 'C-audioEditor',
                  'win.analyseSample': 'D-analyseSample', 'win.pluginPicker': 'C-pluginPicker', 'win.settings': 'C-settings', 'help.palette': 'C-palette',
                  'help.hintBar': 'C-hintBar', 'help.shortcuts': 'C-shortcuts', 'tb.metronome': 'F-metronome', 'tb.typingPiano': 'F-typingKeyboard',
                  'tb.tapTempo': 'D-tempoTapper', 'tb.record': 'F-audioRecording', 'tb.export': 'C-exportDialog', 'tb.save': 'J-saveSafety', 'tb.undo': 'J-undo',
                  'simple.drumMachine': 'C-simpleDrumMachine', 'simple.pads': 'C-simpleSampler', 'simple.tuner': 'F-tuner', 'simple.lyrics': 'C-lyrics',
                  'simple.automation': 'C-automation', 'simple.sections': 'D-sections', 'simple.finish': 'C-finishDock', 'simple.loops': 'C-loopBrowser',
                  'simple.starters': 'C-startPage', 'simple.key': 'D-keyDetect'}.get(tid)
        if not target:
            target = 'C-simpleDock' if tid.startswith('simple.') else 'C-toolbar' if tid.startswith('tb.') else 'C-toolsGuide'
        inv.sub(target, 'toolsguide', tid, t['name'], t['layouts'], '')
    for m in re.finditer(r'\{ EditTool::(\w+), Icon::\w+, TR_NOOP \("([^"]+)"\)', src('src/ui/EditorTools.cpp')):
        inv.sub('C-pianoRoll', 'edit-tool', m.group(1), m.group(2), 'Piano roll', '')
        inv.sub('C-playlist', 'edit-tool', m.group(1), m.group(2), 'Playlist', '')
    for m in re.finditer(r'\{ "([a-zA-Z0-9]+\.[a-zA-Z0-9.]+)", TR_NOOP \("([^"]+)"\), TR_NOOP \("([^"]+)"\)', src('src/core/LynxExtras.h')):
        sid, section, title = m.groups()
        target = EXTRA_SECTIONS.get(section.lower()) or {'mixer': 'C-mixer', 'playlist': 'C-playlist', 'pianoRoll': 'C-pianoRoll', 'rack': 'C-channelRack',
                                                          'browser': 'C-browser', 'simple': 'K-layoutSimple', 'project': 'J-saveSafety'}.get(sid.split('.')[0], 'K-lynxExtras')
        inv.sub(target, 'lynx-extra', sid, title, section, '')
    pages = {}
    for p, page in re.findall(r'case SettingsPage::(\w+): return tr \("([^"]+)"\)', src('src/ui/SettingsDialog.cpp')):
        pages.setdefault(p, page)
    for p, page in pages.items():
        inv.sub('C-settings', 'settings-page', p, page, 'Settings', '')
    for p in sorted(glob.glob(os.path.join(REPO, 'resources/controllers/*.lynxctl'))):
        first = rd(p).splitlines()[:1]
        inv.sub('F-controllers', 'controller-profile', os.path.basename(p), first[0].lstrip('# ').split(':')[0] if first else '', 'resources/controllers', '')
    # menu entries of every UI file, on the item that owns the file
    menu_count = 0
    for p in sorted(glob.glob(os.path.join(REPO, 'src/ui/*.cpp')) + glob.glob(os.path.join(REPO, 'src/ui/*.inc'))):
        rel = os.path.relpath(p, REPO)
        owner = inv.file_owner.get(rel)
        if not owner:
            continue
        texts = menu_texts(rd(p))
        seen = set()
        for t in texts:
            if t in seen:
                continue
            seen.add(t)
            inv.sub(owner, 'menu', os.path.basename(rel), t, rel, '')
            menu_count += 1
    return menu_count


# ======================================================================================================== evidence
def attach_evidence(inv, ctx):
    tests, test_names = ctx['tests'], ctx['test_names']
    inc_files = ctx['test_includes']
    selft, shots, docs = ctx['selftests'], ctx['shots'], ctx['docs']
    meas = ctx['meas']
    for it in inv.items.values():
        kws = set(it['kws'])
        headers = set()
        for f in it['files']:
            if f.startswith('!'):
                continue
            stem = os.path.splitext(os.path.basename(f))[0]
            if len(stem) >= 6 and stem.lower() not in STEM_STOP:
                kws.add(stem.lower())
            rel = f if f.startswith('src/') else 'src/' + f
            headers.add(os.path.splitext(rel[4:])[0])
        kws = {k for k in kws if len(k) >= 4}
        if it['domain'] == 'K' and it['id'].startswith('K-lang-'):
            kws = set()
        tblocks = collections.Counter()
        for k in kws:
            tblocks.update(tests.find(k))
        files_inc = {f for f, inc in inc_files.items() if inc & headers}
        for i, (name, rel) in enumerate(test_names):
            if rel in files_inc:
                tblocks[i] += 1
        st = collections.Counter()
        sh = collections.Counter()
        dc = collections.Counter()
        for k in kws | ({f'"{it["name"].lower()}"'} if it['domain'] in 'AB' else set()):
            st.update(selft.find(k))
            sh.update(shots.find(k))
        for k in doc_keys(it):
            dc.update(docs.find(k))
        tfiles = collections.Counter(test_names[i][1] for i in tblocks)
        it['tests'] = {'unit': len(tblocks), 'unit_files': [os.path.basename(f) for f, _ in tfiles.most_common(3)], 'selftest': len(st), 'shots': len(sh)}
        it['rea'] = {'docs': len(dc), 'top': [os.path.basename(docs.names[i]) for i, _ in dc.most_common(3)]}
        # gates and measurements
        g = []
        flname = it['fl_equivalent'].split(',')[0].strip() if it['fl_equivalent'] and it['kind'].startswith(('FL', 'channel')) else ''
        names = {norm(it['name']), norm(flname)} - {''}
        if it['kind'].startswith(('LYNX', 'Live device')):
            names = {norm(it['name'])} if it['kind'].startswith('LYNX') else set()
        if it['domain'] in 'AB':
            if not it['kind'].startswith(('FL', 'channel')):
                names = set()
            if any(n in meas['gold'] or n.replace('fruity', '') in meas['gold'] for n in names):
                it['tests']['gold'] = True
            for n in names:
                rt = meas['rendertests'].get(n) or meas['rendertests'].get('fruity' + n) or meas['rendertests'].get(n.replace('fruity', ''))
                if rt and 'rendertest' not in it['tests']:
                    it['tests']['rendertest'] = f"{rt['test']}={rt['score']}"
                fs = meas.get('fl_score', {}).get(n)
                if fs and not any(x.startswith('FL sound') for x in g):
                    g.append(f'FL sound {fs[0]}/10 ({fs[1] or "?"})')
            b = it.get('bench')
            if b:
                nb = meas['nativebench'].get(b) or next((v for (gg, k, nm), v in meas['nativebench'].items() if gg == b[0] and k == b[1]), None)
                if nb:
                    g.append(f'CPU {nb[0]:.0f} instr/sample @48k/128, heap {nb[1]} KB')
                    it['tests']['nativebench'] = True
            p3 = meas['p3'].get(norm(it['name']), [])
            sc = [s for _, s, _ in p3 if s is not None]
            if p3:
                g.append(f'3rd-party pairs {len(p3)} (scored {len(sc)}, mean {sum(sc) / len(sc):.2f})' if sc else f'3rd-party pairs {len(p3)} (unscored)')
        if it['domain'] == 'G':
            fmt = {'G-flpImport': 'flp', 'G-alsImport': 'als', 'G-dawproject': 'dawproject', 'G-flm': 'flm', 'G-midiImport': 'mid', 'G-band': 'band',
                   'G-blx': 'blx', 'G-modules': 'module', 'G-lmms': 'mmp'}.get(it['id'])
            if fmt and fmt in meas['corpus']:
                ok, n = meas['corpus'][fmt]
                g.append(f'corpus 0.1.34: {ok}/{n} load')
                it['tests']['corpus'] = True
        if it['domain'] == 'M':
            for key, pat in (('M-startup', 'Empty start'), ('M-openHeavy', 'Thief'), ('M-playHeavy', 'playing'), ('M-idle', 'stopped'),
                             ('M-thirdPartyLoad', 'Surge'), ('M-uiPlaylist', '--uiperf'), ('M-memory', 'private WS')):
                if it['id'] == key and pat in meas['perf034']:
                    g.append('perf-lynx-vs-fl-0.1.34.md')
        it['measured'] = g


# file stems that are ordinary words: they would match unrelated tests and notes, so they give no keyword
STEM_STOP = {'effects', 'mainco', 'theme', 'sections', 'templates', 'history', 'toolbar', 'preferences', 'workspace', 'recorder', 'speech',
             'performance', 'offline', 'groove', 'meters', 'loudness', 'python', 'scheduler', 'metronome', 'updater', 'onboarding', 'notices',
             'dialogs', 'motion', 'splash', 'lyrics', 'comping', 'layout', 'exporter', 'package', 'paths', 'filetypes', 'instruments', 'denormals',
             'dither', 'performance', 'touchinput', 'dropouts', 'transport', 'counin', 'countin'}


def doc_keys(it):
    if it['domain'] in 'AB':
        ks = {it['name'].lower()}
        if it['fl_equivalent']:
            ks |= {x.strip().lower() for x in it['fl_equivalent'].split(',') if len(x.strip()) >= 4}
        if it.get('live_tag'):
            # a Live device: its .als tag, and its name only when it cannot be an ordinary word
            ks = {t.lower() for t in it.get('live_tags', []) if len(t) >= 5 and norm(t) != norm(it['live_tag'])}
            ks |= {f'<{t.lower()} ' for t in it.get('live_tags', [])}
            if ' ' in it['live_tag'] or '-' in it['live_tag']:
                ks.add(it['live_tag'].lower())
            ks.add('live ' + it['live_tag'].lower())
        return {k for k in ks if len(k) >= 4 and k not in ('eq', 'delay', 'reverb', 'filter', 'chorus', 'utility', 'limiter', 'compressor', 'distortion', 'synth', 'snare', 'kick', 'clap')}
    ks = set()
    for f in it['files']:
        stem = os.path.splitext(os.path.basename(f))[0]
        if len(stem) >= 6 and not f.startswith('!') and stem.lower() not in STEM_STOP:
            ks.add(stem.lower())
    for k in it['kws']:
        if len(k) >= 6 and not k.startswith('"'):
            ks.add(k)
    return ks


def attach_ledger(inv, ctx):
    rows = ctx['ledger']
    area_default = {}
    for it in inv.items.values():
        for a in it['areas']:
            area_default.setdefault(a, it['id'])
    area_default.update({
        'FL native generators/effects': None, 'FL 2025/2026 change log': None,
        'Live Racks + macros': 'A-InstrumentRack', 'Live Drum rack / Simpler': 'A-DrumRack',
        'FLM Effects': None, 'FLM Instruments': 'C-simpleDock', 'FLM Mixer': 'C-mixer', 'FLM Piano roll': 'C-pianoRoll', 'FLM Step sequencer': 'C-simpleDrumMachine',
        'BandLab Effects and presets': None, 'BandLab Online, social, store': 'I-onlineSessions',
        'GarageBand Amps + pedals': None, 'GarageBand Arranging + regions': 'C-simpleTimeline', 'GarageBand Drummer': 'C-simpleDrumMachine',
        'GarageBand Editors': 'C-pianoRoll', 'GarageBand Global tracks': 'E-tempoMap', 'GarageBand Learn to Play': 'K-onboarding',
        'GarageBand Live Loops + remix (iOS/Mac)': 'C-clipGrid', 'GarageBand Loops + media': 'C-loopBrowser', 'GarageBand Mix + Smart Controls': 'C-simpleDock',
        'GarageBand Recording': 'F-audioRecording', 'GarageBand Share + settings': 'C-exportDialog', 'GarageBand Touch instruments (iOS)': 'F-touchGamepad',
        'GarageBand file interop': 'G-band', 'GarageBand Projects + tracks': 'K-layoutSimple', 'BandLab Tutorials and onboarding': 'K-onboarding',
    })
    specific = [it for it in inv.items.values() if it['ledger_re']]
    plugin_by_norm = {}
    for it in inv.items.values():
        if it['domain'] in 'AB':
            plugin_by_norm.setdefault(norm(it['name']), it['id'])
            plugin_by_norm.setdefault(norm(re.sub(r'\s*\(Live\)$', '', it['name'])), it['id'])
    file_owner = inv.file_owner
    stats = collections.Counter()
    for r in rows:
        if r.get('_item'):
            stats['plugin-name'] += 1
            continue
        area = r['area']
        text = r['item']
        target = None
        if area in ('FLM Effects', 'BandLab Effects and presets', 'GarageBand Amps + pedals', 'BandLab Instruments', 'FLM Instruments'):
            n = norm(re.split(r'[:(]', text)[0])
            target = plugin_by_norm.get(n) or plugin_by_norm.get('pocket' + n)
            if target:
                stats['plugin-name'] += 1
        if not target:
            cands = [it for it in specific if re.search(it['ledger_re'], text) and (not it['areas'] or area in it['areas'] or area_default.get(area) in ('C-pianoRoll', 'C-playlist', 'C-channelRack', 'C-mixer', 'C-toolbar', 'C-settings', 'C-audioEditor', None))]
            if cands:
                target = cands[0]['id']
                stats['keyword'] += 1
        if not target and area_default.get(area):
            target = area_default[area]
            stats['area'] += 1
        if not target:
            ev = re.match(r'(?:ROLL:)?(src/[\w/.]+)', r.get('ev_ta') or '')
            if ev and ev.group(1) in file_owner:
                target = file_owner[ev.group(1)]
                stats['evidence-file'] += 1
        if not target and area == 'FL 2025/2026 change log':
            head = norm(re.sub(r'^\((Windows|macOS|Mac)\)\s*', '', text).split(':')[0])
            target = plugin_by_norm.get(head) or plugin_by_norm.get('fruity' + head) or plugin_by_norm.get(head.replace('fruity', ''))
            if not target:
                target = next((iid for pat, iid in TEXT_ROUTES if re.search(pat, text)), None)
            stats['change-log'] += bool(target)
        if not target and area in ('BandLab Effects and presets', 'GarageBand Amps + pedals', 'FLM Effects'):
            target = 'C-simpleDock'
            stats['effects-dock'] += 1
        if not target and area == 'Live own technologies and formats':
            target = live_tech_route(text)
            stats['live-tech'] += bool(target)
        r['_item'] = target or ''
        if not target:
            stats['unattributed'] += 1
    for r in rows:
        iid = r.get('_item')
        if not iid or iid not in inv.items:
            continue
        led = inv.items[iid]['ledger']
        led.setdefault('rows', 0)
        if r['ta'] == 'excluded':
            led['excluded'] = led.get('excluded', 0) + 1
            continue
        led['rows'] += 1
        led[r['ta']] = led.get(r['ta'], 0) + 1
        led['v3'] = led.get('v3', 0) + (int(r['value']) >= 3)
        led['v4'] = led.get('v4', 0) + (int(r['value']) >= 4)
        led['vmax'] = max(led.get('vmax', 0), int(r['value']))
    return stats


TEXT_ROUTES = [(r'(?i)piano ?roll', 'C-pianoRoll'), (r'(?i)playlist', 'C-playlist'), (r'(?i)mixer', 'C-mixer'), (r'(?i)channel rack|step seq', 'C-channelRack'),
               (r'(?i)browser', 'C-browser'), (r'(?i)plugin (picker|database)', 'C-pluginPicker'), (r'(?i)wrapper|plugin window|plugin editor', 'C-pluginWrapper'),
               (r'(?i)edison|audio editor|sample editor', 'C-audioEditor'), (r'(?i)render|export', 'C-exportDialog'), (r'(?i)record', 'F-audioRecording'),
               (r'(?i)automation', 'C-automation'), (r'(?i)midi script|controller|akai|novation|launchkey|\bpad', 'F-controllers'), (r'(?i)\bMIDI\b', 'F-midiInput'),
               (r'(?i)audio (device|driver|setting)|asio|wasapi|buffer', 'F-deviceSetup'), (r'(?i)setting|option', 'C-settings'), (r'(?i)\bundo|history', 'J-undo'),
               (r'(?i)save|backup|project', 'J-saveSafety'), (r'(?i)missing', 'J-missingFiles'), (r'(?i)crash', 'J-crashReports'), (r'(?i)loop starter', 'C-loopBrowser'),
               (r'(?i)stem', 'D-stems'), (r'(?i)theme|colou?r|font|icon|hint|menu', 'K-consistency'), (r'(?i)tempo|time signature', 'E-tempoMap'),
               (r'(?i)performance|cpu|faster|speed', 'M-playHeavy'), (r'(?i)gopher|tutorial|welcome', 'K-onboarding')]


def live_tech_route(text):
    for pat, iid in ((r'(?i)warp', 'E-timeStretch'), (r'(?i)link', 'F-abletonLink'), (r'(?i)clip launch|launch|follow action|legato|back to arrangement', 'C-clipGrid'),
                     (r'(?i)groove', 'D-groove'), (r'(?i)MPE', 'E-mpe'), (r'(?i)tuning', 'E-mpe'), (r'(?i)comping', 'F-comping'), (r'(?i)capture', 'F-captureMidi'),
                     (r'(?i)tempo follow', 'D-smartTempo'), (r'(?i)stem', 'D-stems'), (r'(?i)convert|slice to', 'D-audioToMidi'), (r'(?i)freeze', 'D-freeze'),
                     (r'(?i)racks', 'A-InstrumentRack'), (r'(?i)midi tools', 'D-midiTools'), (r'(?i)clip envelope', 'C-automation'), (r'(?i)scale', 'D-scaleTools'),
                     (r'(?i)similarity', 'C-browser'), (r'(?i)linked-track', 'C-liveArrangement'), (r'(?i)\.als read', 'G-alsImport'), (r'(?i)\.als write', 'G-alsExport'),
                     (r'(?i)\.ad[gv]|\.alc|\.alp|\.ams', 'G-presets'), (r'(?i)\.agr', 'G-grooveFiles'), (r'(?i)\.asd', 'D-warp'), (r'(?i)push|control-surface', 'F-controllers'),
                     (r'(?i)max for live|\.amxd', 'H-vst3'), (r'(?i)\.ask', 'K-theme')):
        if re.search(pat, text):
            return iid
    return None


# ======================================================================================================== tier and depth
def usage_value(it, usage):
    fl_total, live_total = max(usage.get('fl_projects', 0), 1), max(usage.get('live_sets', 0), 1)
    v, ev = 0, []
    own = it['kind'].startswith(('LYNX', 'Live device'))
    for nm in ({it['name']} if own else {it['name'], it['fl_equivalent'].split(',')[0].strip() if it['fl_equivalent'] else ''}) - {''}:
        if it['kind'].startswith('Live device'):
            break
        c = usage['fl'].get(nm, 0)
        if c:
            share = c / fl_total
            v = max(v, 5 if share >= .4 else 4 if share >= .2 else 3 if share >= .05 else 2)
            ev.append(f'FL demos {c}/{fl_total}')
            break
    tag = None
    if it.get('live_tag'):
        tag = it['live_tag']
    for t, n in usage['live'].items():
        if tag and norm(t) == norm(tag):
            share = n / live_total
            v = max(v, 5 if share >= .3 else 4 if share >= .1 else 3)
            ev.append(f'Live sets {n}/{live_total}')
            break
    return v, ev


# LYNX's own engines that stand in for no Live device: the value of the role they play (third-party product class it
# replaces, how often that role is used in the reference DAWs; curated, round 190wh). Live stand-ins are computed.
OWN_ROLE_VALUE = {'LYNX Tune': 5, 'Hush De-esser': 4, 'Ridge Strip': 3, 'Glow Leveler': 3, 'Aether': 3, 'Epoch Verb': 3, 'Foil Plate': 3,
                  'Nebula': 3, 'Halo': 3, 'Horizon': 2, 'Spiral Echo': 2, 'Orbit': 3, 'Lattice Mod': 2, 'Quell Denoiser': 3, 'Gemini Doubler': 3,
                  'Voice Shift': 3, 'Kiln Channel': 2, 'Fret Channel': 2, 'Strike Shaper': 3, 'Diptych': 3, 'Soundboard': 2, 'LYNX Model': 2,
                  'Hardware Insert': 1, 'X-Y-Z Controller': 1, 'Volume gate': 2, 'Pitch shift': 3, 'Crossover': 2, 'Rhythmic envelope': 2, 'Auto-pan': 3}

# where the device map names a special case first (AlsDevices.cpp: Compressor in Expand mode -> Sentry Gate)
PRIMARY_STANDIN = {'Compressor': 'Crest Compressor / Sentry Gate'}

LIVE_TAGS = {'Eq8': 'EQ Eight', 'Compressor2': 'Compressor', 'GlueCompressor': 'Glue Compressor', 'StereoGain': 'Utility', 'Reverb': 'Reverb', 'Delay': 'Delay',
             'Echo': 'Echo', 'MultibandDynamics': 'Multiband Dynamics', 'AutoFilter2': 'Auto Filter', 'AutoFilter': 'Auto Filter', 'Saturator': 'Saturator',
             'Overdrive': 'Overdrive', 'Limiter': 'Limiter', 'Gate': 'Gate', 'ChannelEq': 'Channel EQ', 'Chorus2': 'Chorus-Ensemble', 'AutoPan': 'Auto Pan-Tremolo',
             'Redux2': 'Redux', 'FilterEQ3': 'EQ Three', 'DrumBuss': 'Drum Buss', 'Hybrid': 'Hybrid Reverb', 'Roar': 'Roar', 'GrainDelay': 'Grain Delay',
             'Erosion2': 'Erosion', 'Vinyl': 'Vinyl Distortion', 'Corpus': 'Corpus', 'Looper': 'Looper', 'Spectral': 'Spectral Time', 'Transmute': 'Spectral Resonator',
             'OriginalSimpler': 'Simpler', 'MultiSampler': 'Sampler', 'Operator': 'Operator', 'InstrumentVector': 'Wavetable', 'InstrumentMeld': 'Meld', 'Drift': 'Drift',
             'DrumGroupDevice': 'Drum Rack', 'InstrumentGroupDevice': 'Instrument Rack', 'AudioEffectGroupDevice': 'Audio Effect Rack', 'MidiArpeggiator': 'Arpeggiator',
             'MidiChord': 'Chord', 'MidiPitcher': 'Pitch', 'MidiVelocity': 'Velocity', 'MidiNoteLength': 'Note Length', 'MidiScale': 'Scale', 'MidiRandom': 'Random',
             'PhaserNew': 'Phaser-Flanger', 'BeatRepeat': 'Beat Repeat', 'SpectrumAnalyzer': 'Spectrum', 'Tuner': 'Tuner', 'Vocoder': 'Vocoder', 'Amp': 'Amp',
             'Cabinet': 'Cabinet', 'Pedal': 'Pedal', 'Tube': 'Dynamic Tube', 'FrequencyShifter': 'Shifter', 'FilterDelay': 'Filter Delay', 'UltraAnalog': 'Analog',
             'LoungeLizard': 'Electric', 'StringStudio': 'Tension', 'Collision': 'Collision', 'InstrumentImpulse': 'Impulse', 'DrumSampler': 'Drum Sampler',
             'MidiEffectGroupDevice': 'MIDI Effect Rack', 'PluginDevice': '(third-party plugin)'}


def classify(inv, ctx):
    usage = ctx['usage']
    # Live device usage by display name (the device tags of the sets)
    live_named = collections.Counter()
    for tag, n in usage.get('live', {}).items():
        live_named[LIVE_TAGS.get(tag, tag)] += n
    usage = dict(usage)
    usage['live'] = dict(live_named)
    # LYNX engines inherit the value of the Live device / third-party role they stand in for
    stand_in = collections.defaultdict(int)
    for it in inv.items.values():
        if it['domain'] in 'AB' and it['kind'].startswith('Live device') and '-> LYNX ' in it['kind']:
            tgt = it['kind'].split('-> LYNX ', 1)[1]
            tgt = PRIMARY_STANDIN.get(it.get('live_tag', ''), tgt)
            v = max(it['value'], usage_value(it, usage)[0])
            # the first engine named is the device's stand-in; the others (rack members, alternative modes) one step lower
            for i, t in enumerate(x for x in re.split(r'[,()/]| rack', tgt) if norm(x)):
                stand_in[norm(t)] = max(stand_in[norm(t)], v if i == 0 else v - 1)
    for it in inv.items.values():
        dom = it['domain']
        if dom in 'AB':
            v, ev = usage_value(it, usage)
            v = max(v, it['value'], it['ledger'].get('vmax', 0))
            if it['enum'] == 'audioClip':
                v = max(v, 4)  # every FL project with audio clips plays them through this channel type
            if it['kind'].startswith(('LYNX own', 'LYNX built-in')):
                v = max(v, stand_in.get(norm(it['name']), 0), OWN_ROLE_VALUE.get(it['name'], 0))
                if it['kind'].startswith('LYNX built-in') and it['name'] in ('EQ', 'Compressor', 'Delay', 'Reverb', 'Limiter', 'Synth', 'Kick', 'Snare', 'Hat', 'Clap'):
                    v = max(v, 3)
            if 'no-sound' in it['flags'] or 'placeholder' in it['kind']:
                v = min(v, 2) if v else 1
            it['usage'] = {'value': v, 'evidence': ev}
            tier = 'top' if v >= 5 else 'common' if v >= 3 else 'rare'
        else:
            tier = it['tier0'] or 'common'
            if it['ledger'].get('v4', 0) >= 25 and tier != 'top':
                tier = 'top'
                it['notes'].append('tier raised: >= 25 ledger rows of value >= 4')
            it['usage'] = {'value': {'top': 5, 'common': 3, 'rare': 1}[tier], 'evidence': ['curated'] + ([f"ledger v>=4 rows {it['ledger'].get('v4', 0)}"] if it['ledger'].get('v4') else [])}
        it['tier'] = tier
        depth = it['depth0'] or {'top': 'deep', 'common': 'standard', 'rare': 'light'}[tier]
        blind = it['tests'].get('unit', 0) + it['tests'].get('selftest', 0) == 0 and it['rea'].get('docs', 0) == 0
        if blind and dom not in 'LM' and not it['id'].startswith('K-lang-'):
            it['flags'].append('blind-spot')
            if tier in ('top', 'common') and depth == 'light':
                depth = 'standard'
        if not it['tests'].get('unit') and not it['tests'].get('selftest') and dom not in 'LM' and not it['id'].startswith('K-lang-'):
            it['flags'].append('no-tests')
        if 'no-sound' in it['flags'] and depth == 'deep':
            depth = 'standard'
        it['depth'] = depth


# ======================================================================================================== output
def fmt_tests(t):
    parts = []
    if t.get('unit'):
        parts.append(f"unit {t['unit']} ({', '.join(t.get('unit_files', []))})")
    if t.get('selftest'):
        parts.append(f"selftest {t['selftest']}")
    if t.get('shots'):
        parts.append(f"shots {t['shots']}")
    for k in ('gold', 'nativebench', 'corpus'):
        if t.get(k):
            parts.append(k)
    if t.get('rendertest'):
        parts.append('FL render test ' + t['rendertest'])
    return '; '.join(parts) or '-'


def fmt_ledger(l):
    n = l.get('rows', 0)
    if not n:
        return '-'
    score = (l.get('covered', 0) + .5 * l.get('partial', 0)) / n * 100
    return f"{n} rows, {score:.0f} % exact(+½ partial), {l.get('missing', 0)} missing, v>=3 {l.get('v3', 0)}"


def write_outputs(inv, ctx, out):
    os.makedirs(out, exist_ok=True)
    rows = []
    for it in inv.items.values():
        code = it['files'][:4] + ([f"enum {it['enum']}"] if it['enum'] else [])
        notes = '; '.join([n for n in it['notes'] if n])
        row = {
            'id': it['id'], 'domain': it['domain'], 'name': it['name'], 'kind': it['kind'], 'layouts': it['layouts'],
            'fl_equivalent': it['fl_equivalent'] or '-', 'best_in_class': it['best_in_class'] or '-',
            'code': ' '.join(code) or '-', 'tests': fmt_tests(it['tests']),
            'rea_notes': f"{it['rea'].get('docs', 0)} docs" + (f" ({', '.join(it['rea'].get('top', []))})" if it['rea'].get('docs') else ''),
            'measured': '; '.join(it['measured']) or '-', 'ledger': fmt_ledger(it['ledger']),
            'usage': f"v{it['usage']['value']}" + (f" ({', '.join(it['usage']['evidence'])})" if it['usage']['evidence'] else ''),
            'tier': it['tier'], 'depth': it['depth'], 'subrows': str(it['subrows']),
            'flags': ' '.join(it['flags']) + (f' | {notes}' if notes else ''),
        }
        rows.append(row)
    with open(os.path.join(out, 'INVENTORY.tsv'), 'w', encoding='utf-8') as f:
        f.write('\t'.join(COLUMNS) + '\n')
        for r in rows:
            f.write('\t'.join(str(r[c]).replace('\t', ' ').replace('\n', ' ') for c in COLUMNS) + '\n')
    with open(os.path.join(out, 'INVENTORY-SUBROWS.tsv'), 'w', encoding='utf-8') as f:
        f.write('parent\ttype\tsub_id\ttext\twhere\tkeys\n')
        for s in inv.subrows:
            f.write('\t'.join(str(x).replace('\t', ' ') for x in s) + '\n')
    with open(os.path.join(out, 'INVENTORY-LEDGER.tsv'), 'w', encoding='utf-8') as f:
        f.write('key\tgroup\tarea\tvalue\tstatus\titem\tevidence\tinventory_id\n')
        for r in ctx['ledger']:
            f.write('\t'.join(str(x).replace('\t', ' ').replace('\n', ' ') for x in (r['key'], r['group'], r['area'], r['value'], r['ta'], r['item'], r.get('ev_ta', ''), r.get('_item', ''))) + '\n')
    meta = {'generated': datetime.datetime.now().isoformat(timespec='seconds'), 'repo_head': ctx['head'], 'counts': ctx['counts'], 'warnings': WARN}
    json.dump({'meta': meta, 'items': rows}, open(os.path.join(out, 'inventory.json'), 'w'), indent=1)
    write_summary(inv, ctx, rows, out)


def write_summary(inv, ctx, rows, out):
    by = collections.defaultdict(collections.Counter)
    for r in rows:
        by[r['domain']][r['tier']] += 1
        by[r['domain']]['depth-' + r['depth']] += 1
        by[r['domain']]['all'] += 1
    L = [f"# Audit 0.1.35 inventory: summary (generated by scripts/audit-inventory.py, {datetime.date.today().isoformat()})", '',
         f"Repo head `{ctx['head']}`. {len(rows)} items, {len(inv.subrows)} sub-rows, {len(ctx['ledger'])} ledger rows attributed "
         f"({ctx['counts']['ledger_attribution']}). Re-run: `python3 scripts/audit-inventory.py --out /mnt/e/lynx-work/audit035`.", '',
         '## Items per domain and tier', '', '| Domain | Items | top | common | rare | deep | standard | light |', '|---|---:|---:|---:|---:|---:|---:|---:|']
    tot = collections.Counter()
    for d in DOMAINS:
        c = by[d]
        tot.update(c)
        L.append(f"| {d} {DOMAINS[d]} | {c['all']} | {c['top']} | {c['common']} | {c['rare']} | {c['depth-deep']} | {c['depth-standard']} | {c['depth-light']} |")
    L.append(f"| **all** | **{tot['all']}** | {tot['top']} | {tot['common']} | {tot['rare']} | {tot['depth-deep']} | {tot['depth-standard']} | {tot['depth-light']} |")
    kinds = collections.Counter((r['domain'], r['kind'].split(',')[0].split(' -> ')[0]) for r in rows if r['domain'] in 'AB')
    L += ['', '## A / B by kind', '', '| Domain | Kind | Items |', '|---|---|---:|']
    for (d, k), n in sorted(kinds.items()):
        L.append(f'| {d} | {k} | {n} |')
    blind = [r for r in rows if 'blind-spot' in r['flags']]
    notests = [r for r in rows if 'no-tests' in r['flags'] and 'blind-spot' not in r['flags']]
    L += ['', f'## Blind spots: no tests and no REA / analysis note ({len(blind)})', '',
          'Ordered by tier. "No tests" = no unit TEST block, selftest or check names the item; "no note" = no docs/analise file names it.', '',
          '| Tier | ID | Name | Kind | Ledger |', '|---|---|---|---|---|']
    order = {'top': 0, 'common': 1, 'rare': 2}
    for r in sorted(blind, key=lambda r: (order[r['tier']], r['id'])):
        L.append(f"| {r['tier']} | {r['id']} | {r['name']} | {r['kind']} | {r['ledger']} |")
    L += ['', f'## No tests, but an analysis note exists ({len(notests)})', '', '| Tier | ID | Name | REA notes |', '|---|---|---|---|']
    for r in sorted(notests, key=lambda r: (order[r['tier']], r['id'])):
        L.append(f"| {r['tier']} | {r['id']} | {r['name']} | {r['rea_notes']} |")
    nomeas = [r for r in rows if r['domain'] in 'AB' and r['measured'] == '-' and 'no-sound' not in r['flags']]
    L += ['', f'## A / B items with no measurement at all ({len(nomeas)})', '',
          'No FL sound score, no nativebench row, no third-party pair: sound and CPU are unmeasured.', '',
          ', '.join(f"{r['id']} ({r['tier']})" for r in sorted(nomeas, key=lambda r: (order[r['tier']], r['id'])))]
    sub = collections.Counter(s[1] for s in inv.subrows)
    L += ['', '## Sub-rows by type', '', '| Type | Rows |', '|---|---:|'] + [f'| {k} | {v} |' for k, v in sorted(sub.items())]
    L += ['', '## Sources read', '']
    for k, v in ctx['counts'].items():
        L.append(f'- {k}: {v}')
    if WARN:
        L += ['', f'## Warnings ({len(WARN)})', ''] + [f'- {w}' for w in WARN[:80]]
    open(os.path.join(out, 'INVENTORY-SUMMARY.md'), 'w', encoding='utf-8').write('\n'.join(L) + '\n')


# ======================================================================================================== main
def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--out', default=os.path.join(WORK, 'audit035'))
    ap.add_argument('--work', default=WORK)
    ap.add_argument('--fl-root', default=FL_ROOT)
    ap.add_argument('--live-root', default=LIVE_ROOT)
    ap.add_argument('--ledger', default=None)
    ap.add_argument('--no-usage-scan', action='store_true')
    ap.add_argument('--quiet', action='store_true')
    a = ap.parse_args()
    ctx = {'counts': {}}
    try:
        ctx['head'] = subprocess.run(['git', '-C', REPO, 'rev-parse', '--short=10', 'HEAD'], capture_output=True, text=True).stdout.strip()
    except OSError:
        ctx['head'] = '?'
    ledger = a.ledger or os.path.join(a.work, 'rea033_190ta/ledger-rows-190ta.json')
    ctx['ledger'] = json.load(open(ledger)) if os.path.exists(ledger) else []
    ctx['meas'] = load_measurements(a.work)
    os.makedirs(a.out, exist_ok=True)
    ctx['usage'] = usage_scan(a.fl_root, a.live_root, os.path.join(a.out, 'usage-cache.json'), not a.no_usage_scan)
    ctx['als_map'] = {}
    for d in als_device_map(src('src/core/AlsDevices.cpp')):
        ctx['als_map'][norm(d['from'])] = ' / '.join(d['to'])
    for frm, to in (('Simpler', 'Sampler channel'), ('Sampler', 'DirectWave / Sampler channel'), ('Operator', 'Tetra'), ('Wavetable', 'Helix'), ('Meld', 'Braid'),
                    ('Drift', 'Synth'), ('Drum Rack', 'Drum Rack'), ('Instrument Rack', 'Instrument Rack'), ('Audio Effect Rack', 'Audio Effect Rack'),
                    ('MIDI Effect Rack', 'MIDI Effect Rack'), ('Arpeggiator', 'channel arpeggiator'), ('Pitch', 'notes (written into clips)'),
                    ('Velocity', 'notes (written into clips)'), ('Chord', 'notes (written into clips)'), ('Note Length', 'notes (written into clips)')):
        ctx['als_map'].setdefault(norm(frm), to)
    inv = Inventory()
    build_plugins(inv, ctx)
    build_curated(inv)
    build_reference_plugins(inv, ctx)
    tests, includes = load_tests()
    ctx['tests'] = TextIndex(tests)
    ctx['test_names'] = [(b[0], b[2]) for b in tests]
    ctx['test_includes'] = includes
    selft, shots = load_selftests()
    ctx['selftests'], ctx['shots'] = TextIndex(selft), TextIndex(shots)
    ctx['docs'] = TextIndex(load_docs())
    menus = build_subrows(inv)
    attach_evidence(inv, ctx)
    stats = attach_ledger(inv, ctx)
    classify(inv, ctx)
    ctx['counts'] = {
        'InstrumentKind / EffectKind values': f"{len(parse_enum(src('src/core/Song.h'), 'InstrumentKind'))} / {len(parse_enum(src('src/core/Song.h'), 'EffectKind'))}",
        'site catalogue entries': len(json.loads(src('website/_src/catalog.json') or '[]')),
        'third-party substitute entries (PluginSubstitutes.cpp)': len(ctx.get('subs', [])),
        '.als device translations (AlsDevices.cpp)': len(als_device_map(src('src/core/AlsDevices.cpp'))),
        'key-map actions': len(keymap_actions(src('src/core/KeyMap.cpp'))),
        'menu entries (tr() on menu lines of owned UI files)': menus,
        'unit TEST blocks': len(tests), 'selftest / check files': len(selft), 'snapshot shot files': len(shots),
        'docs/analise files': len(ctx['docs'].names), 'REA ledger rows (190ta)': len(ctx['ledger']),
        'ledger_attribution': ', '.join(f'{k} {v}' for k, v in stats.most_common()),
        'FL projects scanned for plugin use': ctx['usage'].get('fl_projects', 0), 'Live sets scanned for device use': ctx['usage'].get('live_sets', 0),
        'nativebench rows (48 kHz / 128, signal)': len(ctx['meas']['nativebench']), 'third-party pair rows (190wf)': sum(len(v) for v in ctx['meas']['p3'].values()),
    }
    write_outputs(inv, ctx, a.out)
    if not a.quiet:
        c = collections.Counter(it['domain'] for it in inv.items.values())
        print('items', len(inv.items), dict(sorted(c.items())), 'subrows', len(inv.subrows), 'warnings', len(WARN))
        print('ledger', ctx['counts']['ledger_attribution'])
        print('out', a.out)


if __name__ == '__main__':
    main()

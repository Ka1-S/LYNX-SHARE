#!/usr/bin/env python3
# Round 192b: the Plugin database written by this build, then LYNX 0.1.35.1 started on it (Linux).
#   dbdowngrade192b.py <this build> <0.1.35.1> <folder with ci-test-plugins.sh's plugins> <out folder>
# Needs Xvfb, openbox, xdotool and strace. The real programs, each with the same home folder one after the other:
#   1. this build finds the plugins, writes the database at the next start (its entries end with "end="); one is filed in "Mine", as a user does it in the file manager
#   2. 0.1.35.1 on it: no plugin is scanned, no entry is changed, no plugin is hidden or loses its folder or its kind
#   3. this build again: the same
# and 0.1.35.1 on a database of its own (what it does without this build), and once without its plugin list: there the scan must be seen (else the check is blind).
import json, os, re, shutil, subprocess, sys, time
from pathlib import Path

new, old, plugins, out = (Path(a).resolve() for a in sys.argv[1:5])
out.mkdir(parents=True, exist_ok=True)
here = 'ON_THIS_DISPLAY' in os.environ  # (an X server with a window manager is there already: $DISPLAY)
display = os.environ['DISPLAY'] if here else os.environ.get('DN', ':94')
rows, bad = [], 0


def say(ok, text):
    global bad
    bad += not ok
    rows.append(f"{'ok  ' if ok else 'FAIL'} {text}")
    print(rows[-1], flush=True)


def until(f, limit):
    end = time.time() + limit
    while time.time() < end:
        v = f()
        if v:
            return v
        time.sleep(.5)
    return None


class Home:
    def __init__(self, name):
        self.home = out / name
        self.prof = self.home / 'prof' / 'LYNX'
        self.prof.mkdir(parents=True)
        for f in plugins.iterdir():
            # (the one that is slow on purpose and the one that crashes on purpose stay out: the check is about the database)
            if 'Slow' in f.name or 'Crash' in f.name:
                continue
            to = self.home / ('.clap' if f.suffix == '.clap' else '.vst3') / f.name
            to.parent.mkdir(exist_ok=True)
            shutil.copytree(f, to) if f.is_dir() else shutil.copy(f, to)
        self.count = len(list(self.home.glob('.clap/*.clap')) + list(self.home.glob('.vst3/*.vst3')))
        (self.prof / 'setup-done.txt').write_text('1')
        self.db = None

    def list(self):
        try:
            text = (self.prof / 'plugins.xml').read_text()
        except OSError:
            return {}
        return {m[1]: m[2] for m in re.finditer(r'<PLUGIN\b[^>]*?name="(LYNX Test[^"]*)"[^>]*?isInstrument="(\d)"', text)}

    def entries(self):
        found = list(self.home.glob('**/Plugin database/Installed'))
        if not found:
            return {}
        self.db = found[0].parent
        return {str(p.relative_to(self.db)): (p.read_text(), p.stat().st_mtime_ns, p.stat().st_ino) for p in self.db.rglob('*.lynxplugin')}

    def start(self, exe, name, done, settle):
        env = {k: v for k, v in os.environ.items() if k not in ('WAYLAND_DISPLAY', 'PULSE_SERVER', 'LYNX_TEST_MODE')}
        env.update(DISPLAY=display, HOME=str(self.home), XDG_CONFIG_HOME=str(self.home / '.config'), XDG_DATA_HOME=str(self.home / '.local/share'),
                   LYNX_PROFILE_DIR=str(self.home / 'prof'), LYNX_OFFLINE='1', LYNX_NO_FL='1')
        trace = out / f'{self.home.name}-{name}.trace'
        p = subprocess.Popen(['strace', '-f', '--seccomp-bpf', '-qq', '-s', '300', '-e', 'trace=execve', '-e', 'signal=none', '-o', str(trace), str(exe)], env=env, cwd=self.home,
                             stdout=open(out / f'{self.home.name}-{name}.txt', 'w'), stderr=subprocess.STDOUT)
        window = until(lambda: subprocess.run(['xdotool', 'search', '--name', 'LYNX SHARE'], env=env, capture_output=True, text=True).stdout.split(), 90)
        ready = until(done, 150)
        time.sleep(settle)
        subprocess.run(['import', '-window', 'root', str(out / f'{self.home.name}-{name}.png')], env=env)
        for w in subprocess.run(['xdotool', 'search', '--onlyvisible', '--name', 'LYNX SHARE'], env=env, capture_output=True, text=True).stdout.split():
            subprocess.run(['wmctrl', '-i', '-c', hex(int(w))], env=env)
        try:
            code = p.wait(60)
        except subprocess.TimeoutExpired:
            p.terminate()
            code = 'did not end'
        scans = [m[1] for m in re.finditer(r'execve\([^\n]*"--scan-one", "[^"]*", "([^"]*)"', trace.read_text())]
        return dict(window=bool(window), ready=bool(ready), exit=code, scans=sorted(os.path.basename(s) for s in scans))


def folders(home):
    return {f.name: f.read_text() for f in (home.prof / 'plugin-database.txt', home.prof / 'plugin-names.txt') if f.exists()}


def own(path): # not Installed's: that folder is LYNX's own list, and a version whose built-in plugins are others writes it again
    return not path.startswith('Installed')


def kinds(entries): # file -> key, kind: the user's folders and every scanned plugin
    o = {}
    for path, (text, _, _) in entries.items():
        if not own(path) and 'LYNX Test' not in path:
            continue
        o[path] = (re.search(r'^key=(.*)$', text, re.M)[1], re.search(r'^kind=(.*)$', text, re.M)[1])
    return o


def file_one(home): # as in the file manager: a scanned plugin's entry copied from Installed into a folder of the user's
    one = next(p for p in home.db.rglob('*.lynxplugin') if 'Installed' in p.parts and 'LYNX Test Synth' in p.name)
    mine = home.db / 'Generators' / 'Mine'
    mine.mkdir(parents=True, exist_ok=True)
    shutil.copy(one, mine / one.name)
    return f'Generators/Mine/{one.name}'


x = wm = None
if not here:
    x = subprocess.Popen(['Xvfb', display, '-screen', '0', '1600x900x24', '-nolisten', 'tcp'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(2)
    wm = subprocess.Popen(['openbox', '--sm-disable'], env=dict(os.environ, DISPLAY=display), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1)
try:
    for name, first in (('written-by-this', new), ('written-by-0.1.35.1', old)):
        h = Home(name)
        found = lambda: len(h.list()) >= h.count
        a = h.start(first, '0-first', found, 8)
        say(a['window'] and a['ready'] and len(a['scans']) >= h.count and a['exit'] == 0, f'{name}: the first start finds the {h.count} plugins {json.dumps(a)}')
        a = h.start(first, '1-written', lambda: sum('Installed' in p and 'LYNX Test' in p for p in h.entries()) >= h.count, 5)
        say(a['ready'] and a['scans'] == [] and a['exit'] == 0, f'{name}: the next start writes their entries {json.dumps(a)}')
        if not a['ready']:
            continue
        filed = file_one(h)
        b = h.start(first, '2-filed', lambda: 'Mine' in str(folders(h)), 10)
        say(b['scans'] == [] and b['exit'] == 0, f'{name}: its own second start scans nothing {json.dumps(b)}')
        before, listed, model = h.entries(), h.list(), folders(h)
        ends = sum(t.endswith('\nend=\n') for t, _, _ in before.values())
        say(ends == (len(before) if first == new else 0) and filed in before, f'{name}: {len(before)} entries, {ends} end with "end="')
        for step, exe in (('3-0.1.35.1', old), ('4-this', new)):
            c = h.start(exe, step, lambda: True, 15)
            after = h.entries()
            changed = sorted(p for p in before.keys() | after.keys() if before.get(p) != after.get(p))
            say(c['window'] and c['exit'] == 0 and c['scans'] == [], f'{name}, then {step}: starts and scans nothing {json.dumps(c)}')
            say(h.list() == listed and '1' in listed.values() and '0' in listed.values(), f'{name}, then {step}: the same {len(listed)} plugins, {sum(v == "1" for v in listed.values())} of them instruments')
            say(kinds(after) == kinds(before), f'{name}, then {step}: the same {len(after)} entries with their kinds and folders')
            say(folders(h) == model and 'Mine' in str(model), f'{name}, then {step}: folders, names and hidden plugins as before')
            for f, text in folders(h).items():
                for line in sorted(set(text.splitlines()) ^ set(model.get(f, '').splitlines()))[:12]:
                    print('     differs in', f, '|', line)
            mine = [p for p in changed if own(p)]
            say(not mine, f"{name}, then {step}: no entry in the user's folders written again {mine[:3]} {len(mine)}; in Installed {len(changed) - len(mine)} of {sum(not own(p) for p in after)}")
            before, model = after, folders(h)
        if first == old:
            (h.prof / 'plugins.xml').unlink()
            d = h.start(old, '5-no-list', found, 5)
            say(len(d['scans']) > 0, f'{name}: without its plugin list the scan is seen {json.dumps(d)}')
finally:
    for p in (wm, x):
        if p:
            p.terminate()
    (out / 'rows.txt').write_text('\n'.join(rows) + '\n')
print('bad', bad)
sys.exit(bad != 0)

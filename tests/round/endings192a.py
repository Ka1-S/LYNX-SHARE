# endings192a.py <LYNX> <label> <work folder>: LYNX is ended in one way after the other, and its next start says what it made of it (round 192a)
import hashlib, os, re, shutil, signal, subprocess, struct, sys, time, pathlib
app, label, work = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
SIM = {'computer restarted (simulated: another boot id)'}

def run(cmd): return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True).stdout
def until(what, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if what(): return True
        time.sleep(0.25)
    return False

def start(profile, display, group=None, qa=None, project=None):
    env = dict(os.environ, LYNX_PROFILE_DIR=str(profile), LYNX_TEST_MODE='1', LYNX_OFFLINE='1', DISPLAY=display)
    env.pop('WAYLAND_DISPLAY', None); env.pop('XDG_DOCUMENTS_DIR', None)
    env['HOME'] = str(profile / 'home'); (profile / 'home').mkdir(exist_ok=True) # (a home folder for each case: takes go to its documents)
    if qa: env['LYNX_QA_END'] = qa
    if qa and 'recording' in qa: env['LYNX_TEST_DEVICE_HANG'] = '1'
    def before():
        os.setsid()
        for s in (signal.SIGINT, signal.SIGQUIT, signal.SIGTERM, signal.SIGHUP): signal.signal(s, signal.SIG_DFL)
    cmd = [app] if group is None else ['bash', '-c', 'echo $$ > "$0/cgroup.procs"; exec "$1"', group, app]
    if project: cmd.append(str(project))
    with open(work / 'app.log', 'a') as log: p = subprocess.Popen(cmd, env=env, stdout=log, stderr=log, preexec_fn=before)
    def up(): return any('start-up finished' in f.read_text(errors='replace') for f in profile.rglob('session-*.txt') if f.exists()) or p.poll() is not None
    return p, until(up, 90) and p.poll() is None

def x_server(number):
    x = subprocess.Popen(['Xvfb', number, '-screen', '0', '1280x800x24', '-nolisten', 'tcp'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(2); wm = subprocess.Popen(['openbox'], env=dict(os.environ, DISPLAY=number), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(1)
    return x, wm

def close_window(p, display):
    env = dict(os.environ, DISPLAY=display)
    for w in subprocess.run(['wmctrl', '-l'], env=env, stdout=subprocess.PIPE, text=True).stdout.splitlines():
        subprocess.run(['wmctrl', '-i', '-c', w.split()[0]], env=env)

# (this build only) name: LYNX_QA_END, what the next start has to say, the longest time the end may take
MORE = {'SIGTERM, unsaved work': ('modified', 'normal, backup offered', 8), 'SIGTERM and SIGHUP together, unsaved work': ('modified', 'normal, backup offered', 8),
        'SIGTERM, unsaved work, the X server gone': ('modified', 'normal, backup offered', 8), 'SIGTERM, the close hangs': ('blocked', 'normal, backup offered', 14),
        'SIGTERM twice, the close hangs': ('blocked', 'normal, backup offered', 5), 'SIGTERM, LYNX frozen': ('frozen', 'unexpected', 3),
        'SIGTERM, a project opened and changed': ('modified', 'normal, backup offered', 8), 'X server gone, unsaved work': ('modified', 'unexpected, crash box', 8),
        'SIGTERM while recording': ('recording', 'normal, backup offered, take offered', 8),
        'SIGTERM while recording, the close hangs': ('recording+blocked', 'normal, backup offered, take offered', 14),
        'SIGTERM twice while recording, the close hangs': ('recording+blocked', 'normal, backup offered, take offered', 5),
        'X server gone while recording': ('recording', 'unexpected, crash box, take offered', 8),
        'SIGKILL while recording': ('recording', 'unexpected, take offered', 3)}
# a take: how long it is and how loud, after the next start put it right
def take_of(profile):
    files = [f for f in profile.rglob('*.wav') if f.name != 'tone.wav']
    print('  takes:', [f'{f.relative_to(profile)} {f.stat().st_size}' for f in files])
    if len(files) != 1: return 0.0, 0.0
    data = files[0].read_bytes(); at, fmt, sound = 12, None, None
    while at + 8 <= len(data) and data[:4] in (b'RIFF', b'RF64'):
        name, size = data[at:at + 4], struct.unpack('<I', data[at + 4:at + 8])[0]
        if name == b'fmt ': fmt = struct.unpack('<HHIIHH', data[at + 8:at + 24])
        if name == b'data': sound = (at + 8, size); break
        at += 8 + size + size % 2
    if fmt is None or sound is None or sound[0] + sound[1] > len(data): print('  the take cannot be read:', fmt, sound, len(data)); return -1.0, 0.0
    channels, rate, bits = fmt[1], fmt[2], fmt[5]; step = bits // 8; samples = range(sound[0], sound[0] + sound[1] - step + 1, step * 7)
    if bits == 32 and data[sound[0] - 8:].startswith(b'data') and (fmt[0] == 3 or b'\x03\x00\x00\x00\x00\x00\x10\x00' in data[:at]): top = max((abs(struct.unpack('<f', data[i:i + 4])[0]) for i in samples), default=0.0)
    else: top = max((abs(int.from_bytes(data[i:i + step], 'little', signed=True)) for i in samples), default=0) / float(1 << (bits - 1))
    return sound[1] / (step * channels) / rate, top
def texts(folder, pattern): return [f for f in folder.rglob(pattern) if b'endings192a' in f.read_bytes()]
project_text = None # (a real project: the first backup a case leaves)
result, times, freezes, problems = {}, {}, set(), []
for name in ['window closed', 'SIGTERM', 'SIGHUP', 'SIGINT', 'SIGQUIT', 'SIGKILL', 'X server gone', 'SIGTERM, then the X server gone', 'out of memory', *SIM, *(MORE if label == 'now' else {})]:
    folder = work / re.sub(r'\W+', '-', name); shutil.rmtree(folder, ignore_errors=True); profile = folder / 'profile'; profile.mkdir(parents=True)
    display, x, group, project = ':98', x_server(':98'), None, None
    if 'a project opened' in name and project_text is not None:
        project = folder / 'My song.lynx'; project.write_bytes(project_text); before = hashlib.sha256(project_text).hexdigest()
    if name == 'out of memory':
        group = '/sys/fs/cgroup/lynx192a'
        subprocess.run(['sudo', 'bash', '-c', f'mkdir -p {group} && echo max > {group}/memory.max && chmod -R a+rw {group} /sys/fs/cgroup/cgroup.procs'])
    p, up = start(profile, display, group, MORE[name][0] if name in MORE else None, project)
    if not up: result[name] = 'NOT STARTED'; print(name, 'did not start: exit', p.poll(), flush=True); p.kill(); p.wait(); [q.kill() for q in x]; [q.wait() for q in x]; continue
    recording = 'recording' in name; recorded = 0.0
    if recording:
        until(lambda: any(profile.rglob('recording-started.txt')), 30); said = [f.read_text().strip() for f in profile.rglob('recording-started.txt')]
        if said != ['recording']: problems.append(f'{name}: the recording did not start: {said}')
    time.sleep(8); began = time.time(); recorded = 8.0
    one = {'SIGTERM': signal.SIGTERM, 'SIGHUP': signal.SIGHUP, 'SIGINT': signal.SIGINT, 'SIGQUIT': signal.SIGQUIT, 'SIGKILL': signal.SIGKILL}
    if name in one: os.kill(p.pid, one[name])
    elif name == 'window closed': close_window(p, display)
    elif name in SIM: os.kill(p.pid, signal.SIGKILL)
    elif name.startswith('X server gone'): x[0].kill()
    elif name.startswith('SIGKILL'): os.kill(p.pid, signal.SIGKILL)
    elif name in MORE:
        os.kill(p.pid, signal.SIGTERM)
        if 'SIGHUP' in name: os.kill(p.pid, signal.SIGHUP)
        if 'X server' in name: time.sleep(0.05); x[0].kill()
        if 'twice' in name: time.sleep(3); os.kill(p.pid, signal.SIGTERM)
    elif name.startswith('SIGTERM,'): os.kill(p.pid, signal.SIGTERM); time.sleep(0.05); x[0].kill()
    else: subprocess.run(['sudo', 'bash', '-c', f'echo 0 > {group}/memory.swap.max; echo 20M > {group}/memory.max'])
    try: code = p.wait(30)
    except subprocess.TimeoutExpired: code = 'still running after 30 s'; p.kill(); p.wait()
    took = time.time() - began; files = list(profile.rglob('session-*.txt'))
    if name in SIM:
        for f in files: f.write_text(re.sub(r'(info\.life=.* )(\S+)( \S+\n)', r'\1another-boot\3', f.read_text()))
    steps = [l for f in files for l in f.read_text(errors='replace').splitlines() if l.startswith('step=')]
    [q.kill() for q in x]; [q.wait() for q in x]
    x = x_server(':98'); p, up = start(profile, ':98'); time.sleep(5)
    for _ in range(4 if recording else 0): # (each box is answered with Escape: the next one waits for it)
        subprocess.run(['xdotool', 'key', 'Escape'], env=dict(os.environ, DISPLAY=':98'), stderr=subprocess.DEVNULL); time.sleep(2.5)
    log = '\n'.join(f.read_text(errors='replace') for f in profile.rglob('test-mode.log'))
    if up: close_window(p, ':98')
    try: p.wait(20)
    except subprocess.TimeoutExpired: p.kill(); p.wait()
    [q.kill() for q in x]; [q.wait() for q in x]
    notice = re.findall(r'"closed unexpectedly" notice \(last step: (.*)\)', log); seen = re.findall(r'seen by the next start: (.*)', log)
    result[name] = ('unexpected' if notice else 'normal') + (', backup offered' if 'backup of the last close offered' in log else '') + (', crash box' if 'recovery box' in log else '') + (', take offered' if 'interrupted takes offered' in log else '')
    times[name] = took
    if recording:
        length, loud = take_of(profile); print(f'  the take: {length:.2f} s, peak {loud:.3f}; at least {recorded - 1.5:.1f} s wanted')
        if length < recorded - 1.5 or loud < 0.02: problems.append(f'{name}: the take has {length:.2f} s, peak {loud:.3f}')
    elif name in MORE and 'frozen' not in name: # (the unsaved change is in the file the next start offers)
        kept = texts(profile, '*.lynx'); print('  backups with the change:', [f.name for f in kept])
        if not kept: problems.append(f'{name}: no backup holds the change')
        elif project_text is None: project_text = kept[0].read_bytes()
    if project is not None and hashlib.sha256(project.read_bytes()).hexdigest() != before: problems.append(f'{name}: the project file was changed')
    if 'a project opened' in name and project is None: problems.append(f'{name}: no project to open')
    if any('UI not responding' in l for l in steps): freezes.add(name)
    print(f'{label} | {name} | exit {code} after {took:.1f} s | {"freeze noted" if any("UI not responding" in s for s in steps) else "no freeze"} | session left: {"yes" if files else "no"} | last step: {steps[-1][5:] if steps else "-"} | next start: {result[name]}'
          + (f' | {seen[-1]}' if seen else ''), flush=True)
for x in problems: print('FAIL', x)
ok = not problems and all(v != 'NOT STARTED' for v in result.values()) and result['window closed'] == 'normal'
if label == 'now':
    for name in ('SIGTERM', 'SIGHUP', 'SIGINT', 'SIGQUIT', 'SIGTERM, then the X server gone', *MORE):
        wanted = MORE[name][1] if name in MORE else 'normal'
        if result[name] != wanted: ok = False; print(f'FAIL {name}: {result[name]}, wanted {wanted}')
    for name in ('SIGKILL', 'out of memory', *SIM):
        if not result[name].startswith('unexpected'): ok = False; print(f'FAIL {name}: {result[name]}, wanted unexpected')
    for name in MORE:
        if times.get(name, 0) > MORE[name][2]: ok = False; print(f'FAIL {name}: took {times[name]:.1f} s')
    if 'SIGTERM, LYNX frozen' not in freezes: ok = False; print('FAIL the frozen LYNX is not known as a freeze')
sys.exit(0 if ok else 1)

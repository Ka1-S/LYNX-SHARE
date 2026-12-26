# endings192a.py <LYNX> <label> <work folder>: LYNX is ended in one way after the other, and its next start says what it made of it (round 192a)
import os, re, shutil, signal, subprocess, sys, time, pathlib
app, label, work = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
SIM = {'computer restarted (simulated: another boot id)'}

def run(cmd): return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True).stdout
def until(what, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if what(): return True
        time.sleep(0.25)
    return False

def start(profile, display, group=None):
    env = dict(os.environ, LYNX_PROFILE_DIR=str(profile), LYNX_TEST_MODE='1', LYNX_OFFLINE='1', DISPLAY=display)
    env.pop('WAYLAND_DISPLAY', None)
    def before():
        os.setsid()
        for s in (signal.SIGINT, signal.SIGQUIT, signal.SIGTERM, signal.SIGHUP): signal.signal(s, signal.SIG_DFL)
    cmd = [app] if group is None else ['bash', '-c', 'echo $$ > "$0/cgroup.procs"; exec "$1"', group, app]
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

result = {}
for name in ['window closed', 'SIGTERM', 'SIGHUP', 'SIGINT', 'SIGQUIT', 'SIGKILL', 'X server gone', 'SIGTERM, then the X server gone', 'out of memory', *SIM]:
    folder = work / re.sub(r'\W+', '-', name); shutil.rmtree(folder, ignore_errors=True); profile = folder / 'profile'; profile.mkdir(parents=True)
    display, x, group = ':98', x_server(':98'), None
    if name == 'out of memory':
        group = '/sys/fs/cgroup/lynx192a'
        subprocess.run(['sudo', 'bash', '-c', f'mkdir -p {group} && chmod -R a+rw {group} /sys/fs/cgroup/cgroup.procs'])
    p, up = start(profile, display, group)
    if not up: result[name] = 'NOT STARTED'; print(name, 'did not start', flush=True); [q.kill() for q in x]; continue
    time.sleep(6)
    one = {'SIGTERM': signal.SIGTERM, 'SIGHUP': signal.SIGHUP, 'SIGINT': signal.SIGINT, 'SIGQUIT': signal.SIGQUIT, 'SIGKILL': signal.SIGKILL}
    if name in one: os.kill(p.pid, one[name])
    elif name == 'window closed': close_window(p, display)
    elif name in SIM: os.kill(p.pid, signal.SIGKILL)
    elif name.startswith('SIGTERM,'): os.kill(p.pid, signal.SIGTERM); time.sleep(0.05); x[0].kill()
    elif name == 'X server gone': x[0].kill()
    else: subprocess.run(['sudo', 'bash', '-c', f'echo 0 > {group}/memory.swap.max; echo 20M > {group}/memory.max'])
    try: code = p.wait(30)
    except subprocess.TimeoutExpired: code = 'still running after 30 s'; p.kill(); p.wait()
    files = list(profile.rglob('session-*.txt'))
    if name in SIM:
        for f in files: f.write_text(re.sub(r'(info\.life=.* )(\S+)( \S+\n)', r'\1another-boot\3', f.read_text()))
    steps = [l for f in files for l in f.read_text(errors='replace').splitlines() if l.startswith('step=')]
    [q.kill() for q in x]; [q.wait() for q in x]
    x = x_server(':98'); p, up = start(profile, ':98'); time.sleep(5)
    log = '\n'.join(f.read_text(errors='replace') for f in profile.rglob('test-mode.log'))
    if up: close_window(p, ':98')
    try: p.wait(20)
    except subprocess.TimeoutExpired: p.kill(); p.wait()
    [q.kill() for q in x]; [q.wait() for q in x]
    notice = re.findall(r'"closed unexpectedly" notice \(last step: (.*)\)', log); seen = re.findall(r'seen by the next start: (.*)', log)
    result[name] = 'unexpected' if notice else 'normal'
    print(f'{label} | {name} | exit {code} | session left: {"yes" if files else "no"} | last step: {steps[-1][5:] if steps else "-"} | next start: {result[name]}'
          + (f' | {seen[-1]}' if seen else ''), flush=True)
sys.exit(0 if all(v != 'NOT STARTED' for v in result.values()) and result['window closed'] == 'normal' else 1)

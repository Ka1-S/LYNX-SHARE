#!/usr/bin/env bash
# profile-matrix.sh (round 191d, NOTES-SWEEP C13; QUALITY-SCORECARD gap: issue #433's class). Settings files that real
# users have: every LYNX extra on, every one off, each layout style, every key-map action pinned to the toolbar (on two
# pages, coloured), a reporter's own file (#433: 0.1.33 crashed at every start with it), and damaged copies (empty, cut in
# half, one byte, random bytes, a 2 MB line). LYNX starts with each profile as a user starts it (window, test mode, an
# optional project), runs WAIT seconds, then gets SIGTERM; a crash, an early exit, a hang at quit or a new crash file in
# the profile fails the run. Some profiles also run one self-test check (CHECKS) and need its "<check>=OK" / "result=OK".
#
# env HANG_BT="<gdb>" saves the stacks of a process that hangs at quit (<profile>/hang-bt.txt).
# usage: profile-matrix.sh --app LYNX --out DIR [--project P] [--wait 12] [--checks "round190ws"] [--only a,b] [--list]
#        profile-matrix.sh --selftest
# Needs a display (DISPLAY set, e.g. under xvfb-run -a) and python3. Exit 0 only when every run passes; DIR/MATRIX.md
# has the table, DIR/<profile>/ the profile after the run and its log. Reporter profiles: put a folder with their files
# under tests/profiles/<name>/ (nothing personal: no paths, names or tokens) and it joins the matrix.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
APP=""; OUT=""; PROJECT=""; WAIT=12; CHECKS="round190ws"; ONLY=""; LIST=0

make_profiles () { # <dir>: one folder per profile, each with prof/ (LYNX_PROFILE_DIR)
  python3 -I - "$REPO" "$1" <<'PY'
import os, random, re, sys
repo, out = sys.argv[1], sys.argv[2]
ex = open(os.path.join(repo, "src/core/LynxExtras.h"), encoding="utf-8").read()
items = re.findall(r'\{\s*"([a-zA-Z0-9.]+)",\s*TR_NOOP.*?"ui-options\.txt:([A-Za-z0-9_]+)"\s*\}', ex, re.S)
keymap = open(os.path.join(repo, "src/core/KeyMap.cpp"), encoding="utf-8").read()
actions = sorted(set(re.findall(r'\{\s*"([a-z][A-Za-z0-9]*\.[A-Za-z0-9.]+)",\s*TR_NOOP', keymap)))
inc = open(os.path.join(repo, "src/Issue433UiOptions.inc"), encoding="utf-8").read()
issue433 = inc[inc.index('R"issue433(') + len('R"issue433('):inc.rindex(')issue433"')]
assert len(items) > 100 and len(actions) > 200, (len(items), len(actions))

def write(name, files):
    d = os.path.join(out, name, "prof")
    os.makedirs(d, exist_ok=True)
    for rel, data in files.items():
        p = os.path.join(d, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(data if isinstance(data, bytes) else data.encode("utf-8"))

def extras(on):
    lines = [f"{key}={'1' if on else '0'}" for _, key in items]
    lines.append("extrasUserSet=" + ",".join(i for i, _ in items))
    return lines

def esc(s):
    return s.replace("%", "%25").replace(":", "%3A").replace(",", "%2C")

pins = ",".join(f"{esc(a)}:{esc(a)}:0:{(0xFF000000 | (i * 2654435761) & 0xFFFFFF):08X}:{i % 2}" for i, a in enumerate(actions))
write("fresh", {})
for style in ("pattern", "clipLaunch", "simple"):
    for on in (True, False):
        write(f"{style}-extras-{'on' if on else 'off'}", {"ui-options.txt": "\n".join(extras(on) + [f"layoutStyle={style}"]) + "\n"})
write("pins-every-action", {"ui-options.txt": "\n".join(extras(True) + [f"toolbarPins={pins}", "pinnedActions=1"]) + "\n"})
write("reporter-433", {"ui-options.txt": issue433})
rnd = random.Random(191)
full = "\n".join(extras(True) + ["layoutStyle=simple"]) + "\n"
damaged = {
    "damaged-empty": b"",
    "damaged-half": full[: len(full) // 2].encode(),
    "damaged-one-byte": full[:1].encode(),
    "damaged-random": bytes(rnd.randrange(256) for _ in range(len(full))),
    "damaged-long-line": ("layoutStyle=" + "x" * (2 << 20) + "\n" + full).encode(),
    "damaged-bad-values": "\n".join(f"{k}=9999999999999999999999" for _, k in items).encode() + b"\nlayoutStyle=\xff\xfe\nextrasUserSet=,,,\n",
}
for name, data in damaged.items():
    write(name, {"ui-options.txt": data, "workspace.txt": data, "keys.json": data})
rep = os.path.join(repo, "tests", "profiles")
if os.path.isdir(rep):
    for name in sorted(os.listdir(rep)):
        src = os.path.join(rep, name)
        if os.path.isdir(src):
            files = {}
            for root, _, fs in os.walk(src):
                for f in fs:
                    files[os.path.relpath(os.path.join(root, f), src)] = open(os.path.join(root, f), "rb").read()
            write("reporter-" + name, files)
print(f"profiles: {len(os.listdir(out))} ({len(items)} extras, {len(actions)} actions pinned)")
PY
}

run_one () { # <profile dir> <name>; prints one table row, returns 0 on pass
  local P=$1 name=$2 log=$1/run.log verdict=ok rc sig alive=1 t0 extra=""
  local H=$P/home; mkdir -p "$H" "$P/cfg" "$P/cache" "$P/data"
  t0=$(date +%s)
  : > "$P/.start"
  ( export HOME=$H XDG_CONFIG_HOME=$P/cfg XDG_CACHE_HOME=$P/cache XDG_DATA_HOME=$P/data LYNX_PROFILE_DIR=$P/prof LYNX_TEST_MODE=1 LYNX_NO_FL=1
    unset WAYLAND_DISPLAY LYNX_FL_INSTALL
    if [ -n "$PROJECT" ]; then exec prlimit --as=6442450944 -- "$APP" "$PROJECT"; else exec prlimit --as=6442450944 -- "$APP"; fi
  ) > "$log" 2>&1 &
  local pid=$!
  for _ in $(seq 1 $((WAIT * 4))); do kill -0 $pid 2>/dev/null || { alive=0; break; }; sleep 0.25; done
  if [ $alive = 1 ]; then
    kill -TERM $pid 2>/dev/null
    for _ in $(seq 1 60); do kill -0 $pid 2>/dev/null || break; sleep 0.25; done
    if kill -0 $pid 2>/dev/null; then
      # HANG_BT=<gdb command> (round 191d): every thread's stack of the hung process into <profile>/hang-bt.txt first
      [ -n "${HANG_BT:-}" ] && timeout 120 $HANG_BT -batch -p $pid -ex "thread apply all bt 30" > "$P/hang-bt.txt" 2>&1
      kill -KILL $pid 2>/dev/null; verdict="hang at quit"
    fi
  fi
  wait $pid; rc=$?
  sig=-; [ $rc -gt 128 ] && sig=$((rc - 128))
  local crashes; crashes=$(find "$P" -newer "$P/.start" -iname 'crash*.txt' -type f 2>/dev/null | wc -l)
  if [ "$verdict" = ok ]; then
    if [ "$crashes" -gt 0 ] || { [ "$sig" != - ] && [ "$sig" != 15 ]; }; then verdict="crash (signal $sig, $crashes crash file(s))"
    elif [ $alive = 0 ]; then verdict="exit before $WAIT s (rc $rc)"; fi
  fi
  # one self-test check with this profile (the profiles a user is most likely to have)
  case "$name" in fresh|*-extras-on|*-extras-off|pins-every-action|reporter-*)
    for c in $CHECKS; do
      [ "$verdict" = ok ] || break
      ( export HOME=$H XDG_CONFIG_HOME=$P/cfg XDG_CACHE_HOME=$P/cache XDG_DATA_HOME=$P/data LYNX_PROFILE_DIR=$P/prof LYNX_TEST_MODE=1 LYNX_NO_FL=1
        unset WAYLAND_DISPLAY LYNX_FL_INSTALL
        exec timeout 300 prlimit --as=6442450944 -- "$APP" --"$c"test "$P/$c.txt" ) >> "$log" 2>&1
      local crc=$?
      if [ $crc -ge 128 ]; then verdict="check $c: crashed (exit $crc)"
      elif ! grep -aqE "^(result|$c)=OK" "$P/$c.txt" 2>/dev/null; then verdict="check $c: $(grep -a -m1 -E 'FAIL|^result=' "$P/$c.txt" 2>/dev/null | cut -c1-80) (exit $crc)"; fi
      extra="$extra $c"
    done;;
  esac
  echo "| $name | $verdict | $rc | $(( $(date +%s) - t0 )) |${extra:- -} |"
  [ "$verdict" = ok ]
}

selftest () {
  local t; t=$(mktemp -d /tmp/profile-matrix-selftest.XXXXXX); local ok=0
  make_profiles "$t" > "$t/gen.txt" 2>&1 || ok=1
  for p in fresh pattern-extras-on simple-extras-off pins-every-action reporter-433 damaged-half damaged-long-line; do
    [ -d "$t/$p/prof" ] || { echo "missing profile $p"; ok=1; }
  done
  grep -q '^layoutStyle=simple$' "$t/simple-extras-off/prof/ui-options.txt" || ok=1
  grep -q '^extrasUserSet=mixer.loudness,' "$t/pattern-extras-on/prof/ui-options.txt" || ok=1
  grep -q 'toolbarPins=transport' "$t/pins-every-action/prof/ui-options.txt" || grep -q 'toolbarPins=' "$t/pins-every-action/prof/ui-options.txt" || ok=1
  grep -q 'File > Start page' "$t/reporter-433/prof/ui-options.txt" || ok=1
  [ "$(stat -c %s "$t/damaged-long-line/prof/ui-options.txt")" -gt 2000000 ] || ok=1
  # run_one's verdicts on a stand-in "app": a script that waits (ok), one that exits at once, one that ignores TERM
  printf '#!/bin/sh\ncase "$1" in --*test) echo result=OK > "$2"; exit 0;; esac\nexec sleep 30\n' > "$t/app-ok"
  printf '#!/bin/sh\nexit 3\n' > "$t/app-exit"
  printf '#!/bin/sh\ntrap "" TERM\nwhile :; do sleep 1; done\n' > "$t/app-hang"
  chmod +x "$t/app-ok" "$t/app-exit" "$t/app-hang"
  WAIT=1
  APP=$t/app-ok; run_one "$t/fresh" fresh > "$t/r1" || ok=1
  APP=$t/app-exit; run_one "$t/damaged-empty" damaged-empty > "$t/r2" && ok=1
  grep -q 'exit before' "$t/r2" || ok=1
  APP=$t/app-hang; run_one "$t/damaged-half" damaged-half > "$t/r3" && ok=1
  grep -q 'hang at quit' "$t/r3" || ok=1
  cat "$t/gen.txt" "$t/r1" "$t/r2" "$t/r3"
  rm -rf "$t"
  [ $ok = 0 ] && echo "selftest ok" || echo "selftest FAILED"
  return $ok
}

while [ $# -gt 0 ]; do
  case "$1" in
    --app) APP=$2; shift 2;; --out) OUT=$2; shift 2;; --project) PROJECT=$2; shift 2;; --wait) WAIT=$2; shift 2;;
    --checks) CHECKS=$2; shift 2;; --only) ONLY=$2; shift 2;; --list) LIST=1; shift;;
    --selftest) selftest; exit $?;;
    -h|--help) sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit 0;;
    *) echo "unknown argument $1" >&2; exit 2;;
  esac
done
[ -n "$OUT" ] || { echo "--out is needed" >&2; exit 2; }
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
make_profiles "$OUT" || exit 2
if [ $LIST = 1 ]; then ls "$OUT"; exit 0; fi
[ -x "$APP" ] || { echo "--app LYNX is needed" >&2; exit 2; }
[ -n "${DISPLAY:-}" ] || { echo "no DISPLAY (run under xvfb-run -a)" >&2; exit 2; }
failed=0; n=0
# (never "$APP --version": LYNX has no such route, it would start the app with the user's own profile)
{ echo "# Profile matrix ($(date -u +%Y-%m-%dT%H:%MZ), $(basename "$APP") of $(date -u -r "$APP" +%Y-%m-%dT%H:%MZ))"; echo
  echo "| Profile | Verdict | Exit | Seconds | Checks |"; echo "|---|---|---:|---:|---|"; } > "$OUT/MATRIX.md"
for d in "$OUT"/*/; do
  name=$(basename "$d")
  if [ -n "$ONLY" ] && [[ ",$ONLY," != *",$name,"* ]]; then continue; fi
  n=$((n + 1))
  row=$(run_one "${d%/}" "$name") || failed=$((failed + 1))
  echo "$row" | tee -a "$OUT/MATRIX.md"
done
echo "" >> "$OUT/MATRIX.md"; echo "profiles: $n, failed: $failed" | tee -a "$OUT/MATRIX.md"
[ $failed = 0 ]

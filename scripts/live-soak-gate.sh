#!/usr/bin/env bash
# live-soak-gate.sh (round 190xf; from the audit 0.1.35 W6 lane I driver, round 190wy): live-session soaks and the
# scripted local gate the rollup runs.
#
# One run: a LYNX SHARE relay (server/app/lynx_relay.py, local) and N headless `LYNX --livesoak` clients (1 host + N-1
# guests), all inside an unprivileged user + network namespace (`unshare -Urn`) whose loopback carries a `tc netem`
# profile. The clients make scripted random edits (notes, clip moves, mixer, effect parameters, a sample upload every
# 2 min) for a set time, then every client's digest / canonical song JSON must match (convergence). Measured: edit-to-
# visible latencies (median / p95), RSS over time (slope, first vs last), CPU, bandwidth, reconnect times after a relay
# restart, and the relay's CPU / RAM -> <out>/soak.json. With --vps the relay runs as this script's own process on
# `ssh lynx-vps` (a loopback port through an SSH tunnel, never the production relay; killed by PID at the end).
#
# usage: live-soak-gate.sh --bin LYNX --out DIR [--clients 2|3|4] [--profile clean|delay|loss|outage] [--minutes M]
#                          [--rate edits/min] [--seed S] [--robust relay-restart|relay-crash|host-restart|guest-rejoin|legacy]
#                          [--vps] [--venv PYVENV] [--json OUT.json]
#        live-soak-gate.sh --gate --bin LYNX --out DIR [--minutes M]   (the rollup's gate: clean, delay, loss, outage,
#                          relay-restart, relay-crash, a guest before 0.1.35, and LYNX --live190xftest; M minutes each,
#                          default 3; exit 0 only when every run passes; summary in DIR/GATE.txt)
#        live-soak-gate.sh --selftest | --help
# Profiles (netem on lo inside the namespace; one client <-> relay hop = 2 lo passes):
#   clean  : none
#   delay  : delay 60 ms +- 15 ms (normal): client <-> relay RTT ~120 ms (100-150 ms)
#   loss   : delay 20 ms +- 5 ms, loss 3.5 %, reorder 25 % (50 % correlation)
#   outage : clean, then 100 % loss for 30 s in the middle of the run
# Robustness: relay-restart = SIGTERM to the relay mid-run (it keeps its rooms in LYNX_RELAY_STATE, close 4004) and a
# new relay 3 s later; relay-crash = SIGKILL (nothing kept: the host registers its room again); host-restart = the host
# "crashes" (exit 7) and comes back from its journal; guest-rejoin = a guest leaves and joins again; legacy = the last
# guest behaves like a copy before 0.1.35 (no key exchange).
# A run passes when it converged, every edit was seen everywhere, no client ended, and RSS stayed flat (after
# minute 5 — the undo history's 100 steps fill first —: growth <= max(10 %, 12 MB) and slope <= 1 MB/min; judged in runs
# of 8 min or more; the gate's clean run lasts 10). Every client runs under prlimit --as=4 GiB and timeout.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
BIN=""; OUT=""; N=2; PROFILE=clean; MIN=10; RATE=30; SEED=1; ROBUST=""; VPS=0; JSON=""; GATE=0; MIN_SET=0
VENV=${SOAK_VENV:-}
LIBS=${SOAK_LIBS:-/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu:/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu}

usage () { sed -n '2,33p' "$0" | sed 's/^# \{0,1\}//'; }

python_for_relay () {
  # the relay needs aiohttp: SOAK_VENV / --venv, else the system python if it has it
  if [ -n "$VENV" ] && [ -x "$VENV/bin/python" ]; then echo "$VENV/bin/python"; return 0; fi
  if python3 -c 'import aiohttp' 2>/dev/null; then command -v python3; return 0; fi
  return 1
}

selftest () {
  local t=/tmp/live-soak-gate-selftest; local ok=0
  rm -rf /tmp/live-soak-gate-selftest
  # the analyser on a synthetic two-client run: one edit seen 80 ms later, digests equal
  mkdir -p "$t/H" "$t/G1"
  printf '%s\n' '{"ev":"edit","seq":1,"kind":"setup","t":1000}' '{"ev":"edit","seq":2,"kind":"note","t":2000}' > "$t/H/events.jsonl"
  printf '%s\n' '{"ev":"seen","from":"H","seq":2,"prev":0,"now":2080,"t":2080}' > "$t/G1/events.jsonl"
  echo '{"name":"H","digest":"ab@3","jsonDigest":"x","settled":true,"edits":2,"hwmKb":1000,"cpuS":1,"bytesSent":10,"bytesReceived":10,"wallS":60}' > "$t/H/final.json"
  echo '{"name":"G1","digest":"ab@3","jsonDigest":"x","settled":true,"edits":1,"hwmKb":1000,"cpuS":1,"bytesSent":10,"bytesReceived":10,"wallS":60}' > "$t/G1/final.json"
  echo '{"profile":"clean","clients":2,"minutes":1}' > "$t/run.json"
  analyse "$t" > /dev/null 2>&1 || ok=1
  python3 -I -c "import json,sys; d=json.load(open('$t/soak.json')); sys.exit(0 if d['converged'] and d['latency']['all']['median_ms']==80.0 else 1)" || ok=1
  rm -rf /tmp/live-soak-gate-selftest
  [ $ok = 0 ] && echo "selftest ok" || echo "selftest FAILED"
  return $ok
}

analyse () {
  python3 -I - "$1" <<'PY'
import glob, json, os, statistics, sys
d = sys.argv[1]
run = json.load(open(os.path.join(d, "run.json"))) if os.path.exists(os.path.join(d, "run.json")) else {}
clients = sorted(x for x in os.listdir(d) if os.path.exists(os.path.join(d, x, "final.json")) or os.path.exists(os.path.join(d, x, "events.jsonl")))
ev, fin = {}, {}
for c in clients:
    ev[c] = []
    for f in sorted(glob.glob(os.path.join(d, c, "events*.jsonl"))):
        for line in open(f, errors="replace"):
            try: ev[c].append(json.loads(line))
            except Exception: pass
    # one timeline per client: events.jsonl + events-resume.jsonl (a restarted host) merged by time, not by file name
    ev[c].sort(key=lambda e: float(e.get("t", 0) or 0))
    try: fin[c] = json.load(open(os.path.join(d, c, "final.json")))
    except Exception: fin[c] = {}
# edit times by (writer name, seq); a client's own name is its --name (the dir name)
edits = {}
for c, es in ev.items():
    for e in es:
        if e.get("ev") == "edit":
            edits[(c, e["seq"])] = e
lat = {"all": [], "host->guest": [], "guest->host": [], "guest->guest": []}
seen_max, counted, catch = {}, set(), []
for c, es in ev.items():
    for e in es:
        if e.get("ev") != "seen": continue
        w = e["from"].split("~")[0]
        if w == c: continue  # (an observer's own marker coming back is not a remote edit)
        # a sighting from scratch (prev 0) after this observer already saw this writer = the catch-up snapshot of a
        # restarted / rejoined side: it measures how long that side was away, not edit latency; counted apart
        catchup = int(e.get("prev", 0)) == 0 and seen_max.get((c, w), 0) > 0
        for k in range(int(e.get("prev", 0)) + 1, int(e["seq"]) + 1):
            ed = edits.get((w, k))
            if ed is None or ed.get("kind") == "setup" or (c, w, k) in counted: continue
            counted.add((c, w, k))
            ms = float(e["now"]) - float(ed["t"])
            if catchup:
                catch.append(ms); continue
            pair = ("host" if w == "H" else "guest") + "->" + ("host" if c == "H" else "guest")
            lat["all"].append(ms); lat[pair].append(ms)
        seen_max[(c, w)] = max(seen_max.get((c, w), 0), int(e["seq"]))
def stats(v):
    if not v: return {"n": 0}
    v = sorted(v)
    return {"n": len(v), "median_ms": round(statistics.median(v), 1), "p95_ms": round(v[min(len(v) - 1, int(0.95 * len(v)))], 1),
            "max_ms": round(v[-1], 1), "mean_ms": round(statistics.fmean(v), 1)}
# round 190xf: RSS over time per client (MB), its slope after the first minute, first vs last; reconnect times
def rss_curve(es):
    pts = [(float(e["t"]), e["rssKb"] / 1024.0) for e in es if e.get("ev") == "stat" and e.get("rssKb", -1) > 0]
    if not pts: return {}
    t0 = pts[0][0]
    pts = [((t - t0) / 60000.0, r) for t, r in pts]
    # (the first minutes fill what is bounded: the undo history's 100 steps take ~3.5 min at 30 edits/min; RSS is judged
    # from minute 5, and only when at least 3 min are left after that)
    warm = [p for p in pts if p[0] >= 5.0]
    judged = len(warm) >= 2 and warm[-1][0] - warm[0][0] >= 3.0
    if not judged: warm = [p for p in pts if p[0] >= 1.0] or pts
    n = len(warm)
    mx = sum(p[0] for p in warm) / n; my = sum(p[1] for p in warm) / n
    vx = sum((p[0] - mx) ** 2 for p in warm)
    slope = sum((p[0] - mx) * (p[1] - my) for p in warm) / vx if vx > 0 else 0.0
    first, last = warm[0][1], warm[-1][1]
    step = max(1, len(pts) // 12)
    return {"first_mb": round(first, 1), "last_mb": round(last, 1), "peak_mb": round(max(p[1] for p in pts), 1),
            "growth_pct": round(100.0 * (last - first) / first, 1) if first > 0 else 0.0, "slope_mb_per_min": round(slope, 2),
            "judged": judged, "curve": [[round(m, 1), round(r, 1)] for m, r in pts[::step]]}
unseen = 0
for (w, k), ed in edits.items():
    for c in ev:
        if c != w and k > seen_max.get((c, w), 0) and ed.get("kind") != "setup":
            unseen += 1
digests = {c: f.get("digest") for c, f in fin.items()}
jd = {c: f.get("jsonDigest") for c, f in fin.items()}
dvals = set(v for v in digests.values())
converged = len(fin) >= 2 and len(dvals) == 1 and None not in dvals and "" not in dvals and len(set(jd.values())) == 1 and all(f.get("settled") for f in fin.values())
mins = max(1e-9, float(run.get("minutes", 1)))
per = {}
for c, f in fin.items():
    st = [e for e in ev[c] if e.get("ev") == "stat"]
    states = [e for e in ev[c] if e.get("ev") == "state"]
    peak10 = max([(e.get("dSent", 0) + e.get("dRecv", 0)) for e in st] or [0])
    per[c] = {"digest": f.get("digest"), "jsonDigest": f.get("jsonDigest"), "settled": f.get("settled"), "edits": f.get("edits"),
              "rss_peak_mb": round(f.get("hwmKb", 0) / 1024, 1), "cpu_s": round(f.get("cpuS", 0), 1),
              "cpu_s_per_min": round(f.get("cpuS", 0) / max(1e-9, f.get("wallS", 60) / 60), 2),
              "kib_per_min": round((f.get("bytesSent", 0) + f.get("bytesReceived", 0)) / 1024 / mins, 1),
              "peak_kib_per_10s": round(peak10 / 1024, 1), "reconnects": f.get("reconnects"), "rejected": f.get("rejected"),
              "replayed": f.get("replayed"), "resumedBySnapshot": f.get("resumedBySnapshot"), "mediaSent": f.get("mediaSent"),
              "mediaReceived": f.get("mediaReceived"), "commits": f.get("commits"),
              "states": [s.get("state") for s in states][:40], "ended": [e.get("text") for e in ev[c] if e.get("ev") in ("ended", "inactive")][:3],
              "exit": f.get("state"), "rss": rss_curve(ev[c]), "channels": f.get("channelsOpened"), "legacy": f.get("legacyPeers"),
              "dropped": f.get("droppedUnadmitted")}
relay = {}
rs = os.path.join(d, "relay-stats.tsv")
if os.path.exists(rs):
    rows = [l.split("\t") for l in open(rs).read().split("\n")[1:] if l.strip()]
    if rows:
        relay = {"cpu_s": float(rows[-1][1]), "rss_peak_mb": round(max(float(r[2]) for r in rows) / 1024, 1), "samples": len(rows)}
restart_ms = up_ms = None
rb = os.path.join(d, "robust.txt")
if os.path.exists(rb):
    for line in open(rb):
        if line.startswith("relay down at "):
            restart_ms = float(line.split()[3])
        if line.startswith("relay up at "):
            up_ms = float(line.split()[3])
reconnect = {}
if restart_ms is not None:
    for c, es in ev.items():
        back = [float(e["t"]) for e in es if e.get("ev") == "state" and e.get("state") == "live" and float(e.get("t", 0)) > restart_ms]
        reconnect[c] = round(back[0] - restart_ms) if back else None
        if back and up_ms is not None:
            reconnect[c + " after up"] = round(back[0] - up_ms)  # (from the moment the relay answered again)
for name in ("robust.txt", "rtt.txt"):
    p = os.path.join(d, name)
    if os.path.exists(p): run[name[:-4] + "_log"] = open(p).read()[-3000:]
ended = sorted(c for c, es in ev.items() if any(e.get("ev") == "inactive" for e in es))  # (the end after the run is the normal one)
rss_ok = all((not v["rss"]) or (not v["rss"]["judged"]) or ((v["rss"]["last_mb"] - v["rss"]["first_mb"]) <= max(12.0, 0.10 * v["rss"]["first_mb"]) and v["rss"]["slope_mb_per_min"] <= 1.0)
             for v in per.values())
reasons = []
if not converged: reasons.append("not converged")
if unseen: reasons.append(f"{unseen} edits unseen")
if ended and run.get("robust") not in ("host-restart", "guest-rejoin"): reasons.append("ended: " + ",".join(ended))
if not rss_ok: reasons.append("RSS not flat")
if len(fin) < int(run.get("clients", 2)): reasons.append(f"only {len(fin)} clients finished")
if restart_ms is not None and any(v is None for v in reconnect.values()): reasons.append("not every client came back after the relay restart")
out = dict(run, clients_seen=len(fin), converged=converged, digests=digests, unseen_edits=unseen,
           latency={k: stats(v) for k, v in lat.items()}, catchup=stats(catch), per_client=per, relay=relay,
           reconnect_ms=reconnect, passed=not reasons, why=reasons)
json.dump(out, open(os.path.join(d, "soak.json"), "w"), indent=1)
print(json.dumps({k: out.get(k) for k in ("profile", "robust", "clients", "minutes", "converged", "unseen_edits", "passed", "why", "reconnect_ms")}
                 | {"lat": out["latency"]["all"], "rss": {c: (v["rss"].get("first_mb"), v["rss"].get("last_mb"), v["rss"].get("slope_mb_per_min")) for c, v in per.items()}}))
sys.exit(0 if out["passed"] else 1)
PY
}

gate () {
  # the rollup's gate: every profile and robustness case once (M minutes each), plus the in-process live checks
  local m=$MIN; [ "$MIN_SET" = 1 ] || m=3
  mkdir -p "$OUT"; OUT=$(readlink -f "$OUT"); local G=$OUT/GATE.txt; : > "$G"; local fails=0
  echo "live-soak-gate $(date -Is) bin $BIN, $m min per run" | tee -a "$G"
  # (clean runs 10 min at least: RSS is judged from minute 5)
  for spec in "clean 2 -" "delay 2 -" "loss 2 -" "outage 2 -" "clean 3 relay-restart" "clean 2 relay-crash" "clean 3 legacy"; do
    set -- $spec; local p=$1 n=$2 r=$3 name=$1-n$2; [ "$r" != - ] && name=$r-n$2
    local extra=(); [ "$r" != - ] && extra=(--robust "$r")
    local mm=$m; [ "$name" = clean-n2 ] && [ "$mm" -lt 10 ] && mm=10
    "$0" --bin "$BIN" --out "$OUT/$name" --clients "$n" --profile "$p" --minutes "$mm" --seed "$SEED" ${VENV:+--venv "$VENV"} "${extra[@]}" > "$OUT/$name.log" 2>&1
    local rc=$?; [ $rc -ne 0 ] && fails=$((fails + 1))
    echo "$( [ $rc = 0 ] && echo PASS || echo FAIL ) $name: $(tail -1 "$OUT/$name.log" | cut -c1-400)" | tee -a "$G"
  done
  # the live checks (chat, channels, admission) over a local relay
  local py; py=$(python_for_relay) || { echo "FAIL live190xftest: no python with aiohttp (set SOAK_VENV)" | tee -a "$G"; return 1; }
  local port=$((18800 + RANDOM % 900)); mkdir -p "$OUT/check/home" "$OUT/check/cfg" "$OUT/check/prof"
  ( cd "$REPO/server/app" && LYNX_RELAY_PORT=$port LYNX_RELAY_ROOMS_PER_HOUR=10000 LYNX_RELAY_HOST=127.0.0.1 exec "$py" lynx_relay.py > "$OUT/check/relay.log" 2>&1 ) &
  local rp=$!
  for i in $(seq 1 50); do curl -s -m 1 "http://127.0.0.1:$port/health" > /dev/null && break; sleep 0.2; done
  ( export HOME=$OUT/check/home XDG_CONFIG_HOME=$OUT/check/cfg LYNX_PROFILE_DIR=$OUT/check/prof LYNX_TEST_MODE=1 LD_LIBRARY_PATH=$LIBS
    unset DISPLAY WAYLAND_DISPLAY LYNX_OFFLINE
    timeout -k 5 600 prlimit --as=4294967296 -- "$BIN" --live190xftest "$OUT/check/report.txt" --relay "http://127.0.0.1:$port" > "$OUT/check/stdout.txt" 2>&1 )
  local rc=$?; kill $rp 2>/dev/null; wait $rp 2>/dev/null
  [ $rc -ne 0 ] && fails=$((fails + 1))
  echo "$( [ $rc = 0 ] && echo PASS || echo FAIL ) live190xftest: $(grep -c '^ok' "$OUT/check/report.txt" 2>/dev/null) ok, $(grep -c '^FAIL' "$OUT/check/report.txt" 2>/dev/null) failed" | tee -a "$G"
  grep '^FAIL' "$OUT/check/report.txt" 2>/dev/null | tee -a "$G"
  echo "GATE $( [ $fails = 0 ] && echo PASS || echo "FAIL ($fails)" ) $(date -Is)" | tee -a "$G"
  [ $fails = 0 ]
}

while [ $# -gt 0 ]; do
  case "$1" in
    --help|-h) usage; exit 0;;
    --selftest) selftest; exit $?;;
    --bin) BIN=$2; shift;; --out) OUT=$2; shift;; --clients) N=$2; shift;; --profile) PROFILE=$2; shift;;
    --minutes) MIN=$2; MIN_SET=1; shift;; --rate) RATE=$2; shift;; --seed) SEED=$2; shift;; --robust) ROBUST=$2; shift;;
    --vps) VPS=1;; --venv) VENV=$2; shift;; --json) JSON=$2; shift;; --gate) GATE=1;;
    --analyse) analyse "$2"; exit $?;;
    *) echo "unknown argument $1"; exit 2;;
  esac; shift
done
[ -x "$BIN" ] || { echo "--bin LYNX missing"; exit 2; }
[ -n "$OUT" ] || { echo "--out DIR missing"; exit 2; }
BIN=$(readlink -f "$BIN")
if [ "$GATE" = 1 ]; then gate; exit $?; fi
PY=$(python_for_relay) || { [ "$VPS" = 1 ] || { echo "no python with aiohttp for the relay (set SOAK_VENV or --venv)"; exit 2; }; PY=python3; }
mkdir -p "$OUT"
OUT=$(readlink -f "$OUT")
echo "{\"profile\":\"$PROFILE\",\"clients\":$N,\"minutes\":$MIN,\"rate_per_min\":$RATE,\"seed\":$SEED,\"robust\":\"$ROBUST\",\"vps\":$VPS,\"bin\":\"$BIN\",\"started\":\"$(date -Is)\"}" > "$OUT/run.json"

# --- the inner run (inside the namespace, or plain for --vps) ---------------------------------------------------------
cat > "$OUT/inner.sh" <<'INNER'
set -u
OUT=$1; BIN=$2; N=$3; PROFILE=$4; MIN=$5; RATE=$6; SEED=$7; ROBUST=$8; VPS=$9; PY=${10}; REPO=${11}; LIBS=${12}; PORT=${13}
log () { echo "$(date +%T) $*" >> "$OUT/run.log"; }
netem () { tc qdisc replace dev lo root netem "$@" 2>> "$OUT/run.log" || log "netem failed: $*"; }
base () {
  case "$PROFILE" in
    clean|outage) tc qdisc del dev lo root 2>/dev/null; true;;
    delay) netem delay 60ms 15ms distribution normal;;
    loss) netem delay 20ms 5ms loss 3.5% reorder 25% 50%;;
  esac
}
RELAYPID=""
start_relay () {
  ( cd "$REPO/server/app" && LYNX_RELAY_PORT=$PORT LYNX_RELAY_ROOMS_PER_HOUR=10000 LYNX_RELAY_HOST=127.0.0.1 LYNX_RELAY_STATE="$OUT/relay-restart.json" \
      exec "$PY" lynx_relay.py >> "$OUT/relay.log" 2>&1 ) &
  RELAYPID=$!; echo $RELAYPID > "$OUT/relay.pid"; log "relay pid $RELAYPID port $PORT"
  for i in $(seq 1 50); do curl -s -m 1 "http://127.0.0.1:$PORT/health" > /dev/null && break; sleep 0.2; done
}
relay_cmd () { # restart|crash: on the VPS through ssh (the test relay's own PID), else locally
  local sig=TERM; [ "$1" = crash ] && sig=KILL
  if [ "$VPS" = 1 ]; then
    ssh -o BatchMode=yes lynx-vps "cd ~/lynx190xf-relay && kill -$sig \$(cat relay.pid); for i in \$(seq 1 40); do kill -0 \$(cat relay.pid) 2>/dev/null || break; sleep 0.25; done; sleep 3; setsid bash -c 'LYNX_RELAY_PORT=$PORT LYNX_RELAY_ROOMS_PER_HOUR=10000 LYNX_RELAY_STATE=\$HOME/lynx190xf-relay/relay-restart.json python3 lynx_relay.py >> relay.log 2>&1 < /dev/null & echo \$! > relay.pid'; sleep 0.5; cat relay.pid" > "$OUT/relay.pid.new" 2>> "$OUT/run.log"
    [ -s "$OUT/relay.pid.new" ] && mv "$OUT/relay.pid.new" "$OUT/relay.pid"
  else
    kill -$sig "$(cat "$OUT/relay.pid")"; wait "$RELAYPID" 2>/dev/null; sleep 3; start_relay
  fi
}
relay_stats () {
  local tck; tck=$(getconf CLK_TCK); echo -e "t\tcpu_s\trss_kb" > "$OUT/relay-stats.tsv"
  while [ -f "$OUT/.running" ]; do
    if [ "$VPS" = 1 ]; then
      ssh -o BatchMode=yes lynx-vps "cat /proc/$(cat "$OUT/relay.pid")/stat /proc/$(cat "$OUT/relay.pid")/status 2>/dev/null" > "$OUT/.rs" 2>/dev/null
    else
      cat /proc/$(cat "$OUT/relay.pid")/stat /proc/$(cat "$OUT/relay.pid")/status > "$OUT/.rs" 2>/dev/null
    fi
    if [ -s "$OUT/.rs" ]; then
      awk -v tck="$tck" -v t="$(date +%s)" 'NR==1{cpu=($14+$15)/tck} /^VmRSS/{rss=$2} END{printf "%s\t%.2f\t%s\n", t, cpu, rss}' "$OUT/.rs" >> "$OUT/relay-stats.tsv"
    fi
    sleep 10
  done
}
client () { # name role seed extra...
  local name=$1 role=$2 seed=$3; shift 3
  mkdir -p "$OUT/$name/home" "$OUT/$name/cfg" "$OUT/$name/prof"
  ( export HOME=$OUT/$name/home XDG_CONFIG_HOME=$OUT/$name/cfg LYNX_PROFILE_DIR=$OUT/$name/prof LYNX_TEST_MODE=1 LD_LIBRARY_PATH=$LIBS
    unset DISPLAY WAYLAND_DISPLAY LYNX_OFFLINE
    exec timeout -k 5 $((MIN * 60 + 900)) prlimit --as=4294967296 -- nice -n 10 ${SOAK_WRAP:-} "$BIN" --livesoak "$role" "$OUT/$name" --relay "$RELAY" \
         --name "$name" --seed "$seed" --rate "$RATE" --peers "$N" --until "$UNTIL" "$@" > "$OUT/$name/stdout.txt" 2>&1 )
}
if [ "$VPS" = 1 ]; then
  RELAY="http://127.0.0.1:$PORT"
else
  ip link set lo up
  base
  start_relay
  RELAY="http://127.0.0.1:$PORT"
  ping -c 5 -i 0.3 -q 127.0.0.1 2>&1 | tail -1 > "$OUT/rtt.txt"   # (one lo pass each way: = client <-> relay RTT)
fi
touch "$OUT/.running"; relay_stats & RSPID=$!
NOW=$(date +%s%3N); UNTIL=$(( NOW + 60000 + MIN * 60000 )); MID=$(( (UNTIL - MIN * 30000) / 1000 ))
log "profile $PROFILE, $N clients, robust '$ROBUST', until $UNTIL"
HOSTX=""; G1X=""; LASTX=""
[ "$ROBUST" = host-restart ] && HOSTX="--crash-at $((60 + MIN * 30))"
[ "$ROBUST" = guest-rejoin ] && G1X="--leave-at $((60 + MIN * 30)) --rejoin-after 20"
[ "$ROBUST" = legacy ] && LASTX="--legacy"
client H host $((SEED * 10)) $HOSTX & HPID=$!
for i in $(seq 1 100); do [ -s "$OUT/H/code.txt" ] && break; sleep 0.3; done
log "host pid $HPID code $( [ -s "$OUT/H/code.txt" ] && echo ok || echo MISSING)"
GPIDS=""
for g in $(seq 1 $((N - 1))); do
  extra=""; [ $g = 1 ] && extra=$G1X; [ $g = $((N - 1)) ] && [ -n "$LASTX" ] && extra="$extra $LASTX"
  client G$g guest $((SEED * 10 + g)) --code "@$OUT/H/code.txt" $extra & GPIDS="$GPIDS $!"
  sleep 1
done
log "guest pids $GPIDS"
# mid-run events
(
  while [ "$(date +%s)" -lt "$MID" ]; do sleep 1; done
  case "$PROFILE" in outage) log "outage: 100 % loss for 30 s"; netem loss 100%; sleep 30; base; log "outage over";; esac
  case "$ROBUST" in
    relay-restart|relay-crash)
      kind=restart; [ "$ROBUST" = relay-crash ] && kind=crash
      echo "relay down at $(date +%s%3N) ($kind)" >> "$OUT/robust.txt"; log "relay $kind"
      relay_cmd $kind
      for i in $(seq 1 120); do curl -s -m 1 "http://127.0.0.1:$PORT/health" 2> /dev/null | grep -q '"ok":true' && break; sleep 0.25; done
      echo "relay up at $(date +%s%3N)" >> "$OUT/robust.txt";;
    version)
      for kind in hello-old hello-v033 unadmitted; do
        ( export HOME=$OUT/raw/home XDG_CONFIG_HOME=$OUT/raw/cfg LYNX_PROFILE_DIR=$OUT/raw/prof LYNX_TEST_MODE=1 LD_LIBRARY_PATH=$LIBS; mkdir -p $HOME $XDG_CONFIG_HOME $LYNX_PROFILE_DIR
          timeout -k 5 60 prlimit --as=4294967296 -- "$BIN" --sessionraw "@$OUT/H/code.txt" "$OUT/raw-$kind.txt" --relay "$RELAY" --send $kind > /dev/null 2>&1 )
        { echo "== $kind"; cat "$OUT/raw-$kind.txt"; } >> "$OUT/robust.txt"
      done;;
  esac
) & MIDPID=$!
# host restart: the host "crashes" (exit 7, journal kept) and comes back from its journal
if [ "$ROBUST" = host-restart ]; then
  wait $HPID; rc=$?; log "host exited rc=$rc"; echo "host crashed rc=$rc at $(date +%T)" >> "$OUT/robust.txt"
  sleep 5
  client H host $((SEED * 10)) --resume & HPID=$!
fi
wait $HPID; log "host done rc=$?"
for p in $GPIDS; do wait $p; log "guest $p done rc=$?"; done
kill $MIDPID 2>/dev/null
rm -f "$OUT/.running"; wait $RSPID 2>/dev/null
curl -s -m 2 "http://127.0.0.1:$PORT/health" > "$OUT/relay-health.json"
[ "$VPS" = 1 ] || { kill "$(cat "$OUT/relay.pid")" 2>/dev/null; wait 2>/dev/null; }
log "inner done"
INNER

PORT=$((18800 + RANDOM % 900))
if [ "$VPS" = 1 ]; then
  # our own relay on the VPS (never the production one), on a loopback port, through an SSH tunnel
  RDIR=lynx190xf-relay
  ssh -o BatchMode=yes lynx-vps "mkdir -p ~/$RDIR" && scp -q "$REPO/server/app/lynx_relay.py" "$REPO/server/app/lynx_common.py" lynx-vps:$RDIR/ || exit 3
  # (detach fully: stdin from /dev/null + setsid, or ssh waits on the channel the backgrounded relay still holds)
  RPID=$(ssh -o BatchMode=yes lynx-vps "cd ~/$RDIR && setsid bash -c 'LYNX_RELAY_PORT=$PORT LYNX_RELAY_ROOMS_PER_HOUR=10000 LYNX_RELAY_STATE=\$HOME/$RDIR/relay-restart.json python3 lynx_relay.py > relay.log 2>&1 < /dev/null & echo \$! > relay.pid'; sleep 0.5; cat relay.pid")
  echo "$RPID" > "$OUT/relay.pid"; echo "vps relay pid $RPID port $PORT" >> "$OUT/run.log"
  ssh -o BatchMode=yes -o ExitOnForwardFailure=yes -N -L 127.0.0.1:$PORT:127.0.0.1:$PORT lynx-vps & TUN=$!
  # (the relay's Python takes a few seconds to listen on a small VPS: wait for its /health through the tunnel)
  for i in $(seq 1 60); do curl -s -m 2 "http://127.0.0.1:$PORT/health" 2> /dev/null | grep -q '"ok":true' && break; sleep 0.5; done
  ( for i in 1 2 3 4 5; do /usr/bin/time -f %e curl -s -o /dev/null -m 5 "http://127.0.0.1:$PORT/health"; done ) 2> "$OUT/rtt.txt"
  bash "$OUT/inner.sh" "$OUT" "$BIN" "$N" "$PROFILE" "$MIN" "$RATE" "$SEED" "$ROBUST" 1 "$PY" "$REPO" "$LIBS" "$PORT"
  # (aiohttp shuts down gracefully: give it up to 5 s, then the relay's log comes back for the report)
  ssh -o BatchMode=yes lynx-vps "cd ~/$RDIR && P=\$(cat relay.pid); kill \$P; for i in 1 2 3 4 5 6 7 8 9 10; do kill -0 \$P 2>/dev/null || break; sleep 0.5; done; kill -0 \$P 2>/dev/null && echo still-running || echo stopped" >> "$OUT/run.log"
  scp -q lynx-vps:$RDIR/relay.log "$OUT/relay.log" 2>/dev/null
  kill $TUN 2>/dev/null
else
  unshare -Urn bash "$OUT/inner.sh" "$OUT" "$BIN" "$N" "$PROFILE" "$MIN" "$RATE" "$SEED" "$ROBUST" 0 "$PY" "$REPO" "$LIBS" "$PORT"
fi
analyse "$OUT"; rc=$?
[ -n "$JSON" ] && cp "$OUT/soak.json" "$JSON"
exit $rc

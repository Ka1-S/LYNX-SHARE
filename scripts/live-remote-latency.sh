#!/usr/bin/env bash
# live-remote-latency.sh (round 190zz-C, audit I-remotePlugins:2.0:45bf52): the felt latency of a remote parameter move —
# a guest turns a parameter of a plugin the host plays for it (Online Sessions P5-A1). One run per network profile:
# a local LYNX SHARE relay (server/app/lynx_relay.py) and `LYNX --liveremotelat` (host and guest in one process, see
# src/engine/LiveSoak.cpp runRemoteLatency) inside an unprivileged user + network namespace (`unshare -Urn`) whose loopback
# carries a `tc netem` profile, as scripts/live-soak-gate.sh does. Every hop (guest -> relay -> host and back) crosses the
# loopback twice, so a profile's delay counts on each pass.
#
# usage: live-remote-latency.sh --bin LYNX --plugin <instrument.vst3> --out DIR [--profiles "clean delay loss far lossy"]
#                               [--moves N] [--venv PYVENV]
# Profiles (netem on lo, per pass):
#   clean : none
#   delay : 60 ms +- 15 ms (normal)          client <-> relay RTT ~120 ms
#   far   : 120 ms +- 30 ms (normal)         client <-> relay RTT ~240 ms (another continent)
#   loss  : 20 ms +- 5 ms, 3.5 % loss, 25 % reorder
#   lossy : 40 ms +- 10 ms, 8 % loss         (a bad Wi-Fi)
# Writes DIR/<profile>/report.txt and DIR/latency.tsv (profile, moves, host median / p95, guest median / p95 in ms).
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
BIN=""; PLUGIN=""; OUT=""; PROFILES="clean delay loss far lossy"; MOVES=12; VENV=${SOAK_VENV:-}
LIBS=${SOAK_LIBS:-/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu:/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu}
while [ $# -gt 0 ]; do
  case "$1" in
    --bin) BIN=$2; shift;; --plugin) PLUGIN=$2; shift;; --out) OUT=$2; shift;; --profiles) PROFILES=$2; shift;;
    --moves) MOVES=$2; shift;; --venv) VENV=$2; shift;;
    --help|-h) sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'; exit 0;;
    *) echo "unknown argument $1"; exit 2;;
  esac; shift
done
[ -x "$BIN" ] && [ -e "$PLUGIN" ] && [ -n "$OUT" ] || { echo "need --bin, --plugin and --out"; exit 2; }
PY=python3
if [ -n "$VENV" ] && [ -x "$VENV/bin/python" ]; then PY=$VENV/bin/python; fi
"$PY" -c 'import aiohttp' 2>/dev/null || { echo "the relay needs a python with aiohttp (--venv)"; exit 2; }
mkdir -p "$OUT"; OUT=$(readlink -f "$OUT"); BIN=$(readlink -f "$BIN"); PLUGIN=$(readlink -f "$PLUGIN")
printf 'profile\tmoves\thost_median_ms\thost_p95_ms\tguest_median_ms\tguest_p95_ms\tresult\n' > "$OUT/latency.tsv"

cat > "$OUT/inner.sh" <<'INNER'
set -u
D=$1; BIN=$2; PLUGIN=$3; PROFILE=$4; MOVES=$5; PY=$6; REPO=$7; LIBS=$8; PORT=$9
ip link set lo up
case "$PROFILE" in
  clean) tc qdisc del dev lo root 2>/dev/null; true;;
  delay) tc qdisc replace dev lo root netem delay 60ms 15ms distribution normal;;
  far)   tc qdisc replace dev lo root netem delay 120ms 30ms distribution normal;;
  loss)  tc qdisc replace dev lo root netem delay 20ms 5ms loss 3.5% reorder 25% 50%;;
  lossy) tc qdisc replace dev lo root netem delay 40ms 10ms loss 8%;;
esac
( cd "$REPO/server/app" && LYNX_RELAY_PORT=$PORT LYNX_RELAY_ROOMS_PER_HOUR=10000 LYNX_RELAY_HOST=127.0.0.1 exec "$PY" lynx_relay.py > "$D/relay.log" 2>&1 ) &
RP=$!
for i in $(seq 1 100); do curl -s -m 2 "http://127.0.0.1:$PORT/health" > /dev/null && break; sleep 0.2; done
ping -c 5 -i 0.3 -q 127.0.0.1 2>&1 | tail -1 > "$D/rtt.txt"
mkdir -p "$D/home" "$D/cfg" "$D/prof"
( export HOME=$D/home XDG_CONFIG_HOME=$D/cfg LYNX_PROFILE_DIR=$D/prof LYNX_TEST_MODE=1 LD_LIBRARY_PATH=$LIBS
  unset DISPLAY WAYLAND_DISPLAY LYNX_OFFLINE
  timeout -k 5 1200 prlimit --as=4294967296 -- nice -n 10 "$BIN" --liveremotelat "$D/report.txt" --relay "http://127.0.0.1:$PORT" --plugin "$PLUGIN" --moves "$MOVES" > "$D/stdout.txt" 2>&1 )
RC=$?
kill $RP 2>/dev/null; wait $RP 2>/dev/null
exit $RC
INNER

for p in $PROFILES; do
  D=$OUT/$p; mkdir -p "$D"
  port=$((18800 + RANDOM % 900))
  unshare -Urn bash "$OUT/inner.sh" "$D" "$BIN" "$PLUGIN" "$p" "$MOVES" "$PY" "$REPO" "$LIBS" "$port"; rc=$?
  json=$(grep -a '^JSON ' "$D/report.txt" 2>/dev/null | tail -1 | cut -c6-)
  row=$(python3 -I -c 'import json,sys
d=json.loads(sys.argv[1]) if sys.argv[1] else {}
h=d.get("host",{}); g=d.get("guest",{})
print("\t".join(str(x) for x in (d.get("moves","-"), h.get("median_ms","-"), h.get("p95_ms","-"), g.get("median_ms","-"), g.get("p95_ms","-"))))' "$json")
  printf '%s\t%s\t%s\n' "$p" "$row" "$( [ $rc = 0 ] && echo OK || echo "FAIL rc=$rc" )" >> "$OUT/latency.tsv"
  echo "$p: $row rc=$rc ($(cat "$D/rtt.txt" 2>/dev/null))"
done
column -t -s $'\t' "$OUT/latency.tsv"

#!/usr/bin/env bash
# Round 192a: scripts/hung-stacks.sh takes the stacks of a program that hangs and ends it, and leaves alone: the same program with another HOME, and one that
# ended in time (for tools/ci-round-linux.sh)
set -uo pipefail
t="$TMPDIR/hung"; mkdir -p "$t/a" "$t/b"; bad=0; say() { echo "$1  $2"; [[ $1 == ok ]] || bad=1; }
cat > "$t/h.c" <<'C'
#include <pthread.h>
#include <unistd.h>
__attribute__ ((noinline)) void the_place_that_hangs (void) { for (;;) sleep (100); }
void* other (void* p) { (void) p; the_place_that_hangs(); return 0; }
int main (int n, char** v) { pthread_t t; (void) v; if (n > 1) { sleep (1); return 0; } pthread_create (&t, 0, other, 0); pthread_join (t, 0); return 0; }
C
cc -O0 -g "$t/h.c" -o "$t/h" -lpthread || exit 2
HOME="$t/a" "$t/h" & a=$!; HOME="$t/b" "$t/h" & b=$!
scripts/hung-stacks.sh 3 "$t/h" "$t/a" "$t/stacks.txt"; cp "$t/stacks.txt" "$OUT/" 2> /dev/null
wait $a; [[ $? == 137 ]] && say ok "the one that hung is ended" || say FAIL "the one that hung is ended"
kill -0 $b 2> /dev/null && say ok "the other one, with another HOME, runs on" || say FAIL "the other one, with another HOME, runs on"; kill -9 $b; wait $b 2> /dev/null
[[ "$(grep -c '^Thread ' "$t/stacks.txt")" -ge 4 ]] && say ok "the stacks of both threads, twice" || say FAIL "the stacks of both threads, twice ($(grep -c '^Thread ' "$t/stacks.txt"))"
grep -q the_place_that_hangs "$t/stacks.txt" && say ok "they name the place" || say FAIL "they name the place"
HOME="$t/a" "$t/h" ends; s=$SECONDS; scripts/hung-stacks.sh 1 "$t/h" "$t/a" "$t/none.txt"; [[ ! -e "$t/none.txt" ]] && say ok "nothing for one that has ended" || say FAIL "nothing for one that has ended"
scripts/hung-stacks.sh 60 "$t/h" "$t/a" "$t/none.txt" & w=$!; sleep 1; kill $w; wait $w; [[ $((SECONDS - s)) -lt 20 ]] && ! pgrep -P $w > /dev/null && say ok "called off in time, it is gone" || say FAIL "called off in time, it is gone"
exit $bad

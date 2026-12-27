#!/usr/bin/env bash
# Round 193a (#568): the script engine without displays, as scripts/build-local.sh builds it for the core tests (-DYSFX_NO_GFX):
# every source compiles, all of it links and a script engine starts. About a minute, no app needed. 193a-jsfx.sh runs it first.
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$root" || exit 1
o="$(mktemp -d)"; trap 'rm -rf "$o"' EXIT
YSFX_WDL=third_party/ysfx/thirdparty/WDL/source/WDL
defs="$(sed -n 's/^YSFX_DEFS="\(.*\)"$/\1/p' scripts/build-local.sh)"
[[ "$defs" == *-DYSFX_NO_GFX* ]] || { echo "without displays: build-local.sh's flags were not found"; exit 1; }
cxx="${CXX:-c++}"; cc="${CC:-cc}"; bad=0
for f in third_party/ysfx/sources/ysfx*.cpp "$YSFX_WDL"/fft.c "$YSFX_WDL"/eel2/nseel-{caltab,cfunc,compiler,eval,lextab,ram,yylex}.c \
         third_party/ysfx/sources/eel2-gas/sources/asm-nseel-x64-sse.S; do
    n="$(basename "$f")"
    case "$f" in # ($defs, $cxx and $cc: several words)
        *.cpp) $cxx -c -O1 -w -std=gnu++17 -fsigned-char $defs "$f" -o "$o/${n%.*}.o" ;;
        *.S) $cc -c -w $defs "$f" -o "$o/${n%.*}.o" ;;
        *) $cc -c -O1 -w -std=gnu11 -fsigned-char $defs "$f" -o "$o/${n%.*}.o" ;;
    esac || { echo "without displays: $f does not compile"; bad=1; }
done
cat > "$o/main.cpp" <<'S'
#include <ysfx.h>
int main()
{
    ysfx_config_t* c = ysfx_config_new();
    ysfx_t* f = ysfx_new (c);
    ysfx_lynx_stop_gfx (f, true);
    const bool keys = ysfx_lynx_gfx_reads_keys (f);
    ysfx_free (f);
    ysfx_config_free (c);
    return keys ? 1 : 0;
}
S
[[ $bad == 0 ]] && { $cxx -w -std=gnu++17 $defs "$o/main.cpp" "$o"/*.o -ldl -lpthread -o "$o/main" && "$o/main"; } || bad=1
echo "without displays: $([[ $bad == 0 ]] && echo ok || echo WRONG)"
exit $bad

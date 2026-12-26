#!/usr/bin/env bash
# Round 192d: text and data of three files under ASan + UBSan, g++ against clang++ (the app's sanitizer build passed 2 GB with g++)
set -uo pipefail
sudo apt-get install -y -q clang-18 > /dev/null || exit 2
f="-std=c++20 -O1 -g0 -DNDEBUG -fsanitize=address,undefined -fsanitize-recover=address -fno-omit-frame-pointer -fno-optimize-sibling-calls -ffp-contract=off -Isrc -DLYNX_SANITIZER_BUILD=1 -fPIC"
for s in ChorusFx Song FlpImport; do for c in g++ clang++-18; do
    file="$(find src -name "$s.cpp" | head -n 1)"
    # shellcheck disable=SC2086 # a list of flags
    /usr/bin/time -f "%e s, %M KB" "$c" $f -c "$file" -o "/tmp/$s.o" 2>&1 | tail -n 1
    echo "$s $c: $(size "/tmp/$s.o" | awk 'NR==2 { printf "text %d data %d", $1, $2 }')"
done; done

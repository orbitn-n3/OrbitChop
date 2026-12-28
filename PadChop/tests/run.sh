#!/bin/bash
# Engine tests: optimised, address/UB-checked and thread-checked builds, side by side.
cd "$(dirname "$0")"; T="${TMPDIR:-/tmp}"; CXX=/Library/Developer/CommandLineTools/usr/bin/clang++
F=(-std=c++17 -isysroot /Library/Developer/CommandLineTools/SDKs/MacOSX.sdk -Wall -Wextra engine_test.cpp)
one() { local n=$1; shift; "$CXX" "${F[@]}" "$@" -o "$T/pc_$n" && "$T/pc_$n" 2>&1 | head -40 | sed "s/^/$n: /"; return "${PIPESTATUS[0]}"; }
one fast -O2 & a=$!; one asan -O1 -g -fsanitize=address,undefined & b=$!; one tsan -O1 -g -fsanitize=thread & c=$!
r=0; wait $a || r=1; wait $b || r=1; wait $c || r=1; exit $r

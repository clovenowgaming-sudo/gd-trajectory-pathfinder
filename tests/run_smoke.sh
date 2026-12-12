#!/usr/bin/env bash
# Builds and runs the Geode-free smoke tests. Needs g++ 13+ or clang 17+ with C++23.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
CXX="${CXX:-g++}"
OUT="$(mktemp -d)/tj_smoke"
"$CXX" -std=c++23 -O2 -Wall -Wextra -Werror \
  -I"$HERE/src" \
  -isystem "$HERE/third_party/gdr/include" \
  "$HERE/tests/smoke_test.cpp" \
  "$HERE/src/core/physics.cpp" \
  "$HERE/src/core/pathfinder.cpp" \
  -o "$OUT"
"$OUT"

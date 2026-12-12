#!/usr/bin/env bash
# Syntax-checks the Geode glue against compile-only stubs (tests/geode_stubs).
# This does NOT replace a real Geode build: the stubs have no behaviour and the
# real Geode/GD headers are not used here.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
cd "$HERE"
g++ -std=c++23 -fsyntax-only -Wall -Wextra -Werror \
  -I tests/geode_stubs -I src \
  -isystem third_party/gdr/include \
  src/mod/main.cpp src/mod/panel.cpp src/mod/state.cpp
echo "glue syntax check: OK"

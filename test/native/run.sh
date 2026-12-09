#!/bin/sh
# Compile et lance les tests du noyau sur ordinateur (aucun ESP32 nécessaire).
# -std=gnu++11 : même standard que le core Arduino-ESP32 2.x.
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="${TMPDIR:-/tmp}/sak_core_tests"
${CXX:-g++} -std=gnu++11 -Wall -Wextra -Werror -Wno-unused-parameter \
  -I"$ROOT/test/native/stubs" -I"$ROOT/src" \
  "$ROOT/test/native/test_core.cpp" \
  "$ROOT/src/drivers/EchoTimer.cpp" -o "$OUT"
"$OUT"

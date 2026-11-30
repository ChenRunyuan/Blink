#!/usr/bin/env bash
# Host-side unit tests (CI / Linux). No board required.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$ROOT/tests/host/test_pure"

g++ -std=c++11 -Wall -Wextra \
    -I"$ROOT/tests/host/stubs" \
    -I"$ROOT/libs/BlinkConfig/src" \
    -I"$ROOT/libs/BlinkCmd/src" \
    -I"$ROOT/libs/BlinkTimeFmt/src" \
    "$ROOT/tests/host/test_pure.cpp" \
    "$ROOT/tests/host/stubs/stub.cpp" \
    "$ROOT/libs/BlinkCmd/src/cmd.cpp" \
    "$ROOT/libs/BlinkTimeFmt/src/time_fmt.cpp" \
    -o "$OUT"

"$OUT"

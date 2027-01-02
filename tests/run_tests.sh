#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The engine's tests, with the address and undefined-behaviour sanitizers on.
set -e
cd "$(dirname "$0")/.."
mkdir -p build
cc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Wdouble-promotion \
   -Wno-misleading-indentation -c app/dsp/tendril.c -o build/tendril.o
cc -std=gnu11 -O1 -g -fsanitize=address,undefined tests/engine_test.c build/tendril.o -o build/engine_test -lm
./build/engine_test
# the pages' list of parameters is made from the same table: it must not fall behind
${CC:-cc} -w -Iapp tools/params_json.c -o "${TMPDIR:-/tmp}/params_json" -lm && "${TMPDIR:-/tmp}/params_json" | cmp - web/site/params.js || { echo "FAIL  web/site/params.js is old: make it again with tools/params_json.c"; exit 1; }

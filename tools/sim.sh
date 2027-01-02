#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build TENDRIL for the host simulator on Linux's own disk (fast under WSL) and run scripts from tests/sim:
#   tools/sim.sh [SCRIPT.txt ...]      pictures and sound go to build/sim/
set -e
cd "$(dirname "$0")/.."
ROOT=$PWD; W=${TENDRIL_WORK:-$HOME/tendril-work}; PY=${PYTHON:-python3}
[ -x "$HOME/tendril-venv/bin/python" ] && PY=$HOME/tendril-venv/bin/python
[ -f platform/fm1-base/.pinned ] || sh tools/fetch_platform.sh
mkdir -p "$W" build/sim
[ -f "$W/platform/fm1-base/.pinned" ] || cp -r platform "$W/"
rm -rf "$W/app"; mkdir "$W/app"; (cd app && tar cf - --exclude=build --exclude=gen .) | tar xf - -C "$W/app"
(cd "$W" && "$PY" platform/fm1-base/tools/build.py app --host) > build/sim/build.log 2>&1 || { grep -hE 'error|Error|warning' build/sim/build.log | head -40; tail -5 build/sim/build.log; exit 1; }
B=$(find "$W/app/build/host" -maxdepth 1 -type f -perm -u+x | head -1)
pids=
for s in "$@"; do n=$(basename "$s" .txt); mkdir -p "$W/out/$n"; cp tests/sim/*.wav "$W/out/$n/"; ( "$B" "$s" "$W/out/$n" > "build/sim/$n.log" 2>&1 || echo "FAILED $n"; cp "$W/out/$n"/*.png "$W/out/$n"/*.wav build/sim/ 2>/dev/null || true ) & pids="$pids $!"; done
for p in $pids; do wait "$p"; done
for s in "$@"; do n=$(basename "$s" .txt); echo "== $n"; grep -E 'FAIL|host:' "build/sim/$n.log" || tail -3 "build/sim/$n.log"; done

#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Record the film's performance from the firmware in the simulator: media/record.sh OUT (on Linux's own disk; build it first: tools/sim.sh)
set -e
cd "$(dirname "$0")/.."
O=${1:?where to}; PY=python3; [ -x "$HOME/tendril-venv/bin/python" ] && PY=$HOME/tendril-venv/bin/python
mkdir -p "$O/f"
$PY media/perform.py "$O"
B=$(find "${TENDRIL_WORK:-$HOME/tendril-work}/app/build/host" -maxdepth 1 -type f -perm -u+x | head -1)
"$B" "$O/script.txt" "$O" > "$O/log.txt" 2>&1 || { tail -5 "$O/log.txt"; exit 1; }
tail -1 "$O/log.txt"; ls "$O/f" | wc -l

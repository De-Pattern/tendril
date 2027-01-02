#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Which FM-1 firmwares' USB sound Tendril's host accepts, by their descriptors (tests/fm1_link_test.c).
set -e
cd "$(dirname "$0")/.."
B=platform/fm1-base/bsp; T=$(mktemp -d)
try() { want=$1; name=$2; shift 2
  cc -std=gnu11 -O1 -w -I$B/chip -I$B/tests -DWANT=$want "$@" -x c tests/fm1_link_test.c -o "$T/t" -lm
  printf '%-46s ' "$name"; "$T/t" || { echo "FAIL  $name"; exit 1; }; }
try 1 "stereo in and out (most fm1-base firmwares)"
try 1 "stereo, sending only" -DTEST_OUT=0
try 1 "in and out as two devices (as Tendril)" -DTEST_SPLIT=1
try 1 "stereo on the host's clock" -DTEST_HC=1
try 0 "4 channels" -DTEST_CH=4
try 0 "8 channels" -DTEST_CH=8

#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Bluetooth audio in, tested without a radio (needs platform/, for the encoder a phone's side is played by).
set -e
cd "$(dirname "$0")/.."
B=platform/fm1-base/bt/br; O=${BT_TEST_OUT:-build/bt_in}; mkdir -p "$O"
F="-std=gnu11 -O1 -g -fwrapv -w -DPLAT_HOST -DAPP_BT_RECEIVER -Iapp -Iapp/bt -Iapp/bt/sbc_dec -I$B"
for f in app/bt/sbc_dec/*.c; do cc $F -c "$f" -o "$O/dec_$(basename "$f" .c).o" & done
cc $F -c "$B/bt_sbc.c" -o "$O/enc.o" &            # (it includes the rest of the encoder)
wait
cc $F -fsanitize=address,undefined -fno-sanitize=alignment,shift -fno-sanitize-recover=all tests/bt_in_test.c "$O"/dec_*.o "$O/enc.o" -o "$O/test" -lm
"$O/test"

# and sound from another FM-1 by USB (here because the same build job has the platform)
sh tests/fm1_link.sh

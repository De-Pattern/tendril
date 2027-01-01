/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* Bluetooth audio in: the FM-1 as a speaker a phone or computer plays to (A2DP, SBC). Main loop, but bt_in_mix. */
#pragma once
#include <stdint.h>
enum { BT_IN_OFF, BT_IN_WAITING, BT_IN_PAIRING, BT_IN_CONNECTED, BT_IN_PLAYING };
int bt_in_on(int on);                 /* 0: the radio did not start */
void bt_in_pair(int on);              /* open to new devices; the ones already paired may always connect */
int bt_in_state(void);
void bt_in_mix(float *lr, uint32_t n);

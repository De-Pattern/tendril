/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* TENDRIL's half of the contract with fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "TENDRIL"
#define APP_SPLASH_RGB RGB(214, 196, 168)
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 48u)       /* the screen is drawn in five strips: the RAM goes to the sound */
#define APP_TOUCH
#define APP_USB_ROUTE                    /* USB audio is the engine's input */
#define APP_USB_STATS
#define APP_BATTERY_RAW
#define APP_DIM_LEVELS
#define APP_OVERLOAD
#define APP_SYSEX
#define APP_BT_RECEIVER                  /* Bluetooth audio comes in (app/bt, patches/fm1-base/0003), not out */
#define APP_BLE_AT_BOOT (!tendril_ble_off())
#define FM1B_ERASE_SLICED 1              /* saving keeps the sound on */
int tendril_ble_off(void);
void app_overload(void);
int app_sysex(const uint8_t *p, uint32_t n);

#define NPATCH 32
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_LIVE, OBJ_PATCH0, OBJ_NOBJ = OBJ_PATCH0 + NPATCH };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xDA000u}
#define APP_STORE_POOL                   /* the patches share sectors: a save never overwrites the only copy */
#define APP_STORE_POOL_BASE 0xA0000u
#define APP_STORE_POOL_N 48
#define APP_STORE_POOL_OBJ0 OBJ_PATCH0
#define APP_STORE_POOL_OBJN NPATCH
#define APP_STORE_POOL_OLD 0

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* Motion: what a hand did to a control, looped. A lane keeps the movement, not the values: the knob still moves where
 * the movement happens. A lane that fills halves its detail and goes on (6 s, 12, 24 ... of it). Each lane is as long
 * as its own gesture, so lanes drift against one another. Ticked by the render at 43 Hz. */
#pragma once
#include "params.h"
#define ML_N 256
#define ML_LANES 10
enum { ML_FREE, ML_REC, ML_PLAY };
typedef struct { uint8_t param, state, div, sub; uint16_t len, pos; int16_t base; int8_t d[ML_N]; } lane_t;
static lane_t LANE[ML_LANES];
static volatile int mo_rec;

static lane_t *mo_find(int p) { int i; for (i = 0; i < ML_LANES; i++) if (LANE[i].state && LANE[i].param == p) return &LANE[i]; return 0; }
static int mo_count(void) { int i, n = 0; for (i = 0; i < ML_LANES; i++) n += LANE[i].state != ML_FREE; return n; }
static int mo_touch(int p, int base)                 /* p is about to move, and REC is on: 0 = no lane left */
{
    lane_t *l = mo_find(p);
    int i;
    if (l && l->state == ML_REC) return 1;
    if (!l) for (i = 0; i < ML_LANES; i++) if (!LANE[i].state) { l = &LANE[i]; break; }
    if (!l) return 0;
    l->state = ML_FREE; l->param = (uint8_t)p; l->base = (int16_t)base; l->len = l->pos = 0; l->div = 1; l->sub = 0; l->state = ML_REC;
    return 1;
}
static void mo_stop(int16_t *val)
{
    int i;
    mo_rec = 0;
    for (i = 0; i < ML_LANES; i++) if (LANE[i].state == ML_REC) {
        if (LANE[i].len < 2) { LANE[i].state = ML_FREE; continue; }
        val[LANE[i].param] = LANE[i].base;
        LANE[i].pos = 0; LANE[i].sub = 0; LANE[i].state = ML_PLAY;
    }
}
static void mo_clear(int p) { lane_t *l = mo_find(p); if (l) l->state = ML_FREE; }
static void mo_clear_all(void) { int i; for (i = 0; i < ML_LANES; i++) LANE[i].state = ML_FREE; mo_rec = 0; }
static void mo_tick(const int16_t *val, const float *extra)   /* extra: what keys add to a parameter, 0 for most */
{
    int i, k;
    for (i = 0; i < ML_LANES; i++) {
        lane_t *l = &LANE[i];
        if (!l->state || ++l->sub < l->div) continue;
        l->sub = 0;
        if (l->state == ML_PLAY) { if (++l->pos >= l->len) l->pos = 0; continue; }
        k = val[l->param] - l->base + (int)extra[l->param];
        l->d[l->len++] = (int8_t)(k < -127 ? -127 : k > 127 ? 127 : k);
        if (l->len >= ML_N) { for (k = 0; k < ML_N / 2; k++) l->d[k] = l->d[2 * k]; l->len = ML_N / 2; l->div = (uint8_t)(l->div * 2); if (l->div > 64) { l->len = ML_N - 1; l->state = ML_PLAY; } }
    }
}
static void mo_apply(int16_t *eff)
{
    int i;
    for (i = 0; i < ML_LANES; i++) {
        const lane_t *l = &LANE[i];
        const param_t *p;
        int v, a, b;
        if (l->state != ML_PLAY || !l->len) continue;
        p = &PARAM[l->param]; a = l->d[l->pos]; b = l->d[l->pos + 1 < l->len ? l->pos + 1 : 0];
        v = eff[l->param] + a + (b - a) * l->sub / l->div;
        eff[l->param] = (int16_t)(v < p->lo ? p->lo : v > p->hi ? p->hi : v);
    }
}

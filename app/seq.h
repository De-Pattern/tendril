/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* The sequencer, off until asked for. STEP walks the line; GRAPH follows cords from step to step (after Ravel); GRID
 * is a 4 x 4 field with a clock along each side; BITS reads each step as a byte, turned over by a counter, a curve, an
 * XOR and a mask (after Kerf's). Runs in the render, a block at a time; no platform calls. */
#pragma once
#include "params.h"

typedef struct { int8_t note; uint8_t on, byte, a, b; } step_t;   /* note: scale degrees; a, b: cords, 0 = the next, 1..16 */
typedef struct {
    int pos, count, x, y, playing, clocked, note;   /* clocked: MIDI clock runs it */
    uint32_t turns, ticks; float due, off; uint8_t out, was, hold; uint32_t rng;
    float hand[2];
} seq_t;
static step_t STEP[16];
static seq_t Q_;

static const uint8_t SCALE[8][12] = {{0,1,2,3,4,5,6,7,8,9,10,11}, {0,2,4,5,7,9,11}, {0,2,3,5,7,8,10}, {0,2,3,5,7,9,10}, {0,1,3,5,7,8,10}, {0,2,4,7,9}, {0,3,5,7,10}, {0,2,4,6,8,10}};
static const uint8_t SCALE_N[8] = {12, 7, 7, 7, 7, 5, 5, 6};

static int seq_note(int deg, int sc, int base)
{
    int n = SCALE_N[sc], o = deg >= 0 ? deg / n : -((-deg + n - 1) / n), v = base + 12 * o + SCALE[sc][deg - o * n];
    return v < 0 ? 0 : v > 127 ? 127 : v;
}
static uint8_t seq_curve(int shape, int b)
{
    float x = (float)b * (1.0f / 255.0f), y;
    switch (shape) {
    case 0: y = 0.5f - 0.5f * td_sin(0.25f + x); break;
    case 1: y = x < 0.5f ? 2 * x : 2 - 2 * x; break;
    case 2: y = x; break;
    case 3: y = b > 127; break;
    case 4: y = (td_exp2(5 * x) - 1) / 31.0f; break;
    case 5: y = td_sin(0.25f * x); break;
    case 6: y = 0.5f - 0.5f * td_sin(0.25f + 2 * x); break;
    case 7: y = 0.5f - 0.5f * td_sin(0.25f + 3 * x); break;
    case 8: y = 0.5f * x; break;
    case 9: return (uint8_t)(b ^ (b >> 1));
    case 10: b = (b & 0xF0) >> 4 | (b & 15) << 4; b = (b & 0xCC) >> 2 | (b & 0x33) << 2; return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
    case 11: return (uint8_t)(b * 3);
    case 12: return (uint8_t)(b * 5);
    case 13: return (uint8_t)(b & 0xE0);
    case 14: y = x * x * (3 - 2 * x); break;
    default: return (uint8_t)(b & (b >> 2));
    }
    return (uint8_t)(y * 255.0f + 0.5f);
}
static float seq_steps_a_beat(int r) { static const float R[8] = {0.25f, 0.5f, 1, 2, 4, 8, 3, 6}; return R[r & 7]; }
static void seq_let_go(void)
{
    int i;
    if (Q_.note >= 0) { td_note_off(Q_.note); Q_.note = -1; }
    for (i = 0; i < 8; i++) if (Q_.was >> i & 1) td_cell(i * 3 + 1, 27, 0);
    if (Q_.hold) { Q_.hold = 0; td_freeze(0); }
    for (i = 0; i < 5; i++) td_gesture(i, 0);
    Q_.was = 0; Q_.hand[0] = Q_.hand[1] = 0;
}
static void seq_start(int on) { Q_.playing = on; Q_.pos = -1; Q_.count = Q_.x = Q_.y = 0; Q_.due = Q_.off = 0; Q_.ticks = 0; Q_.turns = 0; if (!on) seq_let_go(); }

static void seq_step(const int16_t *p, float secs)
{
    const int len = p[P_SQLEN], mode = p[P_SQMODE], dest = p[P_SQDEST];
    int at, b, i, fire;
    Q_.rng = Q_.rng * 1664525u + 1013904223u;
    if (mode == 3) {                                 /* GRID: two clocks, one along, one down */
        if (Q_.pos >= 0) { if (Q_.count % p[P_SQXDIV] == 0) Q_.x = (Q_.x + 1) & 3; if (Q_.count % p[P_SQYDIV] == 0) Q_.y = (Q_.y + 1) & 3; }
        at = Q_.y * 4 + Q_.x;
    } else if (mode == 2 && Q_.pos >= 0) {           /* GRAPH: along cord A, or B if the rule says so */
        const step_t *s = &STEP[Q_.pos];
        int two = 0;
        switch (p[P_SQBRANCH]) {
        case 0: Q_.turns ^= 1u << Q_.pos; two = !(Q_.turns >> Q_.pos & 1); break;
        case 1: two = (Q_.rng >> 20 & 1) != 0; break;
        case 2: two = td_view()->out_peak > 0.35f; break;
        case 3: two = s->byte >> (Q_.count & 7) & 1; break;
        default: break;
        }
        i = two && s->b ? s->b : s->a;
        at = i ? i - 1 : (Q_.pos + 1) % len;
        if (at >= len) at = (Q_.pos + 1) % len;
    } else if (mode == 4) at = Q_.pos < 0 ? 0 : (Q_.pos + p[P_SQADD]) % len;
    else at = (Q_.pos + 1) % len;
    Q_.pos = at; Q_.count++;
    seq_let_go();
    b = seq_curve(p[P_SQSHAPE], STEP[at].byte);
    b = (b ^ p[P_SQXOR]) & p[P_SQAND];
    Q_.out = (uint8_t)b;
    fire = STEP[at].on;
    if (!fire) return;
    if (mode == 4 && dest == 1) for (i = 0; i < 5; i++) td_gesture(i, (float)(b >> i & 1) * 0.8f);
    else if (mode == 4 && dest == 2) { if ((b & 1) && !td_frozen()) { Q_.hold = 1; td_freeze(1); } }
    else if (mode == 4 && dest == 3) { for (i = 0; i < 8; i++) if (b >> i & 1) td_cell(i * 3 + 1, 27, 0.7f); Q_.was = (uint8_t)b; }
    else if (mode == 4 && dest == 4) { Q_.hand[0] = (float)((b >> 4) - 8) * 7.0f; Q_.hand[1] = (float)((b & 15) - 8) * 7.0f; }
    else {
        int d = mode == 4 ? (b * p[P_SQRANGE] * SCALE_N[p[P_SQSCALE]] / 12 + 127) / 255 : STEP[at].note;
        Q_.note = seq_note(d, p[P_SQSCALE], p[P_SQBASE]);
        td_note_on(Q_.note, 104);
    }
    Q_.off = secs * (float)p[P_SQGATE] / 127.0f;
}
static void seq_clock(const int16_t *p)              /* a MIDI clock: 24 a beat */
{
    int every = (int)(24.0f / seq_steps_a_beat(p[P_SQRATE]) + 0.5f);
    if (Q_.playing && Q_.clocked && p[P_SQMODE] && Q_.ticks++ % (uint32_t)every == 0) seq_step(p, (float)every * 2.5f / (float)p[P_TEMPO]);
}
static void seq_block(const int16_t *p, float dt)
{
    float secs = 60.0f / (float)p[P_TEMPO] / seq_steps_a_beat(p[P_SQRATE]);
    if (!Q_.playing || !p[P_SQMODE]) { if (Q_.note >= 0 || Q_.was || Q_.hold) seq_let_go(); return; }
    if (Q_.off > 0 && (Q_.off -= dt) <= 0 && p[P_SQGATE] < 127) seq_let_go();
    if (Q_.clocked) return;
    Q_.due -= dt;
    if (Q_.due <= 0) { Q_.due += secs; if (Q_.due < 0) Q_.due = 0; seq_step(p, secs); }
}
static void seq_init(void) { int i; for (i = 0; i < 16; i++) { STEP[i].note = (int8_t)((i * 5) % 11); STEP[i].on = 1; STEP[i].byte = (uint8_t)(i * 17); STEP[i].a = STEP[i].b = 0; } Q_.note = -1; Q_.pos = -1; Q_.rng = 99; }

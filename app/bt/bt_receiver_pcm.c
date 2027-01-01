/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern (the ring and the servo after fm1-audio-router, maxravedj, MPL-2.0; the light linear
 * mixer after KARMA, GPL-3.0) */
/* The decoded sound between the main loop, which writes, and the audio interrupt, which reads. Fill held at BTR_TARGET
 * (70 ms) by reading up to 1000 ppm faster or slower, so the phone's clock and ours never drift into a click. */
#include "bt_receiver.h"
#define BTR_RING 4096u
#define BTR_TARGET 3072u
static int16_t btr_pcm[BTR_RING][2] __attribute__((aligned(4)));
static volatile uint32_t btr_w, btr_r;
static uint32_t btr_phase, btr_rate = 44100, btr_step = 65536;
static uint8_t btr_primed;
static int32_t btr_servo;
static float btr_fade;
static volatile struct btr_counters btr_stats;
void btr_audio_reset(uint32_t rate)
{
    btr_r = btr_w;
    btr_phase = 0, btr_servo = 0, btr_primed = 0, btr_fade = 0.0f;
    btr_rate = rate;
    btr_step = rate == 48000u ? 71332u : 65536u;
}
static void btr_pcm_put(const int16_t *p, uint32_t frames)
{
    uint32_t i, w = btr_w;
    if (frames > BTR_RING - (w - btr_r)) { btr_stats.overruns++; return; }
    for (i = 0; i < frames; i++) {
        btr_pcm[(w + i) & (BTR_RING - 1u)][0] = p[2 * i];
        btr_pcm[(w + i) & (BTR_RING - 1u)][1] = p[2 * i + 1];
    }
    __asm__ volatile("" ::: "memory");
    btr_w = w + frames;
}
static void btr_mix(float *lr, uint32_t n)        /* the audio interrupt: added to lr, +-1 */
{
    uint32_t i, c, r = btr_r, w = btr_w, base = btr_rate == 48000u ? 71332u : 65536u;
    int32_t err;
    if (!btr_primed) {
        if (w - r < BTR_TARGET) return;
        btr_primed = 1, btr_fade = 0.0f;
    }
    err = ((int32_t)(w - r) - (int32_t)BTR_TARGET) / 16;
    err = err > 66 ? 66 : err < -66 ? -66 : err;
    btr_servo += (err * 256 - btr_servo) / 32;
    btr_step = base + (uint32_t)(btr_servo / 256);
    for (i = 0; i < n; i++) {
        const int16_t *a = btr_pcm[r & (BTR_RING - 1u)], *b = btr_pcm[(r + 1u) & (BTR_RING - 1u)];
        const float f = (float)btr_phase * (1.0f / 65536.0f);
        float to = w - r < 320u ? 0.0f : 1.0f;    /* (running dry: faded out before the end, not cut) */
        if (w - r < 2u) { btr_stats.underruns++; btr_primed = 0, btr_phase = 0; break; }
        btr_fade += (to - btr_fade) * 0.02f;
        for (c = 0; c < 2; c++) lr[2 * i + c] += ((float)a[c] + ((float)b[c] - (float)a[c]) * f) * btr_fade * (1.0f / 32768.0f);
        btr_phase += btr_step;
        r += btr_phase >> 16;
        btr_phase &= 65535u;
    }
    __asm__ volatile("" ::: "memory");
    btr_r = r;
}

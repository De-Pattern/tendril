/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* Bluetooth audio in, without the radio: two tones encoded as a phone does (fm1-base's encoder), packed as RTP, decoded
 * and resampled by app/bt, with the two clocks apart; the result must be the tones, with no gap. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "bt_sbc.h"
#include "bt/bt_receiver_pcm.c"
#include "bt/bt_receiver_media.c"
#include "bt/bt_receiver_profile.c"
static int bad;
#define CHECK(c, ...) do { int ok_ = (c); printf("%s ", ok_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); printf("\n"); bad |= !ok_; } while (0)
/* what is left of x once its best-fitting sine near f is taken out, dB under it (the clocks differ: f is searched) */
static double residue(const float *x, int n, double f, double *amp)
{
    double best = 1e9; int k;
    for (k = -60; k <= 60; k++) {
        double w = 2 * M_PI * f * (1 + k * 2.5e-5) / 44100, ss = 0, sc = 0, cc = 0, xs = 0, xc = 0, e = 0, d, a, b; int i;
        for (i = 0; i < n; i++) { double s = sin(w * i), c = cos(w * i), v = x[2 * i]; ss += s * s; cc += c * c; sc += s * c; xs += v * s; xc += v * c; }
        d = ss * cc - sc * sc; a = (xs * cc - xc * sc) / d; b = (xc * ss - xs * sc) / d;
        for (i = 0; i < n; i++) { double r = x[2 * i] - a * sin(w * i) - b * cos(w * i); e += r * r; }
        d = 10 * log10(e / n / ((a * a + b * b) / 2 + 1e-20) + 1e-20);
        if (d < best) { best = d; *amp = sqrt(a * a + b * b); }
    }
    return best;
}
static void run(uint32_t rate, double ppm, int lose)
{
    static float out[2 * 44100 * 12]; static uint8_t pkt[1200];
    struct bt_sbc_ctx enc; uint8_t conf[4] = {0x3f, 0xff, 2, 250};
    double due = 0, phl = 0, phr = 0, al, ar; uint32_t seq = 0, got = 0; int n, i, k, lost = 0; const int total = 44100 * 12;
    float worst = 0, silent = 0;
    memset((void *)&btr_stats, 0, sizeof btr_stats); memset(out, 0, sizeof out);
    bt_sbc_init(&enc, rate, 53, 1);
    btr_media_reset(); btr_audio_reset(rate);
    for (n = 0; n + 64 <= total; n += 64) {
        for (due += 64.0 * rate / 44100.0 * (1 + ppm * 1e-6); due >= 128 * 5; due -= 128 * 5) {   /* five frames a packet */
            uint32_t at = 13; memset(pkt, 0, 13); pkt[0] = 0x80; pkt[1] = 96; pkt[2] = (uint8_t)(seq >> 8); pkt[3] = (uint8_t)seq; pkt[12] = 5; seq++;
            for (k = 0; k < 5; k++) {
                int16_t pcm[256];
                for (i = 0; i < 128; i++) { pcm[2 * i] = (int16_t)(12000 * sin(phl)); pcm[2 * i + 1] = (int16_t)(12000 * sin(phr)); phl += 2 * M_PI * 441 / rate; phr += 2 * M_PI * 1000 / rate; }
                at += bt_sbc_encode(&enc, pcm, pkt + at);
            }
            if (lose && n > 44100 * 6 && !lost) { lost = 1; continue; }
            btr_media(pkt, at, conf); got++;
        }
        btr_mix(out + 2 * n, 64);
    }
    for (i = 44100 * 4; i < total - 64; i++) { float v = fabsf(out[2 * i] - out[2 * i - 2]); if (v > worst) worst = v; silent = fabsf(out[2 * i]) + fabsf(out[2 * i + 1]) > 1e-4f ? 0 : silent + 1; if (silent > 40) break; }
    printf("-- %u Hz, %+.0f ppm%s: %u packets, %u frames, %u under, %u over, %u bad\n", (unsigned)rate, ppm, lose ? ", one packet lost" : "", (unsigned)got, (unsigned)btr_stats.frames, (unsigned)btr_stats.underruns, (unsigned)btr_stats.overruns, (unsigned)(btr_stats.malformed + btr_stats.decoder_errors));
    CHECK(btr_stats.frames == got * 5 && !btr_stats.malformed && !btr_stats.decoder_errors, "every frame decoded");
    CHECK(!btr_stats.underruns && !btr_stats.overruns && silent <= 40, "no gap in 12 s");
    if (!lose) {
        double l = residue(out + 2 * 44100 * 8, 22050, 441, &al), r = residue(out + 2 * 44100 * 8 + 1, 22050, 1000, &ar);
        CHECK(l < -45 && r < -40, "the tones come back: %.1f dB and %.1f dB under them, levels %.3f %.3f", l, r, al, ar);
        CHECK(worst < 0.03f, "no click (largest step %.4f)", (double)worst);
    }
}
int main(void)
{
    uint8_t junk[64]; uint8_t conf[4] = {0x3f, 0xff, 2, 250}; unsigned i, j, s = 1;
    run(44100, 0, 0); run(44100, 300, 0); run(44100, -300, 0); run(48000, 200, 0); run(44100, 0, 1);
    for (i = 0; i < 20000; i++) { for (j = 0; j < sizeof junk; j++) { s = s * 1103515245u + 12345u; junk[j] = (uint8_t)(s >> 16); } if (i & 1) { junk[0] = 0x80; junk[12] = 1; junk[13] = 0x9c; } btr_media(junk, i % 64, conf); }
    CHECK(1, "20000 broken packets survived");
    return bad;
}

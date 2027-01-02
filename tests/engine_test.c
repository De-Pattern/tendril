/* SPDX-License-Identifier: GPL-3.0-only */
/* The engine under stress: finite, bounded, click-free, and never silent when it should sound. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../app/params.h"
static int16_t body[TD_BODY_N], verb[TD_VERB_N], p[P_N];
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL  "); printf(__VA_ARGS__); puts(""); } else { printf("ok    "); printf(__VA_ARGS__); puts(""); } } while (0)
static void defaults(void) { for (int i = 0; i < P_N; i++) p[i] = PARAM[i].def; }
static float in[512], out[512]; static double phs;
static void tone(float a) { for (int i = 0; i < 256; i++) { phs += 220 / 44100.0; in[2*i] = in[2*i+1] = a * (float)sin(6.283185307 * phs); } }
typedef struct { double rms; float peak, jump; int bad; } st_t;
static st_t run(int blocks, float a) {
    st_t s = {0}; float last[2] = {out[510], out[511]}; 
    for (int b = 0; b < blocks; b++) { if (a >= 0) tone(a); td_params(p); td_render(in, out, 256);
        for (int i = 0; i < 512; i++) { float x = out[i], j = fabsf(x - last[i & 1]); if (!isfinite(x) || fabsf(x) > 1.01f) s.bad++; if (j > s.jump) s.jump = j; if (fabsf(x) > s.peak) s.peak = fabsf(x); s.rms += x * x; last[i & 1] = x; } }
    s.rms = sqrt(s.rms / (blocks * 512.0)); return s; }
static void fresh(void) { td_init(body, TD_BODY_N, verb); defaults(); memset(in, 0, sizeof in); memset(out, 0, sizeof out); }
int main(void) {
    st_t s; 
    for (int i = 0; i < P_N; i++) if (!PARAM[i].name || PARAM[i].def < PARAM[i].lo || PARAM[i].def > PARAM[i].hi) { fails++; printf("FAIL  table entry %d\n", i); }
    for (int i = 0; i < P_N; i++) if (PARAM[i].cc) for (int j = i + 1; j < P_N; j++) if (PARAM[j].cc == PARAM[i].cc) { fails++; printf("FAIL  cc %d twice: %s %s\n", PARAM[i].cc, PARAM[i].name, PARAM[j].name); }
    for (float x = -8; x < 8; x += 0.37f) if (fabsf(td_exp2(x) / exp2f(x) - 1) > 4e-4f) { fails++; printf("FAIL  exp2 %f\n", x); }
    fresh(); s = run(400, 0); CHECK(s.peak < 1e-4f, "no input, no seed: silent (peak %g)", s.peak);
    fresh(); run(700, 0.5f); s = run(400, 0.5f); CHECK(s.rms > 0.03 && !s.bad, "a tone in: sound out (rms %.3f peak %.3f)", s.rms, s.peak);
    CHECK(s.jump < 0.12f, "smooth on a 220 Hz tone (largest step %.3f)", s.jump);
    td_freeze(1); run(40, 0); s = run(1500, 0); CHECK(s.rms > 0.03, "frozen: still sounding 8 s later (rms %.3f)", s.rms); CHECK(s.jump < 0.12f, "frozen: no clicks (%.3f)", s.jump);
    td_freeze(0); run(1200, 0); s = run(100, 0); CHECK(s.rms < 0.01, "flowing again on silence: the body empties (rms %.4f)", s.rms);
    /* kneading */
    fresh(); run(600, 0.5f); td_freeze(1); p[P_GRIP] = 100; { float j = 0, d = 0; for (int k = 0; k < 300; k++) { p[P_HANDL] = 64 + (int)(50 * sin(k * 0.25)); p[P_HANDR] = 64 - (int)(50 * sin(k * 0.31)); s = run(2, 0); if (s.jump > j) j = s.jump; for (int i = 0; i < TD_NODES; i++) d = fmaxf(d, fabsf(td_view()->node[i])); } CHECK(j < 0.2f && d > 0.05f, "kneaded hard: fibre moves %.2f, largest step %.3f", d, j); }
    { float d = 0; p[P_GIVE] = 0; run(600, 0); for (int i = 0; i < TD_NODES; i++) d = fmaxf(d, fabsf(td_view()->node[i])); CHECK(d < 0.02f, "GIVE 0 springs back (%.4f left)", d); }
    { float d = 0; p[P_GIVE] = 127; p[P_HANDL] = 20; run(100, 0); p[P_HANDL] = 60; run(600, 0); for (int i = 0; i < TD_NODES; i++) d = fmaxf(d, fabsf(td_view()->node[i])); CHECK(d > 0.05f, "GIVE full stays bent (%.3f)", d); }
    /* the hands: time and spectra, never pitch */
    { float hz[3] = {0}, wide[3], lev[3], bright[3]; static const int HL[3] = {60, 32, 4}, HR_[3] = {68, 96, 124};
      for (int mv = 0; mv < 3; mv++) { static float rec[200 * 256]; int at = 0; fresh(); td_freeze(1); td_seed_begin(7); while (td_seed_step()) ; p[P_DETUNE] = 0; for (int i = 0; i < 4; i++) { p[P_L0 + 6 * i + PL_PITCH] = 0; p[P_L0 + 6 * i + PL_LEVEL] = i ? 0 : 100; } p[P_RMIX] = 0; p[P_SIZE] = 100; p[P_GRIP] = 110; p[P_TAPE] = mv == 2 ? 127 : 0; run(200, 0);
        for (int k = 0; k < 200; k++) { if (mv) { p[P_HANDL] = 40 + (int)(36 * sin(k * 0.05)); p[P_HANDR] = 88 - (int)(36 * sin(k * 0.037)); } run(1, 0); for (int i = 0; i < 256; i++) rec[at++] = out[2 * i]; }
        double top = 0, sq = 0, e = 0, all = 0; for (int i = 0; i < at; i++) e += rec[i] * rec[i]; lev[mv] = (float)sqrt(e / at);
        for (float f = 120; f < 560; f += 1) { double c = 0, z = 0; for (int i = 0; i < at; i += 8) { double w = (0.5 - 0.5 * cos(6.283185307 * i / at)) * rec[i], t = 6.283185307 * f * i / 44100; c += w * cos(t); z += w * sin(t); } c = c * c + z * z; top += c * f; sq += c * f * f; all += c; } hz[mv] = (float)(top / all); wide[mv] = (float)sqrt(sq / all - top / all * (top / all)); }
      CHECK(fabsf(hz[0] - 261.6f) < 4 && fabsf(hz[1] / hz[0] - 1) < 0.02f && lev[1] > 0.25f * lev[0], "hands moving: the note stays (centred on %.1f Hz still, %.1f kneaded; level %.3f, %.3f)", hz[0], hz[1], lev[0], lev[1]);
      CHECK(wide[2] > 2.5f * wide[1] && lev[2] > 0.25f * lev[0], "TAPE full: the same hands bend it (spread over %.1f Hz, %.1f without)", wide[2], wide[1]);
      for (int k = 0; k < 3; k++) { double d = 0, e = 0; fresh(); td_freeze(1); td_seed_begin(9); while (td_seed_step()) ; p[P_HANDL] = HL[k]; p[P_HANDR] = HR_[k]; p[P_RMIX] = 0; run(600, 0); for (int b = 0; b < 600; b++) { float l = out[510]; run(1, 0); for (int i = 0; i < 256; i++) { float x = out[2 * i]; d += (x - l) * (x - l); e += x * x; l = x; } } bright[k] = (float)sqrt(d / e); }
      CHECK(bright[0] < 0.7f * bright[1] && fabsf(bright[2] / bright[1] - 1) > 0.15f, "hands together, at rest, apart: three colours (%.3f %.3f %.3f)", bright[0], bright[1], bright[2]); }
    /* the buffer cleared: no click, silence, and then it takes new sound in */
    fresh(); td_freeze(1); td_seed_begin(1); while (td_seed_step()) ; p[P_SMIX] = p[P_RMIX] = 60; run(300, 0); { float j0 = run(300, 0).jump; td_clear(); float j = 0; int w = 0; for (int b = 0; b < 60; b++) { s = run(1, 0); if (s.jump > j) j = s.jump; td_clear_step(); w++; } 
      s = run(200, 0); CHECK(s.peak < 1e-4f && j < 1.3f * j0 + 0.01f, "cleared: silent (%.5f), without a click (step %.3f, %.3f before)", s.peak, j, j0); CHECK(td_frozen(), "cleared: what was held is still held"); }
    td_freeze(0); run(500, 0.5f); s = run(200, 0.5f); CHECK(s.rms > 0.02 && td_view()->fresh > 0.9f, "then new sound goes in (rms %.3f)", s.rms);
    /* seeds and effects */
    for (int k = 1; k <= 10; k++) { fresh(); td_freeze(1); td_seed_begin(k); while (td_seed_step()) ; s = run(300, 0); CHECK(s.rms > 0.015 && !s.bad, "seed %s sounds (rms %.3f)", param_word(&PARAM[P_SEED], k), s.rms); }
    static const int FX[4] = {P_WMIX, P_VMIX, P_SMIX, P_RMIX};
    for (int k = 0; k < 4; k++) { fresh(); td_freeze(1); td_seed_begin(1); while (td_seed_step()) ; p[P_RMIX] = 0; s = run(300, 0); double dry = s.rms; p[FX[k]] = 127; run(150, 0); s = run(400, 0); CHECK(!s.bad && s.rms > dry * 0.3 && s.rms < dry * 3.2, "%s full: level %.3f against %.3f dry, step %.3f", PARAM[FX[k]].name, s.rms, dry, s.jump); }
    /* SPECTRA in tune: what it sings is an overtone of the chord, or a note of the scale, and a long SLIDE still gets there */
    for (int k = 0; k < 6; k++) { static const int CH[2][3] = {{48, 64, 67}, {53, 60, 69}}; double on = 0, all = 0; fresh(); td_freeze(1); td_seed_begin(k == 3 ? 9 : 1); while (td_seed_step()) ;
        p[P_SMIX] = 120; p[P_SFOCUS] = 90; p[P_SWARP] = k == 1 ? 40 : 0; p[P_SSLIDE] = k == 2 ? 90 : 40; p[P_STUNE] = k == 5 ? 0 : 127; p[P_SNOTES] = k == 4; td_key(0, 4); s.bad = 0;
        for (int q = 0; q < 2; q++) { for (int j = 0; j < 3; j++) td_note_on(CH[q][j], 100); for (int b = 0; b < 500; b++) { st_t z = run(1, 0); s.bad += z.bad; if (b < 250) continue; const td_view_t *v = td_view();
            for (int i = 0; i < TD_PARTIALS; i++) { double a = v->part_amp[i], best = 1e9, hz = v->part_hz[i]; if (a < 1e-3 || hz < 26) continue;
                if (k == 4) { static const int PE[5] = {0, 2, 4, 7, 9}; double n = 69 + 12 * log2(hz / 440); for (int m = 0; m < 128; m++) for (int o = 0; o < 5; o++) if ((m - CH[q][0] + 120) % 12 == PE[o] && fabs(n - m) * 100 < best) best = fabs(n - m) * 100; }
                else for (int j = 0; j < 3; j++) { double h = hz / (440 * pow(2, (CH[q][j] - 69) / 12.0)); double to = h >= 1 ? floor(h + 0.5) : pow(2, floor(log2(h) + 0.5)), c = fabs(1200 * log2(h / to)); if (c < best) best = c; }
                all += a; if (best < 15) on += a; } } for (int j = 0; j < 3; j++) td_note_off(CH[q][j]); }
        static const char *W[6] = {"on the chord", "WARP 40", "long SLIDE", "a saw", "PENTA", "TUNE 0"};
        if (k < 5) CHECK(!s.bad && on > 0.85 * all && all > 0, "SPECTRA %s: %.0f %% in tune", W[k], 100 * on / all); else CHECK(!s.bad && on < 0.7 * all, "SPECTRA TUNE 0: as it was (%.0f %% happens to be)", 100 * on / all); }
    /* WATER struck: taps, not a flow; DECAY and DAMP reach it; SCALE puts its tones in the key */
    { static float rec[1400 * 128]; float still[2], tail[3], hi[2], in_key[2]; 
      for (int k = 0; k < 2; k++) { fresh(); td_freeze(1); td_seed_begin(1); while (td_seed_step()) ; p[P_RMIX] = 0; p[P_WMIX] = 127; p[P_WRIP] = 0; p[P_WPING] = k ? 127 : 0; p[P_WDECAY] = 30; run(300, 0); s = run(700, 0); int q = 0; for (int b = 0; b < 700; b++) q += run(1, 0).rms < 0.1 * s.rms; still[k] = q / 700.0f; CHECK(!s.bad && s.rms > 0.008 && s.jump < 0.5f, "WATER PING %d: level %.3f, step %.3f", p[P_WPING], s.rms, s.jump); }
      CHECK(still[1] > 0.15f && still[0] < 0.05f, "PING: taps with quiet between them (%.0f %% of the time, %.0f %% in the flow)", 100 * still[1], 100 * still[0]);
      for (int k = 0; k < 7; k++) { fresh(); td_key(1, 9); td_freeze(1); td_seed_begin(4); while (td_seed_step()) ; p[P_SIZE] = 30; p[P_DENS] = 60; p[P_RMIX] = 0; p[P_WMIX] = 127; p[P_WRIP] = 0; p[P_WPING] = 127; p[P_WSCALE] = k == 6 ? 0 : 127; p[P_WDECAY] = k < 3 ? 20 + 35 * k : 80; p[P_WDAMP] = k == 4 ? 127 : 0; run(500, 0); double lev0 = run(40, 0).rms; 
        for (int i = 0; i < TD_LOOPS; i++) p[P_L0 + 6 * i + PL_LEVEL] = 0;
        if (k < 3) { run(40, 0); tail[k] = (float)(run(60, 0).rms / lev0); continue; }
        int at = 0; double e = 0, d = 0, on = 0, all = 0; for (int b = 0; b < 300; b++) { run(1, 0); for (int i = 0; i < 256; i += 2) { rec[at] = out[2 * i]; e += rec[at] * rec[at]; if (at) d += (rec[at] - rec[at - 1]) * (rec[at] - rec[at - 1]); at++; } }
        if (k < 5) { hi[k - 3] = (float)sqrt(d / (e + 1e-12)); continue; }
        for (double f = 50; f < 1500; f *= 1.004) { double c = 0, z = 0; for (int i = 0; i < at; i += 4) { double w = (0.5 - 0.5 * cos(6.283185307 * i / at)) * rec[i], t = 6.283185307 * f * i / 22050; c += w * cos(t); z += w * sin(t); } c = c * c + z * z; double o = log2(f / 32.7032); all += c; if (fabs(o - floor(o + 0.5)) < 0.03) on += c; }
        in_key[k - 5] = (float)(on / (all + 1e-12)); }
      CHECK(tail[2] > 1.5f * tail[1] && tail[1] > 1.5f * tail[0], "DECAY: what is left after a quarter second (%.3f %.3f %.3f)", tail[0], tail[1], tail[2]);
      CHECK(hi[1] < 0.8f * hi[0], "DAMP: duller (%.3f to %.3f)", hi[0], hi[1]);
      CHECK(in_key[0] > 0.9f && in_key[1] < 0.6f, "SCALE: %.0f %% in the key, %.0f %% without", 100 * in_key[0], 100 * in_key[1]); td_key(0, 4); }
    /* loops at each other */
    for (int k = 0; k < 5; k++) { fresh(); td_freeze(1); td_seed_begin(3); while (td_seed_step()) ; p[P_TWPAT] = k; p[P_TWGAIN] = -64; p[P_TWPHASE] = 63; p[P_TWPOS] = 40; run(300, 0); s = run(900, 0); CHECK(!s.bad && s.rms > 0.003, "twine %s alive after 7 s (rms %.3f)", param_word(&PARAM[P_TWPAT], k), s.rms); }
    /* keys only, release to silence */
    fresh(); td_freeze(1); td_seed_begin(1); while (td_seed_step()) ; p[P_GATE] = 1; p[P_RMIX] = 0; p[P_REL] = 10; run(100, 0); s = run(50, 0); CHECK(s.peak < 1e-3f, "VOICE KEYS: silent until a key"); td_note_on(60, 100); s = run(100, 0); CHECK(s.rms > 0.01, "a key speaks (%.3f)", s.rms); td_note_off(60); run(500, 0); s = run(50, 0); CHECK(s.peak < 1e-3f, "and lets go (%g)", s.peak);
    /* fuzz */
    fresh(); srand(7); int bad = 0; float worst = 0; 
    for (int k = 0; k < 40000; k++) {
        if (rand() % 3 == 0) { int i = rand() % P_N; p[i] = PARAM[i].lo + rand() % (PARAM[i].hi - PARAM[i].lo + 1); }
        int r = rand() % 400; if (r < 20) td_note_on(36 + rand() % 60, 1 + rand() % 127); else if (r < 40) td_note_off(36 + rand() % 60); else if (r == 41) td_freeze(rand() & 1); else if (r == 42) td_body_size(8192 + rand() % 122880); else if (r == 43) td_panic(); else if (r < 50) td_cell(rand() % 27, 27, (rand() & 1) ? 0.7f : 0); else if (r < 55) td_gesture(rand() % 5, (rand() % 100) / 100.0f); else if (r == 56) td_seed_begin(rand() % 7); else if (r < 60) td_push(rand() % 9 - 4, rand() % 9 - 4);
        if (rand() % 900 == 0) td_clear();
        if (k % 4 == 0 && !td_clear_step()) td_seed_step();
        s = run(1, (rand() % 50) ? 0.9f : 0); bad += s.bad; if (s.peak > worst) worst = s.peak;
    }
    CHECK(!bad, "fuzz: 232 s of random playing, every sample finite and in range (peak %.3f)", worst);
    /* cost, everything on */
    fresh(); td_seed_begin(1); while (td_seed_step()) ; p[P_DENS] = 127; p[P_SIZE] = 100; p[P_WMIX] = p[P_VMIX] = p[P_SMIX] = p[P_RMIX] = 90; p[P_WPING] = 64; p[P_WDECAY] = 110; for (int i = 0; i < 6; i++) td_note_on(50 + i * 3, 100); run(200, 0.5f);
    { clock_t c = clock(); run(8000, 0.5f); double t = (double)(clock() - c) / CLOCKS_PER_SEC; printf("info  everything on: %.2f %% of one PC core, %d grains\n", 100 * t / (8000 * 256 / 44100.0), td_view()->active); }
    printf("%s: %d failed\n", fails ? "ENGINE TEST" : "engine test", fails); return fails != 0; }

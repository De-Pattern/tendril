/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* See tendril.h. WATER and VOCKEYS follow De-Pattern's effects of the same names for the Waldorf M (water.cpp,
 * vocoder.h); the frequency shifter's allpass pair is Olli Niemitalo's. Everything else is written for TENDRIL. */
#include "tendril.h"

#ifndef TD_HOT
#define TD_HOT
#endif
#define TAU 6.28318531f
#define INL static inline __attribute__((always_inline))

INL float absf(float x) { return x < 0 ? -x : x; }
INL float minf(float a, float b) { return a < b ? a : b; }
INL float maxf(float a, float b) { return a > b ? a : b; }
INL float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
INL float fracf(float x) { x -= (float)(int32_t)x; return x < 0 ? x + 1.0f : x; }
INL float sat(float x) { x = clampf(x, -3.0f, 3.0f); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }
INL float smooth(float x) { return x * x * (3.0f - 2.0f * x); }
INL float rootf(float x)                           /* sqrt, to 0.01 % */
{
    union { float f; uint32_t i; } u;
    if (x < 1e-20f) return 0;
    u.f = x;
    u.i = 0x5F375A86u - (u.i >> 1);
    u.f *= 1.5f - 0.5f * x * u.f * u.f;
    u.f *= 1.5f - 0.5f * x * u.f * u.f;
    return x * u.f;
}
INL float ex2(float x)
{
    union { float f; uint32_t i; } u;
    int32_t n;
    float f;
    x = clampf(x, -60.0f, 60.0f);
    n = (int32_t)x;
    if (x < (float)n) n--;
    f = x - (float)n;
    u.i = (uint32_t)(n + 127) << 23;
    return u.f * (1.0000026f + f * (0.6930038f + f * (0.2414427f + f * (0.0520115f + f * 0.0135342f))));
}
static float sine[1025];
INL float sn(float t)
{
    float x = fracf(t) * 1024.0f;
    int i = (int)x & 1023;
    return sine[i] + (x - (float)(int)x) * (sine[i + 1] - sine[i]);
}
float td_sin(float t) { return sn(t); }
float td_exp2(float x) { return ex2(x); }
static uint32_t rng = 0x2545F491u;
INL float rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float)(rng >> 8) * (1.0f / 16777216.0f); }
INL float rnd2(void) { return 2.0f * rnd() - 1.0f; }

/* ------------------------------------------------------------------ state --- */
typedef struct {
    uint32_t idx, frac;                            /* where it reads: a sample of the body, and Q16 of the next */
    float rate, age, step;                         /* body samples a sample; 0..1 through its window; its speed */
    float atk, rel, iatk, irel;
    float gl, gr, amp;
    float lo, bp, st, mix;                         /* its own filter: the band its place keeps */
    uint8_t on, loop, dying;
} grain_t;
typedef struct { float ph, due, env, place; } loop_t;
typedef struct { float note, vel, env; uint8_t on, held; } note_t;
typedef struct { float lo, bp; } svf_t;

static struct {
    int root, scale; volatile int wipe; float hush; uint32_t fresh;   /* wipe: 1 fading, 2 silent, 3 wiped */
    int16_t *body, *verb;
    uint32_t n, w;                                 /* the body's length in use, the next sample written */
    int dec, dec_at;                               /* TIME: samples averaged into one */
    float dec_acc, rec, rec_to;                    /* what is being averaged; recording, 0..1 (a 6 ms ramp) */
    float d[TD_NODES], v[TD_NODES], rest[TD_NODES];
    float hand[2], hand_v[2], hand_last[2], carry; /* the hands, their speeds; advection of the clay not yet done */
    int hands_known;
    grain_t g[TD_GRAINS];
    loop_t l[TD_LOOPS];
    note_t note[TD_NOTES];
    int note_at;
    float cell[32]; int cell_of, cell_at, cells;
    float gest[5], gest_to[5];                     /* held by keys or a phone */
    float fl_ph, fl_hz, growl_ph, swell, voice, feed_z;
    float sx, sy, svx, svy, path_at;
    uint8_t path[TD_PATH][2]; int npath;
    float gain_lvl, gain_dry, lp[2], hp[2];
    int limit;
    int seed, seed_at, seed_on; uint32_t seed_rng;
    td_view_t view;
    uint8_t peak[240];
} S;
static float V[P_N];                               /* the parameters of this block */
#define U(p) (V[p] * (1.0f / 127.0f))              /* 0..127 as 0..1 */
#define B(p) (V[p] * (1.0f / 64.0f))               /* -64..63 as -1..1 */

const td_view_t *td_view(void) { return &S.view; }
int td_frozen(void) { return S.rec_to < 0.5f; }
void td_clear(void) { S.seed_on = 0; if (S.wipe != 2) S.wipe = 1; }
static void fx_clear(void);
int td_clear_step(void)
{
    uint32_t i, *q = (uint32_t *)(void *)S.body;
    if (S.wipe != 2) return S.wipe == 1;
    for (i = 0; i < TD_GRAINS; i++) S.g[i].on = 0;  /* the render is silent and lets the body be */
    for (i = 0; i < TD_BODY_N / 2u; i++) q[i] = 0;
    for (i = 0; i < TD_VERB_N; i++) S.verb[i] = 0;
    for (i = 0; i < sizeof S.peak; i++) S.peak[i] = 0;
    fx_clear(); S.feed_z = S.dec_acc = 0; S.dec_at = 0;
    S.wipe = 3; S.fresh = 0;
    return 0;
}
void td_freeze(int on) { if (!on && S.rec_to < 0.5f) S.fresh = 0; S.rec_to = on ? 0.0f : 1.0f; }

static void zero(void *p, uint32_t n) { uint8_t *b = p; while (n--) *b++ = 0; }

void td_body_size(uint32_t n)
{
    int i;
    for (i = 0; i < TD_GRAINS; i++) S.g[i].on = 0;
    S.n = n < 8192u ? 8192u : n > TD_BODY_N ? TD_BODY_N : n;
    if (S.w >= S.n) S.w = 0;
}

static void fx_clear(void);
void td_init(int16_t *body, uint32_t n, int16_t *verb)
{
    int i;
    float s = 0, c = 1, ds = 0.00613588465f, dc = 0.99998117528f;
    zero(&S, sizeof S);
    for (i = 0; i <= 1024; i++) {                  /* a turning pointer, put right at each step */
        float s1 = s * dc + c * ds, c1 = c * dc - s * ds, k = 1.5f - 0.5f * (s1 * s1 + c1 * c1);
        sine[i] = s;
        s = s1 * k; c = c1 * k;
    }
    sine[0] = sine[512] = sine[1024] = 0; sine[256] = 1; sine[768] = -1;
    S.body = body; S.verb = verb; S.dec = 1; S.limit = TD_GRAINS;
    zero(body, TD_BODY_N * 2u);
    zero(verb, TD_VERB_N * 2u);
    td_body_size(n);
    S.rec = S.rec_to = 1;
    for (i = 0; i < TD_LOOPS; i++) S.l[i].ph = 0.23f * (float)i;
    fx_clear();
}

void td_limit(int g) { S.limit = g < 6 ? 6 : g > TD_GRAINS ? TD_GRAINS : g; }
void td_params(const int16_t *p) { int i; for (i = 0; i < P_N; i++) V[i] = (float)p[i]; }

/* ------------------------------------------------------------------ notes --- */
void td_note_on(int note, int vel)
{
    int i, k = -1;
    for (i = 0; i < TD_NOTES; i++) if (S.note[i].held && (int)S.note[i].note == note) k = i;
    if (k < 0) for (i = 0; i < TD_NOTES; i++) if (!S.note[i].on) { k = i; break; }
    if (k < 0) { float q = 9; for (i = 0; i < TD_NOTES; i++) if (S.note[i].env + S.note[i].held < q) { q = S.note[i].env + S.note[i].held; k = i; } }
    S.note[k].note = (float)note;
    S.note[k].vel = (float)vel * (1.0f / 127.0f);
    S.note[k].held = 1;
    S.note[k].on = 1;
    for (i = 0; i < TD_LOOPS; i++) S.l[i].due = 0;  /* a key is heard at once, not at the next grain */
}
void td_note_off(int note) { int i; for (i = 0; i < TD_NOTES; i++) if (S.note[i].held && (int)S.note[i].note == note) S.note[i].held = 0; }
void td_notes_off(void) { int i; for (i = 0; i < TD_NOTES; i++) S.note[i].held = 0; for (i = 0; i < 32; i++) S.cell[i] = 0; S.cells = 0; for (i = 0; i < 5; i++) S.gest_to[i] = 0; }
void td_cell(int c, int of, float pr)
{
    int i;
    if (c < 0 || c >= 32) return;
    if (pr > 0 && S.cell[c] <= 0) for (i = 0; i < TD_LOOPS; i++) S.l[i].due = 0;
    S.cell_of = of < 1 ? 1 : of;
    S.cell[c] = clampf(pr, 0, 1);
    for (i = S.cells = 0; i < 32; i++) S.cells += S.cell[i] > 0;
}
void td_gesture(int w, float a) { if (w >= 0 && w < 5) S.gest_to[w] = clampf(a, 0, 1); }
void td_push(float dx, float dy) { S.svx = clampf(S.svx + dx, -4, 4); S.svy = clampf(S.svy + dy, -4, 4); }
void td_path(const uint8_t *xy, int n) { int i; S.npath = 0; for (i = 0; i < n && i < TD_PATH; i++) { S.path[i][0] = xy[2 * i]; S.path[i][1] = xy[2 * i + 1]; } S.npath = i; }
void td_key(int root, int scale) { S.root = root; S.scale = scale; }
void td_panic(void) { int i; td_notes_off(); for (i = 0; i < TD_GRAINS; i++) S.g[i].on = 0; for (i = 0; i < TD_NOTES; i++) S.note[i].on = 0; zero(S.verb, TD_VERB_N * 2u); fx_clear(); }

/* ------------------------------------------------------------------ fibre --- */
INL float fibre(const float *d, float u)           /* the fibre's field at u, 0 oldest .. 1 newest */
{
    float x = clampf(u, 0, 0.99999f) * (float)(TD_NODES - 1);
    int i = (int)x;
    return d[i] + (x - (float)i) * (d[i + 1] - d[i]);
}
INL float strain(float u) { return (fibre(S.d, u + 0.025f) - fibre(S.d, u - 0.025f)) * 20.0f; }   /* + stretched here, - squeezed */
static void fibre_step(float dt)
{
    const float grip = 0.03f + 0.22f * U(P_GRIP), ig = 1.0f / grip;
    const float stiff = 40.0f + 900.0f * U(P_TENSION) * U(P_TENSION), pull = 2.0f + 90.0f * (1.0f - U(P_GIVE)) * (1.0f - U(P_GIVE));
    const float damp = 9.0f + 10.0f * U(P_TENSION), yield = U(P_GIVE) * U(P_GIVE) * 6.0f;
    int h, i, k;
    for (h = 0; h < 2; h++) {
        float to = U(h ? P_HANDR : P_HANDL), was = S.hand[h];
        if (!S.hands_known) was = S.hand[h] = to;
        S.hand[h] += (to - S.hand[h]) * minf(1.0f, 22.0f * dt);   /* a hand has weight */
        S.hand_v[h] = (S.hand[h] - was) / dt;
        if (absf(S.hand_v[h]) > 1e-4f)
            for (i = 0; i < TD_NODES; i++) {
                float x = ((float)i / (float)(TD_NODES - 1) - was) * ig, w;
                if (x < -1 || x > 1) continue;
                w = smooth(1.0f - absf(x));
                S.d[i] += (S.hand[h] - was) * w;   /* the clay goes with the hand */
                S.v[i] += (S.hand_v[h] - S.v[i]) * w * 0.5f;
            }
    }
    S.hands_known = 1;
    for (k = 0; k < 2; k++) {                      /* two half steps: stable at the stiffest */
        float h2 = dt * 0.5f, last = S.d[0];
        for (i = 0; i < TD_NODES; i++) {
            float l = i ? last : S.d[0], r = i < TD_NODES - 1 ? S.d[i + 1] : S.d[i], now = S.d[i];
            float a = stiff * (l + r - 2.0f * now) - pull * (now - S.rest[i]) - damp * S.v[i];
            last = now;
            S.v[i] = clampf(S.v[i] + a * h2, -6, 6);
            S.d[i] = clampf(now + S.v[i] * h2, -0.6f, 0.6f);
            S.rest[i] += (S.d[i] - S.rest[i]) * yield * h2;
            S.rest[i] -= S.rest[i] * (1.0f - U(P_GIVE)) * h2;
        }
    }
    S.carry += S.rec * dt * TD_RATE / ((float)S.n * (float)S.dec) * (float)(TD_NODES - 1);   /* flowing: its dents travel */
    if (S.carry > 0) {
        float c = minf(S.carry, 1);
        for (i = 0; i < TD_NODES - 1; i++) { S.d[i] += c * (S.d[i + 1] - S.d[i]); S.rest[i] += c * (S.rest[i + 1] - S.rest[i]); }
        S.d[TD_NODES - 1] *= 1 - c; S.rest[TD_NODES - 1] *= 1 - c;
        S.carry -= c;
    }
}

/* ------------------------------------------------------------------ loops --- */
static const int8_t TWINE[5][4][4] = {             /* who hears whom: [pattern][listener][speaker] */
    {{0, 0, 0, 1}, {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}},          /* RING */
    {{0, 1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 1}, {0, 0, 1, 0}},          /* PAIRS */
    {{0, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}},          /* ROOT: all follow the first */
    {{0, 1, 1, 1}, {1, 0, 1, 1}, {1, 1, 0, 1}, {1, 1, 1, 0}},          /* KNOT: everyone */
    {{0, 1, 0, -1}, {-1, 0, 1, 0}, {0, -1, 0, 1}, {1, 0, -1, 0}},      /* PREY: each hunts one and flees another */
};
int td_twine(int p, int i, int j) { return TWINE[p < 0 ? 0 : p > 4 ? 4 : p][i & 3][j & 3]; }
static float gest(int k, int p) { return clampf(U(p) + S.gest[k], 0, 1); }

static void grain_start(int li, float u, float semis, float amp, float size_s, int dir)
{
    int i, k = -1;
    float n = (float)S.n, rate, sz, a, age, far, place, wl, wr;
    grain_t *g;
    for (i = 0; i < S.limit; i++) if (!S.g[i].on) { k = i; break; }
    if (k < 0) return;                             /* all sounding: this one is not born (never steal: no clicks) */
    g = &S.g[k];
    rate = ex2(semis * (1.0f / 12.0f));
    if (rate > 4) rate = 4;
    rate /= (float)S.dec;
    sz = clampf(size_s * TD_RATE, 200.0f, 60000.0f);
    far = sz * rate * 1.35f + 700.0f;              /* what it may travel, hands pulling: kept off the record head */
    if (far > n * 0.45f) { sz *= n * 0.45f / far; far = n * 0.45f; }
    u += fibre(S.d, u);
    age = (1.0f - u) * n;                          /* samples behind the head */
    a = dir > 0 ? far : 300.0f;
    age = clampf(age, a, n - (dir > 0 ? 300.0f : far) - TD_BLOCK * 2);
    i = (int)S.w - (int)age;
    if (i < 0) i += (int)S.n;
    g->idx = (uint32_t)i; g->frac = 0;
    g->rate = dir > 0 ? rate : -rate;
    g->age = 0; g->step = 1.0f / sz;
    a = U(P_SHAPE);
    g->atk = clampf(a * 0.98f, 0.01f, 0.98f); g->rel = clampf(1.0f - g->atk, 0.02f, 0.98f);
    if (a > 0.3f && a < 0.7f) g->atk = g->rel = 0.5f - 0.3f * (1.0f - absf(a - 0.5f) * 5.0f);   /* the middle: a wide, flat top */
    g->atk = maxf(g->atk, 64.0f / sz);             /* 1.5 ms at least: no grain clicks */
    g->rel = maxf(g->rel, 64.0f / sz);
    g->iatk = 1.0f / g->atk; g->irel = 1.0f / g->rel;
    place = clampf(B(P_L0 + 6 * li + PL_PAN) + rnd2() * U(P_SPREAD), -1, 1) * 0.125f + 0.125f;
    wl = sn(place + 0.25f); wr = sn(place);
    g->amp = amp;
    g->gl = wl * amp; g->gr = wr * amp;
    g->lo = g->bp = 0; g->st = -1; g->mix = 0;
    g->loop = (uint8_t)li; g->dying = 0; g->on = 1;
}

static void loops_step(int n)
{
    const float dt = (float)n / TD_RATE, dens = U(P_DENS), swell = S.swell;
    const float size = 0.012f * ex2(U(P_SIZE) * 6.2f) * (1.0f + 1.5f * swell);      /* 12 .. 880 ms */
    const float over = 0.6f + 5.0f * dens * dens + 2.0f * swell;                         /* grains at once, a loop */
    const float rattle = gest(3, P_RATTLE), twp = B(P_TWPHASE), twg = B(P_TWGAIN), twx = B(P_TWPOS), path = U(P_PATHAMT);
    const int8_t (*hear)[4] = TWINE[(int)clampf(V[P_TWPAT], 0, 4)];
    float corner[4], norm, dph[4];
    int i, j, k, live = 0;
    corner[0] = (1 - S.sx) * (1 - S.sy); corner[1] = S.sx * (1 - S.sy); corner[2] = (1 - S.sx) * S.sy; corner[3] = S.sx * S.sy;
    for (i = 0; i < 4; i++) {
        float secs = maxf(0.03f, U(P_L0 + 6 * i + PL_LEN) * U(P_L0 + 6 * i + PL_LEN) * (float)S.n * (float)S.dec / TD_RATE), c = 0;
        for (j = 0; j < 4; j++) if (hear[i][j]) c += (float)hear[i][j] * sn(S.l[j].ph - S.l[i].ph);
        dph[i] = B(P_L0 + 6 * i + PL_SPEED) * 2.0f * dt / (secs * clampf(1.0f + 1.4f * (1.0f - U(P_TAPE)) * strain(S.l[i].place), 0.35f, 3.0f)) + twp * 0.9f * c * dt;    /* coupled, they pull together or apart */
    }
    norm = 1.0f / rootf(1.0f + over * 1.1f);
    for (i = 0; i < 4; i++) {
        loop_t *l = &S.l[i];
        const int p = P_L0 + 6 * i;
        float g = U(p + PL_LEVEL), x = 0, haste, len = U(p + PL_LEN) * U(p + PL_LEN), sizei = size, period;
        l->ph = fracf(l->ph + dph[i] + 4.0f);
        for (j = 0; j < 4; j++) if (hear[i][j]) x += (float)hear[i][j] * minf(1.0f, S.l[j].env * 5.0f);
        x = clampf(x, -1, 1);
        g *= g;
        g *= 1.0f + path * (4.0f * corner[i] * corner[i] + 0.0f - 1.0f) * 0.999f;
        if (g < 0) g = 0;
        S.view.loop_gain[i] = g;
        l->place = clampf(U(p + PL_START) + l->ph * len * (1.0f - U(p + PL_START)) + twx * x * 0.25f, 0, 1);
        S.view.loop_ph[i] = l->ph;
        S.view.loop_u[i] = clampf(l->place + fibre(S.d, l->place), 0, 1);
        if (rattle > 0) sizei = sizei + (0.014f - sizei) * minf(1.0f, rattle * 1.4f);
        haste = minf(2.0f, absf(fibre(S.v, l->place))) * (1.0f - U(P_TAPE));
        if (sizei > 0.04f) sizei = maxf(0.04f, sizei / (1.0f + 2.0f * haste));
        period = sizei / over;
        if (haste > 0.15f) l->due = minf(l->due, period);
        if (rattle > 0) period *= 1.0f + rattle * rnd() * 2.5f;
        l->due -= dt;
        for (k = 0; l->due <= 0 && k < 3; k++) {
            float u = l->place, semi = V[P_PITCH] + V[p + PL_PITCH] + rnd2() * U(P_DETUNE) * U(P_DETUNE) * 12.0f, a = g * norm * 0.9f, t;
            int dir = rnd() < U(P_REV) ? -1 : 1;
            l->due += period * (1.0f + 0.5f * rnd2() * (0.3f + U(P_SCAT)));
            if (V[p + PL_SPEED] < 0) dir = -dir;
            /* the grain hears the others as it is born: gain is decided here, grain by grain */
            t = 1.0f + twg * (twg > 0 ? 1.4f * x - 0.7f + 0.6f * rnd2() * absf(x) : 1.3f * x + 0.5f * rnd() * absf(x));
            a *= clampf(t, 0, 1.8f);
            if (S.cells) {                         /* fingers on the body: read there instead */
                for (j = 0; j < 32; j++) { S.cell_at = (S.cell_at + 1) & 31; if (S.cell[S.cell_at] > 0) break; }
                u = ((float)S.cell_at + 0.5f) / (float)S.cell_of + (l->ph - 0.5f) * 0.8f / (float)S.cell_of;
                a *= 0.35f + S.cell[S.cell_at];
            }
            for (j = 0; j < TD_NOTES; j++) {
                S.note_at = (S.note_at + 1) % TD_NOTES;
                if (S.note[S.note_at].on) { semi += S.note[S.note_at].note - 60.0f; a *= (0.25f + 0.75f * S.note[S.note_at].vel) * (V[P_GATE] > 0 ? S.note[S.note_at].env : 1.0f); break; }
            }
            if (j == TD_NOTES && V[P_GATE] > 0 && !S.cells) a = 0;
            u += rnd2() * U(P_SCAT) * U(P_SCAT) * 0.35f;
            if (a > 0.0005f) grain_start(i, clampf(u, 0, 1), semi, a, sizei, dir);
        }
        if (l->due < 0) l->due = 0;
    }
    for (i = 0; i < TD_GRAINS; i++) live += S.g[i].on;
    S.view.active = (uint8_t)live;
}

/* one grain into the block: 4-point Hermite, a smoothed window, then its band: low below, band above, as `low` says */
TD_HOT static void grain_run(grain_t *g, float *out, int n, float bend, float step, float st1, float mix1, float low, float *env)
{
    const int16_t *b = S.body;
    const uint32_t N = S.n;
    uint32_t i = g->idx, f = g->frac;
    const int32_t st = (int32_t)(clampf(g->rate * bend, -4.0f, 4.0f) * 65536.0f);
    float age = g->age, sum = 0, gl = g->gl * (1.0f / 32768.0f), gr = g->gr * (1.0f / 32768.0f);
    const float in = 1.0f / (float)n, q = 1.05f - 0.85f * mix1, gb = (0.45f + 1.6f * q) * (1 - low), gw = 1.25f * low;
    float lo = g->lo, bp = g->bp, fs, dst, mix, dm;
    int k;
    if (g->st < 0) { g->st = st1; g->mix = mix1; }
    fs = g->st; dst = (st1 - fs) * in; mix = g->mix; dm = (mix1 - mix) * in;
    for (k = 0; k < n; k++) {
        uint32_t i0 = i ? i - 1 : N - 1, i2 = i + 1 < N ? i + 1 : 0, i3 = i2 + 1 < N ? i2 + 1 : 0;
        float x = (float)f * (1.0f / 65536.0f), y0 = b[i0], y1 = b[i], y2 = b[i2], y3 = b[i3];
        float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        float s = ((c3 * x + c2) * x + c1) * x + y1, w = 1, e;
        int32_t a;
        if (age < g->atk) { e = age * g->iatk; w = e * e * (3.0f - 2.0f * e); }
        e = (1.0f - age) * g->irel;
        if (e < 1) { if (e < 0) e = 0; w *= e * e * (3.0f - 2.0f * e); }
        fs += dst; mix += dm;
        lo += fs * bp; bp += fs * (s - lo - q * bp);
        s += mix * (gb * bp + gw * lo - s);
        s *= w;
        sum += s < 0 ? -s : s;
        out[2 * k] += s * gl; out[2 * k + 1] += s * gr;
        a = (int32_t)f + st;
        f = (uint32_t)a & 0xFFFFu;
        i += (uint32_t)(a >> 16);
        if (i >= N) i = i > 0x80000000u ? i + N : i - N;
        age += step;
        if (age >= 1) { g->on = 0; break; }
    }
    g->idx = i; g->frac = f; g->age = age; g->lo = lo; g->bp = bp; g->st = st1; g->mix = mix1;
    *env += sum * g->amp * (1.0f / 32768.0f) / (float)n;
}

static void grains_run(float *out, int n)
{
    float env[4] = {0, 0, 0, 0}, growl = gest(4, P_GROWL), bite = gest(2, P_BITE);
    const float fm = 1.0f + growl * 0.05f * sn(S.growl_ph * 0.5f), tape = U(P_TAPE), hue = U(P_HUE) * (1.0f - tape);
    const float h0 = minf(S.hand[0], S.hand[1]), gap = absf(S.hand[1] - S.hand[0]), igap = 1.0f / maxf(gap, 0.08f), low = smooth(clampf((0.40f - gap) * 3.4f, 0, 1));   /* hands close: everything packed low */
    int i;
    for (i = 0; i < TD_GRAINS; i++) {
        grain_t *g = &S.g[i];
        S.view.grain[i].on = g->on;
        if (!g->on) continue;
        {
            float age = (float)(S.w >= g->idx ? S.w - g->idx : S.w + S.n - g->idx), u = 1.0f - age / (float)S.n;
            /* a hand passing under a grain hurries it to its end, so the next, from the new place, is heard: never its pitch. Unless TAPE is up: then the body
             * is a tape under the hands, and the speed of a pull is heard as speed and pitch. At full it is only that, as the first version was: no band, no hurry */
            float vel = fibre(S.v, u), bend = 1.0f + tape * clampf(vel * 1.1f, -0.9f, 1.6f) + bite * 0.12f * (1.0f - g->age), v = absf(vel), e = strain(u), step, st, m;
            float rel = clampf((u - h0) * igap, -0.25f, 1.25f), most = minf(g->atk, g->rel) * (1.0f / 64.0f);
            step = g->step * (1.0f + 4.0f * minf(v, 1.5f) * (1.0f - tape)); if (step > most) step = maxf(most, g->step);
            m = hue * clampf((1 - low) * (0.12f + 1.5f * maxf(0, gap - 0.42f)) + low * 0.95f + 0.8f * absf(e) + 0.15f * minf(v, 2.0f), 0, 0.97f);
            st = low > 0.5f ? 2600.0f * ex2(-3.2f * (low - 0.5f) + 1.2f * rel + 1.5f * e) : 170.0f * ex2(5.3f * rel + 1.6f * e);
            st = 2.0f * sn(0.5f * clampf(st, 70.0f, 7600.0f) / TD_RATE);
            S.view.grain[i].u = u; S.view.grain[i].amp = g->amp * (1.0f - absf(2.0f * g->age - 1.0f));
            S.view.grain[i].pan = g->gr - g->gl; S.view.grain[i].loop = g->loop;
            if (age < 260.0f * 4.0f / (float)S.dec && g->rate * bend > 1.0f / (float)S.dec && S.rec > 0) bend = 1.0f / (g->rate * (float)S.dec);   /* never past the head */
            grain_run(g, out, n, bend * fm, step, st, m, low, &env[g->loop]);
        }
    }
    for (i = 0; i < 4; i++) {
        S.l[i].env += (env[i] - S.l[i].env) * (env[i] > S.l[i].env ? 0.35f : 0.06f);
        S.view.loop_env[i] = S.l[i].env;
    }
}

/* ------------------------------------------------------------------- body --- */
static void body_write(const float *in, const float *wet, int n)
{
    const float keep = U(P_DECAY) * 0.98f, flow = U(P_FLOW), feed = U(P_FEED) * 0.9f, gain = ex2(V[P_INGAIN] * (1.0f / 6.0f));
    const int dec = 1 << (int)clampf(V[P_TIME], 0, 2);
    float pk = 0;
    int i;
    if (dec != S.dec) {                            /* the grain of the clay changes: what is in it plays at another speed */
        S.dec = dec; S.dec_at = 0; S.dec_acc = 0;
        for (i = 0; i < TD_GRAINS; i++) S.g[i].on = 0;
    }
    for (i = 0; i < n; i++) {
        float x = 0.5f * (in[2 * i] + in[2 * i + 1]) * gain;
        pk = maxf(pk, absf(x));
        S.feed_z += 0.35f * (0.5f * (wet[2 * i] + wet[2 * i + 1]) - S.feed_z);
        x = x * flow + S.feed_z * feed;
        S.rec += clampf(S.rec_to - S.rec, -1.0f / 264.0f, 1.0f / 264.0f);
        S.dec_acc += x;
        if (++S.dec_at < S.dec) continue;
        x = S.dec_acc / (float)S.dec;
        S.dec_acc = 0; S.dec_at = 0;
        if (S.rec > 0) {
            float old = (float)S.body[S.w] * (1.0f / 32768.0f), y = old + S.rec * (sat(x + old * keep) - old);
            S.body[S.w] = (int16_t)(clampf(y, -0.9999f, 0.9999f) * 32767.0f);
            if (++S.w >= S.n) S.w = 0;
            if (S.fresh < S.n) S.fresh++;
        }
    }
    S.view.in_peak = maxf(pk, S.view.in_peak * 0.94f);
}

void td_peaks(uint8_t *out, int cols)
{
    static int at;
    int k, i;
    if (cols > 240) cols = 240;
    for (k = 0; k < 48; k++) {                     /* a fifth of the columns a call */
        uint32_t c = (uint32_t)(at++ % cols), base = S.w + (uint32_t)(((uint64_t)c * S.n) / (uint32_t)cols), st = S.n / (uint32_t)cols / 24u;
        int m = 0;
        for (i = 0; i < 24; i++) { uint32_t q = base + (uint32_t)i * st; int s; while (q >= S.n) q -= S.n; s = S.body[q]; if (s < 0) s = -s; if (s > m) m = s; }
        m = (int)(rootf((float)m * (1.0f / 32768.0f)) * 255.0f);
        S.peak[c] = (uint8_t)(S.peak[c] + (m - S.peak[c]) / 2);
    }
    for (k = 0; k < cols; k++) out[k] = S.peak[k];
}

/* --------------------------------------------------- after the grains, at half the rate --- */
#define HALF (TD_BLOCK / 2)
#define HR (TD_RATE * 0.5f)
INL float svf(svf_t *f, float st, float q, float x) { f->lo += st * f->bp; f->bp += st * (x - f->lo - q * f->bp); return f->bp; }
static float svf_hz(float hz) { return minf(2.0f * sn(0.5f * minf(hz, 6400.0f) / HR), 1.35f); }

#define FN 1024
static struct { int16_t hist[FN]; float re[FN], im[FN], hz[TD_PARTIALS], amp[TD_PARTIALS], thz[TD_PARTIALS], tamp[TD_PARTIALS], ph[TD_PARTIALS], inc[TD_PARTIALS], nt[TD_PARTIALS], tg[TD_PARTIALS], lg[TD_PARTIALS], chroma[12], chord[TD_NOTES], f0, pw, mk, air; int at, stage, nch, root, key; uint8_t age[TD_PARTIALS]; } F;
INL float lg2(float x)                            /* octaves, to a hundredth of a cent */
{
    union { float f; uint32_t u; } v; float e, t;
    v.f = x; e = (float)((int)(v.u >> 23) - 127); v.u = (v.u & 0x7FFFFFu) | 0x3F800000u;
    t = (v.f - 1.41421356f) / (v.f + 1.41421356f);
    return e + 0.5f + t * (2.88539f + t * t * (0.961797f + 0.577f * t * t));
}
/* the chord as it was last played: fingers lifted one by one do not take it apart */
static void chord_now(void)
{
    int i, j, n = 0, fresh = 0;
    for (i = 0; i < TD_NOTES; i++) if (S.note[i].held) { n++; for (j = 0; j < F.nch; j++) if (F.chord[j] == S.note[i].note) break; fresh |= j == F.nch; }
    if (!n || !fresh) return;
    for (i = F.nch = 0; i < TD_NOTES; i++) if (S.note[i].held) F.chord[F.nch++] = S.note[i].note;
    for (i = 1, j = 0; i < F.nch; i++) if (F.chord[i] < F.chord[j]) j = i;
    F.root = (int)F.chord[j] % 12; F.key = -1;
}
/* the nearest note to o, in octaves above 1 Hz: an overtone of the chord, or a note of the instrument's key */
static float note_near(float o, int keys)
{
    static const uint16_t SET[10] = {0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x295, 0x4A9, 0x5AB, 0x555, 0x081, 0x001};
    const float c0 = 3.0313597f;                   /* C-1, 8.1758 Hz */
    float best = o, d = 9, e, q;
    int i;
    if (keys && F.nch) {
        for (i = 0; i < F.nch; i++) {
            float b = c0 + (F.chord[i] + V[P_PITCH]) * (1.0f / 12.0f), r = o - b;
            if (r < 0) q = b + (float)(int)(r - 0.5f);                       /* under the note: its octaves */
            else { int h = (int)(ex2(r) + 0.5f), s = h <= 8 ? 1 : h <= 16 ? 2 : h <= 32 ? 4 : 8; h = (h + s / 2) / s * s; q = b + lg2((float)h); }
            e = absf(q - o); if (e < d) { d = e; best = q; }
        }
    } else {
        const float s = (o - c0) * 12.0f;
        const int m = (int)(s + 0.5f), root = S.root ? S.root - 1 : F.root + (F.nch ? (int)V[P_PITCH] : 0);
        int k;
        for (k = m - 6; k <= m + 6; k++) if (SET[S.scale] >> ((k - root + 240) % 12) & 1) { e = absf((float)k - s); if (e < d) { d = e; best = c0 + (float)k * (1.0f / 12.0f); } }
    }
    return best;
}
/* WATER struck: every band's sudden swells (its transients) tap a stretched skin somewhere; sixteen of its modes ring, each in
 * proportion to where and with what it was tapped. DAMP is a hand laid on it: the high modes go first. SCALE draws the modes,
 * which lie between notes on a real skin, to the instrument's key */
#define MODES 16
static struct { float c[MODES], s[MODES], hz[MODES], env[8], tap, tens, in, out, level; uint8_t rest[8]; int nhit; } M;
static void membrane(const float *x, float *L, float *R, const float *band, int h, float base)
{
    static const float RATIO[MODES] = {1, 1.593f, 2.136f, 2.295f, 2.653f, 2.917f, 3.156f, 3.500f, 3.598f, 3.648f, 4.059f, 4.132f, 4.230f, 4.601f, 4.832f, 4.903f};
    const float stick = U(P_WSCALE), damp = U(P_WDAMP), wide = 0.45f * U(P_WSPREAD), ih = 1.0f / (float)h;
    const float t60 = 0.09f * ex2(6.8f * U(P_WDECAY)) * (1 - 0.5f * damp), lose = -9.97f / (t60 * HR), high = 5.0f * damp * damp + 0.05f;
    float pw = 0, tap0 = M.tap, k;
    int i, b, m;
    for (b = 0; b < 8; b++) {
        const float e = band[b], over = e - 1.38f * M.env[b];
        M.env[b] += (e - M.env[b]) * (e > M.env[b] ? 0.35f : 0.05f);
        if (M.rest[b]) { M.rest[b]--; continue; }
        if (over > 0.0015f) {
            const float u = 0.08f + 0.84f * rnd(), a = rootf(over) * 0.30f, at = (float)b * 2.0f;
            M.rest[b] = (uint8_t)(12 - b); M.tap = minf(1, M.tap + 2.5f * a); M.tens = minf(1, M.tens + a);
            for (m = 0; m < MODES; m++) M.c[m] += a * sn(0.5f * u * (float)(m + 1)) * ex2(-0.33f * absf((float)m - at));
            S.view.hit[M.nhit].u = u; S.view.hit[M.nhit].a = minf(1, 3.0f * a); S.view.hit[M.nhit].r = 0; M.nhit = (M.nhit + 1) % 6;
        }
    }
    M.tap *= 0.5f; M.tens *= 0.96f;
    for (i = 0; i < h; i++) { float q = 0.5f * x[i] * (tap0 + (M.tap - tap0) * (float)(i + 1) * ih); L[i] += q; R[i] += q; }      /* the tap itself */
    for (m = 0; m < MODES; m++) {
        float f = base * RATIO[m] * (1.0f + B(P_WBEND) * 0.5f * (RATIO[m] - 1) * 0.3f), c = M.c[m], s = M.s[m], rc, rs, r, pl, pr;
        if (stick > 0) { const float o = lg2(f); f = ex2(o + stick * (note_near(o, 0) - o)); }
        M.hz[m] = M.hz[m] > 0 ? M.hz[m] + 0.25f * (f - M.hz[m]) : f;
        if (absf(c) + absf(s) < 1e-5f) { M.c[m] = M.s[m] = 0; continue; }
        f = minf(0.45f, M.hz[m] * (1.0f + 0.12f * U(P_WRIP) * M.tens) / HR);                       /* struck hard, the skin is tighter: the note falls as it settles */
        r = ex2(maxf(lose * (1.0f + high * (RATIO[m] - 1)), -0.02f));
        rc = r * sn(f + 0.25f); rs = r * sn(f);
        pl = (m & 1) ? 1 - wide : 1 + wide; pr = 2 - pl;
        for (i = 0; i < h; i++) { const float n = c * rc - s * rs; s = s * rc + c * rs; c = n; L[i] += s * pl; R[i] += s * pr; }
        M.c[m] = c; M.s[m] = s; pw = maxf(absf(c), absf(s));
        if (pw > S.view.water[m >> 1]) S.view.water[m >> 1] = minf(1, 0.5f * S.view.water[m >> 1] + 1.6f * pw);
    }
    for (i = 0, pw = k = 0; i < h; i++) { pw += L[i] * L[i] + R[i] * R[i]; k += x[i] * x[i]; }
    if (k * ih > 1e-6f) { M.in += (k - M.in) * 0.004f; M.out += (0.5f * pw - M.out) * 0.004f; }
    k = clampf(rootf((M.in + 1e-5f) / (M.out + 1e-5f)), 0.25f, 7.0f);
    M.level += (k - M.level) * 0.004f;
}

#define WDL 256
static struct { float wan[8], wto[8], chirp[8], dph; int16_t dl[2][WDL]; int at; svf_t a[8], p[8], body[2]; float st[8], mv[8], fast[8], slow[8], place[8], goes[8], g[8][2], last[2], skin, wet, level, c, s, re[4][4], im[4][4], rz; uint8_t sw[8]; } W;
static const float AP_R[4] = {0.47940087f, 0.87621849f, 0.97659759f, 0.99749917f}, AP_I[4] = {0.16175850f, 0.73302892f, 0.94534971f, 0.99059915f};
INL float ap(float *z, float k, float x) { float y = k * (x + z[3]) - z[1]; z[1] = z[0]; z[0] = x; z[3] = z[2]; z[2] = y; return y; }

static void water(float *io, int h)                /* the sound plays through narrow bands that its own swells open. Each band drifts; as it opens it is struck and
 * slides up like a bubble let go; then all of it runs through a short, moving, returning delay: the light on the surface */
{
    const float mix = U(P_WMIX), base = 110.0f * ex2(U(P_WDEPTH) * 3.0f), fall = 0.05f * ex2((0.55f - U(P_WSIZE)) * 5.0f);
    const float sh = V[P_WSHIFT], hz = (ex2(absf(sh) * (9.97f / 63.0f)) - 1.0f) * (sh < 0 ? -1.0f : 1.0f);
    const float ping = U(P_WPING), flow = (1 - ping) * (1 - ping), rip = U(P_WRIP), dc = sn(hz / HR + 0.25f), ds = sn(hz / HR);
    float skin[HALF], low[HALF], mv[HALF], L[HALF], R[HALF], band[8], ss = 0, ws = 0, k;
    int i, b, j;
    if (mix <= 0) { for (b = 0; b < 8; b++) S.view.water[b] *= 0.9f; for (b = 0; b < 6; b++) S.view.hit[b].a = 0; return; }
    for (b = 0; b < 6; b++) { S.view.hit[b].a *= 0.975f; S.view.hit[b].r += 0.011f; }
    k = 1.5f - 0.5f * (W.c * W.c + W.s * W.s); W.c *= k; W.s *= k;
    if (sh == 0) { W.s -= W.s * 0.02f; W.c += (1 - W.c) * 0.02f; }
    for (i = 0; i < h; i++) {
        float x = 0.5f * (io[2 * i] + io[2 * i + 1]), re, im, c;
        svf(&W.body[0], svf_hz(base * 0.8f), 1.41f, x); svf(&W.body[1], svf_hz(base * 0.8f), 1.41f, W.body[0].lo);
        low[i] = W.body[1].lo; skin[i] = x - low[i]; ss += skin[i] * skin[i];
        re = im = skin[i];
        for (j = 0; j < 4; j++) { re = ap(W.re[j], AP_R[j], re); im = ap(W.im[j], AP_I[j], im); }
        c = W.c * dc - W.s * ds; W.s = W.s * dc + W.c * ds; W.c = c;
        mv[i] = W.rz * W.c + im * W.s; W.rz = re;
        L[i] = R[i] = 0;
    }
    for (b = 0; b < 8; b++) {
        float sum = 0, r, sw, g, gl, gr, dl, dr, to = svf_hz(base * ex2((float)b * 0.62f));
        W.st[b] += (to - W.st[b]) * 0.3f;
        for (i = 0; i < h; i++) sum += absf(svf(&W.a[b], W.st[b], 0.33f, skin[i]));
        sum /= (float)h; band[b] = sum;
        W.fast[b] += (sum - W.fast[b]) * (sum > W.fast[b] ? 0.55f : minf(0.9f, fall));
        W.slow[b] += (sum - W.slow[b]) * (sum > W.slow[b] ? 0.03f : 0.004f);
        r = W.fast[b] / (W.slow[b] + 1e-6f); sw = minf(r * r, 4.0f);
        if (sw > 2.5f && !W.sw[b]) { W.goes[b] = rnd2(); W.chirp[b] = 1; W.p[b].bp += rip * minf(0.5f, 5.0f * W.fast[b]); }
        if (rnd() < 0.012f) W.wto[b] = rnd2();
        W.wan[b] += (W.wto[b] - W.wan[b]) * 0.02f; W.chirp[b] *= 0.945f - 0.03f * (float)b * 0.125f;
        W.sw[b] = sw > (W.sw[b] ? 1.5f : 2.5f);
        W.place[b] += (W.goes[b] - W.place[b]) * 0.12f;
        g = 0.07f * W.level * sw * flow; r = W.place[b] * U(P_WSPREAD);
        gl = W.g[b][0]; gr = W.g[b][1];
        dl = (g * (1 - r) - gl) / (float)h; dr = (g * (1 + r) - gr) / (float)h;
        W.mv[b] += (minf(W.st[b] * 1.06f * (1.0f + B(P_WBEND) * 0.9f) * ex2(rip * (0.30f * W.wan[b] - 1.1f * W.chirp[b])), 1.35f) - W.mv[b]) * 0.4f;
        for (i = 0; i < h; i++) { float v = svf(&W.p[b], W.mv[b], 0.055f, mv[i]); gl += dl; gr += dr; L[i] += v * gl; R[i] += v * gr; }
        W.g[b][0] = gl; W.g[b][1] = gr;
        S.view.water[b] = maxf(minf(1, W.fast[b] * 8.0f) * sw * 0.25f * flow, ping > 0 ? 0.93f * S.view.water[b] : 0);
    }
    if (ping > 0) {
        float ml[HALF], mr[HALF];
        for (i = 0; i < h; i++) ml[i] = mr[i] = 0;
        membrane(skin, ml, mr, band, h, 0.5f * base);
        for (i = 0; i < h; i++) { const float q = rootf(ping) * M.level; L[i] += q * ml[i]; R[i] += q * mr[i]; low[i] *= flow; }
    }
    W.dph = fracf(W.dph + (float)h * (0.23f + 0.9f * rip) / HR);
    {
        const float a = 0.55f * rip, d0 = 118.0f + 96.0f * rip * sn(W.dph), d1 = 118.0f + 96.0f * rip * sn(W.dph + 0.31f);
        const float q0 = W.last[0] > 0 ? W.last[0] : d0, q1 = W.last[1] > 0 ? W.last[1] : d1, s0 = (d0 - q0) / (float)h, s1 = (d1 - q1) / (float)h;
        float e0 = q0, e1 = q1;
        for (i = 0; i < h; i++) {
            float y0, y1, f; int q;
            e0 += s0; e1 += s1;
            q = (int)e0; f = e0 - (float)q; y0 = (float)W.dl[0][(W.at - q) & (WDL - 1)]; y0 += f * ((float)W.dl[0][(W.at - q - 1) & (WDL - 1)] - y0);
            q = (int)e1; f = e1 - (float)q; y1 = (float)W.dl[1][(W.at - q) & (WDL - 1)]; y1 += f * ((float)W.dl[1][(W.at - q - 1) & (WDL - 1)] - y1);
            y0 *= 1.0f / 8192.0f; y1 *= 1.0f / 8192.0f;
            W.dl[0][W.at] = (int16_t)(clampf(L[i] + 0.55f * a * y1, -3.9f, 3.9f) * 8192.0f);
            W.dl[1][W.at] = (int16_t)(clampf(R[i] + 0.55f * a * y0, -3.9f, 3.9f) * 8192.0f);
            W.at = (W.at + 1) & (WDL - 1);
            L[i] += a * y0; R[i] += a * y1;
            ws += L[i] * L[i] + R[i] * R[i];
        }
        W.last[0] = d0; W.last[1] = d1;
    }
    W.skin += (ss - W.skin) * 0.01f; W.wet += (0.5f * ws - W.wet) * 0.01f;
    k = rootf((W.skin + 1e-7f) / (W.wet + 1e-7f));
    W.level = clampf(W.level * (1 + 0.01f * (minf(k, 2) - 1)), 0.2f, 5.0f);
    for (i = 0; i < h; i++) {
        io[2 * i] += mix * (1.3f * sat(L[i]) + low[i] - io[2 * i]);
        io[2 * i + 1] += mix * (1.3f * sat(R[i]) + low[i] - io[2 * i + 1]);
    }
}

static struct { svf_t a[12], p[12]; float lev[12], g[12], ph[TD_NOTES], w[TD_NOTES], pw, mk, air; } K;
static void vockeys(float *io, int h)              /* twelve bands of the sound, given to saws on your keys */
{
    const float mix = U(P_VMIX), dec = 0.45f * ex2(-7.0f * U(P_VDECAY)), own = clampf(-B(P_VCARR), 0, 1), below = clampf(B(P_VCARR), 0, 1);
    float car[HALF], src[HALF], air[HALF], L[HALF], R[HALF], inc[TD_NOTES], pw = 0, mk = 0, loud, nv = 0;
    int i, b, j, any = 0;
    if (mix <= 0) { for (b = 0; b < 12; b++) S.view.voc[b] *= 0.9f; return; }
    for (j = 0; j < TD_NOTES; j++) any |= S.note[j].held;
    for (j = 0; j < TD_NOTES; j++) {
        float to = any ? (float)S.note[j].held : (j < 3), nt = S.note[j].held || any ? S.note[j].note : 48.0f + V[P_PITCH] + (float)(j * 7 + (j == 2));
        K.w[j] += (to - K.w[j]) * 0.2f; nv += K.w[j];
        inc[j] = minf(0.4f, 440.0f * ex2((nt - 69.0f) / 12.0f) / HR);
    }
    for (i = 0; i < h; i++) {
        float s = 0, x = 0.5f * (io[2 * i] + io[2 * i + 1]);
        for (j = 0; j < TD_NOTES; j++) {
            float p = K.ph[j] + inc[j], y, d = inc[j];
            if (p >= 2) p -= 2;
            K.ph[j] = p;
            if (K.w[j] < 0.01f) continue;
            y = p >= 1 ? p - 1 : p;
            s += K.w[j] * (2 * y - 1 - (y < d ? 2 * y / d - (y / d) * (y / d) - 1 : y > 1 - d ? ((y - 1) / d + 1) * ((y - 1) / d + 1) : 0) + below * (p - 1));
        }
        K.air += 0.5f * (x - K.air);
        src[i] = x; air[i] = x - K.air; L[i] = R[i] = 0; pw += x * x;
        car[i] = s * (0.35f / (1.0f + 0.5f * nv)) * (1 - own) + own * x + rnd2() * 0.02f;
    }
    for (b = 0; b < 12; b++) {
        float hz = 130.0f * ex2((float)b * 0.46f), sa = svf_hz(hz), sp = svf_hz(hz * ex2(B(P_VFORM) * 1.5f)), sum = 0, g, d, pl = (b & 1) ? 0.8f : 0.45f;
        for (i = 0; i < h; i++) sum += absf(svf(&K.a[b], sa, 0.25f, src[i]));
        sum /= (float)h;
        K.lev[b] += (sum - K.lev[b]) * (sum > K.lev[b] ? 0.5f : dec);
        g = K.g[b]; d = (K.lev[b] * 5.0f - g) / (float)h;
        for (i = 0; i < h; i++) { float v; g += d; v = svf(&K.p[b], sp, 0.16f, car[i]) * g; L[i] += v * pl; R[i] += v * (1.25f - pl); }
        K.g[b] = g; S.view.voc[b] = minf(1, K.lev[b] * 6.0f);
    }
    for (i = 0; i < h; i++) mk += 0.5f * (L[i] * L[i] + R[i] * R[i]);
    K.pw += (pw - K.pw) * 0.02f; K.mk += (mk - K.mk) * 0.02f;
    loud = clampf(rootf((K.pw + 1e-6f) / (K.mk + 1e-6f)), 0.1f, 8.0f);
    for (i = 0; i < h; i++) {
        io[2 * i] += mix * (sat(L[i] * loud + 0.3f * air[i]) - io[2 * i]);
        io[2 * i + 1] += mix * (sat(R[i] * loud + 0.3f * air[i]) - io[2 * i + 1]);
    }
}

/* SPECTRA: the strongest partials found in the sound, sung again by a choir of sines. A sine keeps its partial from one look
 * to the next (the nearest in pitch), so it swells and glides and never hops. WARP moves the overtones apart or together;
 * so do the hands. What is too high or too brief to be a partial stays as breath.
 * TUNE draws every sine to a note: with NOTES at KEYS, to the nearest overtone of the chord you play (or played last), else to
 * a scale on its lowest note. Before any key is played, on the note the sound itself leans on */
static void fft_pass(float *re, float *im, int len)
{
    const int half = len >> 1, st = 1024 / len;
    int i, k;
    for (k = 0; k < half; k++) {
        float wr = sine[(k * st + 256) & 1023], wi = -sine[k * st];
        for (i = k; i < FN; i += len) { int q = i + half; float a = re[q] * wr - im[q] * wi, b = re[q] * wi + im[q] * wr; re[q] = re[i] - a; im[q] = im[i] - b; re[i] += a; im[i] += b; }
    }
}
static void partials(int focus, int glide, float tune, float tr, float warp)
{
    float pf[TD_PARTIALS], pm[TD_PARTIALS], top = 0, *m = F.re;
    uint8_t used[TD_PARTIALS], got[TD_PARTIALS];
    int i, k, n = 0;
    for (i = 0; i < FN / 2; i++) m[i] = F.re[i] * F.re[i] + F.im[i] * F.im[i];
    for (i = 2; i < FN / 2 - 2; i++) if (m[i] > top) top = m[i];
    top = maxf(top * 1e-5f, 2e-4f);
    for (i = 2; i < FN / 2 - 2; i++) if (m[i] > top && m[i] >= m[i - 1] && m[i] > m[i + 1]) {       /* kept strongest first */
        if (n == focus && m[i] <= pm[n - 1]) continue;
        k = n < focus ? n++ : n - 1;
        for (; k > 0 && pm[k - 1] < m[i]; k--) { pm[k] = pm[k - 1]; pf[k] = pf[k - 1]; }
        pm[k] = m[i]; pf[k] = (float)i;
    }
    for (k = 0; k < TD_PARTIALS; k++) used[k] = got[k] = 0;
    k = (((int)V[P_SNOTES] * 64 + (int)V[P_PITCH] + 32) * 12 + F.root) * 130 + S.root * 10 + S.scale;
    if (k != F.key) { F.key = k; for (k = 0; k < TD_PARTIALS; k++) if (F.nt[k] > 0 && absf(note_near(F.nt[k], V[P_SNOTES] < 1) - F.nt[k]) > 0.006f) F.nt[k] = 0; }   /* another chord: notes it lacks fade where they are */
    for (i = 0; i < n; i++) {
        int b = (int)pf[i], best = -1;
        float a = rootf(m[b - 1]), c = rootf(m[b + 1]), y = rootf(pm[i]), d, near;
        pf[i] = ((float)b + clampf(0.5f * (a - c) / (a - 2 * y + c - 1e-9f), -0.5f, 0.5f)) * (HR / FN); pm[i] = y * (4.0f / FN);
        for (k = 0; k < i; k++) if (pm[k] > 2.0f * pm[i] && absf(pf[k] - pf[i]) < maxf(40.0f, 0.07f * pf[k])) pm[i] = 0;   /* in the shadow of a stronger one it is only roughness */
        if (pm[i] <= 0) { got[i] = 1; continue; }
        if (!F.nch) F.chroma[((int)((lg2(pf[i]) - 3.0313597f) * 12.0f + 0.5f) + 1200) % 12] += pm[i];
        if (tune > 0) {                            /* a voice keeps one note and swells there; the sound moves from voice to voice */
            float o = lg2(maxf(25.0f, pf[i] * tr + (pf[i] - F.f0) * tr * warp)), t = note_near(o, V[P_SNOTES] < 1), e;
            for (k = 0, near = absf(t - o) + 0.02f; k < TD_PARTIALS; k++) if (F.nt[k] > 0 && (F.amp[k] > 0.002f || used[k]) && (e = absf(F.nt[k] - o)) < near) { near = e; best = k; }
            if (best < 0 && glide) for (k = 0, d = 0.45f; k < TD_PARTIALS; k++) if (!used[k] && F.nt[k] <= 0 && F.amp[k] > 0.002f && (e = absf(F.lg[k] - t)) < d) { d = e; best = k; }  /* a long SLIDE: a voice the last chord left goes to its nearest new note */
            if (best < 0) for (k = 0, d = 0.004f; k < TD_PARTIALS; k++) if (!used[k] && F.amp[k] < d) { d = F.amp[k]; best = k; }
            got[i] = 1;
            if (best < 0) continue;
            if (used[best]) { F.tamp[best] = rootf(F.tamp[best] * F.tamp[best] + pm[i] * pm[i]); continue; }
            used[best] = 1; F.thz[best] = pf[i];
            if (absf(F.nt[best] - o) > near) { F.nt[best] = t; F.age[best] = 0; } else if (F.age[best] < 9) F.age[best]++;
            F.tamp[best] = pm[i]; F.tg[best] = o + tune * (F.nt[best] - o) + (float)(best % 5 - 2) * 0.0011f * tune;    /* and a cent or two apart: a slow shimmer */
            continue;
        }
        near = maxf(24.0f, pf[i] * 0.045f);
        for (k = 0; k < TD_PARTIALS; k++) if (!used[k] && F.tamp[k] > 0 && (d = absf(F.thz[k] - pf[i])) < near) { near = d; best = k; }
        if (best >= 0) { used[best] = got[i] = 1; F.thz[best] = pf[i]; F.tamp[best] = pm[i]; if (F.age[best] < 9) F.age[best]++; }
    }
    for (k = 0; k < TD_PARTIALS; k++) if (!used[k]) { F.tamp[k] = 0; F.age[k] = 0; }
    for (i = 0; i < n; i++) if (!got[i]) {         /* a new partial: a sine that has gone quiet, or with a long SLIDE any free one, gliding there */
        int best = -1;
        float q = glide ? 9.0f : 0.004f;
        for (k = 0; k < TD_PARTIALS; k++) if (!used[k] && F.amp[k] < q) { q = F.amp[k]; best = k; }
        if (best < 0) continue;
        used[best] = 1; F.thz[best] = pf[i]; F.tamp[best] = pm[i]; F.age[best] = 0;
        if (F.amp[best] < 0.004f && !(glide && F.hz[best] > 0)) F.hz[best] = pf[i];
    }
    for (k = 0, top = 1e9f; k < n; k++) if (pm[k] > 0.2f * pm[0] && pf[k] < top) top = pf[k];
    if (!F.nch) { for (k = i = 0; k < 12; k++) { F.chroma[k] *= 0.995f; if (F.chroma[k] > F.chroma[i]) i = k; } if (F.chroma[i] > 1.4f * F.chroma[F.root]) F.root = i; }
    if (n) F.f0 = F.f0 > 0 ? F.f0 + 0.3f * (top - F.f0) : top;
}
static void spectra(float *io, int h)
{
    const float mix = U(P_SMIX), slide = V[P_SSLIDE] >= 127 ? 0.0f : 0.6f * ex2(-7.0f * U(P_SSLIDE)), tr = ex2(V[P_SSHIFT] / 12.0f);
    const float warp = clampf(B(P_SWARP) + U(P_HUE) * (1.0f - U(P_TAPE)) * 0.9f * (absf(S.hand[1] - S.hand[0]) - 0.5f), -1, 1) * 0.7f, ih = 1.0f / (float)h;
    const int focus = 1 + (int)(U(P_SFOCUS) * (float)(TD_PARTIALS - 1));
    float L[HALF], R[HALF], air[HALF], pw = 0, mk = 0, loud, breath;
    const float loose = 1.0f - U(P_STUNE), tune = 1.0f - loose * loose, rise = clampf(4.0f * slide, 0.05f, 0.35f), port = clampf(6.0f * slide, 0.06f, 1.0f);
    int i, k;
    for (i = 0; i < h; i++) { F.hist[F.at] = (int16_t)(clampf(0.5f * (io[2 * i] + io[2 * i + 1]), -3.9f, 3.9f) * 8192.0f); F.at = (F.at + 1) & (FN - 1); }
    if (mix <= 0) { for (k = 0; k < TD_PARTIALS; k++) { F.amp[k] *= 0.9f; S.view.part_amp[k] = F.amp[k]; } F.stage = 0; return; }
    if (F.stage == 0) {                            /* a look takes seven blocks: none pays for all of it */
        int j = 0, bit;
        for (i = 0; i < FN; i++) {                 /* the window, straight into the order the FFT wants */
            F.re[j] = (float)F.hist[(F.at + i) & (FN - 1)] * (1.0f / 8192.0f) * (0.5f - 0.5f * sine[(i + 256) & 1023]); F.im[j] = 0;
            for (bit = FN >> 1; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
        }
        F.stage = 1;
    } else if (F.stage <= 5) { fft_pass(F.re, F.im, 1 << (2 * F.stage - 1)); fft_pass(F.re, F.im, 2 << (2 * F.stage - 1)); F.stage++; }
    else { partials(focus, V[P_SSLIDE] > 80, tune, tr, warp); F.stage = 0; }
    for (i = 0; i < h; i++) { float x = 0.5f * (io[2 * i] + io[2 * i + 1]); F.air += 0.55f * (x - F.air); air[i] = x - F.air; pw += x * x; L[i] = R[i] = 0; }
    for (k = 0; k < TD_PARTIALS; k++) {
        float r = F.f0 > 1 ? F.hz[k] / F.f0 : 1, even = ((int)(r + 0.5f) & 1) ? 0.0f : 1.0f, odd, a = F.amp[k], to, da, inc, di, ph = F.ph[k], pl = (k & 1) ? 0.85f : 0.4f;
        odd = even > 0 ? 1 - maxf(0, -B(P_SODD)) : 1 - maxf(0, B(P_SODD));
        if (F.hz[k] <= 0) F.hz[k] = F.thz[k];
        F.hz[k] += (F.thz[k] - F.hz[k]) * slide;
        to = F.hz[k] * tr + (F.hz[k] - F.f0) * tr * warp;                    /* the first stays; the rest spread or close up */
        if (tune > 0 && to > 25) {
            const float o = F.tg[k] > 0 ? F.tg[k] : lg2(to);
            F.lg[k] = a < 0.0005f || F.lg[k] <= 0 ? o : F.lg[k] + port * (o - F.lg[k]);
            to = ex2(F.lg[k]);
        } else F.lg[k] = F.nt[k] = F.tg[k] = 0;
        if (slide < 0.3f && slide > 0 && F.age[k] < 1 && a < 0.0005f) odd = 0;   /* heard once is not yet a tone */
        inc = maxf(0, to) / HR;
        if (inc > 0.42f || to < 25) { inc = minf(inc, 0.42f); odd = 0; }
        da = slide > 0 ? (F.tamp[k] * odd - a) * (F.tamp[k] * odd > a ? rise : maxf(0.25f * slide, 0.012f)) * ih : 0;
        if (F.inc[k] <= 0 || a < 0.0005f) F.inc[k] = inc;
        di = (inc - F.inc[k]) * ih; inc = F.inc[k];
        if (a > 0.0001f || da > 0) for (i = 0; i < h; i++) { float v; a += da; inc += di; ph += inc; if (ph >= 1) ph -= 1; v = sine[(int)(ph * 1024.0f) & 1023] * a; L[i] += v * pl; R[i] += v * (1.25f - pl); }
        else inc += di * (float)h;
        F.ph[k] = ph; F.amp[k] = a; F.inc[k] = inc;
        S.view.part_hz[k] = to; S.view.part_amp[k] = a;
    }
    for (i = 0; i < h; i++) mk += 0.5f * (L[i] * L[i] + R[i] * R[i]);
    if (slide > 0) { F.pw += (pw - F.pw) * 0.015f; F.mk += (mk - F.mk) * 0.015f; }
    loud = clampf(rootf((F.pw + 1e-5f) / (F.mk + 1e-5f)), 0.5f, 2.6f); breath = slide > 0 ? 0.5f * mix : 0;
    for (i = 0; i < h; i++) {
        io[2 * i] += mix * (sat(loud * L[i]) + breath * air[i] - io[2 * i]);
        io[2 * i + 1] += mix * (sat(loud * R[i]) + breath * air[i] - io[2 * i + 1]);
    }
}

static const uint16_t VL[4] = {2203, 2687, 3169, 3631};
static struct { uint32_t at[4]; float lp[4], ap1[2], mod; } Q;
static void space(float *io, int h)
{
    const float mix = U(P_RMIX), g = 0.55f + 0.445f * rootf(U(P_RSIZE)), dmp = 1.0f - 0.82f * U(P_RDAMP);
    int i, j;
    if (mix <= 0) return;
    for (i = 0; i < h; i++) {
        float y[4], m, x0 = io[2 * i], x1 = io[2 * i + 1], wl, wr;
        int16_t *v = S.verb;
        for (j = 0; j < 4; j++) { y[j] = (float)v[Q.at[j]] * (1.0f / 16384.0f); Q.lp[j] += dmp * (y[j] - Q.lp[j]); y[j] = Q.lp[j] * g; v += VL[j]; }
        wl = y[0] + y[2]; wr = y[1] + y[3];
        m = 0.5f * (y[0] + y[1] + y[2] + y[3]);
        v = S.verb;
        for (j = 0; j < 4; j++) {
            float z = m - y[(j + 1) & 3] + ((j & 1) ? x1 : x0) * 0.45f;
            v[Q.at[j]] = (int16_t)(clampf(z, -1.99f, 1.99f) * 16384.0f);
            if (++Q.at[j] >= VL[j]) Q.at[j] = 0;
            v += VL[j];
        }
        io[2 * i] += mix * (1.5f * wl - 0.6f * x0); io[2 * i + 1] += mix * (1.5f * wr - 0.6f * x1);
    }
}
static float half_last[2], half_z[2];
static void fx_clear(void) { zero(&W, sizeof W); zero(&M, sizeof M); M.level = 1; zero(&K, sizeof K); zero(&F, sizeof F); zero(&Q, sizeof Q); W.level = W.c = 1; half_last[0] = half_last[1] = half_z[0] = half_z[1] = 0; }

/* ------------------------------------------------------------------ render --- */
void td_render(const float *in, float *out, int n)
{
    static float wet[2 * TD_BLOCK], half[2 * HALF], before[2 * HALF];
    const float dt = (float)n / TD_RATE;
    float flut, growl, bite, am, drive, comp, lvl, dry, tilt, pk = 0;
    int i, c, held = 0, fx = V[P_WMIX] > 0 || V[P_VMIX] > 0 || V[P_SMIX] > 0 || V[P_RMIX] > 0;
    for (i = 0; i < 5; i++) S.gest[i] += (S.gest_to[i] - S.gest[i]) * minf(1, (i == 1 ? 1.6f : 30.0f) * dt);
    for (i = 0; i < TD_NOTES; i++) {
        note_t *t = &S.note[i];
        float a = t->held ? dt / (0.002f + 3.0f * U(P_ATK) * U(P_ATK)) : dt / (0.02f + 6.0f * U(P_REL) * U(P_REL));
        t->env += t->held ? minf(a, 1) * (1.05f - t->env) : -minf(a * 1.6f, 1) * (t->env + 0.01f);
        t->env = clampf(t->env, 0, 1);
        if (!t->held && (t->env <= 0 || V[P_GATE] <= 0)) t->on = 0;
        held |= t->held;
    }
    S.swell += (gest(1, P_SWELL) - S.swell) * minf(1, 1.8f * dt);
    fibre_step(dt);
    /* the seed: along its path, or thrown, or where the knobs put it */
    if (S.npath > 1 && V[P_PATHRATE] > 0) {
        int a; float f, r = U(P_PATHRATE);
        S.path_at += dt * (0.03f + 6.0f * r * r); while (S.path_at >= (float)S.npath) S.path_at -= (float)S.npath;
        a = (int)S.path_at; f = smooth(S.path_at - (float)a);
        S.sx = ((float)S.path[a][0] + f * (float)(S.path[(a + 1) % S.npath][0] - S.path[a][0])) / 127.0f;
        S.sy = ((float)S.path[a][1] + f * (float)(S.path[(a + 1) % S.npath][1] - S.path[a][1])) / 127.0f;
    } else {
        float k = V[P_FRICT] <= 0 ? 0 : 1, hold = 30.0f * (1 - k) + k * 0.0f;
        S.svx += ((U(P_X) - S.sx) * (k ? 1.5f * U(P_FRICT) : hold * 10) - S.svx * (k ? 0.15f + 5.0f * U(P_FRICT) * U(P_FRICT) : hold)) * minf(dt, 0.006f);
        S.svy += ((U(P_Y) - S.sy) * (k ? 1.5f * U(P_FRICT) : hold * 10) - S.svy * (k ? 0.15f + 5.0f * U(P_FRICT) * U(P_FRICT) : hold)) * minf(dt, 0.006f);
        S.sx += S.svx * dt; S.sy += S.svy * dt;
        if (S.sx < 0) S.sx = -S.sx, S.svx = -S.svx * 0.85f; if (S.sx > 1) S.sx = 2 - S.sx, S.svx = -S.svx * 0.85f;
        if (S.sy < 0) S.sy = -S.sy, S.svy = -S.svy * 0.85f; if (S.sy > 1) S.sy = 2 - S.sy, S.svy = -S.svy * 0.85f;
        S.sx = clampf(S.sx, 0, 1); S.sy = clampf(S.sy, 0, 1);
    }
    for (i = 0; i < 2 * n; i++) { wet[i] = 0; if (S.wipe == 2) out[i] = 0; }
    if (S.wipe == 2) return;                       /* being wiped: nothing here may touch it */
    loops_step(n);
    grains_run(wet, n);
    /* the player's mouth: flutter tonguing, singing into the horn, biting the reed */
    flut = gest(0, P_FLUTTER); growl = gest(4, P_GROWL); bite = gest(2, P_BITE);
    S.fl_hz += ((15.0f + 12.0f * flut) * (1 + 0.25f * rnd2()) - S.fl_hz) * 0.2f;
    drive = 1.0f + 7.0f * U(P_DRIVE) * U(P_DRIVE) + 3.0f * bite; comp = 1.0f / (1.0f + 0.32f * (drive - 1));
    tilt = clampf(B(P_TILT) + 0.5f * bite, -1, 1);
    for (i = 0; i < n; i++) {
        float t, g;
        S.fl_ph += S.fl_hz / TD_RATE; if (S.fl_ph >= 1) S.fl_ph -= 1;
        S.growl_ph += (78.0f + 30.0f * growl) / TD_RATE; if (S.growl_ph >= 2) S.growl_ph -= 2;
        am = 1.0f; 
        if (flut > 0) { t = S.fl_ph < 0.35f ? S.fl_ph / 0.35f : 1 - (S.fl_ph - 0.35f) / 0.65f; am *= 1 - flut * 0.95f * (1 - smooth(t)); }
        if (growl > 0) am *= 1 - growl * 0.75f * (0.5f + 0.5f * sn(S.growl_ph));
        for (c = 0; c < 2; c++) {
            float x = sat(wet[2 * i + c] * am * (1 + 0.8f * S.swell) * drive) * comp;
            S.lp[c] += 0.085f * (x - S.lp[c]);
            g = x - S.lp[c];
            wet[2 * i + c] = S.lp[c] * (1 - 0.85f * maxf(tilt, 0)) + g * (1 + 0.9f * minf(tilt, 0) + 0.8f * maxf(tilt, 0));
        }
    }
    if (fx) {                                      /* the effects at half the rate; what they leave of the highs is kept by the difference */
        int h = n / 2;
        for (i = 0; i < h; i++) for (c = 0; c < 2; c++) before[2 * i + c] = half[2 * i + c] = 0.5f * (wet[4 * i + c] + wet[4 * i + 2 + c]);
        chord_now(); vockeys(half, h); spectra(half, h); water(half, h); space(half, h);
        {
            float keep = (1 - U(P_WMIX)) * (1 - U(P_VMIX)) * (1 - U(P_SMIX));
            for (i = 0; i < h; i++) for (c = 0; c < 2; c++) {
                float y = half[2 * i + c], b = before[2 * i + c], m = 0.5f * (half_last[c] + y), bm = 0.5f * (half_z[c] + b);
                wet[4 * i + c] = m + keep * (wet[4 * i + c] - bm); wet[4 * i + 2 + c] = y + keep * (wet[4 * i + 2 + c] - b);
                half_last[c] = y; half_z[c] = b;
            }
        }
    }
    body_write(in, wet, n);
    lvl = U(P_LEVEL) * U(P_LEVEL) * 2.2f; dry = U(P_DRY) * U(P_DRY) * ex2(V[P_INGAIN] * (1.0f / 6.0f));
    for (i = 0; i < n; i++) {
        S.gain_lvl += (lvl - S.gain_lvl) * 0.003f; S.gain_dry += (dry - S.gain_dry) * 0.003f;
        for (c = 0; c < 2; c++) {
            float x = wet[2 * i + c] * S.gain_lvl + in[2 * i + c] * S.gain_dry;
            S.hp[c] += 0.0018f * (x - S.hp[c]);      /* no DC leaves */
            x = sat((x - S.hp[c]) * 0.9f);
            pk = maxf(pk, absf(x));
            out[2 * i + c] = x * (1 - S.hush);
        }
        if (S.wipe) S.hush = clampf(S.hush + (S.wipe == 3 ? -1.0f / 600.0f : 1.0f / 600.0f), 0, 1);
    }
    if (S.wipe == 1 && S.hush >= 1) S.wipe = 2;
    if (S.wipe == 3 && S.hush <= 0) S.wipe = 0;
    for (i = 0; i < TD_NODES; i++) { S.view.node[i] = S.d[i]; S.view.vel[i] = S.v[i]; }
    S.view.hand[0] = S.hand[0]; S.view.hand[1] = S.hand[1]; S.view.grip = 0.03f + 0.22f * U(P_GRIP);
    S.view.seed_x = S.sx; S.view.seed_y = S.sy; S.view.frozen = S.rec_to < 0.5f; S.view.fresh = minf(1, (float)S.fresh / (float)S.n); S.view.secs = (float)S.n * (float)S.dec / TD_RATE;
    S.view.out_peak = maxf(pk, S.view.out_peak * 0.94f); S.view.head = (float)S.w / (float)S.n;
    (void)held;
}

/* ------------------------------------------------------------------- seeds --- */
/* a sound of its own for a body with nothing to eat: written straight into it, a part a call */
typedef struct { float t, hz, dur, amp, h2, noise; } ev_t;
static float sd_ph[10];
/* SINE, TRIANGLE, SAW, SQUARE: one steady note, middle C, so the keys play them in tune; a whole number of waves fits
 * the body, so its end meets its start. blep rounds a corner off over one sample: no whistling from the edges */
static float blep(float p, float d) { if (p < d) { p /= d; return p + p - p * p - 1; } if (p > 1 - d) { p = (p - 1) / d; return p * p + p + p + 1; } return 0; }
static float shape(int k, float p, float d)
{
    if (k == 0) return sn(p) * 0.62f;
    if (k == 1) return (1 - 4 * absf(fracf(p + 0.25f) - 0.5f)) * -0.68f;
    if (k == 2) return (2 * p - 1 - blep(p, d)) * 0.42f;
    return ((p < 0.5f ? 1.0f : -1.0f) + blep(p, d) - blep(fracf(p + 0.5f), d)) * 0.34f;
}
void td_seed_begin(int which) { int i; S.seed = which; S.seed_at = 0; S.seed_on = which > 0; S.seed_rng = 77u + (uint32_t)which * 991u; for (i = 0; i < 10; i++) sd_ph[i] = 0; }
int td_seed_step(void)
{
    static const float HZ[6][8] = {
        {110, 164.8f, 220, 277.2f, 329.6f, 220, 164.8f, 440},          /* REED */
        {523.3f, 784, 659.3f, 1046.5f, 392, 880, 587.3f, 1174.7f},     /* BELL */
        {130.8f, 196, 233.1f, 293.7f, 174.6f, 261.6f, 196, 349.2f},    /* CHOIR */
        {466.2f, 698.5f, 349.2f, 1046.5f, 523.3f, 415.3f, 830.6f, 311.1f},                  /* RAIN */
        {146.8f, 220, 293.7f, 349.2f, 440, 329.6f, 261.6f, 196},       /* GUT */
        {82.4f, 123.5f, 92.5f, 110, 73.4f, 138.6f, 98, 103.8f},        /* ROOT */
    };
    int i, k, w = S.seed - 1, end;
    float sr = TD_RATE / (float)S.dec, N = (float)S.n;
    if (!S.seed_on) return 0;
    if (w < 0 || w > 9) { S.seed_on = 0; return 0; }
    end = S.seed_at + 8192;
    if (end > (int)S.n) end = (int)S.n;
    if (w > 5) {
        const float d = (float)(int)(261.626f * N / sr + 0.5f) / N;
        uint32_t q = S.w + (uint32_t)S.seed_at;
        while (q >= S.n) q -= S.n;
        for (i = S.seed_at; i < end; i++) {
            S.body[q] = (int16_t)(shape(w - 6, sd_ph[0], d) * 32767.0f);
            sd_ph[0] = fracf(sd_ph[0] + d);
            if (++q >= S.n) q = 0;
        }
    } else for (i = S.seed_at; i < end; i++) {
        float t = (float)i / N * 8.0f, f = t - (float)(int)t, sec = f * N / 8.0f / sr, hz = HZ[w][(int)t & 7], y = 0, e, nz, edge = smooth(minf(1, minf(f, 1 - f) * 25.0f));
        uint32_t q;
        S.seed_rng = S.seed_rng * 1664525u + 1013904223u;
        nz = (float)(int32_t)S.seed_rng * (1.0f / 2147483648.0f);
#define OSC(j, h) (sd_ph[j] = fracf(sd_ph[j] + (h) / sr), sn(sd_ph[j]))
        switch (w) {
        case 0: for (k = 0; k < 7; k++) y += OSC(k, hz * (float)(2 * k + 1) * (1 + 0.0007f * (float)k)) * (k < 3 ? 0.5f : 0.2f) / (1.0f + 0.5f * (float)k); y = y * edge * (0.7f + 0.3f * sn(t * 2.5f)) + nz * 0.02f * edge; break;
        case 1: e = ex2(-4.0f * sec); y = (OSC(0, hz) * 0.5f + OSC(1, hz * 2.756f) * 0.3f * e + OSC(2, hz * 5.404f) * 0.2f * e * e + OSC(3, hz * 0.501f) * 0.2f) * ex2(-2.2f * sec) * edge; break;
        case 2: for (k = 0; k < 9; k++) { float h = hz * (float)(k + 1), a = 1.0f / (1.0f + absf(h - 640) * 0.006f) + 0.5f / (1.0f + absf(h - 1150) * 0.005f) + 0.2f / (1.0f + absf(h - 2700) * 0.004f); y += OSC(k, h * (1 + 0.004f * sn(sec * 5.1f + (float)k * 0.1f))) * a; } y *= 0.33f * edge; break;
        case 3: q = (uint32_t)(t * 9.0f); e = t * 9.0f - (float)q; y = OSC(0, hz * (1 + 0.5f * (float)(q % 5u)) * (1 + 1.2f * e)) * ex2(-5.5f * e) * 1.15f * minf(1, e * 60) * minf(1, (1 - e) * 12) + nz * 0.05f * (0.5f + 0.5f * sn(t * 0.4f)); break;
        case 4: e = ex2(-3.0f * sec); for (k = 0; k < 8; k++) y += OSC(k, hz * (float)(k + 1) * (1 + 0.0003f * (float)(k * k))) * ex2(-sec * (1.2f + 1.5f * (float)k)) / (float)(k + 1); y = (y * 0.55f + nz * 0.25f * ex2(-90 * sec)) * edge; (void)e; break;
        default: for (k = 0; k < 6; k++) y += OSC(k, hz * (float)(k + 1) * (1 + 0.002f * (float)(k & 1))) / (1.0f + (float)k * 0.8f); y = sat(y * (1.2f + sn(t * 1.3f))) * 0.5f * edge + nz * 0.03f; break;
        }
#undef OSC
        q = S.w + (uint32_t)i; while (q >= S.n) q -= S.n;
        S.body[q] = (int16_t)(clampf(y * 0.8f, -0.99f, 0.99f) * 32767.0f);
    }
    S.seed_at = end;
    if (end >= (int)S.n) S.seed_on = 0;
    return S.seed_on;
}

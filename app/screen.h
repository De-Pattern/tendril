/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* The screen: one lit object a page, drawn in ink, on an empty ground. Light falls from the upper left. Everything
 * is drawn into a strip of 48 rows, five times a frame (sc_y0: the strip's first row), to keep the RAM for sound. */
#pragma once
typedef struct { int r, g, b; } col_t;
static struct { col_t bg0, bg1, ink, dim, line, fib, cold, pin, loop[4], rec; int shade; } TH;
static int sc_y0, sc_h;
static float sc_t;
#define SH 48

static void theme(void)
{
    static const col_t LD[4] = {{158, 144, 182}, {172, 176, 164}, {184, 166, 152}, {160, 168, 178}}, LL[4] = {{102, 88, 126}, {92, 100, 86}, {122, 96, 80}, {84, 94, 108}};
    int i, l = gs.g[G_LIGHT];
    for (i = 0; i < 4; i++) TH.loop[i] = l ? LL[i] : LD[i];
    if (gs.g[G_TINT]) TH.loop[0] = l ? (col_t){118, 20, 50} : (col_t){184, 54, 92};   /* WINE */
    TH.rec = l ? (col_t){204, 34, 30} : (col_t){255, 66, 54};
    if (l) { TH.bg0 = (col_t){238, 234, 226}; TH.bg1 = (col_t){214, 207, 195}; TH.ink = (col_t){38, 34, 30}; TH.dim = (col_t){132, 124, 114}; TH.line = (col_t){196, 188, 176}; TH.fib = (col_t){150, 138, 122}; TH.cold = (col_t){66, 74, 82}; TH.pin = (col_t){120, 112, 104}; TH.shade = 90; }
    else { TH.bg0 = (col_t){24, 23, 24}; TH.bg1 = (col_t){10, 10, 11}; TH.ink = (col_t){236, 230, 220}; TH.dim = (col_t){124, 118, 110}; TH.line = (col_t){46, 45, 46}; TH.fib = (col_t){222, 213, 197}; TH.cold = (col_t){196, 204, 206}; TH.pin = (col_t){196, 190, 180}; TH.shade = 170; }
}
static inline uint16_t c565(col_t c) { return RGB(c.r, c.g, c.b); }
static const uint8_t BAY[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};   /* ordered dither: 5 and 6 bits a colour look like 8 */
static inline uint16_t dith(int x, int y, int r, int g, int b) { int d = BAY[(y & 3) * 4 + (x & 3)]; r += d >> 1; g += d >> 2; b += d >> 1; return swap16(RGB(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b)); }
static inline int lim(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
/* colour c at alpha a (0..256) over what is there */
static inline void dot(int x, int y, int r, int g, int b, int a)
{
    uint16_t *p;
    uint32_t o;
    int R, G, B;
    y -= sc_y0;
    if ((uint32_t)x >= 240u || (uint32_t)y >= (uint32_t)sc_h || a <= 0) return;
    if (a > 256) a = 256;
    p = &cv_px[(uint32_t)y * 240u + (uint32_t)x];
    o = swap16(*p);
    R = (int)(o >> 8 & 0xF8u); G = (int)(o >> 3 & 0xFCu); B = (int)(o << 3 & 0xF8u);
    R += (r - R) * a >> 8; G += (g - G) * a >> 8; B += (b - B) * a >> 8;
    *p = dith(x, y, lim(R), lim(G), lim(B));
}
static inline float rt(float x) { union { float f; uint32_t i; } u; if (x <= 0) return 0; u.f = x; u.i = 0x5F375A86u - (u.i >> 1); u.f *= 1.5f - 0.5f * x * u.f * u.f; return x * u.f; }
static inline float ab(float x) { return x < 0 ? -x : x; }
static int off_strip(float y0, float y1) { return y1 < (float)sc_y0 || y0 >= (float)(sc_y0 + sc_h); }

static uint8_t NZ[32 * 32];                       /* one table of blotchy noise: the paper's tooth, the ink's edge, the pen's pressure */
/* everything is drawn with one pen. A stroke: w its half width, pressure wandering along it */
static void pen(float x0, float y0, float x1, float y1, float w, col_t c, int alpha)
{
    float dx = x1 - x0, dy = y1 - y0, s, a, b, u, v;
    int i, k, i1, steep = ab(dy) > ab(dx);
    if (off_strip(td_min(y0, y1) - w - 2, td_max(y0, y1) + w + 2)) return;
    if (steep) { a = y0; b = y1; u = x0; s = dx / (ab(dy) < 0.01f ? 0.01f : dy); } else { a = x0; b = x1; u = y0; s = dy / (ab(dx) < 0.01f ? 0.01f : dx); }
    w *= 1 + 0.4f * s * s;
    i = (int)(td_min(a, b) + 0.5f); i1 = (int)(td_max(a, b) + 0.5f); if (i1 == i) i1++;
    if (steep) { if (i < sc_y0) i = sc_y0; if (i1 > sc_y0 + sc_h) i1 = sc_y0 + sc_h; } else { if (i < 0) i = 0; if (i1 > 240) i1 = 240; }
    for (; i < i1; i++) {
        float n = (float)NZ[((i >> 1) & 31) + (((int)(x0 + y0) * 7) & 31) * 32] * (1.0f / 255), h = w * (0.7f + 0.6f * n);
        v = u + ((float)i - a) * s;
        for (k = (int)(v - h - 0.5f); k <= (int)(v + h + 1.5f); k++) {
            float e = h + 0.5f - ab((float)k - v);
            if (e > 0) { int q = (int)((e > 1 ? 1 : e) * (float)alpha); if (steep) dot(k, i, c.r, c.g, c.b, q); else dot(i, k, c.r, c.g, c.b, q); }
        }
    }
}
static inline uint32_t speck(int x, int y)          /* 0: no dot belongs here; else 1..255, the tone at which this one appears */
{
    uint32_t h = (uint32_t)(x >> 1) * 0x9E3779B1u ^ (uint32_t)(y >> 1) * 0x85EBCA77u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12;
    if ((h & 1u) != ((uint32_t)x & 1u) || (h >> 1 & 1u) != ((uint32_t)y & 1u)) return 0;
    return (h >> 9 & 255u) | 1u;
}
static inline int drawn(int x, int y) { return speck(x, y) || !((x + y) & 3) || !((x - y) & 3); }        /* could any tone put ink here? (ask before working the tone out) */
static inline void tone(int x, int y, float t, col_t c)
{
    uint32_t k = speck(x, y);
    int a = 0;
    if (k && (float)k < t * 330.0f) a = 190;
    if (t > 0.52f && !((x + y) & 3)) { int h = (int)((t - 0.52f) * 520.0f); if (h > 150) h = 150; if (h > a) a = h; }
    if (t > 0.78f && !((x - y) & 3)) { int h = (int)((t - 0.78f) * 620.0f); if (h > 130) h = 130; if (h > a) a = h; }
    if (a) dot(x, y, c.r, c.g, c.b, a);
}
/* a round body, in dots and hatching: in black ink its shade is drawn, in white ink its light; cast: how long a shadow it throws */
static void solid(float cx, float cy, float R, float sq, float k, col_t c)
{
    const int light = gs.g[G_LIGHT];
    float iR = 1.0f / R, isq = 1.0f / (R * sq);
    int x, y;
    if (off_strip(cy - R * sq - 1, cy + R * sq + 1)) return;
    for (y = (int)(cy - R * sq) < sc_y0 ? sc_y0 : (int)(cy - R * sq); y <= (int)(cy + R * sq) && y < sc_y0 + sc_h; y++) for (x = (int)(cx - R); x <= (int)(cx + R); x++) if (drawn(x, y)) {
        float dx = ((float)x - cx) * iR, dy = ((float)y - cy) * isq, d = dx * dx + dy * dy, l;
        if (d >= 1) continue;
        l = 0.50f * rt(1 - d) - 0.42f * dx - 0.56f * dy;                            /* light, from the upper left */
        tone(x, y, k * (light ? 0.82f - 1.15f * l : 1.18f * l - 0.10f), c);
    }
}
static void cast(float cx, float cy, float rx, float ry, float k)                   /* a shadow (or, in white ink, a glow) on the paper */
{
    int x, y;
    if (off_strip(cy - ry, cy + ry)) return;
    for (y = (int)(cy - ry) < sc_y0 ? sc_y0 : (int)(cy - ry); y <= (int)(cy + ry) && y < sc_y0 + sc_h; y++) for (x = (int)(cx - rx); x <= (int)(cx + rx); x++) if (speck(x, y)) {
        float dx = ((float)x - cx) / rx, dy = ((float)y - cy) / ry, d = 1 - dx * dx - dy * dy;
        if (d > 0) tone(x, y, d * k, TH.ink);
    }
}
static void spot(float cx, float cy, float r, col_t c, int alpha)     /* the pen set down */
{
    int x, y;
    if (off_strip(cy - r - 1, cy + r + 1)) return;
    for (y = (int)(cy - r - 1) < sc_y0 ? sc_y0 : (int)(cy - r - 1); y <= (int)(cy + r + 1) && y < sc_y0 + sc_h; y++) for (x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
        float dx = (float)x - cx, dy = (float)y - cy, e = r + 0.5f - rt(dx * dx + dy * dy);
        if (e > 0) dot(x, y, c.r, c.g, c.b, (int)((e > 1 ? 1 : e) * (float)alpha));
    }
}
/* an arc from a to a + len (turns, clockwise from the top), not quite round: wob its unevenness, sq its height to its width */
static void arc(float cx, float cy, float R, float sq, float a, float len, float wob, float seed, float w, col_t c, int alpha)
{
    int i, n = 6 + (int)(38.0f * len);
    float px = 0, py = 0;
    if (off_strip(cy - (R + wob) * sq - 3, cy + (R + wob) * sq + 3)) return;
    for (i = 0; i <= n; i++) {
        float t = a + len * (float)i / (float)n, r = R + wob * (0.6f * td_sin(2 * t + seed) + 0.4f * td_sin(3 * t + seed * 1.7f)), x = cx + r * td_sin(t), y = cy - r * sq * td_sin(t + 0.25f);
        if (i) pen(px, py, x, y, w, c, alpha);
        px = x; py = y;
    }
}

/* the fibre: a loose bundle of ink strands. Each follows the hands with its own lateness (four followers, quick to slow),
 * so a pull runs through the bundle and settles; they draw together where a hand holds them */
#define LAGS 4
static struct { float c, r, tw; } FB[240];
static int16_t LC[LAGS][240];                     /* in 1/32 of a pixel */
static float lagn[LAGS][TD_NODES];
static uint8_t pk[240];
static float soft[240];
static void fibre_shape(float cy, float thick, float bend)
{
    const td_view_t *v = td_view();
    static float flow;
    int x, h;
    td_peaks(pk, 240);
    { int acc = 0; for (x = -9; x <= 9; x++) acc += pk[x < 0 ? 0 : x]; for (x = 0; x < 240; x++) { soft[x] += ((float)acc * (1.0f / 19.0f) - soft[x]) * 0.25f; acc += pk[x + 10 > 239 ? 239 : x + 10] - pk[x - 9 < 0 ? 0 : x - 9]; } }
    if (!v->frozen) flow += 0.0045f;
    if (flow > 1) flow -= 1;
    for (h = 0; h < LAGS; h++) { static const float K[LAGS] = {0.55f, 0.24f, 0.11f, 0.055f}; for (x = 0; x < TD_NODES; x++) lagn[h][x] += (v->node[x] - lagn[h][x]) * K[h]; }
    for (x = 0; x < 240; x++) {
        float u = (float)x / 239.0f, q = u * (float)(TD_NODES - 1), d, s, r, g, w[4];
        int i = (int)q, i0, i2;
        if (i > TD_NODES - 2) i = TD_NODES - 2;
        q -= (float)i; g = 1 - q; i0 = i ? i - 1 : 0; i2 = i < TD_NODES - 2 ? i + 2 : TD_NODES - 1;
        w[0] = g * g * g * (1.0f / 6); w[3] = q * q * q * (1.0f / 6); w[1] = (3 * q * q * q - 6 * q * q + 4) * (1.0f / 6); w[2] = 1 - w[0] - w[1] - w[3];   /* (a curve with no corners) */
        for (h = 0; h < LAGS; h++) { const float *n = lagn[h]; LC[h][x] = (int16_t)(32.0f * (cy - bend * (w[0] * n[i0] + w[1] * n[i] + w[2] * n[i + 1] + w[3] * n[i2]) + (1.5f + 1.5f * (float)h) * td_sin(u * (0.8f + 0.23f * (float)h) + sc_t * (0.05f + 0.017f * (float)h)))); }
        d = lagn[1][i] + q * (lagn[1][i + 1] - lagn[1][i]);
        s = (lagn[1][i + 1] - lagn[1][i]) * (float)(TD_NODES - 1);                  /* stretched or squeezed here */
        r = thick * (0.30f + 0.85f * soft[x] * (1.0f / 255.0f)) * (1 - 0.16f * td_max(-1.2f, td_min(1.6f, s)));
        for (h = 0; h < 2; h++) { float k = 1 - ab(u - v->hand[h]) / 0.13f; if (k > 0) r *= 1 - 0.80f * k * k * (3 - 2 * k); }
        FB[x].c = (float)LC[1][x] * (1.0f / 32); FB[x].r = td_max(1.6f, r);
        FB[x].tw = u * 1.5f + d * 1.6f + flow;
    }
}
static uint32_t ink_rnd = 2463534242u;
static uint32_t irnd(void) { ink_rnd ^= ink_rnd << 13; ink_rnd ^= ink_rnd >> 17; ink_rnd ^= ink_rnd << 5; return ink_rnd; }
static inline int grit(int x, int y) { return NZ[(y & 31) * 32 + (x & 31)] + NZ[((((y * 3) >> 2) + 11) & 31) * 32 + (((x * 5) >> 3) + 7 & 31)]; }   /* 0..510, blotchy */
static void paper_make(void)
{
    int i;
    if (!NZ[0]) {
        int k; for (i = 0; i < 1024; i++) NZ[i] = (uint8_t)(irnd() >> 24);
        for (k = 0; k < 2; k++) for (i = 0; i < 1024; i++) { int r = i & ~31; NZ[i] = (uint8_t)((NZ[i] + NZ[r | ((i + 1) & 31)] + NZ[(i + 32) & 1023] + NZ[((i + 32) & 992) | ((i + 1) & 31)] + 2) >> 2); }
        for (i = 0; i < 1024; i++) NZ[i] = (uint8_t)lim(((int)NZ[i] - 128) * 2 + 128);
        NZ[0] |= 1;
    }
}
static inline float nz(int i) { return (float)NZ[i & 1023] * (1.0f / 255); }
static inline int lead(int x, int y, float press)  /* how much pencil the paper's tooth takes here: 0..256 */
{
    int a = (int)(press * 400.0f) - ((grit(x, y) * 5) >> 3) + 120;
    return a < 0 ? 0 : a > 256 ? 256 : (a * (int)(press * 256.0f + 40.0f)) >> 8;
}
/* the bundle, sketched: every strand is a row of separate pencil strokes that overshoot, miss one another a little and are
 * gone over again now and then; a few slanting strokes underneath for its shadow */
#define STRANDS 26
static void fibre_draw(int xa, int xb, col_t c)
{
    const int fz = td_view()->frozen;
    static float pen_t; static uint32_t pen_at;
    int j, x, y;
    if (!sc_y0) { uint32_t now = plat_ms(); if (!fz) pen_t += td_min(0.1f, (float)(now - pen_at) * 0.001f); pen_at = now; }
    for (x = xa; x < xb; x++) {
        float y0 = (float)LC[2][x] * (1.0f / 32) + FB[x].r * 0.5f, len = 12 + FB[x].r * 0.9f, il = 1.0f / len;
        for (y = (int)y0 < sc_y0 ? sc_y0 : (int)y0; y < (int)(y0 + len) && y < sc_y0 + sc_h; y++) {
            int h = 2 * x + y, id = h / 9;
            float q = 1 - ((float)y - y0) * il;
            if (h % 9 < 2 && nz(id * 7) * 0.9f < q) dot(x, y, c.r, c.g, c.b, lead(x, y, 0.42f * q * (0.5f + 0.5f * nz(id * 13))) >> 1);
        }
    }
    for (j = 0; j < STRANDS; j++) {
        const float ph = (float)j * (1.0f / STRANDS), k1 = 0.55f + 0.9f * nz(j * 31 + 7), out = (j % 5 == 0 ? 1.35f : 0.35f + 0.65f * nz(j * 17 + 3));
        const int16_t *a0 = LC[j % LAGS], *a1 = LC[(j + 1) % LAGS];
        const float mx = (float)(j & 7) * (1.0f / 8), dr = sc_t * (0.008f + 0.003f * (float)(j % 7)), len = 0.010f + 0.012f * nz(j * 23 + 5), from = 8 * nz(j * 41);
        const col_t q = j % 9 == 4 ? TH.loop[0] : c;
        float py = 0;
        for (x = xa; x < xb; x++) {
            float r = FB[x].r, t = ph + FB[x].tw * k1 + dr, f = (float)x * len + from, yy, sl, w, z, pr, e, rn;
            int i = (int)f, again;
            yy = ((float)a0[x] + mx * (float)(a1[x] - a0[x])) * (1.0f / 32) + r * out * td_sin(t);
            sl = x > xa ? ab(yy - py) : 0; py = yy;
            if (yy + 9 + sl < (float)sc_y0 || yy - 9 - sl > (float)(sc_y0 + sc_h)) continue;
            f -= (float)i;
            again = (int)(pen_t * 0.7f + nz(i * 19 + j * 5) * 4);                 /* this stroke's turn to be drawn afresh */
            rn = nz(i * 29 + j * 67 + again * 131);
            if (rn < 0.13f) continue;             /* a stroke left out */
            z = 0.5f + 0.5f * td_sin(t + 0.25f);  /* 0 behind, 1 in front */
            pr = td_min(1, td_min(f * 9, (1 - f) * 3.2f)) * (0.28f + 0.72f * z * z) * (out > 1.2f ? 0.72f : 1) * (0.62f + 0.38f * nz(i * 11 + j));
            yy += (rn - 0.56f) * 3.4f + (nz(i * 43 + j * 3 + again * 17) - 0.5f) * 5.0f * (f - 0.5f);
            if (sl > 5) sl = 5;
            w = (0.16f + 0.52f * z * z * (1 - 0.5f * f)) * (1 + 0.55f * sl);
            y = (int)(yy - w - 1); if (y < sc_y0) y = sc_y0;
            for (; y <= (int)(yy + w + 1.5f) && y < sc_y0 + sc_h; y++) if ((e = w + 0.5f - ab((float)y - yy)) > 0) dot(x, y, q.r, q.g, q.b, (int)((e > 1 ? 1 : e) * (float)lead(x, y, pr)));
        }
    }
}
static void fibre_beads(void)                     /* the grains: short dashes riding the strands */
{
    const td_view_t *v = td_view();
    int i;
    for (i = 0; i < TD_GRAINS; i++) if (v->grain[i].on && v->grain[i].u >= 0 && v->grain[i].u < 1) {
        int x = (int)(v->grain[i].u * 239.0f), x1 = clamp(x - 3 - (int)(9.0f * td_min(1, v->grain[i].amp * 5.0f)), 0, 239);
        float a = td_min(1, v->grain[i].amp * 5.0f), o = td_max(-1, td_min(1, v->grain[i].pan * 9.0f)) * 0.85f;
        pen((float)x1, FB[x1].c + o * FB[x1].r, (float)x, FB[x].c + o * FB[x].r, 0.5f + 0.6f * a, TH.loop[v->grain[i].loop & 3], 110 + (int)(146 * a));
    }
}
static void pins(void)                            /* the hands: two plumb lines, the strands drawn together between their tips */
{
    const td_view_t *v = td_view();
    int h;
    for (h = 0; h < 2; h++) {
        int x = clamp((int)(v->hand[h] * 239.0f), 0, 239);
        float c = FB[x].c, r = FB[x].r, X = (float)x;
        pen(X, 38, X, c - r - 5, 0.15f, TH.ink, 110); pen(X, c + r + 5, X, 170, 0.15f, TH.ink, 110);
        pen(X - 3, c - r - 5, X + 4, c - r - 5, 0.3f, TH.ink, 230); pen(X - 3, c + r + 5, X + 4, c + r + 5, 0.3f, TH.ink, 230);
    }
}

static void label(int x, int y, const felucca_font_t *f, const char *s, col_t c) { if (!off_strip((float)y, (float)(y + f->h))) cv_text(x, y - sc_y0, f, s, c565(c)); }
/* in words, and staying: is sound going in? New sound comes in at the right and pushes the old out at the left; the red line
 * is how much of the cord is new, and its tip moves */
static void intake(void)
{
    const td_view_t *v = td_view();
    char t[24];
    if (v->frozen || snd_wait) { label(14, 26, &FONT_XS, snd_wait ? "WAITING FOR SOUND" : "HELD", snd_wait ? TH.rec : TH.dim); return; }
    t[0] = 0; cat(t, "RECORDING ");
    if (v->fresh < 1) { int d = (int)(v->fresh * v->secs * 10); num(t + 10, d / 10); cat(t, "."); { char q[2] = {(char)('0' + d % 10), 0}; cat(t, q); } cat(t, " S"); }
    label(14, 26, &FONT_XS, t, TH.rec);
    { float x = 226 - 212 * v->fresh, a = td_min(1, 2.2f * v->in_peak);
      pen(x, 174, 226, 174, 0.35f, TH.rec, 230); if (v->fresh < 1) pen(x, 169, x, 179, 0.4f, TH.rec, 256);
      pen(229, 174 - 2 - 26 * a, 229, 174, 0.9f, TH.rec, 250); }                                 /* and how loud it is at the door */
}
static void pic_clay(void) { int fz = td_view()->frozen; fibre_draw(0, 240, fz ? TH.cold : TH.ink); fibre_beads(); pins(); intake(); }
static void pic_touch(void)                       /* five tufts of fine strands: what each gesture does to one */
{
    int i, j, k;
    for (i = 0; i < 5; i++) {
        float a = td_min(1, ((float)eff[P_FLUTTER + i] + extra[P_FLUTTER + i]) / 127.0f), x = 40.0f + 40.0f * (float)i;
        cast(x + 9, 169, 21, 5, 0.75f); cast(x, 150, 9 + 8 * a, 30, 0.34f);
        for (j = 0; j < 9; j++) {
            float f = (float)j - 4, px = x + f * 0.9f, py = 168, ht = (96 + (float)(NZ[j * 23 + i * 71] & 31)) * (i == 2 ? 1 - 0.3f * a : 1), sp = f * (0.9f + (i == 1 ? 3.4f * a : 0));
            for (k = 1; k <= 9; k++) {
                float u = (float)k / 9.0f, w, nx, ny = 168 - ht * u, q = (float)j * 0.05f;
                w = i == 0 ? 9 * td_sin(sc_t * 5.0f + u + q) : i == 2 ? 30 * u : i == 3 ? 9 * td_sin(u * 7.0f + (float)(int)(sc_t * 14.0f) * 0.37f + q * 3) : i == 4 ? 11 * td_sin(u * 2.2f - sc_t * 2.0f + q) : 0;
                nx = x + f * 0.9f + sp * u * u + w * u * a + 2.6f * td_sin(sc_t * 0.07f + (float)i * 0.2f + u * 0.3f + q) * u;
                pen(px, py, nx, ny, 0.62f - 0.42f * u, j == 4 && a > 0.02f ? TH.loop[0] : TH.ink, (j & 1 ? 150 : 245) - (int)(60 * u));
                px = nx; py = ny;
            }
        }
    }
}
static void pod_shape(void)
{
    float a = (float)eff[P_SHAPE] / 127.0f, pkx = 24 + 192 * td_max(0.04f, td_min(0.96f, a)), turn = sc_t * 0.05f;
    int x;
    for (x = 24; x <= 216; x++) {
        float t = (float)x < pkx ? ((float)x - 24) / (pkx - 24) : (216 - (float)x) / (216 - pkx), h;
        t = td_min(1, t * (1 + 1.6f * (1 - ab(2 * a - 1)))); h = t * t * (3 - 2 * t);
        FB[x].c = 120; FB[x].r = 1.5f + h * (16 + 20 * (float)eff[P_DENS] / 127.0f);
        FB[x].tw = ((float)x - 120) * (0.016f - 0.011f * (float)eff[P_SIZE] / 127.0f) + turn; { int h; for (h = 0; h < LAGS; h++) LC[h][x] = 120 * 32; }
    }
}
static void pic_grain(void)
{
    const td_view_t *v = td_view();
    int i;
    for (i = 0; i < TD_GRAINS; i++) if (v->grain[i].on) {                         /* each grain hangs over the place it was taken from */
        float am = td_min(1, v->grain[i].amp * 5), x = 24 + 192 * td_max(0, td_min(1, v->grain[i].u)), y = 58 - 16 * td_max(-1, td_min(1, v->grain[i].pan * 9));
        pen(x, y, x, 120 - FB[clamp((int)x, 24, 216)].r, 0.05f, TH.ink, 50 + (int)(70 * am)); pen(x - 1 - 7 * am, y, x + 2 + 7 * am, y, 0.3f + 0.5f * am, TH.loop[v->grain[i].loop & 3], 130 + (int)(126 * am));
    }
    fibre_draw(24, 217, TH.ink);
}
/* a loop: a few turns of one unhurried line; what has been played of it is darker, and the pen stands where it is now */
static void ink_loop(int i, float cx, float cy, float R)
{
    const td_view_t *v = td_view();
    float g = td_min(1, v->loop_env[i] * 6), a = v->loop_ph[i], s = (float)i * 0.31f + sc_t * 0.02f, c1, s1;
    int k;
    a -= (float)(int)a; if (a < 0) a += 1;
    solid(cx, cy, R - 1, 1, 0.85f + 0.5f * g, TH.ink); cast(cx + 5, cy + R + 5, R * 0.8f, 3.5f, 0.5f);
    for (k = 0; k < 4; k++) arc(cx, cy, R - 2.6f * (float)k, 1, 0, 1, 1.3f + 1.8f * g, s + 0.21f * (float)k, 0.05f + 0.15f * (float)(k & 1), TH.ink, 120 + (int)(90 * g));
    arc(cx, cy, R + 0.5f, 1, 0, a, 1.3f + 1.8f * g, s, 0.6f + 0.9f * g, TH.loop[i], 256);
    s1 = td_sin(a); c1 = td_sin(a + 0.25f);
    pen(cx + (R - 15) * s1, cy - (R - 15) * c1, cx + (R + 6) * s1, cy - (R + 6) * c1, 0.35f, TH.ink, 240);
}
static void pic_loops(int twine)
{
    const td_view_t *v = td_view();
    float cx[4], cy[4], R[4];
    int i, j, k, n;
    for (i = 0; i < 4; i++) { float l = (float)eff[P_L0 + 6 * i + PL_LEN] / 127.0f; cx[i] = twine ? 62.0f + 116.0f * (float)(i & 1) : 33.0f + 58.0f * (float)i; cy[i] = twine ? 64.0f + 74.0f * (float)(i >> 1) : 98; R[i] = (twine ? 15 : 16) + 9 * l; }
    if (twine) for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) {                   /* one pulling on another: threads between them, more and looser the harder it pulls */
        int h = td_twine(eff[P_TWPAT], i, j), th;
        float e, m, dx, dy, il, x0, y0, sp, q;
        if (!h) continue;
        e = td_min(1, v->loop_env[j] * 5); m = td_min(1, (ab((float)eff[P_TWPHASE]) + ab((float)eff[P_TWGAIN]) + ab((float)eff[P_TWPOS])) / 64.0f);
        dx = cx[i] - cx[j]; dy = cy[i] - cy[j]; il = 1.0f / (rt(dx * dx + dy * dy) + 0.01f);
        x0 = cx[j] + dx * il * (R[j] + 4); y0 = cy[j] + dy * il * (R[j] + 4); dx -= dx * il * (R[i] + R[j] + 8); dy -= dy * il * (R[i] + R[j] + 8);
        if (off_strip(td_min(y0, y0 + dy) - 12, td_max(y0, y0 + dy) + 12)) continue;
        th = 2 + (int)(3.9f * m); sp = 2.5f + 7 * m * (0.4f + 0.6f * e);
        for (k = 0; k < th; k++) {
            float px = x0, py = y0, f = ((float)k - 0.5f * (float)(th - 1)) / (float)th * 2;
            for (n = 1; n <= 10; n++) { float u = (float)n * 0.1f, b = 4 * u * (1 - u) * (f * sp + 2.5f * m * td_sin(u * 1.5f - sc_t * 0.4f + (float)k * 0.3f)), x = x0 + dx * u - dy * il * b * 1.3f, y = y0 + dy * u + dx * il * b * 1.3f; pen(px, py, x, y, h > 0 ? 0.15f : 0.05f, h > 0 ? TH.ink : TH.rec, 110 + (int)(120 * m)); px = x; py = y; }
        }
        if (m > 0) { q = sc_t * 0.5f; q -= (float)(int)q; pen(x0 + dx * q, y0 + dy * q, x0 + dx * (q + 0.07f), y0 + dy * (q + 0.07f), 0.5f + 0.9f * e, TH.loop[0], 90 + (int)(160 * e)); }
    }
    for (i = 0; i < 4; i++) { ink_loop(i, cx[i], cy[i], R[i]); if (!twine && i == ui.loop) pen(cx[i] - 12, 148, cx[i] + 12, 148, 0.5f, TH.ink, 256); }
}
#define WEB 13
static void pic_path(void)                        /* a cloth of threads; the seed is a weight on it, each loop a hand under a corner */
{
    static float gx[WEB][WEB], gy[WEB][WEB];
    const td_view_t *v = td_view();
    float bx = 56 + 128 * v->seed_x, by = 166 - 128 * v->seed_y;
    int i, j, k;
    if (!sc_y0) for (j = 0; j < WEB; j++) for (i = 0; i < WEB; i++) {
        float x = 56 + 128 * (float)i / (WEB - 1), y = 38 + 128 * (float)j / (WEB - 1), dx = bx - x, dy = by - y, q = 1 / (1 + (dx * dx + dy * dy) * (1.0f / 900)), ed = td_min(1, 4 * (float)(i * (WEB - 1 - i)) / 144 + 0.35f) * td_min(1, 4 * (float)(j * (WEB - 1 - j)) / 144 + 0.35f);
        float ox = dx * q * q * 0.62f * ed, oy = (dy * 0.62f + 9) * q * q * ed;
        for (k = 0; k < 4; k++) { float ex = x - (k & 1 ? 172.0f : 68.0f), ey = y - (k & 2 ? 50.0f : 154.0f), w = 1 / (1 + (ex * ex + ey * ey) * (1.0f / 420)); oy -= 13 * w * td_min(1, v->loop_gain[k] * 1.2f); }
        gx[j][i] = x + ox; gy[j][i] = y + oy;
    }
    for (j = 34 < sc_y0 ? sc_y0 : 34; j < 172 && j < sc_y0 + sc_h; j++) for (i = 54; i < 186; i++) if (drawn(i, j)) {
        float dx = (float)i - bx, dy = (float)j - by - 4, q = 1 / (1 + (dx * dx + dy * dy) * (1.0f / 620)), sl = -(dx * 0.6f + dy * 0.8f) * (1.0f / 26);
        tone(i, j, q * q * (gs.g[G_LIGHT] ? 0.55f + 1.25f * sl : 0.40f - 1.35f * sl) + 0.05f, TH.ink);
    }
    for (j = 0; j < WEB; j++) for (i = 0; i < WEB; i++) {
        if (i) pen(gx[j][i - 1], gy[j][i - 1], gx[j][i], gy[j][i], 0.05f, TH.ink, 96 + (int)(110 * td_min(1, ab(gy[j][i] - gy[j][i - 1]) * 0.25f)));
        if (j) pen(gx[j - 1][i], gy[j - 1][i], gx[j][i], gy[j][i], 0.05f, TH.ink, 96 + (int)(110 * td_min(1, ab(gx[j][i] - gx[j - 1][i]) * 0.25f)));
    }
    for (k = 0; k < 4; k++) { float g = td_min(1, v->loop_gain[k] * 1.2f), x = k & 1 ? 172 : 68, y = (k & 2 ? 50 : 154) - 13 * g; pen(x - 3 - 4 * g, y, x + 4 + 4 * g, y, 0.35f, TH.loop[k], 120 + (int)(136 * g)); pen(x, y - 3 - 4 * g, x, y + 4 + 4 * g, 0.35f, TH.loop[k], 120 + (int)(136 * g)); }
    for (i = 0; npath > 1 && i < npath; i++) { j = (i + 1) % npath; pen(56 + 128 * (float)path[i][0] / 127, 166 - 128 * (float)path[i][1] / 127, 56 + 128 * (float)path[j][0] / 127, 166 - 128 * (float)path[j][1] / 127, 0.5f, TH.loop[0], 200); }
    { int i2, j2; for (j2 = -9; j2 <= 9; j2++) for (i2 = -9; i2 <= 9; i2++) if (i2 * i2 + j2 * j2 < 76) { int k2 = (int)(by + 4) + j2; k2 = k2 * 256 / 240; dot((int)bx + i2, (int)(by + 4) + j2, TH.bg0.r + ((TH.bg1.r - TH.bg0.r) * k2 >> 8), TH.bg0.g + ((TH.bg1.g - TH.bg0.g) * k2 >> 8), TH.bg0.b + ((TH.bg1.b - TH.bg0.b) * k2 >> 8), 250); } }
    solid(bx, by + 4, 9, 1, 1.25f, TH.ink); arc(bx, by + 4, 9, 1, 0, 1, 0.4f, sc_t * 0.05f, 0.3f, TH.ink, 250);
}
static void pic_water(void)                       /* the filters' energy as swell on a surface, seen from low down */
{
    static float pr[200];
    const td_view_t *v = td_view();
    int i, x, y;
    if (!sc_y0) for (x = 0; x < 200; x++) { float q = (float)x * (7.6f / 199) - 0.3f, h = 0; for (i = 0; i < 8; i++) { float d = (q - (float)i) * 1.9f, w = 1 / (1 + d * d); h += w * w * td_min(1, v->water[i]); } pr[x] = td_min(1.3f, 1.25f * rt(h)) * td_min(1, (float)(x < 100 ? x : 199 - x) * 0.05f); }
    if (!sc_y0) for (i = 0; i < 6; i++) {          /* struck: two crests run out from each tap */
        const float a = v->hit[i].a, at = 199 * v->hit[i].u, r = 200 * v->hit[i].r;
        if (a > 0.04f) for (x = 0; x < 200; x++) { float d = ab(ab((float)x - at) - r) * 0.16f; if (d < 2) { d = 1 - 0.25f * d * d; pr[x] = td_min(1.3f, pr[x] + 0.8f * a * d * d); } }
    }
    for (i = 0; i < 13; i++) {
        float base = 64 + 7.6f * (float)i, c = ((float)i - 6) * 0.27f, rw = 1 / (1 + c * c), py = base;
        if (off_strip(base - 62, base + 5)) continue;
        for (x = 0; x < 200; x++) {
            float yy = base - rw * pr[x] * 44 - (0.7f + 2.6f * rw * pr[x]) * td_sin((float)x * 0.017f + (float)i * 0.19f + sc_t * (0.10f + 0.013f * (float)i));
            for (y = (int)(yy + 1) < sc_y0 ? sc_y0 : (int)(yy + 1); y <= (int)base + 3 && y < sc_y0 + sc_h; y++) { int k = y * 256 / 240; dot(20 + x, y, TH.bg0.r + ((TH.bg1.r - TH.bg0.r) * k >> 8), TH.bg0.g + ((TH.bg1.g - TH.bg0.g) * k >> 8), TH.bg0.b + ((TH.bg1.b - TH.bg0.b) * k >> 8), 246); }
            { float fc = rw * pr[x], sl = gs.g[G_LIGHT] ? yy - py : py - yy, len = 3 + 30 * fc;
              for (y = (int)(yy + 1) < sc_y0 ? sc_y0 : (int)(yy + 1); y <= (int)base + 2 && y < sc_y0 + sc_h && (float)y < yy + len; y++) if (drawn(20 + x, y)) tone(20 + x, y, (1 - ((float)y - yy) / len) * (0.30f + 0.55f * fc + 0.55f * td_max(-0.6f, td_min(0.8f, sl))), TH.ink); }
            if (x) pen((float)(19 + x), py, (float)(20 + x), yy, 0.1f + 0.35f * rw * td_min(1, pr[x]), TH.ink, 125 + (int)(130 * rw * td_min(1, 0.3f + pr[x])));
            py = yy;
        }
    }
}
static void pic_voice(void)                       /* a voice print: fine strokes either side of a line */
{
    const td_view_t *v = td_view();
    int i;
    for (i = 0; i < 67; i++) {
        float q = (float)i * (11.0f / 66), f, h, x = 21 + 3 * (float)i, n = (float)NZ[i * 13 + 5] * (1.0f / 255);
        int b = (int)q; if (b > 10) b = 10; f = q - (float)b; f = f * f * (3 - 2 * f);
        h = td_min(1, v->voc[b]) * (1 - f) + td_min(1, v->voc[b + 1]) * f;
        h = 1.5f + 58 * h * (0.62f + 0.38f * n + 0.10f * td_sin(sc_t * 0.7f + n * 3));
        { int X, Y; for (X = (int)x; X < (int)x + 3; X++) for (Y = 103 - (int)(h * 1.35f) < sc_y0 ? sc_y0 : 103 - (int)(h * 1.35f); Y < 103 + (int)(h * 1.2f) && Y < sc_y0 + sc_h; Y++) if (speck(X, Y)) tone(X, Y, 0.42f * (1 - ab((float)Y - 103) / (h * 1.35f + 1)), TH.ink); }
        pen(x, 103 - h, x, 103 + h * 0.86f, 0.1f + 0.4f * n * (h > 6), i % 6 == 3 ? TH.loop[0] : TH.ink, 120 + (int)(120 * n));
    }
}
static void pic_spec(void)                        /* the partials: a plucked line each, its overtones bowed above it */
{
    const td_view_t *v = td_view();
    int i;
    pen(14, 150, 226, 150, 0.1f, TH.ink, 120);
    for (i = 0; i <= 8; i++) pen(16 + 26 * (float)i, 150, 16 + 26 * (float)i, 155, 0.05f, TH.dim, 200);
    for (i = 0; i < TD_PARTIALS; i++) {
        float a = td_min(1, rt(v->part_amp[i]) * 1.7f), f = v->part_hz[i], l = 0, x, h;
        if (a < 0.02f || f < 30) continue;
        while (f >= 80) { f *= 0.5f; l += 1; }
        x = 16 + 27 * (l + f / 40 - 1); if (x > 226) x = 226;
        h = 104 * a;
        { int X, Y; for (X = (int)x + 1; X < (int)(x + 6 + 20 * a) && X < 232; X++) for (Y = (int)(150 - h) < sc_y0 ? sc_y0 : (int)(150 - h); Y < 150 && Y < sc_y0 + sc_h; Y++) if (speck(X, Y)) { float q = 1 - ((float)X - x) / (6 + 20 * a); tone(X, Y, 0.62f * q * q, TH.ink); } }
        pen(x, 150, x, 150 - h, 0.15f + 0.5f * a, TH.ink, 120 + (int)(136 * a)); pen(x, 152, x, 152 + 0.16f * h, 0.05f, TH.ink, 70);
        pen(x - 2 - 3 * a, 150 - h, x + 3 + 3 * a, 150 - h, 0.35f, TH.loop[0], 120 + (int)(136 * a));
    }
}
static void pic_space(void)                       /* rings going out across a floor */
{
    const td_view_t *v = td_view();
    float pk1 = td_min(1, v->out_peak), sz = (float)eff[P_RSIZE] / 127, mx = (float)eff[P_RMIX] / 127;
    int i;
    { int x, y; float R = 52 + 62 * sz, fl = sc_t * 0.09f * 9;
      for (y = 62 < sc_y0 ? sc_y0 : 62; y < 168 && y < sc_y0 + sc_h; y++) for (x = 6; x < 234; x++) if (drawn(x, y)) {
          float dx = (float)x - 120, dy = ((float)y - 112) * 2.38f, d = rt(dx * dx + dy * dy), q = (d - 8) / (R - 8), f;
          if (q < 0 || q >= 1) continue;
          f = td_sin(q * 9 - fl + (gs.g[G_LIGHT] ? 0.5f : 0)) * (-0.6f * dx - 0.8f * dy) / (d + 1);           /* lit on the side that faces the light */
          tone(x, y, (1 - q) * (0.20f + 0.75f * mx * f + 0.3f * mx), TH.ink); } }
    for (i = 0; i < 9; i++) { float q = sc_t * 0.09f + (float)i * (1.0f / 9), k; q -= (float)(int)q; k = td_min(1, q * 8) * (1 - q); arc(120, 112, 8 + q * (44 + 62 * sz), 0.42f, 0, 1, 1 + 3 * pk1 * (1 - q), (float)i * 0.37f + sc_t * 0.03f, 0.05f + 0.7f * k * mx, TH.ink, (int)(k * (90 + 160 * mx))); }
    pen(120, 112, 120, 104 - 54 * pk1, 0.3f, TH.ink, 220); pen(116, 104 - 54 * pk1, 125, 104 - 54 * pk1, 0.35f, TH.loop[0], 256);
}
static void tie(float x0, float y0, float x1, float y1, col_t c, int alpha, float bow)     /* a slack thread between two steps */
{
    float px = x0, py = y0, dx = x1 - x0, dy = y1 - y0;
    int n;
    if (off_strip(td_min(y0, y1) - 14, td_max(y0, y1) + 14)) return;
    for (n = 1; n <= 8; n++) { float u = (float)n * 0.125f, b = 4 * u * (1 - u) * bow, x = x0 + dx * u - dy * b, y = y0 + dy * u + dx * b; pen(px, py, x, y, 0.1f, c, alpha); px = x; py = y; }
}
static void pic_seq(void)                         /* sixteen strokes, each as tall as its note is high */
{
    int i, m = P[P_SQMODE], to;
#define SX(i) (48.0f + 48.0f * (float)((i) & 3))
#define SY(i) (52.0f + 36.0f * (float)((i) >> 2))
    if (m == 2) for (i = 0; i < P[P_SQLEN]; i++) { to = STEP[i].a ? STEP[i].a - 1 : (i + 1) % P[P_SQLEN]; if (to != i) tie(SX(i), SY(i), SX(to), SY(to), TH.ink, STEP[i].a ? 210 : 70, 0.14f); if (STEP[i].b && STEP[i].b - 1 != i) tie(SX(i), SY(i), SX(STEP[i].b - 1), SY(STEP[i].b - 1), TH.loop[0], 200, -0.14f); }
    for (i = 0; i < 16; i++) {
        float x = SX(i), y = SY(i), h = 5.0f + 0.5f * (float)clamp(STEP[i].note + 4, 0, 24);
        int now = Q_.playing && i == Q_.pos;
        if (i >= P[P_SQLEN]) { spot(x, y, 0.3f, TH.dim, 130); continue; }
        if (now) solid(x, y, 12, 1, 0.9f, TH.loop[0]); else if (STEP[i].on) cast(x + 7, y + 2, 8, h + 2, 0.60f);
        if (now) arc(x, y, 13, 1, 0, 1, 1.4f, sc_t * 0.3f, 0.5f, TH.loop[0], 256);
        if (STEP[i].on) { pen(x, y - h, x, y + h, now ? 1.3f : 0.55f, now ? TH.loop[0] : TH.ink, 250); pen(x + 3, y - h + 3, x + 3, y + h - 2, 0.05f, TH.ink, 110); } else pen(x - 3, y, x + 4, y, 0.15f, now ? TH.loop[0] : TH.ink, 150);
        if (i == ui.step) { pen(x - 13, y + 15, x + 14, y + 15, 0.4f, TH.ink, 256); }
    }
    if (m == 4) for (i = 0; i < 8; i++) { int on = STEP[ui.step].byte >> (7 - i) & 1, hot = Q_.playing && (Q_.out >> (7 - i) & 1); float y = 48 + 15.0f * (float)i; pen(on ? 214.0f : 221.0f, y, 227, y, on ? 0.8f : 0.1f, hot ? TH.loop[0] : TH.ink, on ? 250 : 130); }
}
static void pic_set(void)
{
    static const char *const BT[] = {"OFF", "MIDI READY", "MIDI CONNECTED"}, *const BI[] = {"OFF", "AUDIO READY", "FIND TENDRIL", "CONNECTED", "SOUND IN"};
    char t[24];
    int bat = plat_battery(), i, y = 46;
    static uint32_t cpu, at; if (plat_ms() - at > 500u) { at = plat_ms(); cpu = plat_cpu_pct(); }
#define LINE(a, b) do { label(28, y, &FONT_S, a, TH.dim); label(212 - text_w(&FONT_S, b), y, &FONT_S, b, TH.ink); pen(28, (float)y + 19, 212, (float)y + 19, 0.05f, TH.dim, 90); y += 25; } while (0)
    t[0] = 0;
    if (bat < 0) cat(t, "READING"); else if (bat == 4) cat(t, "ON USB"); else { static const char *const L[] = {"ALMOST EMPTY", "LOW", "HALF", "FULL"}; cat(t, L[bat]); }
    LINE("BATTERY", t);
    LINE("BLUETOOTH", gs.g[G_BLE] == 2 ? BI[bt_in_state()] : BT[!gs.g[G_BLE] ? 0 : plat_ble_connected() ? 2 : 1]);
    LINE("USB", plat_usb_host_state() == USBH_CONNECTED ? "CONNECTED" : plat_usb_host_state() == USBH_LOOKING ? "LOOKING" : plat_usb_session() ? "COMPUTER" : "NOTHING");
    num(t, (int)cpu); cat(t, "%"); LINE("WORK", t);
    num(t, (int)plat_xruns()); LINE("DROPOUTS", t);
    (void)i;
}

static void pic_list(void)                        /* the patches around one; saving, the one to be written shows its new name */
{
    int i, j, y = 42, top = clamp(ui.slot - 2, 0, NPATCH - 5);
    char t[8], c[2] = {0, 0};
    for (i = 0; i < 5; i++, y += 27) {
        const int me = top + i == ui.slot;
        const col_t k = me ? TH.ink : TH.dim;
        int x = 54;
        num(t, top + i + 1); label(40 - text_w(&FONT_S, t), y, &FONT_S, t, k);
        if (!me || !ui.saving) label(x, y, &FONT_S, ui.near[i], k);
        else for (j = 0; j < 12; j++) {            /* letter by letter, a stroke under the one being changed */
            int w; c[0] = ui.name[j] ? ui.name[j] : ' '; w = text_w(&FONT_S, c); if (c[0] == ' ' && w < 7) w = 7;
            label(x, y, &FONT_S, c, k);
            if (j == ui.cur) pen((float)x, (float)y + 19, (float)(x + w - 1), (float)y + 19, 0.7f, TH.loop[0], 256);
            x += w + 1;
        }
        if (me) pen(14, (float)y + 2, 14, (float)y + 17, 0.8f, TH.loop[0], 256);
        else pen(54, (float)y + 21, 226, (float)y + 21, 0.05f, TH.dim, 60);
    }
}
static void header(void)
{
    int b = plat_battery(), x = 214, i;
    if (sc_y0 > 28) return;
    if (plat_ms() < ui.msg_until) { label(14, 9, &FONT_S, ui.msg[0], TH.ink); label(14 + text_w(&FONT_S, ui.msg[0]) + 7, 9, &FONT_S, ui.msg[1], TH.dim); }
    else if (ui.saving) { label(14, 9, &FONT_S, "SAVE", TH.ink); label(14 + text_w(&FONT_S, "SAVE") + 8, 9, &FONT_S, "AGAIN TO KEEP", TH.dim); }
    else { label(14, 9, &FONT_S, PAGE[ui.page].name, TH.ink); label(14 + text_w(&FONT_S, PAGE[ui.page].name) + 8, 9, &FONT_S, pname, TH.dim); }
    if (b >= 0) {                                 /* the battery: three strokes, as many full ones as it has left; purple on USB power, red when nearly empty */
        col_t c = b == 4 ? TH.loop[0] : b == 0 ? TH.rec : TH.ink;
        for (i = 0; i < 3; i++) { int f = i < (b == 4 ? 3 : b) || (b == 0 && i == 0 && (plat_ms() >> 9 & 1u)); pen((float)(x + 4 * i), f ? 12 : 20, (float)(x + 4 * i), 22, f ? 0.5f : 0.1f, c, f ? 250 : 150); }
        x -= 13;
    }
    if (gs.g[G_BLE] == 2 ? bt_in_state() >= BT_IN_CONNECTED : gs.g[G_BLE] && plat_ble_connected()) { arc((float)x, 17, 3.4f, 1, 0.05f, 0.4f, 0, 0, 0.3f, TH.ink, 240); spot((float)x, 17, 0.8f, TH.ink, 250); x -= 13; }
    if (td_frozen()) { pen((float)x - 2, 13, (float)x - 2, 22, 0.4f, TH.ink, 240); pen((float)x + 2, 13, (float)x + 2, 22, 0.4f, TH.ink, 240); x -= 13; }
    if (mo_rec || mo_count()) {                   /* purple, a wave: the knobs, being recorded (it blinks) or looping */
        int a = mo_rec && (plat_ms() >> 7 & 1u) ? 70 : 256;
        for (i = -5; i < 5; i++) pen((float)x + (float)i, 17 - 3.6f * td_sin((float)i * 0.1f), (float)x + (float)i + 1, 17 - 3.6f * td_sin((float)(i + 1) * 0.1f), mo_rec ? 0.7f : 0.3f, TH.loop[0], a);
        x -= 16;
    }
    if (!td_frozen() || snd_wait) {               /* red, a dot and its word: sound goes in (hollow: waiting for some) */
        if (snd_wait) arc((float)x, 17, 3.2f, 1, 0, 1, 0, 0, 0.35f, TH.rec, plat_ms() >> 9 & 1u ? 256 : 90); else spot((float)x, 17, 3.4f, TH.rec, 256);
        if (plat_ms() >= ui.msg_until && ui.page != PG_CLAY && !ui.saving) label(x - 8 - text_w(&FONT_XS, "REC"), 12, &FONT_XS, "REC", TH.rec);
    }
}
static void footer(void)
{
    const page_t *g = &PAGE[ui.page];
    int k, v, i;
    char t[24];
    if (sc_y0 + sc_h < 182) return;
    if (ui.saving) {
        static const char *const W[4] = {"PLACE", "LETTER", "CHANGE", "NAME"};
        for (k = 0; k < 4; k++) {
            if (k == 0) num(t, ui.slot + 1); else if (k == 1) num(t, ui.cur + 1); else if (k == 2) { t[0] = ui.name[ui.cur] > ' ' ? ui.name[ui.cur] : '-'; t[1] = 0; } else { t[0] = 0; cat(t, "CLEAR"); }
            label(14 + 56 * k, 190, &FONT_XS, W[k], TH.dim); label(14 + 56 * k, 206, &FONT_S, t, TH.ink);
        }
        return;
    }
    for (k = 0; k < 4; k++) {
        const param_t *p = item(g->it[ui.row][k], &v);
        int x = 14 + 56 * k, q = item_param(g->it[ui.row][k]);
        float u, e;
        if (!p) continue;
        label(x, 184, &FONT_XS, p->name, TH.dim);
        value_text(p, v, t);
        label(x, 200, text_w(&FONT_S, t) > 52 ? &FONT_XS : &FONT_S, t, TH.ink);
        u = (float)(v - p->lo) / (float)(p->hi - p->lo);                       /* a hairline rule, inked as far as the value */
        { int hot = plat_ms() - ui.turned[k] < 500u; float X = (float)x + 1, z = p->lo < 0 ? (float)(-p->lo) / (float)(p->hi - p->lo) : 0;
          pen(X, 227, X + 42, 227, 0.05f, TH.ink, 80); pen(X + 42 * td_min(z, u), 227, X + 42 * td_max(z, u), 227, 0.45f, hot ? TH.loop[0] : TH.ink, 240); pen(X + 42 * u, hot ? 220 : 223, X + 42 * u, 231, 0.35f, hot ? TH.loop[0] : TH.ink, 256);
          if (q >= 0 && mo_find(q)) { e = (float)(eff[q] - p->lo) / (float)(p->hi - p->lo); pen(X + 42 * e, 229, X + 42 * e, 235, 0.5f, TH.loop[0], 256); } }
    }
    for (i = 0; g->rows > 1 && i < g->rows; i++) pen(i == ui.row ? 229.0f : 232.0f, (float)(190 + 7 * i), 236, (float)(190 + 7 * i), i == ui.row ? 0.5f : 0.05f, TH.ink, i == ui.row ? 250 : 130);
}
static void screen_draw(void)
{
    int y, x, pg = ui.page;
    theme(); paper_make();
    sc_t = (float)(plat_ms() % 1000000u) * 0.001f;
    if (pg == PG_CLAY) { fibre_shape(102, 30, 120); }
    else if (pg == PG_GRAIN) { pod_shape(); }
    for (sc_y0 = 0; sc_y0 < 240; sc_y0 += SH) {
        cv_begin(240, SH, 0);
        sc_h = SH;
        for (y = 0; y < SH; y++) {
            int k = (sc_y0 + y) * 256 / 240, r = TH.bg0.r + ((TH.bg1.r - TH.bg0.r) * k >> 8), g = TH.bg0.g + ((TH.bg1.g - TH.bg0.g) * k >> 8), b = TH.bg0.b + ((TH.bg1.b - TH.bg0.b) * k >> 8);
            for (x = 0; x < 240; x++) {
                int m = NZ[(((sc_y0 + y) >> 2) & 31) * 32 + ((x >> 2) & 31)] - 128, t = NZ[((sc_y0 + y) & 31) * 32 + ((x + (sc_y0 + y) / 32 * 13) & 31)] - 128, q = gs.g[G_LIGHT] ? (m * 5 + t * 12) >> 8 : (m * 5 + t * 9) >> 8;
                cv_px[y * 240 + x] = dith(x, sc_y0 + y, lim(r + q), lim(g + q), lim(b + q));
            }
        }
        for (y = 0; y < 16; y++) { float fx = (float)NZ[y * 37 + 5] * 0.94f, fy = (float)NZ[y * 53 + 9] * 0.94f, a = (float)NZ[y * 29 + 2] * 0.004f, l = 5.0f + (float)(NZ[y * 41] & 7); pen(fx, fy, fx + l * td_sin(a), fy + l * td_sin(a + 0.25f), 0.05f, gs.g[G_LIGHT] ? TH.dim : TH.line, gs.g[G_LIGHT] ? 60 : 130); }
        if (ui.saving || plat_ms() < ui.list_until) pic_list();
        else switch (pg) {
        case PG_CLAY: pic_clay(); break;
        case PG_TOUCH: pic_touch(); break;
        case PG_GRAIN: pic_grain(); break;
        case PG_LOOPS: pic_loops(0); break;
        case PG_TWINE: pic_loops(1); break;
        case PG_PATH: pic_path(); break;
        case PG_WATER: pic_water(); break;
        case PG_VOICE: pic_voice(); break;
        case PG_SPEC: pic_spec(); break;
        case PG_SPACE: pic_space(); break;
        case PG_SEQ: pic_seq(); break;
        default: pic_set(); break;
        }
        header(); footer();
        cv_blit(0, (uint32_t)sc_y0);
        input();                                  /* a long frame never makes the knobs wait */
    }
}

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
    static const col_t LD[4] = {{218, 146, 92}, {172, 176, 164}, {184, 166, 152}, {160, 168, 178}}, LL[4] = {{184, 94, 40}, {92, 100, 86}, {122, 96, 80}, {84, 94, 108}};
    int i, l = gs.g[G_LIGHT];
    for (i = 0; i < 4; i++) TH.loop[i] = l ? LL[i] : LD[i];
    TH.rec = l ? (col_t){168, 50, 36} : (col_t){206, 84, 62};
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
static float LC[LAGS][240], lagn[LAGS][TD_NODES];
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
        for (h = 0; h < LAGS; h++) { const float *n = lagn[h]; LC[h][x] = cy - bend * (w[0] * n[i0] + w[1] * n[i] + w[2] * n[i + 1] + w[3] * n[i2]) + (1.5f + 1.5f * (float)h) * td_sin(u * (0.8f + 0.23f * (float)h) + sc_t * (0.05f + 0.017f * (float)h)); }
        d = lagn[1][i] + q * (lagn[1][i + 1] - lagn[1][i]);
        s = (lagn[1][i + 1] - lagn[1][i]) * (float)(TD_NODES - 1);                  /* stretched or squeezed here */
        r = thick * (0.30f + 0.85f * soft[x] * (1.0f / 255.0f)) * (1 - 0.16f * td_max(-1.2f, td_min(1.6f, s)));
        for (h = 0; h < 2; h++) { float k = 1 - ab(u - v->hand[h]) / 0.13f; if (k > 0) r *= 1 - 0.80f * k * k * (3 - 2 * k); }
        FB[x].c = LC[1][x]; FB[x].r = td_max(1.6f, r);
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
/* the tendrils: a few round stems wound about one another, sketched. Their middles, nearness and girth are worked out once a
 * picture; then each column is drawn from the nearest stem back, so the near ones hide the far. An outline searched for
 * twice, hatching round the form on its dark side (in white pencil, its light side), loose lines along the flow, and fine
 * shoots that curl, and uncurl as the tape is pulled */
#define STEMS 6
#define LOOSE 12
#define SHOOTS 4
#define SPTS 20
static struct { int16_t y; int8_t z; uint8_t r; } ST[STEMS][240];                  /* y and r in 1/16 and 1/24 of a pixel */
static struct { float x[SPTS], y[SPTS]; } SHT[SHOOTS];
static int stem_xa, stem_xb, stem_y0, stem_y1;
static inline float nz(int i) { return (float)NZ[i & 1023] * (1.0f / 255); }
static inline float nzs(float x, int row) { int i = (int)x; float f = x - (float)i; const uint8_t *n = NZ + (row & 31) * 32; return ((float)n[i & 31] + f * (float)(n[(i + 1) & 31] - n[i & 31])) * (1.0f / 255); }
static void stems_shape(int xa, int xb)
{
    int j, x, i;
    stem_xa = xa; stem_xb = xb; stem_y0 = 32767; stem_y1 = -32768;
    for (j = 0; j < STEMS; j++) {
        const float ph = (float)j * (1.0f / STEMS), k1 = 0.50f + 0.55f * nz(j * 31 + 7), o = 0.50f + 0.40f * nz(j * 17 + 3), g = 0.15f + 0.05f * (float)(j * 5 % STEMS) * (4.0f / STEMS), dr = sc_t * (0.006f + 0.002f * (float)j);
        const float *a0 = LC[j % LAGS], *a1 = LC[(j + 1) % LAGS], mx = (float)(j & 3) * 0.25f;
        for (x = xa; x < xb; x++) {
            float r = FB[x].r, t = ph + FB[x].tw * k1 + dr, w = r * g * (0.70f + 0.6f * nzs((float)x * 0.045f + (float)(j * 5), j * 3 + 1));
            ST[j][x].y = (int16_t)((a0[x] + mx * (a1[x] - a0[x]) + r * o * td_sin(t) + (nzs((float)x * 0.03f + (float)j * 3, j + 9) - 0.5f) * r * 0.5f) * 16.0f);
            ST[j][x].z = (int8_t)(100.0f * td_sin(t + 0.25f)); w = td_max(1.1f, td_min(9.0f, w)); ST[j][x].r = (uint8_t)(w * 24.0f);
            if (ST[j][x].y < stem_y0) stem_y0 = ST[j][x].y;
            if (ST[j][x].y > stem_y1) stem_y1 = ST[j][x].y;
        }
    }
    for (j = 0; j < SHOOTS; j++) {                 /* a shoot leaves along its stem, then winds up */
        int b = (j * 2 + 1) % STEMS, x0 = xa + (xb - xa) * (2 * j + 1) / (2 * SHOOTS) - 12, x1 = x0 + 8;
        float up = j & 1 ? 1.0f : -1.0f, px = (float)x0, py = (float)ST[b][x0].y * (1.0f / 16), sl = ((float)(ST[b][x1].y - ST[b][x0].y)) * (1.0f / 128), L = FB[x0].r * (2.3f + 1.3f * nz(j * 77)) * (1.0f / SPTS), a, pull = ab(LC[0][x0] - LC[3][x0]);
        float turn = up * (1.15f + 0.55f * nz(j * 91 + 4)) * (1 - 0.5f * td_min(1, pull * 0.06f)) + 0.07f * td_sin(sc_t * 0.06f + (float)j * 0.3f);
        sl = td_max(-1.5f, td_min(1.5f, sl)); a = sl * (0.159f - 0.032f * ab(sl));
        for (i = 0; i < SPTS; i++) { float e = (float)i * (1.0f / SPTS), A = a + turn * e * e * (0.25f + 0.95f * e); SHT[j].x[i] = px; SHT[j].y[i] = py; px += L * (1.35f - 0.95f * e) * td_sin(A + 0.25f); py += L * (1.35f - 0.95f * e) * td_sin(A); }
    }
}
static inline int lead(int x, int y, float press)  /* how much pencil the paper's tooth takes here: 0..256 */
{
    int a = (int)(press * 400.0f) - ((grit(x, y) * 5) >> 3) + 120;
    return a < 0 ? 0 : a > 256 ? 256 : (a * (int)(press * 256.0f + 40.0f)) >> 8;
}
static void fibre_draw(col_t c)
{
    static const uint8_t CU[17] = {0, 89, 124, 148, 169, 185, 199, 211, 222, 230, 237, 244, 248, 252, 254, 255, 255};     /* sqrt(1 - n^2), n from 1 to 0 */
    const float lit = gs.g[G_LIGHT] ? 1.0f : -1.0f;
    const int boil = (int)(sc_t * 4.0f) * (td_view()->frozen ? 0 : 7);             /* the outline is gone over again, four times a second */
    int x, j, k, y;
    if (!off_strip((float)(stem_y0 >> 4) - 24, (float)(stem_y1 >> 4) + 24)) for (x = stem_xa; x < stem_xb; x++) {
        uint8_t ord[STEMS], mask[SH];
        int n = 0, xn = x + 2 < stem_xb ? x + 2 : stem_xb - 1, xp = x - 2 > stem_xa ? x - 2 : stem_xa;
        memset(mask, 0, sizeof mask);
        for (j = 0; j < STEMS; j++) { for (k = n++; k > 0 && ST[ord[k - 1]][x].z < ST[j][x].z; k--) ord[k] = ord[k - 1]; ord[k] = (uint8_t)j; }
        for (k = 0; k < STEMS; k++) {
            float yc, r, sl, q, h, il, near, tk, w0, w1, sh0, along, far, bare;
            int y0, y1;
            j = ord[k];
            if ((ST[j][x].y >> 4) < sc_y0 - 50 || (ST[j][x].y >> 4) > sc_y0 + sc_h + 50) continue;
            yc = (float)ST[j][x].y * (1.0f / 16); r = (float)ST[j][x].r * (1.0f / 24);
            sl = (float)(ST[j][xn].y - ST[j][xp].y) / (16.0f * (float)(xn > xp ? xn - xp : 1));
            tk = rt(1 + sl * sl); h = r * tk; il = 1.0f / h; q = sl / (1 + sl * sl);
            y0 = (int)(yc - h - 1); y1 = (int)(yc + h + 2);
            if (y1 < sc_y0 || y0 >= sc_y0 + sc_h) continue;
            if (y0 < sc_y0) y0 = sc_y0;
            if (y1 > sc_y0 + sc_h - 1) y1 = sc_y0 + sc_h - 1;
            near = 0.5f + (float)ST[j][x].z * 0.005f;
            w0 = 0.42f + 0.75f * nzs((float)x * 0.10f, j * 7 + boil) * near; w1 = 0.30f + 0.55f * nzs((float)x * 0.13f, j * 5 + 11 + boil);
            sh0 = 0.55f + 1.0f * nzs((float)x * 0.07f, j * 3 + 20);
            along = 0.40f + 0.60f * near; far = 1.25f - 0.35f * near; bare = 1 - sh0 * 1.4f * far;       /* above this no hatch reaches */
            for (y = y0; y <= y1; y++) {
                float d = (float)y - yc, m = d * il * lit, am = ab(m), e, T = 0;
                if (mask[y - sc_y0]) continue;
                e = (am - 1) * r;                 /* from the edge, across the stem, in pixels */
                if (e > 1.2f) continue;
                if (e > -3.2f) { float w = m > 0 ? w0 : w1, l = w + 0.5f - ab(e + 0.25f), l2 = w1 * 0.55f + 0.35f - ab(e + 1.1f + 1.6f * w1); if (l > 0) T = td_min(1, l) * (m > 0 ? 1 : 0.72f); if (r > 2.6f && m > 0 && l2 > T) T = td_min(0.7f, l2); }
                if (am < 1) mask[y - sc_y0] = 1;
                if (am < 1 && m > bare) {
                    float cu = (float)CU[(int)((1 - am) * 16)] * (1.0f / 255), ph = ((float)x + d * q + (cu * 0.62f - m * 0.35f) * r) * (1.0f / 3.3f) + 40.0f, fr, rn, end;
                    int id = (int)ph;
                    fr = ph - (float)id; rn = nz(id * 37 + j * 211); end = 1 - sh0 * (0.55f + 0.85f * rn) * far;
                    if (m > end && rn > 0.10f) { float on = td_min(1, (m - end) * 2.2f), l = 0.20f + 0.42f * on + 0.5f - ab(fr - 0.5f - (rn - 0.5f) * 0.4f) * 3.3f; if (l > 0) { l = td_min(1, l) * (0.45f + 0.5f * on); if (l > T) T = l; } }
                    if (m > 0.35f && r > 3.0f) { float p2 = ((float)x + d * q - (cu * 0.9f + m * 0.2f) * r) * (1.0f / 4.3f) + 60.0f, l; id = (int)p2; rn = nz(id * 53 + j * 97); l = 0.62f - ab(p2 - (float)id - 0.5f) * 4.3f; if (rn > 0.45f && l > 0 && l * 0.7f > T) T = l * 0.7f; }
                }
                if (T > 0) { int a = (int)(T * (float)lead(x, y, along)); if (a > 6) dot(x, y, c.r, c.g, c.b, a); }
            }
        }
        for (j = 0; j < LOOSE; j++) {              /* loose lines: in short strokes, over the near side and under the far */
            const int b = j % STEMS;
            float f = (float)x * (0.011f + 0.012f * nz(j * 13 + 2)) + 9.0f * nz(j * 41), t, o, env, yy, sl, l;
            int i = (int)f;
            f -= (float)i;
            if (nz(i * 29 + j * 67) < 0.42f) continue;
            env = td_min(1, td_min(f * 6, (1 - f) * 2.5f)) * (0.35f + 0.45f * nz(i * 11 + j));
            t = nz(j * 7 + 1) + FB[x].tw * (0.8f + 1.1f * nz(j * 19)) ; o = j % 4 == 0 ? 2.6f : 1.25f;
            yy = (float)ST[b][x].y * (1.0f / 16) + o * (float)ST[b][x].r * (1.0f / 24) * td_sin(t);
            if (yy < (float)sc_y0 - 5 || yy > (float)(sc_y0 + sc_h) + 5) continue;
            sl = (float)(ST[b][xn].y - ST[b][xp].y) / (16.0f * (float)(xn > xp ? xn - xp : 1)); l = 0.30f + 0.5f * ab(sl);
            for (y = (int)(yy - l); y <= (int)(yy + l + 1.5f); y++) {
                float e = l + 0.5f - ab((float)y - yy);
                if (e <= 0 || y < sc_y0 || y >= sc_y0 + sc_h || (mask[y - sc_y0] && ST[b][x].z < 20)) continue;
                { int a = (int)(td_min(1, e) * (float)lead(x, y, env)); const col_t q = j == 5 ? TH.loop[0] : c; dot(x, y, q.r, q.g, q.b, a); }
            }
        }
    }
    for (j = 0; j < SHOOTS; j++) for (k = 0; k + 1 < SPTS; k++) pen(SHT[j].x[k], SHT[j].y[k], SHT[j].x[k + 1], SHT[j].y[k + 1], 0.55f - 0.022f * (float)k, c, 225 - 5 * k);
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

static void pic_clay(void) { int fz = td_view()->frozen; fibre_draw(fz ? TH.cold : TH.ink); fibre_beads(); pins(); }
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
        FB[x].tw = ((float)x - 120) * (0.016f - 0.011f * (float)eff[P_SIZE] / 127.0f) + turn; { int h; for (h = 0; h < LAGS; h++) LC[h][x] = 120; }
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
    fibre_draw(TH.ink);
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
static void label(int x, int y, const felucca_font_t *f, const char *s, col_t c) { if (!off_strip((float)y, (float)(y + f->h))) cv_text(x, y - sc_y0, f, s, c565(c)); }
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

static void header(void)
{
    int b = plat_battery(), x = 214, i;
    if (sc_y0 > 28) return;
    if (plat_ms() < ui.msg_until) { label(14, 9, &FONT_S, ui.msg[0], TH.ink); label(14 + text_w(&FONT_S, ui.msg[0]) + 7, 9, &FONT_S, ui.msg[1], TH.dim); }
    else { label(14, 9, &FONT_S, PAGE[ui.page].name, TH.ink); label(14 + text_w(&FONT_S, PAGE[ui.page].name) + 8, 9, &FONT_S, pname, TH.dim); }
    if (b >= 0) {                                 /* the battery: three strokes, as many full ones as it has left; copper on USB power, rust when nearly empty */
        col_t c = b == 4 ? TH.loop[0] : b == 0 ? TH.rec : TH.ink;
        for (i = 0; i < 3; i++) { int f = i < (b == 4 ? 3 : b) || (b == 0 && i == 0 && (plat_ms() >> 9 & 1u)); pen((float)(x + 4 * i), f ? 12 : 20, (float)(x + 4 * i), 22, f ? 0.5f : 0.1f, c, f ? 250 : 150); }
        x -= 13;
    }
    if (gs.g[G_BLE] == 2 ? bt_in_state() >= BT_IN_CONNECTED : gs.g[G_BLE] && plat_ble_connected()) { arc((float)x, 17, 3.4f, 1, 0.05f, 0.4f, 0, 0, 0.3f, TH.ink, 240); spot((float)x, 17, 0.8f, TH.ink, 250); x -= 13; }
    if (td_frozen()) { pen((float)x - 2, 13, (float)x - 2, 22, 0.4f, TH.ink, 240); pen((float)x + 2, 13, (float)x + 2, 22, 0.4f, TH.ink, 240); x -= 13; }
    if (mo_rec) spot((float)x, 17, 3, TH.rec, plat_ms() >> 8 & 1u ? 256 : 120); else if (mo_count()) arc((float)x, 17, 3.4f, 1, 0.1f, 0.8f, 0, 0, 0.35f, TH.rec, 250);
}
static void footer(void)
{
    const page_t *g = &PAGE[ui.page];
    int k, v, i;
    char t[24];
    if (sc_y0 + sc_h < 182) return;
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
          if (q >= 0 && mo_find(q)) { e = (float)(eff[q] - p->lo) / (float)(p->hi - p->lo); pen(X + 42 * e, 229, X + 42 * e, 235, 0.5f, TH.rec, 256); } }
    }
    for (i = 0; g->rows > 1 && i < g->rows; i++) pen(i == ui.row ? 229.0f : 232.0f, (float)(190 + 7 * i), 236, (float)(190 + 7 * i), i == ui.row ? 0.5f : 0.05f, TH.ink, i == ui.row ? 250 : 130);
}
static void screen_draw(void)
{
    int y, x, pg = ui.page;
    theme(); paper_make();
    sc_t = (float)(plat_ms() % 1000000u) * 0.001f;
    if (pg == PG_CLAY) { fibre_shape(102, 30, 120); stems_shape(0, 240); }
    else if (pg == PG_GRAIN) { pod_shape(); stems_shape(24, 217); }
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
        switch (pg) {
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

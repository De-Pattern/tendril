/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* The screen: one lit object a page, drawn in ink, on an empty ground. Light falls from the upper left. Everything
 * is drawn into a strip of 48 rows, five times a frame (sc_y0: the strip's first row), to keep the RAM for sound. */
#pragma once
typedef struct { int r, g, b; } col_t;
static struct { col_t bg0, bg1, ink, dim, line, fib, cold, pin, loop[4]; int shade; } TH;
static int sc_y0, sc_h;
static float sc_t;
#define SH 48

static void theme(void)
{
    static const col_t LD[4] = {{224, 142, 80}, {148, 170, 142}, {188, 84, 66}, {146, 162, 184}}, LL[4] = {{190, 96, 36}, {84, 112, 84}, {158, 52, 40}, {76, 94, 124}};
    int i, l = gs.g[G_LIGHT];
    for (i = 0; i < 4; i++) TH.loop[i] = l ? LL[i] : LD[i];
    if (l) { TH.bg0 = (col_t){238, 234, 226}; TH.bg1 = (col_t){214, 207, 195}; TH.ink = (col_t){38, 34, 30}; TH.dim = (col_t){132, 124, 114}; TH.line = (col_t){196, 188, 176}; TH.fib = (col_t){150, 138, 122}; TH.cold = (col_t){92, 102, 110}; TH.pin = (col_t){120, 112, 104}; TH.shade = 90; }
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
static inline void lit(int x, int y, col_t c, float k, float spec, int a)   /* k: how lit, 1 as the colour is */
{
    int q = (int)(k * 256.0f), s = (int)(spec * 255.0f);
    dot(x, y, lim((c.r * q >> 8) + s), lim((c.g * q >> 8) + s), lim((c.b * q >> 8) + s), a);
}
static inline float rt(float x) { union { float f; uint32_t i; } u; if (x <= 0) return 0; u.f = x; u.i = 0x5F375A86u - (u.i >> 1); u.f *= 1.5f - 0.5f * x * u.f * u.f; return x * u.f; }
static inline float ab(float x) { return x < 0 ? -x : x; }
static int off_strip(float y0, float y1) { return y1 < (float)sc_y0 || y0 >= (float)(sc_y0 + sc_h); }

static void shadow(float cx, float cy, float rx, float ry, float k)
{
    int x, y;
    if (off_strip(cy - ry, cy + ry)) return;
    for (y = (int)(cy - ry) < sc_y0 ? sc_y0 : (int)(cy - ry); y <= (int)(cy + ry) && y < sc_y0 + sc_h; y++)
        for (x = (int)(cx - rx); x <= (int)(cx + rx); x++) {
            float dx = ((float)x - cx) / rx, dy = ((float)y - cy) / ry, d = 1 - dx * dx - dy * dy;
            if (d > 0) dot(x, y, 0, 0, 0, (int)(d * d * k * (float)TH.shade));
        }
}
static void ball(float cx, float cy, float r, col_t c, float glow)
{
    int x, y;
    if (r < 0.6f || off_strip(cy - r - 1, cy + r + 1)) return;
    for (y = (int)(cy - r - 1) < sc_y0 ? sc_y0 : (int)(cy - r - 1); y <= (int)(cy + r + 1) && y < sc_y0 + sc_h; y++)
        for (x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
            float dx = ((float)x - cx) / r, dy = ((float)y - cy) / r, d = dx * dx + dy * dy, z, k, s;
            int a = 256;
            if (d >= 1) { a = (int)((1 - (rt(d) - 1) * r) * 256.0f); if (a <= 0) continue; d = 1; }
            z = rt(1 - d);
            k = 0.38f + 0.62f * td_max(0, -0.45f * dx - 0.6f * dy + 0.66f * z) + glow;
            s = td_max(0, 1 - 9 * ((dx + 0.36f) * (dx + 0.36f) + (dy + 0.42f) * (dy + 0.42f)));
            lit(x, y, c, k, s * s * 0.5f, a);
        }
}
static void rod(float x0, float y0, float x1, float y1, float r, col_t c, int alpha)   /* a round stick between two points */
{
    float dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy + 0.001f, lo = td_min(y0, y1) - r - 1, hi = td_max(y0, y1) + r + 1, xl = td_min(x0, x1) - r - 1, xh = td_max(x0, x1) + r + 1, iL = 1.0f / L2;
    int x, y;
    if (off_strip(lo, hi)) return;
    for (y = (int)lo < sc_y0 ? sc_y0 : (int)lo; y <= (int)hi && y < sc_y0 + sc_h; y++)
        for (x = xl < 0 ? 0 : (int)xl; x <= (int)xh && x < 240; x++) {
            float px = (float)x - x0, py = (float)y - y0, t = td_max(0, td_min(1, (px * dx + py * dy) * iL)), ex = px - t * dx, ey = py - t * dy, d = rt(ex * ex + ey * ey), z;
            int a = (int)((r + 0.5f - d) * 256.0f);
            if (a <= 0) continue;
            if (a > 256) a = 256;
            z = td_max(0, 1 - d * d / (r * r + 0.01f));
            lit(x, y, c, r < 1.2f ? 0.9f : 0.42f + 0.5f * rt(z) + 0.3f * td_max(0, -(0.5f * ex + 0.7f * ey) / r), r < 2 ? 0 : z * z * z * 0.12f, a * alpha >> 8);
        }
}
static void hoop(float cx, float cy, float R, float r, col_t c, float glow)   /* a ring of round stock */
{
    int x, y;
    if (off_strip(cy - R - r - 1, cy + R + r + 1)) return;
    for (y = (int)(cy - R - r - 1) < sc_y0 ? sc_y0 : (int)(cy - R - r - 1); y <= (int)(cy + R + r + 1) && y < sc_y0 + sc_h; y++)
        for (x = (int)(cx - R - r - 1); x <= (int)(cx + R + r + 1); x++) {
            float dx = (float)x - cx, dy = (float)y - cy, d2 = dx * dx + dy * dy, d, q, z;
            int a;
            if (d2 > (R + r + 1) * (R + r + 1) || d2 < (R - r - 1) * (R - r - 1)) continue;
            d = rt(d2); q = (d - R) / r;
            a = (int)((r + 0.5f - ab(d - R)) * 256.0f);
            if (a <= 0) continue;
            z = rt(td_max(0, 1 - q * q));
            q = -q * (0.5f * dx + 0.72f * dy) / (d + 0.01f);
            lit(x, y, c, 0.36f + 0.5f * z + 0.45f * q + glow, td_max(0, q + z - 1.15f) * 0.5f, a);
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
/* wet ink on paper: strands that swell and thin like a quill's line, blots that open and soak away where a hand has just
 * moved, runs that fall from them and dry */
static uint8_t NZ[32 * 32];
static float wet[240];
#define RUNS 10
static struct { float x, y, len, to, r, dry; uint8_t on, s; } run[RUNS];
static uint32_t ink_rnd = 2463534242u;
static uint32_t irnd(void) { ink_rnd ^= ink_rnd << 13; ink_rnd ^= ink_rnd >> 17; ink_rnd ^= ink_rnd << 5; return ink_rnd; }
static inline int grit(int x, int y) { return NZ[(y & 31) * 32 + (x & 31)] + NZ[(((y * 3) >> 2) + 11 & 31) * 32 + (((x * 5) >> 3) + 7 & 31)]; }   /* 0..510, blotchy */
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
static void ink_step(void)
{
    static float was[2];
    static uint32_t at;
    const td_view_t *v = td_view();
    uint32_t now = plat_ms();
    float dt = td_min(0.1f, (float)(now - at) * 0.001f);
    int i, h, x;
    at = now;
    for (x = 0; x < 240; x++) wet[x] *= 1 - 0.9f * dt;
    for (h = 0; h < 2; h++) {
        float m = ab(v->hand[h] - was[h]), c = v->hand[h] * 239.0f;
        was[h] = v->hand[h];
        if (m < 0.002f || v->frozen) continue;
        for (x = clamp((int)c - 26, 0, 239); x <= clamp((int)c + 26, 0, 239); x++) { float w = 1 - ab((float)x - c) / 26.0f; wet[x] = td_min(1, wet[x] + w * m * 9.0f); }
        if ((irnd() & 1023u) < (uint32_t)(td_min(0.6f, m * 14.0f) * 1024.0f)) for (i = 0; i < RUNS; i++) if (!run[i].on) {   /* too much ink: it runs */
            run[i].on = 1; run[i].s = (uint8_t)irnd(); run[i].x = td_max(3, td_min(236, c + (float)(irnd() & 31u) - 16.0f)); run[i].y = -1; run[i].len = 0;
            run[i].to = 10.0f + (float)(irnd() & 31u) + 130.0f * td_min(0.2f, m); run[i].r = 1.0f + (float)(irnd() & 7u) * 0.16f; run[i].dry = 0; break;
        }
    }
    for (i = 0; i < RUNS; i++) if (run[i].on) {
        run[i].y = FB[(int)run[i].x].c + FB[(int)run[i].x].r - 1;
        run[i].len += (run[i].to - run[i].len) * 1.5f * dt;
        if (!v->frozen) run[i].dry += dt * 0.28f;                               /* frozen, the ink stays where it was caught */
        if (run[i].dry > 1) run[i].on = 0;
    }
}
static void blot(float cx, float cy, float r, col_t c, int alpha)   /* flat, its edge eaten by the paper */
{
    int x, y;
    if (off_strip(cy - r - 2, cy + r + 2)) return;
    for (y = (int)(cy - r - 2) < sc_y0 ? sc_y0 : (int)(cy - r - 2); y <= (int)(cy + r + 2) && y < sc_y0 + sc_h; y++) for (x = (int)(cx - r - 2); x <= (int)(cx + r + 2); x++) {
        float dx = (float)x - cx, dy = (float)y - cy, e = r - rt(dx * dx + dy * dy) + ((float)grit(x, y) - 255.0f) * 0.006f * r;
        int a = (int)(e * 220.0f) + 128;
        if (a > 0) dot(x, y, c.r, c.g, c.b, (a > 256 ? 256 : a) * alpha >> 8);
    }
}
static void ink_runs(void)
{
    int i, x, y;
    for (i = 0; i < RUNS; i++) if (run[i].on) {
        float y0 = run[i].y, y1 = y0 + run[i].len, r = run[i].r, il = 1.0f / (run[i].len + 1);
        int al = (int)(256.0f * td_min(1, (1 - run[i].dry) * 2.5f));
        if (off_strip(y0 - 3, y1 + 2 * r)) continue;
        for (y = (int)y0 < sc_y0 ? sc_y0 : (int)y0; y < (int)y1 && y < sc_y0 + sc_h; y++) {
            float q = ((float)y - y0) * il, w = 0.3f + 1.1f * (1 - q) * (1 - q) * (1 - q) * td_min(1, il * 30.0f) + 0.45f * r * q * q, c = run[i].x + ((float)grit(run[i].s, y >> 1) - 255.0f) * 0.0035f;
            for (x = (int)(c - w - 1); x <= (int)(c + w + 1); x++) { int a = (int)((w + 0.5f - ab((float)x - c)) * 256.0f); if (a > 0) dot(x, y, TH.ink.r, TH.ink.g, TH.ink.b, (a > 256 ? 256 : a) * al >> 8); }
        }
        blot(run[i].x, y1, r, TH.ink, al);
        blot(run[i].x + 3, y0 - 2, 5.0f + 17.0f * run[i].dry, TH.ink, (int)(62.0f * (1 - run[i].dry)));
    }
}
#define STRANDS 22
static void fibre_draw(int xa, int xb, col_t c, float gloss)
{
    int j, x, y;
    (void)gloss;
    ink_runs();
    for (j = 0; j < STRANDS; j++) {               /* each strand: a line round the bundle, darker as it comes to the front */
        const float ph = (float)j * (1.0f / STRANDS), k1 = 0.55f + 0.9f * (float)NZ[j * 31 + 7] * (1.0f / 255), out = (j % 5 == 0 ? 1.35f : 0.35f + 0.65f * (float)NZ[j * 17 + 3] * (1.0f / 255));
        const float *a0 = LC[j % LAGS], *a1 = LC[(j + 1) % LAGS];
        const float mx = (float)(j & 7) * (1.0f / 8), dr = sc_t * (0.008f + 0.003f * (float)(j % 7));
        const int acc = j % 11 == 4;              /* (two of them carry a little colour) */
        float py = 0;
        for (x = xa; x < xb; x++) {
            float r = FB[x].r, t = ph + FB[x].tw * k1 + dr, yy, sl, w, z, al, e;
            int a, y0, y1, g;
            yy = a0[x] + mx * (a1[x] - a0[x]) + r * out * td_sin(t);
            sl = x > xa ? ab(yy - py) : 0; py = yy;
            if (yy + 6 + sl < (float)sc_y0 || yy - 6 - sl > (float)(sc_y0 + sc_h)) continue;
            z = 0.5f + 0.5f * td_sin(t + 0.25f);  /* 0 behind, 1 in front */
            g = NZ[((j * 5 + (x >> 5)) & 31) * 32 + ((x >> 1) & 31)];
            w = (0.28f + 0.85f * z * z) * (0.55f + (float)g * 0.0042f) * (1 + 1.1f * wet[x]);
            if (sl > 5) sl = 5;
            w *= 1 + 0.55f * sl;                  /* (as thick across a steep stroke as along a flat one) */
            al = (0.16f + 0.84f * z * z) * (out > 1.2f ? 0.55f : 1) * (0.72f + (float)g * 0.0012f);
            y0 = (int)(yy - w - 1); y1 = (int)(yy + w + 1.5f);
            if (y0 < sc_y0) y0 = sc_y0;
            for (y = y0; y <= y1 && y < sc_y0 + sc_h; y++) {
                e = w + 0.5f - ab((float)y - yy);
                if (e <= 0) continue;
                a = (int)((e > 1 ? 1 : e) * al * 256.0f);
                if (acc) dot(x, y, TH.loop[0].r, TH.loop[0].g, TH.loop[0].b, a); else dot(x, y, c.r, c.g, c.b, a);
            }
        }
    }
}
static void fibre_beads(float scale)
{
    const td_view_t *v = td_view();
    int i;
    for (i = 0; i < TD_GRAINS; i++) if (v->grain[i].on && v->grain[i].u >= 0 && v->grain[i].u < 1) {
        int x = (int)(v->grain[i].u * 239.0f);
        float a = td_min(1, v->grain[i].amp * 5.0f);
        ball((float)x, FB[x].c + td_max(-1, td_min(1, v->grain[i].pan * 9.0f)) * FB[x].r * 0.72f, (0.9f + 2.1f * a) * scale, TH.loop[v->grain[i].loop & 3], 0.35f * a);
    }
}
static void pins(void)                            /* the hands: two pairs of points, the strands drawn together between them */
{
    const td_view_t *v = td_view();
    int h;
    for (h = 0; h < 2; h++) {
        int x = (int)(v->hand[h] * 239.0f);
        float c, r;
        x = clamp(x, 0, 239); c = FB[x].c; r = FB[x].r;
        rod((float)x, c - r - 26, (float)x, c - r - 9, 0.35f, TH.ink, 130); rod((float)x, c + r + 9, (float)x, c + r + 26, 0.35f, TH.ink, 130);
        ball((float)x, c - r - 6, 2.6f, TH.ink, 0.5f); ball((float)x, c + r + 6, 2.6f, TH.ink, 0.5f);
    }
}

static void pic_clay(void) { int fz = td_view()->frozen; fibre_draw(0, 240, fz ? TH.cold : TH.ink, 0); fibre_beads(1); pins(); }
static void pic_touch(void)                       /* five reeds: what each gesture does to one */
{
    int i, k;
    for (i = 0; i < 5; i++) {
        float a = td_min(1, ((float)eff[P_FLUTTER + i] + extra[P_FLUTTER + i]) / 127.0f), x = 40.0f + 40.0f * (float)i, px = x, py = 168;
        float r = 3.6f + (i == 1 ? 6 * a : 0);
        shadow(x, 169, 15, 4, 0.9f);
        for (k = 1; k <= 9; k++) {
            float u = (float)k / 9.0f, w, nx, ny = 168 - 112 * u * (i == 2 ? 1 - 0.25f * a : 1);
            w = i == 0 ? 7 * td_sin(sc_t * 5.0f + u) : i == 2 ? 26 * u : i == 3 ? 9 * td_sin(u * 7.0f + (float)(int)(sc_t * 14.0f) * 0.37f) : i == 4 ? 8 * td_sin(u * 2.2f - sc_t * 2.0f) : 3 * td_sin(sc_t * 0.3f + u * 0.4f);
            nx = x + w * u * (0.08f + a) + 2 * td_sin(sc_t * 0.11f + (float)i * 0.2f + u * 0.3f) * u;
            rod(px, py, nx, ny, r * (1.15f - 0.62f * u), i < 4 ? TH.loop[i] : TH.fib, 256);
            px = nx; py = ny;
        }
        ball(px, py, 3.2f + 3 * a, TH.fib, 0.3f * a);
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
    fibre_draw(24, 217, TH.ink, 0);
    for (i = 0; i < TD_GRAINS; i++) if (v->grain[i].on) { float am = td_min(1, v->grain[i].amp * 5); ball(20 + 200 * v->grain[i].u, 58 - 18 * td_max(-1, td_min(1, v->grain[i].pan * 9)), 1.5f + 5.5f * am, TH.loop[v->grain[i].loop & 3], 0.25f * am); }
}
static void pic_loops(int twine)
{
    const td_view_t *v = td_view();
    float cx[4], cy[4], R[4];
    int i, j;
    for (i = 0; i < 4; i++) { float l = (float)eff[P_L0 + 6 * i + PL_LEN] / 127.0f; cx[i] = twine ? 68.0f + 104.0f * (float)(i & 1) : 33.0f + 58.0f * (float)i; cy[i] = twine ? 62.0f + 74.0f * (float)(i >> 1) : 100; R[i] = (twine ? 12 : 9) + 15 * l; }
    if (twine) for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) {
        int h = td_twine(eff[P_TWPAT], i, j);
        if (h) { float e = td_min(1, v->loop_env[j] * 5), m = td_min(1, (ab((float)eff[P_TWPHASE]) + ab((float)eff[P_TWGAIN]) + ab((float)eff[P_TWPOS])) / 64.0f), dx = cx[i] - cx[j], dy = cy[i] - cy[j], q = sc_t * 0.5f; q -= (float)(int)q;
            rod(cx[j], cy[j], cx[i], cy[i], 1.0f + 2.4f * m * e, h > 0 ? TH.fib : TH.loop[2], 70 + (int)(150 * m)); if (m > 0) ball(cx[j] + dx * q, cy[j] + dy * q, 1.5f + 3 * e * m, TH.loop[j], 0.3f); }
    }
    for (i = 0; i < 4; i++) {
        float g = td_min(1, v->loop_env[i] * 6), a = v->loop_ph[i], r = 3.4f + 2.2f * g;
        shadow(cx[i] + 3, cy[i] + R[i] * 0.35f + 9, R[i] + 8, R[i] + 4, 0.55f);
        hoop(cx[i], cy[i], R[i], r, TH.loop[i], 0.3f * g);
        ball(cx[i] + R[i] * td_sin(a), cy[i] - R[i] * td_sin(a + 0.25f), r + 2.2f, TH.fib, 0.1f + 0.3f * g);
        if (!twine && i == ui.loop) ball(cx[i], 152, 2.5f, TH.ink, 0.3f);
    }
}
static void pic_path(void)
{
    const td_view_t *v = td_view();
    float bx = 56 + 128 * v->seed_x, by = 164 - 128 * v->seed_y;
    int x, y, i;
    for (y = 34 < sc_y0 ? sc_y0 : 34; y < 170 && y < sc_y0 + sc_h; y++) for (x = 52; x < 188; x++) {   /* a shallow dish pressed into the ground */
        float dx = ((float)x - 120) / 68, dy = ((float)y - 102) / 68, q = td_max(ab(dx), ab(dy)), d = dx * dx * dx * dx + dy * dy * dy * dy, e;
        if (d >= 1 || q >= 1) continue;
        e = (dx + dy) * 0.5f * (0.25f + 0.75f * d) * td_min(1, (1 - d) * 8);
        if (e > 0) dot(x, y, 255, 250, 240, (int)(e * (gs.g[G_LIGHT] ? 200 : 54))); else dot(x, y, 0, 0, 0, (int)(-e * (gs.g[G_LIGHT] ? 110 : 240)));
    }
    for (i = 0; i < 4; i++) ball(i & 1 ? 172 : 68, i & 2 ? 50 : 154, 4 + 7 * td_min(1, v->loop_gain[i] * 1.2f), TH.loop[i], 0.1f);
    for (i = 0; i < npath; i++) { int j = (i + 1) % npath; float x0 = 56 + 128 * (float)path[i][0] / 127, y0 = 164 - 128 * (float)path[i][1] / 127; if (npath > 1) rod(x0, y0, 56 + 128 * (float)path[j][0] / 127, 164 - 128 * (float)path[j][1] / 127, 0.9f, TH.fib, 110); ball(x0, y0, 2.6f, TH.fib, 0); }
    shadow(bx + 4, by + 7, 13, 9, 1.1f);
    ball(bx, by, 9.5f, TH.fib, 0.08f);
}
static void pic_water(void)
{
    const td_view_t *v = td_view();
    int i;
    for (i = 0; i < 8; i++) { float w = td_min(1, v->water[i]), x = 24 + 27.4f * (float)i, r = 6.5f + 11 * w, y = 104 + 22 * td_sin((float)i * 0.19f + sc_t * 0.06f) - 20 * w; shadow(x, 160, r + 3, 4, 0.9f); ball(x, y, r, TH.cold, 0.3f * w); ball(x + r * 0.35f, y + r * 0.4f, r * 0.26f, TH.ink, 0); }
}
static void pic_voice(void)
{
    const td_view_t *v = td_view();
    int i;
    for (i = 0; i < 12; i++) { float w = td_min(1, v->voc[i]), x = 21 + 18 * (float)i; shadow(x, 166, 9, 4, 0.8f); rod(x, 163, x, 158 - 6 - 100 * w, 6.2f, i & 1 ? TH.fib : TH.loop[0], 256); ball(x, 152 - 100 * w, 4, TH.ink, 0.2f); }
}
static void pic_spec(void)
{
    const td_view_t *v = td_view();
    int i;
    rod(14, 164, 226, 164, 1, TH.line, 256);
    for (i = 0; i < TD_PARTIALS; i++) { float a = td_min(1, rt(v->part_amp[i]) * 1.7f), f = v->part_hz[i], l = 0, x; if (a < 0.02f || f < 30) continue; while (f >= 80) { f *= 0.5f; l += 1; } x = 16 + 27 * (l + f / 40 - 1); if (x > 226) x = 226; rod(x, 163, x + 4 * td_sin(sc_t * 0.2f + (float)i * 0.13f) * a, 160 - 104 * a, 1.5f + a, TH.fib, 256); ball(x + 4 * td_sin(sc_t * 0.2f + (float)i * 0.13f) * a, 158 - 104 * a, 2.5f + 5 * a, TH.loop[i & 3], 0.3f * a); }
}
static void pic_space(void)
{
    const td_view_t *v = td_view();
    int i;
    for (i = 3; i >= 0; i--) { float q = sc_t * 0.25f + (float)i * 0.25f; q -= (float)(int)q; hoop(120, 102, 14 + q * (18 + 44 * (float)eff[P_RSIZE] / 127), 1 + 2.6f * (1 - q) * (float)eff[P_RMIX] / 127, TH.cold, 0.1f); }
    shadow(123, 114, 18, 12, 1); ball(120, 102, 9 + 7 * td_min(1, v->out_peak), TH.fib, 0.1f);
}
static void pic_seq(void)
{
    int i, m = P[P_SQMODE], to;
#define SX(i) (54.0f + 44.0f * (float)((i) & 3))
#define SY(i) (46.0f + 36.0f * (float)((i) >> 2))
    if (m == 2) for (i = 0; i < P[P_SQLEN]; i++) { to = STEP[i].a ? STEP[i].a - 1 : (i + 1) % P[P_SQLEN]; rod(SX(i), SY(i), SX(to), SY(to), 1.1f, TH.fib, STEP[i].a ? 210 : 70); if (STEP[i].b) rod(SX(i), SY(i) + 3, SX(STEP[i].b - 1), SY(STEP[i].b - 1) + 3, 1.1f, TH.loop[2], 210); }
    for (i = 0; i < 16; i++) {
        float x = SX(i), y = SY(i), r = STEP[i].on ? 9.5f : 5.0f;
        int now = Q_.playing && i == Q_.pos;
        if (i >= P[P_SQLEN]) { ball(x, y, 2, TH.line, 0); continue; }
        shadow(x + 2, y + 5, r + 4, r, 0.9f);
        ball(x, y, now ? r + 2.5f : r, now ? TH.loop[0] : STEP[i].on ? TH.fib : TH.pin, now ? 0.35f : 0);
        if (i == ui.step) hoop(x, y, 14.5f, 1, TH.ink, 0.3f);
    }
    if (m == 4) for (i = 0; i < 8; i++) ball(222, 46 + 15.4f * (float)i, (STEP[ui.step].byte >> (7 - i) & 1) ? 4.5f : 2, (Q_.playing && (Q_.out >> (7 - i) & 1)) ? TH.loop[0] : TH.pin, 0.1f);
}
static void label(int x, int y, const felucca_font_t *f, const char *s, col_t c) { if (!off_strip((float)y, (float)(y + f->h))) cv_text(x, y - sc_y0, f, s, c565(c)); }
static void pic_set(void)
{
    static const char *const BT[] = {"OFF", "READY", "CONNECTED"};
    char t[24];
    int bat = plat_battery(), i, y = 46;
    static uint32_t cpu, at; if (plat_ms() - at > 500u) { at = plat_ms(); cpu = plat_cpu_pct(); }
#define LINE(a, b) do { label(28, y, &FONT_S, a, TH.dim); label(212 - text_w(&FONT_S, b), y, &FONT_S, b, TH.ink); y += 25; } while (0)
    t[0] = 0;
    if (bat < 0) cat(t, "READING"); else if (bat == 4) cat(t, "ON USB"); else { static const char *const L[] = {"ALMOST EMPTY", "LOW", "HALF", "FULL"}; cat(t, L[bat]); }
    LINE("BATTERY", t);
    LINE("BLUETOOTH", BT[!gs.g[G_BLE] ? 0 : plat_ble_connected() ? 2 : 1]);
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
    if (b >= 0) {                                 /* the battery: three beads in a tube; USB power: lit green */
        col_t c = b == 4 ? TH.loop[1] : b == 0 ? TH.loop[2] : TH.pin;
        for (i = 0; i < 3; i++) ball((float)(x + 5 * i), 17, i < (b == 4 ? 3 : b) || (b == 0 && i == 0 && (plat_ms() >> 9 & 1u)) ? 2.3f : 0.9f, c, 0.2f);
        x -= 12;
    }
    if (gs.g[G_BLE] && plat_ble_connected()) { ball((float)x, 17, 2.4f, TH.loop[3], 0.4f); x -= 9; }
    if (td_frozen()) { ball((float)x, 17, 3, TH.cold, 0.4f); x -= 9; }
    if (mo_rec) ball((float)x, 17, 3.2f, TH.loop[2], plat_ms() >> 8 & 1u ? 0.5f : 0); else if (mo_count()) ball((float)x, 17, 2.2f, TH.loop[2], 0);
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
        u = (float)(v - p->lo) / (float)(p->hi - p->lo);                       /* a bead on a wire */
        rod((float)x + 2, 226, (float)x + 42, 226, 0.9f, TH.line, 256);
        if (q >= 0 && mo_find(q)) { e = (float)(eff[q] - p->lo) / (float)(p->hi - p->lo); ball((float)x + 2 + 40 * e, 226, 2.4f, TH.loop[2], 0.3f); }
        ball((float)x + 2 + 40 * u, 226, plat_ms() - ui.turned[k] < 500u ? 4.6f : 3.4f, TH.fib, 0.05f);
    }
    for (i = 0; g->rows > 1 && i < g->rows; i++) ball(233, 190 + 9 * (float)i, i == ui.row ? 2.2f : 1.1f, i == ui.row ? TH.ink : TH.dim, 0.2f);
}
static void screen_draw(void)
{
    int y, x, pg = ui.page;
    theme(); paper_make();
    sc_t = (float)(plat_ms() % 1000000u) * 0.001f;
    if (pg == PG_CLAY) { fibre_shape(102, 30, 120); ink_step(); }
    else if (pg == PG_GRAIN) { int i; pod_shape(); for (i = 0; i < RUNS; i++) run[i].on = 0; ink_step(); for (i = 0; i < RUNS; i++) run[i].on = 0; }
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
        for (y = 0; y < 16; y++) { float fx = (float)(NZ[y * 37 + 5] * 15 >> 4), fy = (float)(NZ[y * 53 + 9] * 15 >> 4), a = (float)NZ[y * 29 + 2] * 0.004f, l = 5.0f + (float)(NZ[y * 41] & 7); rod(fx, fy, fx + l * td_sin(a), fy + l * td_sin(a + 0.25f), 0.35f, gs.g[G_LIGHT] ? TH.dim : TH.line, gs.g[G_LIGHT] ? 60 : 130); }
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

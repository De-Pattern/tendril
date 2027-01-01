# SPDX-License-Identifier: GPL-3.0-only
"""The mark: a cord of wound strands, woven through one loop, its surface all grains, coming loose at both tips.
One model in three dimensions with a depth buffer, so what passes over really does; small sizes use the same weave, smooth.
Writes web/site/{icon-192,icon-512}.png, favicon.ico, tendril.ico, logo.png and docs/brand/*.  --sheet: a comparison only."""
import math, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter
ROOT = Path(__file__).resolve().parents[1]; OUT = ROOT / "web/site"; BR = ROOT / "docs/brand"
TILT, OPEN = math.radians(-14), math.radians(58)

def path(tail, n=2400):
    R = .60; a = np.linspace(-OPEN, math.pi + OPEN, 1200); c = np.stack([R * np.cos(a), R * np.sin(a)], 1)
    t = np.linspace(0, 1, 500)[1:, None]; d = np.array([math.sin(OPEN), math.cos(OPEN)]); flat = np.array([1., .10])     # the tails: on from the tangent, levelling out
    def run(p, v, sx):
        out, h = [p], v.copy()
        for k in t[:, 0]: w = min(1, k * 1.25); h = v * (1 - w) + flat * np.array([sx, -1]) * w; h /= np.hypot(*h); out.append(out[-1] + h * tail / 499)
        return np.array(out[1:])
    e = run(c[-1], np.array([d[0], -d[1]]), 1); s = run(c[0], np.array([-d[0], -d[1]]), -1)[::-1]; p = np.concatenate([s, c, e])
    u = np.linspace(-1, 1, len(p)); z = .30 * np.tanh(u * 1.6); x, y = p.T; y = y - .02
    return np.stack([x * math.cos(TILT) - y * math.sin(TILT), x * math.sin(TILT) + y * math.cos(TILT), z], 1)

INK = np.array([(236, 148, 92), (246, 208, 172), (196, 84, 50)], float)
def render(s, dark=True, plate=True, grainy=None):
    k = 4 if s < 100 else 3 if s < 300 else 2; n = s * k; small = s < 72; grainy = (not small) if grainy is None else grainy
    N, turns, body, rho, tail, half = (2, 3.0, .105, .125, .98, 1.10) if small else (3, 5.0, .125, .094, 1.18, 1.26); px = n / (2 * half); rnd = np.random.default_rng(7)
    p = path(tail); d = np.gradient(p[:, :2], axis=0); d /= np.hypot(*d.T)[:, None]; L = len(p); q = np.linspace(0, 1, L); e = np.minimum(q, 1 - q) * 2; w = np.clip(e / .36, 0, 1); w = w * w * (3 - 2 * w); thin = .26 + .74 * w
    Z = np.full((n, n), -9.); C = np.zeros((n, n, 3)); NX = np.zeros((n, n)); NY = np.zeros((n, n)); NZ = np.ones((n, n))
    def ball(x, y, z, r, col, tx=0., ty=0., tz=1., mix=0.):
        X, Y, rp = n / 2 + x * px, n / 2 - y * px, r * px; x0, x1, y0, y1 = int(X - rp), int(X + rp) + 2, int(Y - rp), int(Y + rp) + 2
        if x0 < 0 or y0 < 0 or x1 > n or y1 > n: return
        yy, xx = np.mgrid[y0:y1, x0:x1]; a, b = (xx - X) / rp, -(yy - Y) / rp; rr = a * a + b * b; c = np.sqrt(np.clip(1 - rr, 0, 1)); zz = z + c * r; m = (rr < 1) & (zz > Z[y0:y1, x0:x1]); S = (slice(y0, y1), slice(x0, x1))
        Z[S][m] = zz[m]; C[S][m] = col; NX[S][m] = (a * (1 - mix) + tx * mix)[m]; NY[S][m] = (b * (1 - mix) + ty * mix)[m]; NZ[S][m] = (c * (1 - mix) + tz * mix)[m]
    for j in range(N):
        f = 2 * math.pi * (turns * q + j / N); ca, sa = np.cos(f), np.sin(f); cx = p[:, 0] - d[:, 1] * body * thin * ca; cy = p[:, 1] + d[:, 0] * body * thin * ca; cz = p[:, 2] + body * thin * sa; R = rho * thin; ink = INK[j % 3]
        if not grainy:
            for i in range(0, L, 9): ball(cx[i], cy[i], cz[i], R[i], ink)
            continue
        core = .88                              # a solid heart under the grains, gone where the tip comes loose
        for i in range(0, L, 6):
            if e[i] > .17: ball(cx[i], cy[i], cz[i], R[i] * core, ink * .42)
        for _ in range(4600 if s > 300 else 2300):
            i = rnd.integers(0, L); loose = max(0., 1 - e[i] / .34)
            if rnd.random() < loose ** 1.3 * .80: continue
            t = rnd.uniform(0, math.pi); a, b = math.cos(t), math.sin(t); g = (.0175 if s > 300 else .024) * rnd.uniform(.62, 1.25) * (1 - .25 * loose); jx, jy = rnd.normal(0, .004 + .13 * loose ** 2.2, 2)
            x, y = cx[i] - d[i, 1] * R[i] * a + jx, cy[i] + d[i, 0] * R[i] * a + jy; ball(x, y, cz[i] + R[i] * b, g, np.clip(ink * rnd.uniform(.80, 1.16), 0, 255), -d[i, 1] * a, d[i, 0] * a, b, .58 * (1 - loose))
    hit = Z > -8; zi = np.where(hit, Z, -1.)
    def blur(a, r): return np.asarray(Image.fromarray(((np.clip(a, -1, 1) + 1) * 127.5).astype("uint8")).filter(ImageFilter.GaussianBlur(r * px)), float) / 127.5 - 1
    l = np.array((-.48, .66, .58)); dif = np.clip(NX * l[0] + NY * l[1] + NZ * l[2], 0, 1); hv = np.array((-.27, .37, .89)); sp = np.clip(NX * hv[0] + NY * hv[1] + NZ * hv[2], 0, 1) ** 34
    if small:                                   # flat, with a dark line wherever one strand lies over another
        r = max(1, int(round(.040 * px))); up = np.asarray(Image.fromarray(((np.clip(zi, -1, 1) + 1) * 127.5).astype("uint8")).filter(ImageFilter.MaxFilter(2 * r + 1)), float) / 127.5 - 1
        col = C * (1.06 - .0 * dif)[..., None] * np.where(up - zi > .115, .16, 1.)[..., None]
    else:
        ao = np.clip(1 - np.clip(blur(zi, .035) - zi, 0, 1) * 3.4, .12, 1) * np.clip(1 - np.clip(blur(zi, .10) - zi, 0, 1) * 1.3, .4, 1); dep = np.clip(.72 + .55 * zi, .45, 1.08)
        col = C * ((.16 + .98 * dif) * ao * dep)[..., None] + np.array((255, 236, 214.)) * (sp * .34 * ao)[..., None]; col += np.array((130, 50, 24.)) * ((1 - np.clip(NZ, 0, 1)) ** 2 * .35 * ao)[..., None]
    if not plate: im = np.dstack([np.clip(col, 0, 255), hit * 255.])
    else:
        b0, b1 = ((39, 36, 38), (11, 10, 12)) if dark else ((251, 248, 242), (224, 215, 202)); r = np.linspace(0, 1, n)[:, None, None]; bg = np.array(b0) * (1 - r) + np.array(b1) * r
        o = int(.10 * px); sh = (blur(np.roll(np.roll(hit * 1., o, 0), o // 2, 1), .055) + 0).clip(0, 1); bg = bg * (1 - (0 if small else .66 if dark else .30) * sh[..., None]); im = np.where(hit[..., None], np.clip(col, 0, 255), bg)
        yy, xx = np.mgrid[0:n, 0:n] / (n - 1) * 2 - 1; r = .46; qx, qy = np.maximum(np.abs(xx) - (1 - r), 0), np.maximum(np.abs(yy) - (1 - r), 0); im = np.dstack([im, np.clip((r - (qx ** 2.5 + qy ** 2.5) ** .4) * n / 2 + .5, 0, 1) * 255])
    return Image.fromarray(im.astype("uint8"), "RGBA").resize((s, s), Image.LANCZOS)

if __name__ == "__main__":
    if "--sheet" in sys.argv:
        a = Image.new("RGB", (1180, 480), (239, 235, 227)); big = render(440); a.paste(big, (15, 20), big); m = render(300, False); a.paste(m, (470, 20), m)
        for s, x, y in ((128, 470, 335), (64, 612, 335), (48, 690, 335), (32, 752, 335), (16, 800, 335)): m = render(s); a.paste(m, (x, y), m)
        for s, z, y in ((32, 7, 20), (16, 13, 255)): m = render(s).resize((s * z,) * 2, 0); a.paste(m, (850, y), m)
        a.save(ROOT / "build/brand.png"); sys.exit()
    BR.mkdir(parents=True, exist_ok=True)
    for s in (192, 512): render(s).save(OUT / f"icon-{s}.png")
    render(144, plate=False, grainy=False).save(OUT / "logo.png"); render(1024).save(BR / "mark.png"); render(1024, False).save(BR / "mark-light.png"); render(1024, plate=False).save(BR / "mark-clear.png")
    sizes = [16, 24, 32, 48, 64, 128, 256]; ims = [render(s) for s in sizes]
    for f, m in (("favicon.ico", ims[:4]), ("tendril.ico", ims)): m[-1].save(OUT / f, sizes=[i.size for i in m], append_images=m[:-1])

# SPDX-License-Identifier: GPL-3.0-only
"""The logo: an open strand, its two ends reaching for each other, with the name set behind it. The icons are the
strand alone, at every size. Writes web/site/{icon-192,icon-512,logo,logo-light}.png, favicon.ico, tendril.ico and
docs/brand/*.  --sheet: a comparison only. Needs the pages' font as a TTF: fonttools turns the woff2 into one."""
import io, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont
ROOT = Path(__file__).resolve().parents[1]; OUT = ROOT / "web/site"; BR = ROOT / "docs/brand"
INK, EGG, COPPER, COPPER_L, BONE = (20, 19, 21), (236, 229, 216), (226, 160, 110), (190, 108, 58), (239, 235, 227)

def strand(S=2048):
    """coverage of the strand, cropped to its bounds"""
    y, x = np.mgrid[0:S, 0:S] / S * 2 - 1; y = -y; aa = lambda d: np.clip(.5 - d * S / 2, 0, 1); n = 900; t = np.linspace(0, 1, n); px = -.74 + 1.48 * t - .59 * np.sin(2 * np.pi * t); py = -.40 + .86 * np.sin(np.pi * t) ** 1.5; im = np.zeros_like(x)
    for i in range(0, n, 3):
        a, b = [int(np.clip((q + 1) * S / 2, 0, S)) for q in (px[i] - .2, px[i] + .2)]; c, e = [int(np.clip((1 - q) * S / 2, 0, S)) for q in (py[i] + .2, py[i] - .2)]; Q = (slice(c, e), slice(a, b)); d = np.hypot(x[Q] - px[i], y[Q] - py[i]) - .135
        if n * .60 < i < n * .88: im[Q] *= 1 - aa(d - .05)      # where it passes itself, a clear gap
        im[Q] = np.maximum(im[Q], aa(d))
    m = Image.fromarray((im * 255).astype("uint8")); return m.crop(m.getbbox())
ST = strand()

def icon(s, dark=True):
    k = 4 if s < 300 else 2; n = s * k; im = Image.new("RGB", (n, n), INK if dark else BONE); w = int(n * (.72 if s >= 48 else .84)); m = ST.resize((w, int(w * ST.height / ST.width)), Image.LANCZOS); im.paste(COPPER if dark else COPPER_L, ((n - w) // 2, (n - m.height) // 2), m)
    yy, xx = np.mgrid[0:n, 0:n] / (n - 1) * 2 - 1; r = .46; qx, qy = np.maximum(np.abs(xx) - (1 - r), 0), np.maximum(np.abs(yy) - (1 - r), 0); im.putalpha(Image.fromarray((np.clip((r - (qx ** 2.5 + qy ** 2.5) ** .4) * n / 2 + .5, 0, 1) * 255).astype("uint8"))); return im.resize((s, s), Image.LANCZOS)

def symbol(h, dark=True):
    m = ST.resize((int(h * ST.width / ST.height), h), Image.LANCZOS); im = Image.new("RGBA", m.size, (COPPER if dark else COPPER_L) + (0,)); im.putalpha(m); return im

def face(size, name):
    from fontTools.ttLib import TTFont
    f = TTFont(next((ROOT / "platform/fm1-base/web/fonts").glob(name))); f.flavor = None; b = io.BytesIO(); f.save(b); b.seek(0); return ImageFont.truetype(b, size)

def logo(w, dark=True, ground=None, word="Tendril", font="Barlow-400.woff2"):
    """the name, the strand lying over it"""
    W = 2400; f = face(545, font); H = 1180; t = Image.new("L", (W, H), 0); d = ImageDraw.Draw(t); x = (W - sum(f.getlength(c) for c in word) - 6 * (len(word) - 1)) / 2 + 24
    for c in word: d.text((x, 800), c, font=f, fill=255, anchor="ls"); x += f.getlength(c) + 6
    sw = 1990; m = ST.resize((sw, int(sw * .50)), Image.LANCZOS); M = Image.new("L", (W, H), 0); M.paste(m, ((W - sw) // 2, 118)); from PIL import ImageFilter
    halo = M.filter(ImageFilter.MaxFilter(13)); a = np.asarray(t, float) * (1 - np.asarray(halo, float) / 255); s = np.asarray(M, float); al = np.maximum(a, s); rgb = np.where((s > a)[..., None], np.array(COPPER if dark else COPPER_L), np.array(EGG if dark else (38, 34, 30)))
    im = Image.fromarray(np.dstack([rgb, al]).astype("uint8"), "RGBA")
    if ground: g = Image.new("RGBA", im.size, ground + (255,)); g.alpha_composite(im); im = g
    return im.resize((w, w * H // W), Image.LANCZOS)

if __name__ == "__main__":
    if "--sheet" in sys.argv:
        a = Image.new("RGB", (1180, 560), BONE); m = logo(700, ground=INK); a.paste(m, (20, 20), m); m = logo(400, False); a.paste(m, (745, 20), m); x = 20
        for s in (128, 64, 48, 32, 16): m = icon(s); a.paste(m, (x, 400), m); x += s + 16
        for s, z in ((32, 4), (16, 8)): m = icon(s).resize((s * z,) * 2, 0); a.paste(m, (x, 400), m); x += s * z + 16
        a.save(ROOT / "build/brand.png"); sys.exit()
    BR.mkdir(parents=True, exist_ok=True)
    for s in (192, 512): icon(s).save(OUT / f"icon-{s}.png")
    for n, d in (("", True), ("-light", False)): symbol(110, d).save(OUT / f"logo{n}.png"); icon(1024, d).save(BR / f"mark{n}.png"); logo(2000, d).save(BR / f"logo{n}.png"); logo(2000, d, INK if d else BONE).save(BR / f"logo{n}-ground.png")
    sizes = [16, 24, 32, 48, 64, 128, 256]; ims = [icon(s) for s in sizes]
    for f, m in (("favicon.ico", ims[:4]), ("tendril.ico", ims)): m[-1].save(OUT / f, sizes=[i.size for i in m], append_images=m[:-1])

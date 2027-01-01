# SPDX-License-Identifier: GPL-3.0-only
"""The mark: a tendril that rises and curls round a seed. Writes web/site/logo.svg, favicon.ico, tendril.ico (desktop),
icon-192/512.png and docs/brand/mark.png from one curve."""
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
ROOT = Path(__file__).resolve().parents[1]; OUT = ROOT / "web/site"; BR = ROOT / "docs/brand"
def curve(n=330):
    """one line whose bend only ever tightens (so it has no corner), centred; it thins as it goes"""
    x = y = 0.0; h = -math.pi / 2 - .30; raw = []
    for i in range(n + 1):
        t = i / n; raw.append((x, y)); h += (.15 + 1.0 * t ** 1.1 + 3.6 * t ** 5) * 9.6 / n; x += math.cos(h); y += math.sin(h)
    x0, x1, y0, y1 = min(p[0] for p in raw), max(p[0] for p in raw), min(p[1] for p in raw), max(p[1] for p in raw); k = 68 / (y1 - y0)
    return [(50 + (x - (x0 + x1) / 2) * k, 50 + (y - (y0 + y1) / 2) * k, 9.8 - 5.0 * i / n) for i, (x, y) in enumerate(raw)]
P = curve()
def svg():
    q = lambda a: "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y, _ in a[::3])
    seg = "".join(f'<path d="{q(P[i:i + 37])}" stroke-width="{P[min(330, i + 18)][2]:.1f}"/>' for i in range(0, 330, 33))
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100" role="img" aria-label="Tendril"><g fill="none" stroke="#c98f66" stroke-linecap="round" stroke-linejoin="round">{seg}</g><circle cx="{P[-1][0]:.1f}" cy="{P[-1][1]:.1f}" r="5.2" fill="#e08a45"/></svg>\n'
def tile(s, plate=True):
    k = 4 * s / 100; im = Image.new("RGBA", (4 * s, 4 * s), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    if plate:
        m = Image.new("L", im.size, 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, 4 * s - 1, 4 * s - 1), 4 * s * .225, fill=255)
        g = Image.linear_gradient("L").resize(im.size); im = Image.composite(Image.composite(Image.new("RGBA", im.size, (14, 14, 16, 255)), Image.new("RGBA", im.size, (40, 37, 38, 255)), g), im, m)
    def cord(im, dx, dy, w, col):
        d = ImageDraw.Draw(im)
        for x, y, r in P: r = r / 2 * w; d.ellipse(((x + dx - r) * k, (y + dy - r) * k, (x + dx + r) * k, (y + dy + r) * k), fill=col)
    if s >= 48 and plate:
        sh = Image.new("RGBA", im.size, (0, 0, 0, 0)); cord(sh, 2, 3.5, 1.1, (0, 0, 0, 150)); im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(k * 2.2)))
    wide = 1.35 if s < 40 else 1.12
    for j in range(15):
        q = j / 14; lo, mi, hi = (96, 62, 42), (203, 146, 106), (242, 206, 172); c = [int(lo[m] + (mi[m] - lo[m]) * min(1, q * 2) + (hi[m] - mi[m]) * max(0, q * 2 - 1)) for m in range(3)]
        cord(im, -q * 1.15, -q * 1.35, wide * (1 - q * .86), (*c, 255))
    d = ImageDraw.Draw(im); X, Y, _ = P[-1]; R = 7 if s < 40 else 5.8
    for j in range(24): q = j / 23; r = R * (1 - q * .93); d.ellipse(((X - q * 1.7 - r) * k, (Y - q * 2 - r) * k, (X - q * 1.7 + r) * k, (Y - q * 2 + r) * k), fill=(int(158 + 97 * q), int(70 + 150 * q ** 1.4), int(26 + 165 * q ** 1.8), 255))
    return im.resize((s, s), Image.LANCZOS)
if __name__ == "__main__":
    BR.mkdir(parents=True, exist_ok=True); (OUT / "logo.svg").write_text(svg())
    for s in (192, 512): tile(s).save(OUT / f"icon-{s}.png")
    tile(1024).save(BR / "mark.png")
    sizes = [16, 24, 32, 48, 64, 128, 256]; ims = [tile(s) for s in sizes]
    for f in ("favicon.ico", "tendril.ico"): ims[-1].save(OUT / f, sizes=[(s, s) for s in (sizes if f != "favicon.ico" else sizes[:4])], append_images=ims[:-1])

# SPDX-License-Identifier: GPL-3.0-only
"""The site from its parts: site.py EMU_DIR SHOTS_DIR OUT_DIR [INSTALL_SITE_DIR]
EMU_DIR has app.wasm (build.py --web); SHOTS_DIR the simulator's pictures; INSTALL_SITE_DIR fm1-base's make_site output,
whose tested installer and firmware files are taken as they are."""
import re, shutil, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]; emu, shots, out = map(Path, sys.argv[1:4]); base = ROOT / "platform/fm1-base/web"
# said on the install page until this version has been played on a real FM-1; then ""
TEST = '<p class="backup"><b>0.3 is a test version.</b> It passes its tests in the simulator and has not yet been played on a real FM-1. <a href="https://github.com/De-Pattern/tendril/releases/tag/v0.2">0.2</a> is the one that has.</p>'
if out.exists(): shutil.rmtree(out)
shutil.copytree(ROOT / "web/site", out); shutil.copy(emu / "app.wasm", out / "play/app.wasm"); shutil.copy(base / "fm1panel.js", out / "panel.js")
shutil.copytree(base / "fonts", out / "fonts"); (out / "img").mkdir(); (out / ".nojekyll").write_text("")
for page in ("index.html", "manual/index.html"):
    for n in re.findall(r'src="(?:\.\./)?img/([^"]+)"', (out / page).read_text(encoding="utf-8")): shutil.copy(shots / n, out / "img" / n)
if len(sys.argv) > 4:
    s = Path(sys.argv[4])
    for d in ("install", "firmware", "words"):
        if (s / d).is_dir(): shutil.copytree(s / d, out / d)
    # the tested installer, its code as it is, in the site's paper and type
    dress = """<link rel="icon" href="../favicon.ico"><style>
:root, :root[data-theme] { --fg: var(--ink); --accent: var(--hot); --on-accent: #fff; --focus: var(--hot); } :root[data-theme=dark] { --on-accent: #150a22; }
body { background: var(--paper), linear-gradient(var(--bg), var(--bg2)) fixed; font: 400 1.02rem/1.6 Barlow, system-ui, sans-serif; } main { max-width: 620px; padding-top: 2.4rem; } footer { max-width: 620px; }
h1 { font-size: clamp(2.2rem, 5vw, 3.1rem); font-weight: 500; letter-spacing: -.02em; line-height: 1.1; } h2 { font-size: 1.35rem; font-weight: 500; } .small { font-size: .92rem; }
main button:not(.lang):not(.plain):not(.round) { background: var(--accent); color: var(--on-accent); font-weight: 600; } .backup { border: 0; border-left: 3px solid var(--accent); border-radius: 0; padding: .2rem 0 .2rem 1rem; } nav .round { background: linear-gradient(var(--card), var(--bg2)) !important; color: var(--ink) !important; } .lang { box-shadow: none; } hr { border: 0; border-top: 1px solid var(--line); }
</style></head>"""
    p = out / "install/index.html"; h = p.read_text(encoding="utf-8"); h = h.replace("<style>", '<link rel="stylesheet" href="../style.css"><style>', 1).replace("</head>", dress, 1)
    h = h.replace("<body", '<body data-page="install"', 1).replace("</body>", '<script type="module" src="../page.js"></script></body>', 1)
    assert "<h1>Install TENDRIL</h1>" in h; h = h.replace("<h1>Install TENDRIL</h1>", "<h1>Install TENDRIL</h1>" + TEST, 1); p.write_text(h, encoding="utf-8")
print("site:", out, sum(f.stat().st_size for f in out.rglob("*") if f.is_file()) // 1024, "KB")

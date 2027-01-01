# SPDX-License-Identifier: GPL-3.0-only
"""The site from its parts: site.py EMU_DIR SHOTS_DIR OUT_DIR [INSTALL_SITE_DIR]
EMU_DIR has app.wasm (build.py --web); SHOTS_DIR the simulator's pictures; INSTALL_SITE_DIR fm1-base's make_site output,
whose tested installer and firmware files are taken as they are."""
import re, shutil, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]; emu, shots, out = map(Path, sys.argv[1:4]); base = ROOT / "platform/fm1-base/web"
if out.exists(): shutil.rmtree(out)
shutil.copytree(ROOT / "web/site", out); shutil.copy(emu / "app.wasm", out / "play/app.wasm"); shutil.copy(base / "fm1panel.js", out / "panel.js")
shutil.copytree(base / "fonts", out / "fonts"); (out / "img").mkdir(); (out / ".nojekyll").write_text("")
for page in ("index.html", "manual/index.html"):
    for n in re.findall(r'src="(?:\.\./)?img/([^"]+)"', (out / page).read_text(encoding="utf-8")): shutil.copy(shots / n, out / "img" / n)
if len(sys.argv) > 4:
    s = Path(sys.argv[4])
    for d in ("install", "firmware", "words"):
        if (s / d).is_dir(): shutil.copytree(s / d, out / d)
    p = out / "install/index.html"; h = p.read_text(encoding="utf-8"); p.write_text(h.replace("</head>", '<link rel="icon" href="../favicon.ico"></head>', 1), encoding="utf-8")
print("site:", out, sum(f.stat().st_size for f in out.rglob("*") if f.is_file()) // 1024, "KB")

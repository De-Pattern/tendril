# SPDX-License-Identifier: GPL-3.0-only
"""montage.py OUT.png COLUMNS SCALE SHOT.png ...: screenshots side by side, to look at."""
import sys
from PIL import Image
out, cols, sc, files = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4:]
s = 240 * sc; g = 8
im = Image.new("RGB", (cols * (s + g) + g, ((len(files) + cols - 1) // cols) * (s + g) + g), (70, 70, 74))
for i, f in enumerate(files):
    im.paste(Image.open(f).convert("RGB").resize((s, s), Image.LANCZOS if sc == 1 else Image.NEAREST), (g + i % cols * (s + g), g + i // cols * (s + g)))
im.save(out)

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 De-Pattern (the idea and the section: MURMUR's ram_engine.py, substatica)
"""fm1.toml ir_pass: td_render and every function it calls go in .app_ram, so USB and Bluetooth code filling the flash
cache cannot slow the sound. Stops the build if code left in the flash also calls one of them directly.
    ram_engine.py IN.ll OUT.ll [UNIT]"""
import re, sys
src, dst, unit = sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else ""
text = open(src).read()
if unit == "dsp/tendril.c":
    fns = {m[1]: m for m in re.finditer(r'^define [^\n]*?@"?([\w.]+)"?\([^\n]*\{\n(.*?)^\}', text, re.M | re.S)}
    calls = {n: set(re.findall(r'@"?([\w.]+)"?\(', m[2])) & set(fns) for n, m in fns.items()}
    inline = {n for n, m in fns.items() if any("alwaysinline" in l for l in [attr for g in re.findall(r'#(\d+)', m[0].split("\n")[0]) for attr in re.findall(rf'^attributes #{g} = .*$', text, re.M)])}
    hot, todo = set(), ["td_render"]
    while todo:
        n = todo.pop()
        if n not in hot:
            hot.add(n); todo += calls[n]
    for n, c in calls.items():
        if n not in hot and (c & hot) - inline:
            sys.exit(f"ram_engine: {n} is in the flash but calls {sorted((c & hot) - inline)} in RAM")
    def tag(m):
        line = m[0]
        return line if m[1] not in hot - inline or " section " in line else line[:-1].rstrip() + ' section ".app_ram" {'
    text = re.sub(r'^define [^\n]*?@"?([\w.]+)"?\([^\n]*\{$', tag, text, flags=re.M)
    print("ram_engine:", " ".join(sorted(hot - inline)))
open(dst, "w").write(text)

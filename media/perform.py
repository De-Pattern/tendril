# SPDX-License-Identifier: GPL-3.0-only
"""The film's performance: writes OUT/script.txt for the simulator (the firmware's own sound and a picture of its screen
30 times a second), OUT/state.json (what the hands do, for the film to draw) and OUT/pluck.wav (a melody played in over USB)."""
import json, math, sys, wave
from pathlib import Path
import numpy as np
OUT = Path(sys.argv[1]); OUT.mkdir(parents=True, exist_ok=True); FPS, LEN = 30, 120
ev = {}                                            # frame -> [(command, ms it takes)]
hold, knob, btn = {}, {}, []                       # what the film draws
F = lambda t: int(round(t * FPS))
MS = {"press": 2, "release": 2, "key": 2, "midi": 2, "spin": 1}
def do(t, c): ev.setdefault(F(t), []).append((c, MS.get(c.split()[0], 0)))
def cc(t, n, v): do(t, f"midi B0 {n:02X} {max(0, min(127, int(round(v)))):02X}")
def tap(t, b): do(t, f"press {b}"); do(t + .1, f"release {b}"); btn.append((F(t), F(t) + 8, b))
def spin(t, e, n): do(t, f"spin {e} {n}"); knob.setdefault(e, []).append((F(t), n))
def key(t, d, k, vel=90, press=0):
    do(t, f"key {k} down {vel} {press}"); do(t + d, f"key {k} up"); hold.setdefault(k, []).append((F(t), F(t + d)))
def chord(t, d, ks, vel=80): [key(t + .05 * i, d, k, vel) for i, k in enumerate(ks)]
ease = lambda x: x * x * (3 - 2 * x)
curves = {}
def move(n, pts):                                  # a controller through (time, value) points, smoothly
    last = None
    for (a, x), (b, y) in zip(pts, pts[1:]):
        for f in range(F(a), F(b) + 1):
            v = x + (y - x) * ease((f - F(a)) / max(1, F(b) - F(a)))
            curves.setdefault(n, {})[f] = v
            if round(v) != last: last = round(v); n == 7 or cc(f / FPS, n, v)   # 7: how loud the film is, turned afterwards (media/film.py)
L, R = 16, 17
# 0-9 the cord alone
move(7, [(0, 0), (2.5, 92)]); move(L, [(0, 32), (3.4, 32), (4.3, 6), (5.4, 52), (6.6, 30)]); move(R, [(0, 96), (3.4, 96), (4.3, 122), (5.4, 74), (6.8, 96)])
# 9-24 two hands
chord(9.2, 4.2, [0, 7]); move(L, [(10, 30), (11.6, 4), (13.0, 44), (13.5, 16), (14.0, 50), (14.5, 20), (15.0, 56), (16.4, 8), (16.9, 34)]); move(R, [(10.4, 96), (11.8, 124), (13.2, 78), (13.7, 112), (14.2, 72), (14.7, 108), (15.2, 66), (16.4, 120), (16.9, 92)])
chord(14, 4, [3, 10]); move(19, [(17, 46), (18, 4)]); move(L, [(18.3, 34), (19.0, 2), (19.25, 32), (20.6, 32), (21.3, 60), (21.5, 32)]); move(R, [(18.3, 92), (19.0, 126), (19.25, 94), (20.6, 94), (21.3, 66), (21.5, 96)]); chord(19, 4, [0, 12])
spin(17.3, "SELECT", 1); move(28, [(9, 0), (17.6, 0), (18.3, 127)]); spin(22.9, "SELECT", -1)                              # TAPE: the same hands, heard as speed and pitch
# 24-38 played into, then stopped
move(7, [(23.2, 92), (23.8, 10), (24.6, 104)]); spin(23.5, "PRESET", 8); do(24.0, "usb_play pluck.wav"); move(L, [(28, 32), (29.3, 14), (30.4, 40)]); tap(31.2, "SEL")
move(L, [(32.2, 40), (33.4, 8), (34.2, 50), (35.0, 20), (36.4, 34)]); move(R, [(32.6, 96), (33.8, 124), (34.6, 76), (35.6, 110), (36.6, 92)])
# 38-50 four loops
move(7, [(37.2, 104), (37.8, 8), (38.8, 96)]); do(37.7, "usb_play off"); spin(37.5, "PRESET", -6); tap(38.0, "EDIT"); spin(40, "ALGO", 1); move(48, [(40.2, 64), (42, 100), (43, 84)]); spin(42.4, "ALGO", 1); chord(39, 5, [0, 7, 15])
tap(44, "LFO"); move(81, [(44.6, 24), (46.4, 2), (48.4, 126), (49.6, 110)]); move(80, [(45.4, 94), (47.6, 124)]); chord(44.4, 5, [3, 10, 19])
# 50-61 breath
tap(50, "HOME"); tap(50.3, "HOME"); spin(50.6, "SELECT", 1); spin(50.8, "K3", 2); spin(51.0, "SELECT", -1)
for t, d, k, p in ((51.4, 1.3, 2, 40), (52.9, 1.3, 6, 80), (54.4, 1.0, 10, 60), (55.6, 1.1, 14, 90), (56.9, 1.2, 19, 90), (58.2, .5, 3, 90), (58.7, .5, 11, 90), (59.2, .5, 15, 90), (59.7, .9, 19, 100)): key(t, d, k, 100, p)
# 61-72 water
move(7, [(60.5, 96), (61, 8), (62, 98)]); spin(60.8, "PRESET", -1); tap(61.3, "FX"); chord(62, 4.5, [0, 7, 12]); move(89, [(63, 73), (65, 104), (67, 50), (69, 78)]); move(90, [(65.5, 64), (67.5, 100), (69.5, 54)]); chord(66.6, 4.4, [3, 8, 15]); move(L, [(67, 32), (68.5, 8), (70, 40)])
# 72-83 the keys sing
move(7, [(71.4, 98), (71.9, 8), (72.8, 100)]); spin(71.7, "PRESET", 5); tap(72.2, "FX")
for t, c in ((73, [0, 7, 15]), (75.3, [3, 10, 19]), (77.6, [5, 12, 20]), (79.9, [0, 7, 12, 22])): chord(t, 2.1, c)
move(95, [(75, 74), (77, 110), (79, 40), (81.5, 84)])
# 83-92 rebuilt from tones
move(7, [(82.4, 100), (82.9, 8), (83.9, 100)]); spin(82.7, "PRESET", -1); tap(83.2, "FX"); chord(84, 3.6, [0, 12]); move(109, [(84.5, 70), (87, 124), (89.5, 50)]); move(112, [(86, 64), (88, 120), (90, 10)]); chord(88, 3.4, [7, 15])
# 92-103 a sequence that finds its way
move(7, [(91.4, 100), (91.9, 8), (92.6, 102)]); spin(91.7, "PRESET", 2); tap(92.1, "SEQ"); spin(92.5, "K1", 2); spin(92.7, "K2", 1); tap(93.0, "PLAY"); spin(97.6, "K1", 1); spin(97.7, "K1", 1); [tap(98 + .25 * i, "SEQ") for i in range(3)]; move(L, [(96, 32), (98, 12), (100, 46), (102, 30)])
# 103-111 a movement that stays
tap(102.5, "PLAY"); move(7, [(102.2, 102), (102.8, 8), (103.6, 98)]); spin(102.6, "PRESET", -3); tap(103.2, "HOME"); chord(103.8, 7, [0, 7]); do(103.5, "press REC"); do(104.3, "release REC"); btn.append((F(103.5), F(104.3), "REC")); move(L, [(104.5, 32), (105.1, 4), (105.6, 48), (106.2, 20), (106.7, 32)]); move(R, [(104.5, 96), (105.2, 124), (105.9, 72), (106.7, 96)]); tap(106.8, "REC")
# 111-120 let go
move(7, [(110.4, 98), (110.9, 10), (111.8, 92), (116, 88), (119.6, 0)]); spin(110.7, "PRESET", -4); chord(112, 5, [0, 7, 12]); move(L, [(113, 32), (114.4, 10), (114.8, 32)]); move(R, [(113, 96), (114.4, 120), (114.8, 96)])
s, at = ["master 4096", "wait 2500", "wav take.wav"], 0.0
for f in range(FPS * LEN):
    end = (f + 1) * 1000 / FPS
    for c, ms in ev.get(f, []): s.append(c); at += ms
    w = int(round(end - at)); s += [f"wait {w}", f"shot f/{f:05d}.png"]; at += w
(OUT / "script.txt").write_text("\n".join(s + ["wavstop"]) + "\n")
# the curves as the film wants them: a value for every frame
full = {}
for n, c in curves.items():
    v, r = c[min(c)], []
    for f in range(FPS * LEN): v = c.get(f, v); r.append(round(v, 2))
    full[n] = r
(OUT / "state.json").write_text(json.dumps({"cc": full, "keys": hold, "spin": knob, "btn": btn}))
# the melody: struck strings (Karplus-Strong), made here
SR = 44100; out = np.zeros(SR * 16); rng = np.random.default_rng(3)
def pluck(t, note, g=.5, dur=3.0):
    p = SR / (440 * 2 ** ((note - 69) / 12)); n = int(p); b = rng.uniform(-1, 1, n); b = np.convolve(np.r_[b, b, b], np.ones(7) / 7, "same")[n:2 * n]; y = np.empty(int(SR * dur)); prev = 0.0
    for i in range(len(y)): x = b[i % n]; y[i] = x; b[i % n] = .9975 * (.5 * x + .5 * prev); prev = x
    a = int(t * SR); m = min(len(y), len(out) - a); out[a:a + m] += g * y[:m]
for i, n in enumerate([53, 60, 68, 72, 70, 68, 60, 63, 65, 72, 75, 80, 77, 72, 68, 65, 56, 63, 72, 75]): pluck(.15 + i * .36, n, .5 if i % 4 else .7)
out *= .7 / np.abs(out).max(); pcm = (out * 32767).astype("<i2")
with wave.open(str(OUT / "pluck.wav"), "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes(np.repeat(pcm, 2).tobytes())
print("script", len(s), "lines")

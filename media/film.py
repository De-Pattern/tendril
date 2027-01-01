# SPDX-License-Identifier: GPL-3.0-only
"""Render the film: python media/film.py TAKE OUT [EVERY [FROM TO]]. TAKE is media/record.sh's folder; the pictures go to OUT/*.jpg.
Chrome draws media/film.html, a few windows at once, each its own part of the two minutes."""
import http.server, os, subprocess, sys, tempfile, threading, time
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent; TAKE = Path(sys.argv[1]).resolve(); OUT = Path(sys.argv[2]).resolve(); OUT.mkdir(parents=True, exist_ok=True)
STILLS = sys.argv[3:4] == ["stills"]                # the thumbnail and the collage instead, into OUT
if STILLS: del sys.argv[3]
EVERY = int(sys.argv[3]) if len(sys.argv) > 3 else 1; A, B = (int(sys.argv[4]), int(sys.argv[5])) if len(sys.argv) > 5 else (0, 3600); WORKERS = int(os.environ.get("WORKERS", 6)); done = set()
TYPES = {".js": "text/javascript", ".css": "text/css", ".html": "text/html", ".png": "image/png", ".json": "application/json", ".woff2": "font/woff2"}
MAP = {"web": [ROOT / "web/site", ROOT / "platform/fm1-base/web", ROOT / "build/site"], "brand": [ROOT / "docs/brand"], "take": [TAKE], "media": [ROOT / "media"], "sim": [ROOT / "build/sim"]}
class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def say(self, code, body=b"", kind="text/plain"): self.send_response(code); self.send_header("Content-Type", kind); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
    def do_GET(self):
        p = self.path.split("?")[0].strip("/"); top, _, rest = p.partition("/")
        if rest == "panel.js": rest = "fm1panel.js"
        for d in MAP.get(top, []):
            f = (d / rest).resolve()
            if f.is_file() and d.resolve() in f.parents: return self.say(200, f.read_bytes(), TYPES.get(f.suffix, "application/octet-stream"))
        self.say(404)
    def do_POST(self):
        b = self.rfile.read(int(self.headers["Content-Length"] or 0)); k, n = self.path.strip("/").split("/")
        if k == "say": print("page:", b.decode()[:400], flush=True)
        elif k == "frame": (OUT / f"{int(n):05d}.jpg").write_bytes(b)
        elif k == "still": (OUT / Path(n).name).write_bytes(b)
        else: done.add(int(n))
        self.say(200)
class Srv(http.server.ThreadingHTTPServer):
    daemon_threads = True
    def handle_error(self, *a): pass                # a window that closed while talking
srv = Srv(("127.0.0.1", 0), H); threading.Thread(target=srv.serve_forever, daemon=True).start(); port = srv.server_address[1]
chrome = next(p for p in (os.environ.get("CHROME", ""), r"C:\Program Files\Google\Chrome\Application\chrome.exe", "/usr/bin/google-chrome") if p and Path(p).exists())
step = -(-(B - A) // WORKERS); step += -step % EVERY; parts = [(a, min(B, a + step)) for a in range(A, B, step)]
if STILLS: parts = [(0, 1)]
kids = []; t0 = time.time()
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
    for a, b in parts: kids.append(subprocess.Popen([chrome, "--headless=new", "--no-first-run", "--enable-unsafe-swiftshader", "--hide-scrollbars", "--window-size=1920,1080", "--disable-background-timer-throttling", "--disable-renderer-backgrounding", "--disable-extensions", "--remote-debugging-port=0", f"--user-data-dir={tmp}/{a}", f"http://127.0.0.1:{port}/media/{'stills' if STILLS else 'film'}.html?from={a}&to={b}&every={EVERY}"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
    limit = float(os.environ.get("LIMIT", 900))
    while len(done) < len(parts) and time.time() - t0 < limit: time.sleep(.3)
    for k in kids: k.terminate()
    for k in kids: k.wait()
print(f"{len(done)} of {len(parts)} parts, {len(list(OUT.glob('*.jpg')))} pictures, {time.time() - t0:.0f} s")
if STILLS or len(done) < len(parts) or EVERY > 1 or B - A < 3600: sys.exit(len(done) < len(parts))
# the sound: the firmware's own, its loudness turned as the performance says (controller 7), then the film itself
import array, json, wave
w = wave.open(str(TAKE / "take.wav")); x = array.array("h", w.readframes(w.getnframes())); v = json.loads((TAKE / "state.json").read_text())["cc"]["7"]; spf = w.getframerate() // 30
for i in range(0, len(x), 2):
    q = i // 2 / spf; k = min(int(q), len(v) - 1); m = min(k + 1, len(v) - 1); g = ((v[k] + (v[m] - v[k]) * (q - k)) / 104) ** 1.6
    x[i] = max(-32768, min(32767, int(x[i] * g))); x[i + 1] = max(-32768, min(32767, int(x[i + 1] * g)))
with wave.open(str(OUT.parent / "mix.wav"), "wb") as o: o.setparams(w.getparams()); o.writeframes(x.tobytes())
subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", "30", "-i", str(OUT / "%05d.jpg"), "-i", str(OUT.parent / "mix.wav"), "-af", "loudnorm=I=-15:TP=-1.2:LRA=11", "-c:v", "libx264", "-preset", "medium", "-crf", "17", "-pix_fmt", "yuv420p", "-vf", "scale=out_color_matrix=bt709:out_range=tv", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-c:a", "aac", "-b:a", "256k", "-ar", "48000", "-movflags", "+faststart", "-t", "120", str(OUT.parent / "tendril-film.mp4")], check=True)
print("film:", OUT.parent / "tendril-film.mp4")

# Oscillators, film, public site and 0.1

**Sound**
- SEED gained SINE, TRIANGLE, SAW and SQUARE: one steady middle C filling the body with a whole number of waves, corners
  rounded (polyBLEP). Choosing a seed by hand freezes the body, or silence coming in would wash it away. Patch PLAIN SAW.
- SEED PODS (RAIN) was about 20 dB below the other patches, found by measuring every factory patch. Its drops are now
  longer, lower and louder, about 15 dB up. All factory patches were measured again.
- Drips caught under a freeze dry slowly instead of never.

**Film** (media/)
- `perform.py` writes two minutes of playing; `record.sh` runs the real firmware in the simulator, sound and 30 screens a
  second together; `film.html` draws each picture; `film.py` renders and encodes it. `film.py TAKE OUT stills`: thumbnail, collage.
- The loudness is turned in the edit: loading a patch restores that patch's own volume, so a fade by MIDI volume jumped.
- The film itself is a release asset, not in the history (size).

**Public**
- Repository public after a scan of every commit for names, addresses, paths and keys: none.
- Site on the gh-pages branch, made by tools/site.py with the installer artifact of the 0.1 build (run 53199248367, commit 218f772).
- Identity FM-1_07000100: free on the hub's checker on this date. No samples, so fmhub.json has no `sounds` line.
- To update the site: run the build with a version, fetch `emu` and `installer`, run tools/site.py, commit to gh-pages.

**Not done**
- Never run on a real FM-1. The hub needs: installed from V15, installed from another firmware, left again to another one.
- After that: mark the release as full, send the hub form, open its mailed link, add its code to fmhub.json as `verify`.

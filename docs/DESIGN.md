# Design

Written = code exists and its test passes. Planned = not written yet.

## Engine (written: app/dsp/tendril.c)
- BODY: mono 16-bit ring, 131072 samples: 2.97 s, 5.9 s or 11.9 s by averaging 1, 2 or 4 samples (LENGTH).
- FIBRE: 48 masses and springs along the body. LEFT and RIGHT are hands that drag it. Displacement moves where grains
  read; the fibre's speed bends their pitch. GRIP, GIVE (spring back or stay bent), TENSION.
- Four LOOPS with their own start, length, speed, level, pitch and pan; up to 24 grains between them.
- TWINE: loops pull each other's phase (PULL), gain (SHADE, decided per grain) and place (LEAN), in five patterns.
- PATH: a seed rolls between the four loops, thrown or along up to 16 points.
- Gestures: FLUTTER, SWELL, BITE, RATTLE, GROWL.
- After the grains, at half rate: VOCKEYS, SPECTRA (16 partials from a 512-point FFT), WATER, SPACE.
- SEEDS: six built-in sounds, so it plays with no input.

## Look (planned)
One living image a page: the buffer as a fibre that looks like real, touchable material, with depth, soft light and a
surface that dents and stretches. Much empty space, little text, a restrained palette in light and in dark. The
richest version is in the emulator, the patcher and the phone page; the FM-1's 240 x 240 screen gets as much as runs
without costing audio.

## Memory (estimate, to be checked by the first firmware build)
body 256 KB + reverb 24 KB + engine about 20 KB, of the platform's 464 KB budget (ram_layout = "packed").

## Open questions
- Speed on the FM-1 is unknown until it is built and run there. PC figures do not carry over.
- Bluetooth audio in: KARMA's receiver borrows 32 KB; td_body_size() can lend the end of the body.
- Package identity: FM-1_07, unused in the hub catalogue read on 2026-12-31.

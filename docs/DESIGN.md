# Design

Written = code exists and its test passes. Planned = not written yet.

## Engine (written: app/dsp/tendril.c)
- BODY: mono 16-bit ring, 126976 samples: 2.88 s, 5.8 s or 11.5 s by averaging 1, 2 or 4 samples (LENGTH).
- FIBRE: 48 masses and springs along the body. LEFT and RIGHT are hands that drag it. Displacement moves where grains
  read; the fibre's speed bends their pitch. GRIP, GIVE (spring back or stay bent), TENSION.
- Four LOOPS with their own start, length, speed, level, pitch and pan; up to 24 grains between them.
- TWINE: loops pull each other's phase (PULL), gain (SHADE, decided per grain) and place (LEAN), in five patterns.
- PATH: a seed rolls between the four loops, thrown or along up to 16 points.
- Gestures: FLUTTER, SWELL, BITE, RATTLE, GROWL.
- After the grains, at half rate: VOCKEYS, SPECTRA (24 partials from a 1024-point FFT, drawn to the chord or a scale), WATER, SPACE.
- SEEDS: six built-in sounds, so it plays with no input.

## Look (written)
Ink on paper: near-black, greys and eggshell, copper used sparingly. The FM-1's screen is drawn with one pen stroke of
varying pressure, stippling for tone and hatching for shadow. The web cord is 110 strands of ink that blot and drip. The
phone's Seed, Tilt and Freeze are drawn by a moving plotter pen. A plotter version of the FM-1 screens was tried and put
aside: docs/ideas.

## Memory (from the build)
460,036 B of 475,136 B used with Bluetooth audio in; 15,100 B free, of which 8,192 B stay spare.

## Bluetooth audio in (written, not tried on hardware)
A phone sees a speaker called Tendril. SBC only. Received packets wait in a ring of 32, are decoded in the main loop
into 93 ms of sound kept about 70 ms full, and read by the audio interrupt with a servo of up to 1000 ppm. Bluetooth MIDI
is off meanwhile. tests/bt_in.sh encodes two tones as a phone does and checks what comes out with the clocks 300 ppm apart.

## Open questions
- Speed on the FM-1. PC figures do not carry over.
- The pen-and-ink screens cost 35 to 45 % more than the first ones in the simulator, whole run compared.
- The Bluetooth link, and USB host between two FM-1s.

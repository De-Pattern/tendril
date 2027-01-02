# 2 January 2027: pencil strands, time and spectra, two kinds of recording

The hatched stems of this morning were not wanted: back to the first strands and their movement, sketchier.

- **Look**: every strand is a row of separate pencil strokes that overshoot and are gone over again. No drops, no stems. Brown is
  now electric blue everywhere (screen, site, logo, film page). Red means only one thing: sound being recorded.
- **Hands** (`app/dsp/tendril.c`): no varispeed. They move the place that is read (time), slow the loops through stretched places,
  and scrub with short grains. Every grain has a filter whose band follows its place between the hands (spectra). New knob SPECTRA;
  PITCH is beside it on the first page. Test: a kneaded middle C stays centred on 262.9 Hz (261.8 still); the old engine gave 333.
- **WATER**: RIPPLE (drift, rising bubbles, short moving returning delay), sharper resonance.
- **SPECTRA**: FFT of 1024 for 512, 24 sines for 16, each keeps its own partial from look to look; WARP; breath; level matched.
- **REC**: tap = sound (waits for some, so silence never wipes the body), hold = knobs. SAVE + knob stops one; REC + SAVE all.
- **Keys** are lit, same brightness setting as the buttons, KEYS DARK/LIT.
- P_HUE, P_WRIP and P_SWARP are at the end of the table. The patch record grew, so patches kept by a 0.1 build are not read.
- Checked: engine tests, all six simulator scripts. Patch levels within 1.5 dB of before. PC time +9 % for the whole CLAY page.
- To do once the look and sound are approved: film, thumbnail, collage, new installer.

## Later the same day: TAPE, and version 0.2

- **TAPE** (P_TAPE, CC 28, CLAY row 2): how much the hands bend speed and pitch. At 0 the new hands; at full the first version's
  exactly (no band, no hurry, loops not slowed); a mix between. Measured against the old engine with the same hands: spread 173 Hz,
  the old one 170, without TAPE 18. SIZE, which was there, is on GRAIN.
- Patches now keep 128 places for parameters, so later knobs do not make kept patches unreadable. 0.1 patches are not read.
- The patch page shows the late parameters in their own groups. Brown is gone from the site's styles too.
- 0.2 built by CI run 53283642647: free 9 KB of RAM with 8 KB kept spare. Engine tests, six simulator scripts: all pass.
- Film recorded again and drawn again; thumbnail shows the tendril; the collage has sixteen screens.
- Still never run on a real FM-1.
- **Purple** instead of blue, asked for before 0.2 went live: screen, site, logo, icons, film, pictures.
- **Colour, chosen from eight purples**: a grey purple (SLATE) is the standard; WINE is a setting (COLOUR, GLO row 3). PATH's SEED knob is now ROLL: two knobs had one name.
- **0.2 published** (pre-release, site, installer, film). CI run 53285928954, free RAM 9068 B. Waiting for the first test on a real FM-1, then The Firmware Hub.
- **First test on a real FM-1, by De-Pattern, 2 January 2027**: installed from stock; Ligature over it, Tendril again; no clicks, dropouts or crashes; patches kept over power-off; sound in (Bluetooth or USB) worked. 0.2 becomes a full release and goes to The Firmware Hub.
- **Sent to The Firmware Hub** on 2 January 2027, 10:58 by the hub's clock. Its check starts when De-Pattern opens the mailed link; `verify` is in fmhub.json.

## SPECTRA, more musical (after 0.2)

- De-Pattern, after playing it: "i still think that Spectra could be more musical" (the FX page's SPECTRA).
- Measured first, with one four-chord song: of what it sang, 7 to 67 % was an overtone of the chord, and tones chased the sound.
- First try, every sine pulled to its nearest note: 32 to 92 %, and they still wandered. Dropped.
- Now **a voice keeps one note and swells there**; the sound moves from voice to voice. Weak partials beside a strong one are left
  out, they were only roughness. A long SLIDE leads each voice to its nearest note of the next chord. 95 to 100 %.
- **TUNE** (default 110) and **NOTES** (KEYS, ALL 12, MAJOR, MINOR, PENTA, MINOR 5, FIFTHS, OCTAVES) on the page's second row, CC 29 and 30.
  TUNE 0 is the old way. Patches from 0.2 load, with TUNE at 110.

## WATER struck (after 0.2)

- Asked for: impulses, taken from the sound by a multiband follower, tapping a spectral membrane that can be damped and tuned; four
  new knobs; root and scale in the global settings.
- **PING** (flow to struck), **DAMP**, **DECAY**, **SCALE** on WATER's second row, CC 31, 14, 15, 3. Eight bands watch for sudden swells;
  each taps a round skin (sixteen modes at a drumhead's own ratios) at another place. PING 0 is WATER as it was.
- **ROOT** and **SCALE** in GLO, last row. PLAYED follows the lowest note. SPECTRA's NOTES is now KEYS or SCALE, and SCALE is this key.
- Settings are now kept in 32 places. Those saved by 0.2 are read and moved over.
- New factory patch TAUT SKIN, eleventh.
- The body is 2.88 s instead of 2.97 s: SPECTRA alone had left 5.6 KB of RAM free, and 8 KB are kept spare.

## One FM-1 into another

- De-Pattern asked to advertise it: USB-C to USB-C data cable, "running any fw". Checked first. **Not any**: tests/fm1_link.sh feeds the
  platform's own descriptors to the host's parser. Stereo 16-bit firmwares are taken (Tendril among them); 4 and 8 channels are not; MIDI-only
  ones send no sound. The stock firmware is said by reviews to send USB audio; its descriptor was not seen.
- ChoralRoot 0.31 linked two FM-1s by a plain cable on their own batteries, for MIDI. Sound this way has not been tried on two FM-1s: the pages say so until it has.
- **Heard working, by De-Pattern, 2 January 2027**: one FM-1 into another. The sender was Ravel (bare metal, unchanged) on the oldest version of the FM-1. The notes saying it was untried are gone; it is in fmhub.json.

## Clearing, saving, and seeing what is recorded (after 0.2)

- Asked for: a way to clear the buffer; a way to save patches; "recording into the buffer is kind of ambiguous".
- **Clear**: hold REC, press SEL. The render fades out in 14 ms, the main loop wipes the body unheard, and it comes back listening. SEED goes to NONE.
- **Save**: SAVE opens a list of places with the name to edit; SAVE again keeps it. Before, one tap wrote over the patch at once, and another
  place needed SAVE and a key, which nobody could guess. Turning PRESETS shows the same list.
- **Recording**: the CLAY page says HELD, WAITING FOR SOUND or RECORDING with the seconds, and a red line grows from the right over the new part.
- What SEL and REC do is unchanged; De-Pattern is to be asked first.

## 0.3 published as a test version

- De-Pattern said to publish it. The install page installs 0.3 and says it is a test version; on GitHub it is a pre-release, and 0.2 stays the
  latest full release, which the hub is reviewing.
- Once 0.3 has been played on a real FM-1: empty `TEST` in tools/site.py, the front page's button and the README's line, and make v0.3 a full release.

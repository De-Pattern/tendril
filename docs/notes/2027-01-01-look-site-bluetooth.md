# 2027-01-01: look, site, phone, Bluetooth audio in

- Name kept: TENDRIL. Logo: the open strand of ink, the word behind it; icons have the strand alone.
- Look changed twice on the maker's word: from soft 3D to ink on paper, then every screen element redrawn as pen work
  with stippling. Kept: the FM-1 screens as they are, the web cord, the patch page.
- Phone page: Cord, Seed, Tilt, Freeze. The last three are drawn by a plotter pen with tiny characters; the seed's place
  is written in large ruled numerals. Tilt needs a real phone and has not been tried.
- Bluetooth audio in: receiver from fm1-audio-router put into app/bt, hooks as patches/fm1-base/0003 and bsp/0002.
  BT is now OFF, MIDI or AUDIO. First build lacked two radio registers; then the address check mistook the decoder's
  constants for hardware, so sbc_dec is marked vendored.
- Sound test: tones come back 43 to 61 dB clean, no gaps, clocks up to 300 ppm apart.
- Manual page, fmhub.json, firmware.json keys.

Not done: anything on a real FM-1. The hub asks for that, a public repo, and a release.

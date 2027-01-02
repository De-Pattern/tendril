# Tendril

![Tendril](docs/brand/logo.png)

Granular firmware for the M-VAVE FM-1. Whatever plays into it becomes a cord between two knobs: pull it, knead it,
freeze it, let it spring back. Four loops of different lengths read it and pull at one another.

**Status: a test build. It has not been run on a real FM-1 yet.** It builds, fits, and passes its tests on a PC and in
the simulator. Speed, battery life and the Bluetooth link are unknown until someone plays one.

- **Sound in** over USB from a computer, over Bluetooth from a phone, from a powered USB sound card, or from six seeds
  made in code
- **Two hands**: LEFT and RIGHT knead time and spectrum, TAPE lets them bend speed and pitch, GIVE decides whether it springs back
- **Four loops** that change one another's timing, loudness and place, grain by grain
- **Five gestures** on the keys: flutter, swell, bite, rattle, growl
- **After the grains**: WATER (resonators), VOCKEYS (vocoder), SPECTRA (resynthesis), SPACE
- **Two kinds of recording**: tap REC for sound, hold REC for knobs; ten movements, each looping at its own length
- **An optional sequencer**: steps, a graph with two ways out of every step, a grid, or bits
- MIDI over USB, Bluetooth and TRS, as a device or a USB host. 32 patches, kept with everything else at power-off
- Dark and light screens, dimmable buttons, battery level
- A browser version, a patch page and a phone controller in [web/site](web/site)

## Build

Linux or WSL. `tools/build.sh` builds the firmware, `tools/sim.sh tests/sim/*.txt` runs the simulator,
`tests/run_tests.sh` and `tests/bt_in.sh` test the engine and Bluetooth sound. Every push runs all of them.

[Design](docs/DESIGN.md), [notes for every step](docs/notes), [where things come from](docs/SOURCES.md).

Licence: GPL-3.0-only. Tendril is not made by M-VAVE.

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* Every parameter: its name on the screen, its range, where it starts, how its value reads, its MIDI CC (0: none).
 * The order is tendril.h's. Patches, motion, MIDI, the editor and the phone page all go by this table. */
#pragma once
#include "dsp/tendril.h"

enum { F_PCT, F_BI, F_SEMI, F_LIST, F_INT, F_DB, F_RATE, F_MS, F_BITS, F_NOTE, F_BPM };
typedef struct { const char *name; int16_t lo, hi, def; uint8_t fmt, cc; const char *list; } param_t;
#define LP(s, l, sp, lv, pi, pa, c) \
    {"START", 0, 127, s, F_PCT, c, 0}, {"LENGTH", 1, 127, l, F_PCT, c + 1, 0}, {"SPEED", -64, 63, sp, F_RATE, c + 2, 0}, \
    {"LEVEL", 0, 127, lv, F_PCT, c + 3, 0}, {"PITCH", -24, 24, pi, F_SEMI, c + 4, 0}, {"PAN", -64, 63, pa, F_BI, c + 5, 0}
static const param_t PARAM[P_N] = {
    {"LEFT", 0, 127, 32, F_PCT, 16, 0}, {"RIGHT", 0, 127, 96, F_PCT, 17, 0}, {"GRIP", 0, 127, 52, F_PCT, 18, 0},
    {"GIVE", 0, 127, 46, F_PCT, 19, 0}, {"TENSION", 0, 127, 40, F_PCT, 20, 0}, {"TOUCH", 0, 127, 50, F_PCT, 21, 0},
    {"INPUT", 0, 127, 127, F_PCT, 22, 0}, {"KEEP", 0, 127, 0, F_PCT, 23, 0}, {"FEED", 0, 127, 0, F_PCT, 24, 0},
    {"LENGTH", 0, 2, 0, F_LIST, 0, "3 SEC\0" "6 SEC\0" "12 SEC\0"},
    {"SEED", 0, 10, 0, F_LIST, 0, "NONE\0REED\0BELL\0CHOIR\0RAIN\0GUT\0ROOT\0SINE\0TRIANGLE\0SAW\0SQUARE\0"}, {"GAIN", -24, 24, 0, F_DB, 0, 0},
    LP(18, 76, 32, 100, 0, -30, 40), LP(40, 64, 25, 84, 0, 30, 46), LP(8, 90, 20, 70, -12, -12, 52), LP(60, 50, 41, 56, 12, 14, 58),
    {"SIZE", 0, 127, 72, F_MS, 70, 0}, {"DENSITY", 0, 127, 64, F_PCT, 71, 0}, {"SHAPE", 0, 127, 64, F_PCT, 72, 0},
    {"SCATTER", 0, 127, 24, F_PCT, 73, 0}, {"SPREAD", 0, 127, 50, F_PCT, 74, 0}, {"DETUNE", 0, 127, 8, F_PCT, 75, 0},
    {"REVERSE", 0, 127, 0, F_PCT, 76, 0}, {"PITCH", -24, 24, 0, F_SEMI, 77, 0},
    {"PULL", -64, 63, 0, F_BI, 80, 0}, {"SHADE", -64, 63, 0, F_BI, 81, 0}, {"LEAN", -64, 63, 0, F_BI, 82, 0},
    {"TWINE", 0, 4, 0, F_LIST, 83, "RING\0PAIRS\0ROOT\0KNOT\0PREY\0"},
    {"X", 0, 127, 64, F_PCT, 12, 0}, {"Y", 0, 127, 64, F_PCT, 13, 0}, {"ROLL", 0, 127, 0, F_PCT, 84, 0},
    {"PATH", 0, 127, 0, F_PCT, 85, 0}, {"DRAG", 0, 127, 0, F_PCT, 86, 0},
    {"FLUTTER", 0, 127, 0, F_PCT, 102, 0}, {"SWELL", 0, 127, 0, F_PCT, 103, 0}, {"BITE", 0, 127, 0, F_PCT, 104, 0},
    {"RATTLE", 0, 127, 0, F_PCT, 105, 0}, {"GROWL", 0, 127, 0, F_PCT, 106, 0},
    {"VOICE", 0, 1, 0, F_LIST, 0, "ALWAYS\0KEYS\0"}, {"ATTACK", 0, 127, 20, F_PCT, 78, 0}, {"RELEASE", 0, 127, 50, F_PCT, 79, 0},
    {"KEYS", 0, 2, 0, F_LIST, 0, "PITCH\0CELLS\0TOUCH\0"},
    {"WATER", 0, 127, 0, F_PCT, 87, 0}, {"DEPTH", 0, 127, 40, F_PCT, 88, 0}, {"SHIFT", -64, 63, 0, F_BI, 89, 0},
    {"BEND", -64, 63, 0, F_BI, 90, 0}, {"SWELLS", 0, 127, 70, F_PCT, 91, 0}, {"WIDTH", 0, 127, 80, F_PCT, 92, 0},
    {"VOCKEYS", 0, 127, 0, F_PCT, 93, 0}, {"DECAY", 0, 127, 40, F_PCT, 94, 0}, {"FORMANT", -64, 63, 0, F_BI, 95, 0},
    {"CARRIER", -64, 63, 0, F_BI, 107, 0},
    {"SPECTRA", 0, 127, 0, F_PCT, 108, 0}, {"FOCUS", 0, 127, 90, F_PCT, 109, 0}, {"SLIDE", 0, 127, 40, F_PCT, 110, 0},
    {"SHIFT", -24, 24, 0, F_SEMI, 111, 0}, {"ODD EVEN", -64, 63, 0, F_BI, 112, 0},
    {"DRIVE", 0, 127, 12, F_PCT, 113, 0}, {"TILT", -64, 63, 0, F_BI, 114, 0}, {"SPACE", 0, 127, 24, F_PCT, 115, 0},
    {"SIZE", 0, 127, 80, F_PCT, 116, 0}, {"DAMP", 0, 127, 50, F_PCT, 117, 0},
    {"DRY", 0, 127, 0, F_PCT, 118, 0}, {"LEVEL", 0, 127, 96, F_PCT, 7, 0}, {"GLIDE", 0, 127, 30, F_PCT, 5, 0},
    {"MODE", 0, 4, 0, F_LIST, 0, "OFF\0STEP\0GRAPH\0GRID\0BITS\0"}, {"RATE", 0, 7, 3, F_LIST, 0, "1/1\0" "1/2\0" "1/4\0" "1/8\0" "1/16\0" "1/32\0" "1/8T\0" "1/16T\0"},
    {"STEPS", 1, 16, 16, F_INT, 0, 0}, {"GATE", 1, 127, 64, F_PCT, 0, 0},
    {"BRANCH", 0, 4, 0, F_LIST, 0, "TURNS\0CHANCE\0LOUD\0BITS\0A ONLY\0"}, {"X EVERY", 1, 8, 1, F_INT, 0, 0}, {"Y EVERY", 1, 8, 4, F_INT, 0, 0},
    {"SCALE", 0, 7, 2, F_LIST, 0, "ALL 12\0MAJOR\0MINOR\0DORIAN\0PHRYGIAN\0PENTA\0MINOR 5\0WHOLE\0"},
    {"ADD", 1, 15, 1, F_INT, 0, 0}, {"CURVE", 0, 15, 2, F_LIST, 0, "SINE\0TRI\0RAMP\0SQUARE\0EXP\0DOME\0SINE X2\0SINE X3\0HALF\0GRAY\0MIRROR\0X3\0X5\0STAIRS\0BENT\0AND\0"},
    {"INVERT", 0, 255, 0, F_BITS, 0, 0}, {"MASK", 0, 255, 255, F_BITS, 0, 0}, {"RANGE", 1, 48, 24, F_SEMI, 0, 0}, {"LOWEST", 24, 84, 48, F_NOTE, 0, 0},
    {"BIT TO", 0, 4, 0, F_LIST, 0, "NOTES\0BITE\0FREEZE\0CELLS\0HANDS\0"}, {"TEMPO", 40, 240, 96, F_BPM, 0, 0},
    {"SPECTRA", 0, 127, 84, F_PCT, 25, 0}, {"RIPPLE", 0, 127, 60, F_PCT, 26, 0}, {"WARP", -64, 63, 0, F_BI, 27, 0}, {"TAPE", 0, 127, 0, F_PCT, 28, 0},
    {"TUNE", 0, 127, 110, F_PCT, 29, 0}, {"NOTES", 0, 1, 0, F_LIST, 30, "KEYS\0SCALE\0"},
    {"PING", 0, 127, 0, F_PCT, 31, 0}, {"DAMP", 0, 127, 40, F_PCT, 14, 0}, {"DECAY", 0, 127, 64, F_PCT, 15, 0}, {"SCALE", 0, 127, 127, F_PCT, 3, 0},
};
#undef LP
static inline const char *param_word(const param_t *p, int v) { const char *s = p->list; while (v-- > 0) { while (*s) s++; s++; } return s; }

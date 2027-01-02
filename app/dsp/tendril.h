/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* TENDRIL's engine: portable C, no hardware, no libm, no double. The firmware, the emulator and the tests build this
 * same file.
 *
 * The BODY is a mono ring of the last few seconds. Along it lies a FIBRE: TD_NODES masses joined by springs. Two hands
 * hold the fibre and drag it. That moves two things: TIME (what the loops read, and how fast they pass through it) and
 * SPECTRA (each place between the hands keeps its own band: apart, they spread the sound thin; together, they pack it).
 * Never the pitch: that has its own knob. Four LOOPS of their own lengths walk the body as grains, and listen to one another. */
#pragma once
#include <stdint.h>

#define TD_RATE 44100.0f
#define TD_BLOCK 256
#define TD_BODY_N 126976u                     /* 2.88 s */
#define TD_NODES 48
#define TD_LOOPS 4
#define TD_GRAINS 24
#define TD_NOTES 6
#define TD_PARTIALS 24
#define TD_VERB_N 11696
#define TD_PATH 16

/* every parameter is an int16 in min..max (params.h has the table: names, ranges, defaults) */
enum {
    /* the clay */
    P_HANDL, P_HANDR, P_GRIP, P_GIVE, P_TENSION, P_TOUCH, P_FLOW, P_DECAY, P_FEED, P_TIME, P_SEED, P_INGAIN,
    /* four loops, six each: P_L0 + 6 * loop + PL_* */
    P_L0, P_L_LAST = P_L0 + 23,
    /* grains */
    P_SIZE, P_DENS, P_SHAPE, P_SCAT, P_SPREAD, P_DETUNE, P_REV, P_PITCH,
    /* twine: how the loops move one another */
    P_TWPHASE, P_TWGAIN, P_TWPOS, P_TWPAT,
    /* path: a seed rolling between the four loops */
    P_X, P_Y, P_PATHAMT, P_PATHRATE, P_FRICT,
    /* gestures, after wind players' extended techniques */
    P_FLUTTER, P_SWELL, P_BITE, P_RATTLE, P_GROWL,
    /* voice */
    P_GATE, P_ATK, P_REL, P_KEYMODE,
    /* after the grains */
    P_WMIX, P_WDEPTH, P_WSHIFT, P_WBEND, P_WSIZE, P_WSPREAD,
    P_VMIX, P_VDECAY, P_VFORM, P_VCARR,
    P_SMIX, P_SFOCUS, P_SSLIDE, P_SSHIFT, P_SODD,
    P_DRIVE, P_TILT, P_RMIX, P_RSIZE, P_RDAMP,
    P_DRY, P_LEVEL, P_GLIDE,
    /* the sequencer (seq.c) */
    P_SQMODE, P_SQRATE, P_SQLEN, P_SQGATE, P_SQBRANCH, P_SQXDIV, P_SQYDIV, P_SQSCALE,
    P_SQADD, P_SQSHAPE, P_SQXOR, P_SQAND, P_SQRANGE, P_SQBASE, P_SQDEST, P_TEMPO,
    /* added later, so at the end: older patches keep their places */
    P_HUE, P_WRIP, P_SWARP, P_TAPE, P_STUNE, P_SNOTES, P_WPING, P_WDAMP, P_WDECAY, P_WSCALE,
    P_N
};
enum { PL_START, PL_LEN, PL_SPEED, PL_LEVEL, PL_PITCH, PL_PAN };
enum { KM_PITCH, KM_CELLS, KM_GESTURE };
enum { GATE_DRONE, GATE_KEYS };

typedef struct {                        /* what the screen draws: written by the render, read whenever */
    float node[TD_NODES], vel[TD_NODES];
    float hand[2], grip;
    float loop_ph[TD_LOOPS], loop_u[TD_LOOPS], loop_env[TD_LOOPS], loop_gain[TD_LOOPS];
    struct { float u, pan, amp; uint8_t loop, on; } grain[TD_GRAINS];
    float water[8], voc[12];
    struct { float u, a, r; } hit[6];   /* WATER struck: where, how hard, how far its ring has run */
    float part_hz[TD_PARTIALS], part_amp[TD_PARTIALS];
    float seed_x, seed_y, in_peak, out_peak, head;
    float fresh, secs;                  /* how much of the body is new since it last began to take sound in, and its length */
    uint8_t frozen, active;
} td_view_t;

void td_init(int16_t *body, uint32_t body_n, int16_t *verb);   /* body_n <= TD_BODY_N; may be called again with less */
void td_body_size(uint32_t body_n);              /* lend the end of the body to someone else (Bluetooth audio) */
void td_params(const int16_t *p);                /* once a block, before td_render: the values to use */
void td_render(const float *in, float *out, int n);   /* stereo interleaved, +-1; n a multiple of 4, <= TD_BLOCK */
void td_key(int root, int scale);                /* the instrument's key: root 0 = as played, 1..12 = C..B; see GLOB in app.c for the scales */
void td_clear(void);                             /* empty the body: the sound fades, and td_clear_step (main loop) wipes it unheard */
int td_clear_step(void);
void td_freeze(int on);
int td_frozen(void);
void td_note_on(int note, int vel);
void td_note_off(int note);
void td_notes_off(void);
void td_cell(int cell, int of, float pressure);  /* CELLS: a finger on slice cell of `of`; pressure 0 lifts it */
void td_gesture(int which, float amount);        /* 0..4 = flutter, swell, bite, rattle, growl: held on top of the knob */
void td_push(float dx, float dy);                /* throw the seed */
void td_path(const uint8_t *xy, int n);          /* up to TD_PATH points, 0..127 each */
void td_panic(void);
void td_limit(int grains);                       /* at most this many at once (an overloaded render sheds some) */
void td_seed_begin(int which);                   /* main loop: grow a sound in the body ... */
int td_seed_step(void);                          /* ... a part a call; 0 once done */
const td_view_t *td_view(void);
void td_peaks(uint8_t *out, int n);              /* n columns of the body's loudness, oldest first, 0..255 */
int td_twine(int pattern, int listener, int speaker);
float td_sin(float turns);
float td_exp2(float x);

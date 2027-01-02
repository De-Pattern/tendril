/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 De-Pattern */
/* TENDRIL: the instrument around the engine. Part of the unity build (device/unity.c, host/plat_host.c). */
#include "params.h"
#include "seq.h"
#include "motion.h"

static inline float td_max(float a, float b) { return a > b ? a : b; }
static inline float td_min(float a, float b) { return a < b ? a : b; }
#define REC_MAGIC 0x54445231u             /* "TDR1" */
#define P_ROOM 128                        /* places for parameters in a kept patch: more than there are, so a later version still reads it */
static int16_t body[TD_BODY_N] __attribute__((section(".pool")));
static int16_t verb[TD_VERB_N] __attribute__((section(".pool")));

/* ------------------------------------------------------------------ state --- */
enum { G_LIGHT, G_LAMPS, G_CHAN, G_CCOUT, G_BLE, G_HOST, G_OCT, G_INLEVEL, G_KEYLT, G_TINT, G_ROOT, G_SCALE, G_N };
#define G_ROOM 32                                /* places kept for settings: later ones do not lose the kept */
static const param_t GLOB[G_N] = {
    {"SCREEN", 0, 1, 0, F_LIST, 0, "DARK\0LIGHT\0"}, {"LIGHTS", 0, 4, 2, F_LIST, 0, "OFF\0LOW\0MID\0HIGH\0FULL\0"},
    {"CHANNEL", 0, 16, 0, F_LIST, 0, "ALL\0" "1\0" "2\0" "3\0" "4\0" "5\0" "6\0" "7\0" "8\0" "9\0" "10\0" "11\0" "12\0" "13\0" "14\0" "15\0" "16\0"},
    {"KNOB OUT", 0, 1, 1, F_LIST, 0, "OFF\0ON\0"}, {"BT", 0, 2, 1, F_LIST, 0, "OFF\0MIDI\0AUDIO\0"}, {"USB", 0, 1, 0, F_LIST, 0, "DEVICE\0HOST\0"},
    {"OCTAVE", -2, 2, 0, F_INT, 0, 0}, {"USB IN", 0, 1, 1, F_LIST, 0, "OFF\0ON\0"}, {"KEYS", 0, 1, 1, F_LIST, 0, "DARK\0LIT\0"}, {"COLOUR", 0, 1, 0, F_LIST, 0, "SLATE\0WINE\0"},
    {"ROOT", 0, 12, 0, F_LIST, 0, "PLAYED\0C\0C#\0D\0D#\0E\0F\0F#\0G\0G#\0A\0A#\0B\0"},
    {"SCALE", 0, 9, 4, F_LIST, 0, "ALL 12\0MAJOR\0MINOR\0DORIAN\0PENTA\0MINOR 5\0PHRYG\0WHOLE\0FIFTHS\0OCTAVES\0"},
};
static struct { uint32_t magic; int16_t g[G_ROOM], patch, kept; } gs;      /* kept: how many of g were saved */
static int16_t P[P_N], eff[P_N];
static char pname[13];
typedef struct {
    uint32_t magic; uint16_t ver, nparam;
    char name[12]; uint8_t frozen, npath, rsv[2];
    int16_t p[P_ROOM];
    step_t step[16]; uint8_t path[TD_PATH][2];
    lane_t lane[ML_LANES];
} patch_t;
typedef char patch_fits[sizeof(patch_t) <= PLAT_STORE_MAX && P_N <= P_ROOM ? 1 : -1];
static patch_t pbuf;
static uint8_t path[TD_PATH][2]; static int npath;
static float extra[P_N], hand_ofs[2];
static volatile int want_patch = -1, load_shed, dirty;
static int grain_cap = TD_GRAINS;
static uint32_t dirty_at;

int tendril_ble_off(void) { return gs.g[G_BLE] != 1; }

/* ---- Bluetooth audio in (bt/bt_receiver_device.c). The simulator and the emulator have no radio: a stand-in */
#include "bt/bt_in.h"
#define BT_OPEN_MS 120000u                        /* open to new phones this long after AUDIO is chosen */
#ifdef PLAT_HOST
static int bt_sim;
int bt_in_on(int on) { bt_sim = on ? BT_IN_PAIRING : BT_IN_OFF; return 1; }
void bt_in_pair(int on) { if (bt_sim) bt_sim = on ? BT_IN_PAIRING : BT_IN_WAITING; }
int bt_in_state(void) { return bt_sim; }
void bt_in_mix(float *lr, uint32_t n) { (void)lr, (void)n; }
#endif
static int bt_mode = -1, bt_was; static uint32_t bt_at, bt_open;
static void bt_poll(void)                         /* the setting applied once the knob has rested: turning past MIDI does not start it */
{
    int st;
    if (bt_mode != gs.g[G_BLE] && plat_ms() - bt_at > 500u) {
        const int boot = bt_mode < 0, was = bt_mode;
        bt_mode = gs.g[G_BLE];
        if (was == 2) bt_in_on(0);
        if (bt_mode == 2) {
            if (!bt_in_on(1)) app_say("BLUETOOTH", "NO RADIO");
            else if (!boot) { bt_in_pair(1); bt_open = plat_ms() | 1u; app_say("BLUETOOTH", "FIND TENDRIL"); }
        } else if (!boot) plat_ble_enable(bt_mode == 1);
    }
    if (bt_open && plat_ms() - bt_open > BT_OPEN_MS) { bt_open = 0; bt_in_pair(0); }
    st = bt_in_state();
    if (st >= BT_IN_CONNECTED && bt_was < BT_IN_CONNECTED) { bt_open = 0; app_say("BLUETOOTH", "SOUND IN"); }
    if (st < BT_IN_CONNECTED && bt_was >= BT_IN_CONNECTED && bt_mode == 2) app_say("BLUETOOTH", "LOST");
    bt_was = st;
}
void app_overload(void) { load_shed = 1; }

/* ---------------------------------------------------------------- patches --- */
typedef struct { const char *name; uint8_t frozen; int16_t v[24]; } factory_t;
#define END -1
static const factory_t FACTORY[] = {
    {"FIRST TOUCH", 1, {P_SEED, 1, P_RMIX, 40, P_SIZE, 84, END}},
    {"WET STONE", 1, {P_SEED, 2, P_WMIX, 92, P_WSHIFT, 9, P_SIZE, 60, P_RMIX, 46, P_DENS, 48, P_TWGAIN, 24, P_WRIP, 84, END}},
    {"SLOW BREATH", 1, {P_SEED, 3, P_SWELL, 50, P_SIZE, 104, P_TWPHASE, 30, P_TWGAIN, -40, P_RMIX, 64, P_TWPAT, 4, END}},
    {"SEED PODS", 1, {P_SEED, 4, P_SIZE, 24, P_SHAPE, 22, P_SCAT, 60, P_DENS, 84, P_RMIX, 50, P_TWPAT, 1, P_TWGAIN, 50, END}},
    {"PULLED GUT", 1, {P_SEED, 5, P_GRIP, 90, P_GIVE, 90, P_TENSION, 20, P_SIZE, 64, P_DRIVE, 34, END}},
    {"MYCELIUM", 1, {P_SEED, 6, P_SMIX, 74, P_SFOCUS, 70, P_SSLIDE, 90, P_SSHIFT, 12, P_RMIX, 70, P_SIZE, 90, P_SWARP, 14, END}},
    {"VOWEL ROOT", 1, {P_SEED, 1, P_VMIX, 100, P_VDECAY, 60, P_VFORM, 10, P_RMIX, 36, P_DENS, 80, END}},
    {"PLAIN SAW", 1, {P_SEED, 9, P_GATE, 1, P_ATK, 12, P_REL, 62, P_SCAT, 6, P_DETUNE, 14, P_SIZE, 78, P_DENS, 84, P_SPREAD, 70, P_RMIX, 34, END}},
    {"LIVE CLAY", 0, {P_DECAY, 70, P_RMIX, 30, P_DRY, 64, P_SIZE, 70, END}},
    {"OPEN HAND", 0, {P_INGAIN, 0, P_DRY, 90, P_RMIX, 20, END}},
    {"TAUT SKIN", 1, {P_SEED, 4, P_WMIX, 124, P_WPING, 127, P_WDEPTH, 40, P_WDAMP, 34, P_WDECAY, 74, P_WRIP, 30, P_SIZE, 30, P_SCAT, 50, P_DENS, 46, P_RMIX, 44, END}},
};
#define NFACTORY ((int)(sizeof FACTORY / sizeof FACTORY[0]))

static void copy_name(char *d, const char *s) { int i; for (i = 0; i < 12 && s[i]; i++) d[i] = s[i]; for (; i < 13; i++) d[i] = 0; }
static void defaults(void) { int i; for (i = 0; i < P_N; i++) P[i] = PARAM[i].def; }
static void mark(void) { dirty = 1; dirty_at = plat_ms(); }

static void patch_pack(patch_t *b)
{
    int i;
    uint32_t f = plat_lock();
    b->magic = REC_MAGIC; b->ver = 1; b->nparam = P_N;
    for (i = 0; i < 12; i++) b->name[i] = pname[i];
    b->frozen = (uint8_t)td_frozen(); b->npath = (uint8_t)npath; b->rsv[0] = b->rsv[1] = 0;
    for (i = P_N; i < P_ROOM; i++) b->p[i] = 0;
    for (i = 0; i < P_N; i++) b->p[i] = P[i];
    for (i = 0; i < 16; i++) { b->step[i] = STEP[i]; b->path[i][0] = path[i][0]; b->path[i][1] = path[i][1]; }
    for (i = 0; i < ML_LANES; i++) b->lane[i] = LANE[i];
    plat_unlock(f);
}
static int patch_unpack(const patch_t *b)
{
    int i;
    uint32_t f;
    if (b->magic != REC_MAGIC || b->ver != 1 || b->nparam > P_N) return 0;
    f = plat_lock();
    seq_let_go();
    defaults();
    for (i = 0; i < b->nparam; i++) P[i] = (int16_t)clamp(b->p[i], PARAM[i].lo, PARAM[i].hi);   /* (an older patch: what it lacks keeps its default) */
    for (i = 0; i < 16; i++) { STEP[i] = b->step[i]; if (STEP[i].a > 16) STEP[i].a = 0; if (STEP[i].b > 16) STEP[i].b = 0; path[i][0] = b->path[i][0] & 127; path[i][1] = b->path[i][1] & 127; }
    for (i = 0; i < ML_LANES; i++) {
        LANE[i] = b->lane[i];
        if (LANE[i].state != ML_PLAY || LANE[i].param >= P_N || !LANE[i].len || LANE[i].len > ML_N || !LANE[i].div || LANE[i].pos >= LANE[i].len) LANE[i].state = ML_FREE;
    }
    mo_rec = 0;
    npath = b->npath > TD_PATH ? 0 : b->npath;
    td_path(&path[0][0], npath);
    td_freeze(b->frozen);
    plat_unlock(f);
    for (i = 0; i < 12; i++) pname[i] = b->name[i];
    pname[12] = 0;
    return 1;
}
static void factory_load(int k)
{
    const int16_t *v;
    uint32_t f = plat_lock();
    seq_let_go(); seq_init(); mo_clear_all(); defaults();
    npath = 0; td_path(&path[0][0], 0);
    for (v = FACTORY[k % NFACTORY].v; v[0] != END; v += 2) P[v[0]] = v[1];
    td_freeze(FACTORY[k % NFACTORY].frozen);
    plat_unlock(f);
    copy_name(pname, FACTORY[k % NFACTORY].name);
}
static void patch_name(int k, char *t)            /* slot k's name, without loading it */
{
    struct { uint32_t magic; uint16_t a, b; char name[12]; } h;
    if (plat_store_head((uint32_t)(OBJ_PATCH0 + k), &h, sizeof h) == (int)sizeof h && h.magic == REC_MAGIC) { h.a = 0; for (; h.a < 12; h.a++) t[h.a] = h.name[h.a]; t[12] = 0; }
    else copy_name(t, k < NFACTORY ? FACTORY[k].name : "EMPTY");
}
static void factory_pack(int k, patch_t *b)       /* the factory's patch k (past the last: an empty one), nothing that sounds touched */
{
    const int16_t *v;
    uint8_t *raw = (uint8_t *)b;
    uint32_t i;
    for (i = 0; i < sizeof *b; i++) raw[i] = 0;
    patch_name(k, b->name);
    if (k >= NFACTORY) return;
    b->magic = REC_MAGIC; b->ver = 1; b->nparam = P_N; b->frozen = FACTORY[k].frozen;
    for (i = 0; i < P_N; i++) b->p[i] = PARAM[i].def;
    for (v = FACTORY[k].v; v[0] != END; v += 2) b->p[v[0]] = v[1];
    for (i = 0; i < 16; i++) { b->step[i].note = (int8_t)((i * 5) % 11); b->step[i].on = 1; b->step[i].byte = (uint8_t)(i * 17); }
}
static void patch_load(int k)
{
    int n = plat_store_load((uint32_t)(OBJ_PATCH0 + k), &pbuf, sizeof pbuf);
    if (n != (int)sizeof pbuf || !patch_unpack(&pbuf)) factory_load(k < NFACTORY ? k : NFACTORY - 1);
    gs.patch = (int16_t)k;
    if (P[P_SEED]) td_seed_begin(P[P_SEED]);
    mark();
}
static int patch_save(int k)
{
    if (pname[0] == 0) { static const char L[] = "HAND "; int i; for (i = 0; i < 5; i++) pname[i] = L[i]; pname[5] = (char)('0' + (k + 1) / 10); pname[6] = (char)('0' + (k + 1) % 10); pname[7] = 0; }
    patch_pack(&pbuf);
    if (plat_store_save((uint32_t)(OBJ_PATCH0 + k), &pbuf, sizeof pbuf)) return 0;
    gs.patch = (int16_t)k;
    plat_store_save(OBJ_SETTINGS, &gs, sizeof gs);
    return 1;
}
static void autosave(void)                        /* as you left it: a while after the last change, at most once a minute */
{
    static uint32_t last;
    uint32_t now = plat_ms();
    if (!dirty || now - dirty_at < 8000u || (last && now - last < 60000u)) return;
    dirty = 0; last = now;
    patch_pack(&pbuf);
    plat_store_save(OBJ_LIVE, &pbuf, sizeof pbuf);
    plat_store_save(OBJ_SETTINGS, &gs, sizeof gs);
}

void app_init(void)
{
    int i, ok;
    td_init(body, TD_BODY_N, verb);
    seq_init();
    i = plat_store_load(OBJ_SETTINGS, &gs, sizeof gs);
    ok = gs.magic == REC_MAGIC ? i : 0;
    if (ok == 28) { gs.patch = gs.g[10]; gs.kept = 10; }                     /* 0.2: ten settings, then the patch */
    else if (ok != (int)sizeof gs) { gs.magic = REC_MAGIC; gs.patch = gs.kept = 0; }
    for (i = clamp(gs.kept, 0, G_N); i < G_N; i++) gs.g[i] = GLOB[i].def;
    gs.kept = G_N;
    for (i = 0; i < G_N; i++) gs.g[i] = (int16_t)clamp(gs.g[i], GLOB[i].lo, GLOB[i].hi);
    gs.g[G_HOST] = 0;                             /* never kept: every start can be updated over USB */
    gs.patch = (int16_t)clamp(gs.patch, 0, NPATCH - 1);
    factory_load(gs.patch < NFACTORY ? gs.patch : 0);
    if (plat_store_load(OBJ_LIVE, &pbuf, sizeof pbuf) == (int)sizeof pbuf) patch_unpack(&pbuf);
    for (i = 0; i < P_N; i++) eff[i] = P[i];
    td_key(gs.g[G_ROOT], gs.g[G_SCALE]); td_params(eff);
    if (P[P_SEED]) td_seed_begin(P[P_SEED]);
    plat_usb_audio_route(1);
}

/* ------------------------------------------------------------------- MIDI --- */
static void midi_cc(int cc, int v)
{
    int i;
    if (cc == 1) { td_gesture(1, (float)v / 127.0f); return; }
    if (cc == 64) { td_freeze(v > 63); return; }
    if (cc == 14 || cc == 15) { td_push(cc == 14 ? (float)(v - 64) / 16.0f : 0, cc == 15 ? (float)(v - 64) / 16.0f : 0); return; }   /* throw the seed */
    if (cc == 120 || cc == 123) { td_notes_off(); return; }
    for (i = 0; i < P_N; i++) if (PARAM[i].cc == cc) {
        const param_t *p = &PARAM[i];
        int to = p->lo + (v * (p->hi - p->lo) + 63) / 127;
        if (mo_rec) mo_touch(i, P[i]);
        P[i] = (int16_t)to;
        dirty = 1;
        return;
    }
}
static void midi_in(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        int st = (int)(pkt >> 8 & 0xFFu), d1 = (int)(pkt >> 16 & 0x7Fu), d2 = (int)(pkt >> 24 & 0x7Fu);
        if (st == 0xF8) { seq_clock(eff); continue; }
        if (st == 0xFA || st == 0xFB) { if (st == 0xFA) seq_start(1); Q_.playing = 1; Q_.clocked = 1; continue; }
        if (st == 0xFC) { seq_start(0); Q_.clocked = 0; continue; }
        if (st >= 0xF0 || (gs.g[G_CHAN] && (st & 15) != gs.g[G_CHAN] - 1)) continue;
        switch (st & 0xF0) {
        case 0x90: if (d2) { td_note_on(d1, d2); break; }   /* fall through */
        case 0x80: td_note_off(d1); break;
        case 0xB0: midi_cc(d1, d2); break;
        case 0xC0: want_patch = d1 % NPATCH; break;
        case 0xD0: td_gesture(1, (float)d1 / 127.0f); break;
        default: break;
        }
    }
}

#ifdef PLAT_WEB                            /* the emulator's input: the page writes frames here (stereo, +-1) */
#define WIN 8192u
static float win[2 * WIN]; static uint32_t win_w, win_r;
__attribute__((used, visibility("default"))) float *tendril_in(void) { return win; }
__attribute__((used, visibility("default"))) uint32_t tendril_in_at(void) { return win_w % WIN; }
__attribute__((used, visibility("default"))) void tendril_in_add(uint32_t n) { win_w += n; if (win_w - win_r > 2048u) win_r = win_w - 1024u; }
#endif

/* ----------------------------------------------------------------- render --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float in[2 * APP_BLOCK], out[2 * APP_BLOCK], gain;
    static int quarter; static uint32_t calm;
    const int32_t *u = gs.g[G_INLEVEL] ? plat_usb_audio_in() : 0;
    const float to = (float)master_q12 / 4096.0f * 8300000.0f;
    uint32_t i;
    midi_in();
    if (++quarter >= 4) { quarter = 0; mo_tick(P, extra); }
    for (i = 0; i < P_N; i++) eff[i] = P[i];
    mo_apply(eff);
    for (i = 0; i < 2; i++) eff[P_HANDL + i] = (int16_t)clamp(eff[P_HANDL + i] + (int)(Q_.hand[i] + hand_ofs[i]), 0, 127);
    seq_block(eff, (float)n / TD_RATE);
    td_key(gs.g[G_ROOT], gs.g[G_SCALE]); td_params(eff);
    if (load_shed) { load_shed = 0; calm = 0; grain_cap = grain_cap > 8 ? grain_cap - 2 : 6; td_limit(grain_cap); }
    else if (++calm > 340u && grain_cap < TD_GRAINS) { calm = 0; td_limit(++grain_cap); }
    for (i = 0; i < 2 * n; i++) in[i] = u ? (float)u[i] * (1.0f / 8388608.0f) : 0.0f;
    bt_in_mix(in, n);
#ifdef PLAT_WEB
    for (i = 0; i < n && win_r != win_w; i++, win_r++) { in[2 * i] += win[2 * (win_r % WIN)]; in[2 * i + 1] += win[2 * (win_r % WIN) + 1]; }
#endif
    PLAT_FAR(td_render)(in, out, (int)n);          /* (it runs from RAM: app/tools/ram_engine.py) */
    for (i = 0; i < n; i++) {
        gain += (to - gain) * 0.004f;
        lr[2 * i] = (int32_t)(out[2 * i] * gain);
        lr[2 * i + 1] = (int32_t)(out[2 * i + 1] * gain);
    }
}
void app_panic(void) { seq_start(0); td_panic(); }

/* ------------------------------------------------------------------ pages --- */
#define GL(i) (1000 + (i))
#define LOOPP(k) (2000 + (k))                     /* of the loop ALGORITHM picks */
#define STEPP(k) (3000 + (k))                     /* of the step ALGORITHM picks: note, byte, cord A, cord B */
#define NO -1
enum { PG_CLAY, PG_TOUCH, PG_GRAIN, PG_LOOPS, PG_TWINE, PG_PATH, PG_WATER, PG_VOICE, PG_SPEC, PG_SPACE, PG_SEQ, PG_SET, PG_N };
typedef struct { const char *name; int8_t btn; uint8_t rows; int16_t it[4][4]; } page_t;
static const page_t PAGE[PG_N] = {
    {"CLAY", B_HOME, 4, {{P_HANDL, P_HANDR, P_HUE, P_PITCH}, {P_GRIP, P_GIVE, P_TENSION, P_TAPE}, {P_FLOW, P_DECAY, P_FEED, P_INGAIN}, {P_TIME, P_SEED, P_DRY, P_LEVEL}}},
    {"TOUCH", B_HOME, 2, {{P_FLUTTER, P_SWELL, P_BITE, P_RATTLE}, {P_GROWL, P_TOUCH, P_KEYMODE, NO}}},
    {"GRAIN", B_ENV, 3, {{P_SIZE, P_DENS, P_SHAPE, P_SCAT}, {P_SPREAD, P_DETUNE, P_REV, P_PITCH}, {P_GATE, P_ATK, P_REL, P_KEYMODE}}},
    {"LOOPS", B_EDIT, 2, {{LOOPP(0), LOOPP(1), LOOPP(2), LOOPP(3)}, {LOOPP(4), LOOPP(5), NO, NO}}},
    {"TWINE", B_LFO, 1, {{P_TWPHASE, P_TWGAIN, P_TWPOS, P_TWPAT}}},
    {"PATH", B_ARP, 2, {{P_X, P_Y, P_PATHAMT, P_FRICT}, {P_PATHRATE, NO, NO, NO}}},
    {"WATER", B_FX, 3, {{P_WMIX, P_WDEPTH, P_WRIP, P_WSHIFT}, {P_WPING, P_WDAMP, P_WDECAY, P_WSCALE}, {P_WBEND, P_WSIZE, P_WSPREAD, NO}}},
    {"VOCKEYS", B_FX, 1, {{P_VMIX, P_VDECAY, P_VFORM, P_VCARR}}},
    {"SPECTRA", B_FX, 2, {{P_SMIX, P_SFOCUS, P_SSLIDE, P_SWARP}, {P_SSHIFT, P_SODD, P_STUNE, P_SNOTES}}},
    {"SPACE", B_FX, 2, {{P_RMIX, P_RSIZE, P_RDAMP, P_DRIVE}, {P_TILT, P_LEVEL, P_DRY, NO}}},
    {"SEQ", B_SEQ, 4, {{P_SQMODE, P_SQRATE, P_SQLEN, P_SQGATE}, {STEPP(0), STEPP(1), STEPP(2), STEPP(3)}, {P_SQBRANCH, P_SQSCALE, P_TEMPO, P_SQDEST}, {P_SQADD, P_SQSHAPE, P_SQXOR, P_SQAND}}},
    {"SETTINGS", B_GLO, 3, {{GL(G_LIGHT), GL(G_LAMPS), GL(G_BLE), GL(G_HOST)}, {GL(G_KEYLT), GL(G_INLEVEL), GL(G_CHAN), GL(G_CCOUT)}, {GL(G_OCT), GL(G_TINT), GL(G_ROOT), GL(G_SCALE)}}},
};
static const param_t STEPQ[4] = {{"NOTE", -14, 28, 0, F_INT, 0, 0}, {"BITS", 0, 255, 0, F_BITS, 0, 0}, {"CORD A", 0, 16, 0, F_INT, 0, 0}, {"CORD B", 0, 16, 0, F_INT, 0, 0}};
static struct {
    int page, row, loop, step, pick, picking;
    uint32_t btn, keys, sel_t, rec_t, msg_until, turned[4], drawn, mode_keys; uint8_t note[NKEYS], km[NKEYS]; uint8_t rec_used, rec_hold, save_used, seq_used, sel_was;
    char msg[2][20];
    uint8_t saving, cur; int slot, listed; uint32_t list_until; char name[13], near[5][13];   /* the save screen, and the list of patches */
} ui;

static const param_t *item(int it, int *v)
{
    if (it < 0) return 0;
    if (it >= 3000) { const step_t *s = &STEP[ui.step]; it -= 3000; *v = it == 0 ? s->note : it == 1 ? s->byte : it == 2 ? s->a : s->b; return &STEPQ[it]; }
    if (it >= 2000) it = P_L0 + 6 * ui.loop + it - 2000;
    else if (it >= 1000) { *v = gs.g[it - 1000]; return &GLOB[it - 1000]; }
    *v = P[it];
    return &PARAM[it];
}
/* REC tapped: SOUND goes into the body, until it is tapped again. REC held: what the KNOBS do is recorded, and loops */
static int snd_wait;                              /* asked to record, and nothing to hear yet: the body is not washed away for silence */
static void sound_rec(int on)
{
    if (!on) { snd_wait = 0; td_freeze(1); app_say("SOUND", "KEPT"); }
    else if (td_view()->in_peak > 0.004f || P[P_FEED]) { snd_wait = 0; td_freeze(0); app_say("SOUND", "RECORDING"); }
    else { snd_wait = 1; app_say("SOUND", "WAITING"); }
    mark();
}
static void knobs_done(void)
{
    uint32_t f = plat_lock(); mo_stop(P); plat_unlock(f);
    ui.rec_hold = 0; app_say("KNOBS", mo_count() ? "LOOPING" : "NOTHING MOVED"); mark();
}
static int item_param(int it) { return it < 0 || it >= 3000 ? -1 : it >= 2000 ? P_L0 + 6 * ui.loop + it - 2000 : it >= 1000 ? -1 : it; }

static void num(char *b, int v) { char t[8]; int n = 0; if (v < 0) { *b++ = '-'; v = -v; } do t[n++] = (char)('0' + v % 10); while ((v /= 10) && n < 7); while (n) *b++ = t[--n]; *b = 0; }
static void cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void value_text(const param_t *p, int v, char *t)
{
    static const char NN[] = "C C#D D#E F F#G G#A A#B ";
    int i, ms;
    t[0] = 0;
    switch (p->fmt) {
    case F_LIST: cat(t, param_word(p, v)); break;
    case F_BITS: for (i = 0; i < 8; i++) t[i] = v >> (7 - i) & 1 ? '1' : '0'; t[8] = 0; break;
    case F_NOTE: t[0] = NN[v % 12 * 2]; t[1] = NN[v % 12 * 2 + 1]; if (t[1] == ' ') t[1] = 0; else t[2] = 0; num(t + (t[1] ? 2 : 1), v / 12 - 1); break;
    case F_MS: ms = (int)(12.0f * td_exp2((float)v / 127.0f * 6.2f)); num(t, ms); cat(t, " MS"); break;
    case F_RATE: num(t, v * 2 * 100 / 64); cat(t, "%"); break;
    case F_PCT: num(t, (v * 100 + 63) / 127); break;
    case F_DB: if (v > 0) cat(t, "+"); num(t + (v > 0), v); cat(t, " DB"); break;
    case F_SEMI: case F_BI: if (v > 0) cat(t, "+"); num(t + (v > 0), v); break;
    default: num(t, v); break;
    }
}
void app_say(const char *a, const char *b)
{
    int i;
    char t[48];
    for (i = 0; i < 19 && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 19 && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1400u;
    if (ann_on()) { t[0] = 0; cat(t, ui.msg[0]); cat(t, " "); cat(t, ui.msg[1]); ann_say(t, 0, ANN_NOW); }
}

static void knob_out(int i)
{
    const param_t *p = &PARAM[i];
    if (gs.g[G_CCOUT] && p->cc) plat_midi_send(0x0Bu | (0xB0u | (uint32_t)(gs.g[G_CHAN] ? gs.g[G_CHAN] - 1 : 0)) << 8 | (uint32_t)p->cc << 16 | (uint32_t)((P[i] - p->lo) * 127 / (p->hi - p->lo)) << 24, TO_USB | TO_BLE);
}
static void glob_apply(int i)
{
    if (i == G_BLE) bt_at = plat_ms();
    else if (i == G_HOST) plat_usb_host(gs.g[G_HOST]);
}
static void knob(int k, int e)
{
    int it = PAGE[ui.page].it[ui.row][k], v, range, i = item_param(it), s;
    const param_t *p = item(it, &v);
    uint32_t now = plat_ms(), dt = now - ui.turned[k];
    char t[20];
    ui.turned[k] = now;
    if (!p) return;
    if (ui.btn >> B_SAVE & 1u) { ui.save_used = 1; if (i >= 0) { mo_clear(i); app_say("KNOB STILL", p->name); mark(); } return; }   /* SAVE held: this knob's motion goes */
    if (ui.btn >> B_REC & 1u) { ui.rec_used = ui.rec_hold = 1; mo_rec = 1; }        /* REC held: this knob's movement is recorded */
    range = p->hi - p->lo;
    s = range <= 24 || p->fmt == F_SEMI ? 1 : dt < 35u ? 6 : dt < 80u ? 3 : 1;
    v = clamp(v + e * s, p->lo, p->hi);
    if (it >= 3000) { step_t *q = &STEP[ui.step]; it -= 3000; if (it == 0) q->note = (int8_t)v; else if (it == 1) q->byte = (uint8_t)v; else if (it == 2) q->a = (uint8_t)v; else q->b = (uint8_t)v; }
    else if (i < 0) { gs.g[it - 1000] = (int16_t)v; glob_apply(it - 1000); }
    else {
        if (mo_rec && !mo_touch(i, P[i])) app_say("KNOBS", "TEN AT MOST");
        P[i] = (int16_t)v;
        if (i == P_SEED) { td_seed_begin(v); if (v) td_freeze(1); }   /* held still, or the silence coming in would wash it away */
        knob_out(i);
    }
    mark();
    if (ann_on()) { t[0] = 0; value_text(p, v, t); ann_say(p->name, 0, ANN_NOW); ann_say(t, 0, ANN_NOW); }
}

static void key_event(uint32_t k, int down, int vel, float pr)
{
    static const int8_t WHITE[NKEYS] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};
    uint32_t f;
    int i;
    if (down > 0 && (ui.btn >> B_SAVE & 1u)) { ui.save_used = 1; if ((int)k != gs.patch) pname[0] = 0; app_say(patch_save((int)k) ? "KEPT" : "NOT KEPT", pname); ui.km[k] = 9; return; }
    if (down > 0 && (ui.btn >> B_SEQ & 1u)) {     /* SEQ held: the white keys are the sixteen steps */
        ui.seq_used = 1; ui.km[k] = 9;
        if (WHITE[k] >= 0) { ui.step = WHITE[k]; STEP[ui.step].on ^= 1; mark(); }
        return;
    }
    if (down > 0) ui.km[k] = (uint8_t)P[P_KEYMODE];
    f = plat_lock();
    if (ui.km[k] == KM_PITCH) {
        if (down > 0) { ui.note[k] = (uint8_t)clamp(53 + (int)k + 12 * gs.g[G_OCT], 0, 127); td_note_on(ui.note[k], vel); }
        else if (down < 0) td_note_off(ui.note[k]);
        td_gesture(1, pr * (float)P[P_TOUCH] / 127.0f);
    } else if (ui.km[k] == KM_CELLS) td_cell((int)k, NKEYS, down < 0 ? 0 : td_max(0.3f * (float)vel / 127.0f + 0.1f, pr));
    else if (ui.km[k] == KM_GESTURE) {
        if (k < 20) {                             /* four keys a gesture, each deeper than the last; leaning adds */
            i = (int)k / 4;
            extra[P_FLUTTER + i] = down < 0 ? 0 : 127.0f * td_min(1, 0.25f + 0.17f * (float)(k & 3u) + 0.5f * pr);
            if (down > 0 && (ui.btn >> B_REC & 1u)) { ui.rec_used = ui.rec_hold = 1; mo_rec = 1; }
            if (mo_rec && down > 0) mo_touch(P_FLUTTER + i, P[P_FLUTTER + i]);
            td_gesture(i, extra[P_FLUTTER + i] / 127.0f);
        } else if (k < 24) { if (down > 0) td_push(k == 20 ? -2.5f : k == 23 ? 2.5f : 0, k == 21 ? 2.5f : k == 22 ? -2.5f : 0); }
        else if (k == 24) { if (down) td_freeze(down > 0); }
        else { hand_ofs[0] = down < 0 ? 0 : k == 25 ? -28.0f : 26.0f; hand_ofs[1] = -hand_ofs[0]; }   /* pull apart, squeeze together */
    }
    plat_unlock(f);
    if (ui.km[k] == KM_PITCH && down) plat_midi_send(down > 0 ? 0x09u | 0x90u << 8 | (uint32_t)ui.note[k] << 16 | (uint32_t)vel << 24 : 0x08u | 0x80u << 8 | (uint32_t)ui.note[k] << 16, TO_USB | TO_BLE);
}

static void go(int pg) { if (pg != ui.page) { ui.page = pg; ui.row = 0; } app_say(PAGE[pg].name, ""); }
/* the patches, five at a time around slot k: the save screen's, and what PRESETS shows */
static void list_at(int k) { int i; ui.slot = k; for (i = 0; i < 5; i++) { int s = clamp(k - 2, 0, NPATCH - 5) + i; if (s < NPATCH) patch_name(s, ui.near[i]); } }
static void save_open(void) { int i; ui.saving = 1; ui.cur = 0; for (i = 0; i < 13; i++) ui.name[i] = pname[i]; list_at(gs.patch); }
static void save_done(int ok)
{
    char t[20];
    int i, n = 12;
    ui.saving = 0; ui.list_until = 0;
    if (!ok) { app_say("NOT SAVED", ""); return; }
    while (n && (ui.name[n - 1] == ' ' || !ui.name[n - 1])) n--;
    for (i = 0; i < 13; i++) pname[i] = i < n ? ui.name[i] : 0;
    ok = patch_save(ui.slot);
    t[0] = 'I'; t[1] = 'N'; t[2] = ' '; num(t + 3, ui.slot + 1);
    app_say(ok ? "SAVED" : "NOT SAVED", ok ? t : "");
}
static void save_knob(int k, int e)                /* 1 the place, 2 which letter, 3 the letter, 4 the name away */
{
    static const char L[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
    int i, n = 0;
    if (k == 0) list_at(clamp(ui.slot + e, 0, NPATCH - 1));
    else if (k == 1) ui.cur = (uint8_t)clamp(ui.cur + e, 0, 11);
    else if (k == 2) {
        for (i = 0; i < (int)ui.cur; i++) if (!ui.name[i]) ui.name[i] = ' ';
        for (i = 0; L[i]; i++) if (L[i] == ui.name[ui.cur]) n = i;
        ui.name[ui.cur] = L[((n + e) % 38 + 38) % 38];
    } else { for (i = 0; i < 13; i++) ui.name[i] = 0; ui.cur = 0; }
}
static void page_button(int b)                    /* its first page; again: its next row, then its next page */
{
    int i, first = -1, next = -1;
    for (i = 0; i < PG_N; i++) if (PAGE[i].btn == b) { if (first < 0) first = i; if (i > ui.page && next < 0) next = i; }
    if (first < 0) return;
    if (PAGE[ui.page].btn != b) { go(first); return; }
    if (b != B_HOME && b != B_FX && ui.row + 1 < PAGE[ui.page].rows) { ui.row++; return; }
    if (next >= 0) go(next); else if (first != ui.page) go(first); else ui.row = 0;
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms(), lit, dim, hit, up;
    int e;
    touch_poll();
    keys = touch_keys();
    hit = btn & ~ui.btn; up = ui.btn & ~btn; ui.btn = btn;
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) key_event(k, 1, touch_vel(k), 0);
        else if (!(keys & bit) && (ui.keys & bit)) key_event(k, -1, 0, 0);
        else if ((keys & bit) && k < 20 && ui.km[k] != 9) key_event(k, 0, touch_vel(k), (float)touch_pressure(k) / 127.0f);
    }
    ui.keys = keys;
    if (ui.saving && (hit & ~(1u << B_SAVE | 1u << B_OCTDN | 1u << B_OCTUP))) { save_done(0); ui.sel_t = now - 100u; ui.sel_was = (uint8_t)td_frozen(); ui.rec_used = ui.seq_used = 1; hit = 0; }   /* any other button: out of it, and nothing else */
    if ((btn >> B_REC & 1u) && (hit >> B_SEL & 1u)) {     /* REC held, SEL pressed: the buffer is emptied, and listens */
        ui.rec_used = 1; ui.rec_hold = 0; snd_wait = 0; ui.sel_t = now; ui.sel_was = 0; hit &= ~(1u << B_SEL);
        if (mo_rec) { uint32_t f = plat_lock(); mo_stop(P); plat_unlock(f); }
        td_clear(); P[P_SEED] = 0; td_freeze(0); app_say("BUFFER", "CLEARED"); mark();
    }
    for (k = 0; k < NB; k++) if (hit >> k & 1u) switch (k) {
        case B_SEL: ui.sel_t = now; ui.sel_was = (uint8_t)td_frozen(); snd_wait = 0; td_freeze(!ui.sel_was); mark(); break;
        case B_PLAY: { uint32_t f; if (!P[P_SQMODE]) { P[P_SQMODE] = 1; app_say("SEQ", "STEP"); } f = plat_lock(); seq_start(!Q_.playing); Q_.clocked = 0; plat_unlock(f); break; }
        case B_REC: ui.rec_t = now; ui.rec_used = 0; if (btn >> B_SAVE & 1u) { ui.save_used = ui.rec_used = 1; mo_clear_all(); app_say("ALL KNOBS", "STILL"); mark(); } break;
        case B_SAVE: ui.save_used = 0; if (btn >> B_REC & 1u) { ui.save_used = ui.rec_used = 1; mo_clear_all(); app_say("ALL KNOBS", "STILL"); mark(); } break;
        case B_SEQ: ui.seq_used = 0; break;
        case B_OCTDN: case B_OCTUP: { char t[6]; gs.g[G_OCT] = (int16_t)clamp(gs.g[G_OCT] + (k == B_OCTUP ? 1 : -1), -2, 2); num(t, gs.g[G_OCT]); app_say("OCTAVE", t); mark(); break; }
        default: page_button((int)k); break;
    }
    if (up >> B_SEL & 1u && now - ui.sel_t > 400u) td_freeze(ui.sel_was);          /* held: only while held */
    if (up >> B_SEQ & 1u && !ui.seq_used) page_button(B_SEQ);
    if ((btn >> B_REC & 1u) && !ui.rec_used && !mo_rec && now - ui.rec_t > 500u) { ui.rec_used = 1; mo_rec = 1; app_say("KNOBS", "MOVE THEM"); }   /* held: both hands free */
    if (up >> B_REC & 1u) {
        if (ui.rec_hold || (mo_rec && !ui.rec_used)) knobs_done();
        else if (!ui.rec_used) sound_rec(td_frozen() && !snd_wait);
    }
    if (up >> B_SAVE & 1u && !ui.save_used) { if (ui.saving) save_done(1); else save_open(); }
    for (k = 0; k < 4; k++) if ((e = plat_enc(EN_K1 + (int)k)) != 0) { if (ui.saving) { ui.turned[k] = now; save_knob((int)k, e); } else knob((int)k, e); }
    if ((e = plat_enc(EN_SELECT)) != 0) { if (ui.saving) save_knob(0, e); else ui.row = clamp(ui.row + e, 0, PAGE[ui.page].rows - 1); }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (ui.page == PG_SEQ) ui.step = clamp(ui.step + e, 0, 15);
        else if (ui.page == PG_PATH) { if (e > 0 && npath < TD_PATH) { path[npath][0] = (uint8_t)P[P_X]; path[npath][1] = (uint8_t)P[P_Y]; npath++; } else if (e < 0 && npath) npath--; td_path(&path[0][0], npath); mark(); }
        else ui.loop = (ui.loop + e) & 3;
    }
    if ((e = plat_enc(EN_PRESET)) != 0 && ui.saving) save_knob(0, e);
    else if (e) { char t[13]; if (!ui.picking) ui.pick = gs.patch; ui.picking = 1; ui.pick = clamp(ui.pick + e, 0, NPATCH - 1); patch_name(ui.pick, t); app_say("PATCHES", ""); list_at(ui.pick); ui.list_until = now + 1500u; ui.turned[0] = ui.turned[0]; ui.mode_keys = now; }
    if (ui.picking && now - ui.mode_keys > 220u) { ui.picking = 0; patch_load(ui.pick); app_say(pname, ""); }   /* the one you stop on */
    if (want_patch >= 0) { k = (uint32_t)want_patch; want_patch = -1; patch_load((int)k); app_say(pname, ""); }
    lit = btn | 1u << PAGE[ui.page].btn;
    if (td_frozen()) lit |= 1u << B_SEL;
    if (mo_rec ? now >> 7 & 1u : snd_wait ? now >> 9 & 1u : !td_frozen()) lit |= 1u << B_REC;      /* steady: sound goes in. Fast: knobs. Slow: waiting for a sound */
    if (Q_.playing) lit |= LED_PLAY_GREEN;
    dim = gs.g[G_LAMPS] ? (1u << NB) - 1u : 0;
    { static const uint16_t NS[5] = {0, 600, 1400, 2600, 4000}; static int was = -1; if (was != gs.g[G_LAMPS]) { was = gs.g[G_LAMPS]; plat_dim_ns(was ? NS[was] : 0); } }
    {                                             /* the keys: all glow; brighter ones are the map: the Cs, the steps, the groups, or where the loops are */
        static const uint8_t WK[16] = PLAT_WHITE_KEYS;
        const int on = gs.g[G_KEYLT] && gs.g[G_LAMPS], seq = ui.page == PG_SEQ || (btn >> B_SEQ & 1u);
        uint32_t mid = 0;
        k = keys;
        if (seq) for (e = 0; e < 16; e++) { if (STEP[e].on) mid |= 1u << WK[e]; if (Q_.playing && e == Q_.pos) k |= 1u << WK[e]; }
        else if (!on) mid = 0;
        else if (P[P_KEYMODE] == KM_CELLS) for (e = 0; e < TD_LOOPS; e++) { if (td_view()->loop_gain[e] > 0.01f) mid |= 1u << clamp((int)(td_view()->loop_u[e] * (float)NKEYS), 0, NKEYS - 1); }
        else if (P[P_KEYMODE] == KM_GESTURE) mid = 1u | 1u << 4 | 1u << 8 | 1u << 12 | 1u << 16 | 1u << 20 | 1u << 24;
        else mid = 1u << 7 | 1u << 19;
        plat_lights(lit, k, dim, on ? (1u << NKEYS) - 1u : 0u, gs.g[G_LAMPS] ? 2 : 0);
        plat_lights_mid(mo_count() && !mo_rec && td_frozen() ? 1u << B_REC : 0u, mid);
    }
}
void app_input_only(void) { input(); }

#include "screen.h"

/* ------------------------------------------------------------------ SysEx --- */
/* F0 7D 54 44 cmd .. F7: the patcher page. 1 slot (127: as it sounds now) block -> 2 slot block data; 3 slot block data;
 * 4 slot (keep what came; 127: play it); 5 index lo hi: set a parameter; 6 -> 7 version, sizes; each byte of a block as two nibbles */
#define SX_BLOCK 128u
static void sx_hex(uint8_t *d, uint8_t b) { d[0] = b >> 4; d[1] = b & 15; }
int app_sysex(const uint8_t *p, uint32_t n)
{
    static uint8_t out[10 + 2 * SX_BLOCK];
    uint8_t *raw = (uint8_t *)&pbuf;
    uint32_t i, at, len = 0, off;
    if (n < 4 || p[0] != 0x7D || p[1] != 'T' || p[2] != 'D') return 0;
    out[0] = 0xF0; out[1] = 0x7D; out[2] = 'T'; out[3] = 'D';
    if (p[3] == 6) { out[4] = 7; out[5] = 1; out[6] = NPATCH; out[7] = (uint8_t)(sizeof(patch_t) >> 7); out[8] = sizeof(patch_t) & 127; out[9] = P_N; out[10] = (uint8_t)gs.patch; out[11] = 0xF7; plat_sysex_send(out, 12); return 1; }
    if (p[3] == 5 && n >= 7 && p[4] < P_N) { i = p[4]; P[i] = (int16_t)clamp((int)(p[5] | p[6] << 7) - 8192, PARAM[i].lo, PARAM[i].hi); if (i == P_SEED) { td_seed_begin(P[i]); if (P[i]) td_freeze(1); } mark(); return 1; }
    if (n < 6) return 1;
    off = p[5] * SX_BLOCK;
    if (p[3] == 1) {
        if (!p[5]) { if (p[4] == 127) patch_pack(&pbuf); else if (p[4] >= NPATCH || plat_store_load((uint32_t)(OBJ_PATCH0 + p[4]), &pbuf, sizeof pbuf) != (int)sizeof pbuf) factory_pack(p[4] % NPATCH, &pbuf); }
        if (off >= sizeof pbuf) return 1;
        len = sizeof pbuf - off < SX_BLOCK ? sizeof pbuf - off : SX_BLOCK;
        out[4] = 2; out[5] = p[4]; out[6] = p[5];
        for (i = 0; i < len; i++) sx_hex(&out[7 + 2 * i], raw[off + i]);
        out[7 + 2 * len] = 0xF7;
        plat_sysex_send(out, 8 + 2 * len);
    } else if (p[3] == 3) for (i = 6, at = off; i + 1 < n && at < sizeof pbuf; i += 2) raw[at++] = (uint8_t)(p[i] << 4 | (p[i + 1] & 15));
    else if (p[3] == 4) {
        int ok = pbuf.magic == REC_MAGIC && pbuf.ver == 1;
        if (ok && p[4] == 127) { ok = patch_unpack(&pbuf); if (ok && P[P_SEED]) td_seed_begin(P[P_SEED]); mark(); }
        else if (ok && p[4] < NPATCH) ok = plat_store_save((uint32_t)(OBJ_PATCH0 + p[4]), &pbuf, sizeof pbuf) == 0;
        else ok = 0;
        out[4] = 8; out[5] = p[4]; out[6] = (uint8_t)ok; out[7] = 0xF7;
        plat_sysex_send(out, 8);
        app_say(ok ? "PATCH IN" : "BAD PATCH", "");
    }
    return 1;
}

void app_frame(void)
{
    input();
    if (!td_clear_step()) td_seed_step();
    bt_poll();
    if (snd_wait && td_view()->in_peak > 0.004f) sound_rec(1);
    if (plat_usb_lost()) { uint32_t f = plat_lock(); td_notes_off(); plat_unlock(f); }
    switch (plat_usb_host_msg()) {
    case USBH_MSG_AUDIO: app_say("USB", "SOUND IN"); break;
    case USBH_MSG_MIDI: app_say("USB", "MIDI IN"); break;
    case USBH_MSG_LOST: app_say("USB", "UNPLUGGED"); break;
    case USBH_MSG_OFF: gs.g[G_HOST] = 0; break;
    default: break;
    }
    autosave();
    if (plat_ms() - ui.drawn >= 33u) { ui.drawn = plat_ms(); screen_draw(); }
}
void app_ui_init(void) { screen_draw(); }

static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
int app_expect(const char *w, int *got)
{
    int i = 0, neg = w[0] == 'e';
    const char *q = w + 1;
    if (w[0] == 'p' || w[0] == 'e') { if (*q < '0' || *q > '9') goto words; while (*q >= '0' && *q <= '9') i = 10 * i + *q++ - '0'; if (i >= P_N) return 0; *got = neg ? eff[i] : P[i]; return 1; }
words:
#define W(s) same(w, s)
    if (W("page")) *got = ui.page;
    else if (W("row")) *got = ui.row;
    else if (W("motion")) *got = mo_count();
    else if (W("waiting")) *got = snd_wait;
    else if (W("knobs")) *got = mo_rec;
    else if (W("frozen")) *got = td_frozen();
    else if (W("slot")) *got = gs.patch;
    else if (W("saving")) *got = ui.saving;
    else if (W("seed")) *got = P[P_SEED];
    else if (W("light")) *got = gs.g[G_LIGHT];
    else if (W("playing")) *got = Q_.playing;
    else if (W("pos")) *got = Q_.pos;
    else if (W("xruns")) *got = (int)plat_xruns();
    else if (W("grains")) *got = td_view()->active;
    else return 0;
    return 1;
}

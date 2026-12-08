/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña on the FM-1, the audio side: the engine (dsp/zanfona.c) and the crank estimator
 * (dsp/crank.c) run in the audio ISR, one ZF_BLOCK (= CTL, 32 samples) at a time, in place of
 * Felucca's mix_block (audio.c). Included before audio.c; its main-loop side is zanfona_ui.c.
 *
 * Float is used only here, in the audio ISR (and once at boot, before the audio starts): the
 * main loop hands settings over as integers (milli-units) and reads results back as integers.
 * With -mcpu=r3 -mfprev1 (tools/build.py) float lives in the integer registers, which the ISR
 * entry saves, but keeping float out of the main loop leaves nothing to doubt. */
#if ZANFONA

#include "../../dsp/crank.c"
#include "../../dsp/zanfona.c"

/* the settings the knobs and the console reach, in milli-units of zf_params_t's floats */
enum { ZP_PRESSURE, ZP_CHIEN, ZP_BRIGHT, ZP_DRONE, ZP_TROMP, ZP_BUZZ, ZP_MELODY, ZP_REVERB, ZP_RSIZE,
       ZP_BODY, ZP_DELAY, ZP_DTIME, ZP_DFB, ZP_WHEEL, ZP_STROKE, ZP_DETUNE, ZP_VOLUME, ZP_WEIGHT, ZP_ROSIN, ZP_ROUGH, ZP_COUPLE, ZP_RATTLE, ZP_ATTACK, ZP_SOFT, ZP_COTTON,
       ZP_BOURDON, ZP_MOUCHE, ZP_SYMP, ZP_SIZE, ZP_WOOD, ZP_N };
static const struct {
    const char *name;
    uint16_t off, max, def;         /* offset in zf_params_t (ZP_CRANK: the estimator's inertia); range; default */
} ZP[ZP_N] = {
#define ZPO(f) (uint16_t)__builtin_offsetof(zf_params_t, f)
    {"PRESSURE", ZPO(pressure), 1000, 700},
    {"CHIEN", ZPO(chien), 1000, 500},
    {"BRIGHT", ZPO(brightness), 1000, 600},
    {"DRONES", ZPO(drone_level), 1500, 600},
    {"TROMPETTE", ZPO(tromp_level), 3000, 1500},   /* on G4 in G/C in G: the recorded solo's steady G4 */
    {"BUZZ", ZPO(buzz_level), 2000, 800},
    {"MELODY", ZPO(melody_level), 1500, 700},
    {"REVERB", ZPO(reverb_mix), 1000, 200},
    {"ROOM", ZPO(reverb_size), 1000, 500},
    {"BODY", ZPO(body), 1000, 850},
    {"DELAY", ZPO(delay_mix), 1000, 0},
    {"DTIME", ZPO(delay_time_s), 370, 300},
    {"DFEEDBACK", ZPO(delay_fb), 900, 350},
    {"WHEEL", ZPO(wheel_gain), 3000, 1000},
    {"STROKE", ZPO(stroke_gain), 3000, 0},
    {"DETUNE", ZPO(detune_cents), 20000, 0},
    {"VOLUME", ZPO(volume), 1000, 800},
    {"WEIGHT", 0xFFFFu, 3000, 2000},   /* the wheel's inertia (dsp/crank.c) */
    {"ROSIN", ZPO(rosin), 1000, 150},
    {"ROUGH", ZPO(rough), 1000, 200},
    {"COUPLE", ZPO(couple), 1000, 0},     /* 0: at 300 the drones swelled and dipped up to 17 dB with the melody note */
    {"RATTLE", ZPO(rattle), 1000, 500},
    {"ATTACK", ZPO(attack), 300, 40},      /* ms */
    {"SOFT", ZPO(soft), 1000, 200},
    {"COTTON", ZPO(cotton), 1000, 300},
    {"BOURDON", ZPO(bourdon_level), 1500, 1000},   /* each drone, within DRONES */
    {"MOUCHE", ZPO(mouche_level), 1500, 1000},
    {"SYMPATHETIC", ZPO(symp_level), 1000, 300},
    {"SIZE", ZPO(body_size), 1000, 500},
    {"WOOD", ZPO(body_wood), 1000, 500},
#undef ZPO
};

#define ZF_OCT0 0                      /* the octave the unit starts in (the screen shows it as 0): open G4, as built */

static zf_t zf_eng __attribute__((section(".pool"), aligned(8)));
static crank_t zf_cr __attribute__((section(".pool"), aligned(8)));

static struct {
    volatile uint8_t on;               /* the engine plays (else Felucca's mix_block) */
    volatile uint8_t tuning;           /* main loop -> ISR */
    volatile int8_t octave;            /* the melody strings transposed, in octaves (ZF_OCT0-1..1, ZF_OCT0 shown as 0); the drones stay */
    volatile uint16_t par[ZP_N];       /* main loop -> ISR, milli-units */
    uint8_t tuning_now;                /* the ISR's */
    uint32_t r;                        /* the crank ring's reader (ISR) */
    /* ISR -> main loop, integers */
    volatile int32_t speed_m;          /* milli rev/s */
    volatile int16_t note;             /* the melody's MIDI note sounding, -1 open */
    volatile uint16_t meter;           /* output peak, 0..1000 */
    volatile uint32_t lost, blocks, ticks_max, ticks_last, impacts, strokes;
    /* for the drawing (zanfona_scene.c), ISR -> main loop */
    volatile uint16_t angle;           /* the wheel, 65536 a turn: the crank speed integrated */
    volatile uint8_t amp[ZF_STRINGS];  /* each string's motion, 0..255 */
    volatile uint8_t lift;             /* the chien's lift, 0..255 */
    float turns, env[ZF_STRINGS];      /* (the ISR's) */
} zfd;

static void zfd_init(void)             /* at boot, before audio_init */
{
    crank_cfg_t cfg;
    uint32_t i;
    zf_init(&zf_eng, 44117.647f);       /* 24 MHz / 544 */
    crank_cfg_default(&cfg);
    crank_init(&zf_cr, &cfg, 24000000.0f);
    for (i = 0; i < ZP_N; i++)
        zfd.par[i] = ZP[i].def;
    zfd.tuning = zfd.tuning_now = 1;   /* G/C in G (dsp/zanfona.c) */
    zf_eng.p.strings_on = zf_tunings[1].on;
    zfd.octave = ZF_OCT0;               /* the melody's open note G4, as on the instrument and in the recorded solo */
    zfd.note = -1;
    zfd.r = crank.w;
    zfd.on = 1;
}

/* one block in the audio ISR: settings, crank edges, keys, then the engine; out: Q15 stereo */
static void zfd_block(int32_t *out, uint32_t n)
{
    float bl[ZF_BLOCK], br[ZF_BLOCK], g;
    uint32_t i, w, notes, t0 = fm1_ticks(), dt;
    int semi = 0;

    if (n > ZF_BLOCK)
        n = ZF_BLOCK;
    for (i = 0; i < ZP_N; i++)
        if (ZP[i].off != 0xFFFFu)
            *(float *)((char *)&zf_eng.p + ZP[i].off) = (float)zfd.par[i] * 0.001f;
    zf_cr.cfg.inertia = (float)zfd.par[ZP_WEIGHT] * 0.001f;
    if (zfd.tuning != zfd.tuning_now) {
        zfd.tuning_now = zfd.tuning < (uint32_t)zf_ntunings ? zfd.tuning : 0u;
        zf_eng.p.strings_on = zf_tunings[zfd.tuning_now].on;
    }
    zf_eng.p.tuning = zfd.tuning_now;
    zf_eng.p.transpose = 0.0f;
    zf_eng.p.melody_transpose = (float)(12 * zfd.octave);

    /* the crank: the edges the scan timestamped since the last block (TIMER5 nests in this ISR,
     * so read the time after them: no edge is newer than now) */
    w = crank.w;
    if (w - zfd.r > CRANK_RING) {
        zfd.lost += w - zfd.r - CRANK_RING;
        zfd.r = w - CRANK_RING;
    }
    while (zfd.r != w) {
        uint32_t j = zfd.r & (CRANK_RING - 1u);
        crank_edge(&zf_cr, crank.t[j], crank.s[j]);
        zfd.r++;
    }
    crank_update(&zf_cr, fm1_ticks());

    /* the keys: the highest held sounds (the tangent nearest the wheel); none: the open string */
    notes = fm1_in.notes;
    if (notes) {
        int k = 26, midi, open;
        while (k > 0 && !(notes & (1u << k)))
            k--;
        midi = 65 + k + 12 * zfd.octave;   /* the keys F3..G5 sound F4..G6: two octaves over the open G4 */
        open = zf_tunings[zfd.tuning_now].midi[ZF_CHANT1] + 12 * zfd.octave;
        semi = midi - open;
        zfd.note = (int16_t)(semi > 0 ? midi : -1);
    } else {
        zfd.note = -1;
    }
    zf_melody(&zf_eng, semi);
    zf_control(&zf_eng, zf_cr.speed, zf_cr.accel);
    zf_render(&zf_eng, bl, br, (int)n);

    g = (float)song.master_q12 * (32767.0f / 4096.0f);     /* MASTER, already squared (fx.c) */
    for (i = 0; i < n; i++) {
        out[2u * i] = (int32_t)(bl[i] * g);
        out[2u * i + 1u] = (int32_t)(br[i] * g);
    }

    zfd.speed_m = (int32_t)(zf_cr.speed * 1000.0f);
    /* the drawing's state: the wheel's angle, each string's motion (a peak follower on one sample a block:
     * the strings move far slower than it falls), the chien's lift */
    zfd.turns += zf_cr.speed * (float)n * (1.0f / 44117.647f);
    zfd.turns -= zm_floorf(zfd.turns);
    zfd.angle = (uint16_t)(zfd.turns * 65535.0f);
    for (i = 0; i < ZF_STRINGS; i++) {
        float a = zm_fabsf(zf_eng.s[i].out), e = zfd.env[i] * 0.97f;
        zfd.env[i] = a > e ? a : e;
        zfd.amp[i] = (uint8_t)zm_minf(zfd.env[i] * 320.0f, 255.0f);      /* (an out peak of 0.8: full) */
    }
    zfd.lift = (uint8_t)zm_minf(zf_eng.chien.x * 1000.0f, 255.0f);
    zfd.meter = (uint16_t)(zf_eng.meter * 1000.0f);
    zfd.impacts = zf_eng.chien.impacts;
    zfd.strokes = zf_cr.strokes;
    dt = fm1_ticks() - t0;
    zfd.ticks_last = dt;
    if (dt > zfd.ticks_max)
        zfd.ticks_max = dt;
    zfd.blocks++;
}

#endif

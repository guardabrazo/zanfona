/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña: a physically modelled hurdy-gurdy. Portable C99, single-precision float, no libc,
 * no allocation: the caller owns the zf_t (it holds every delay line).
 *
 *   crank (rev/s) --> wheel surface speed --+--> bowed strings (waveguide + friction) --+
 *   keys (tangents) --> melody string length-+                                          |
 *                       trompette string --> chien (bouncing bridge): impacts ----------+
 *                                                                                       v
 *                                         body (modal resonators) --> delay --> reverb --> out
 *
 * Control: call zf_control() once per block of ZF_BLOCK samples (the crank estimator's update
 * rate), then zf_render() for that block. Parameters are read from zf->p at zf_control() time. */
#ifndef ZANFONA_H
#define ZANFONA_H

#include <stdint.h>

#define ZF_BLOCK 32              /* samples per control step */
#define ZF_STRINGS 6

/* waveguide sizes (powers of two): the neck line spans tangent..wheel, the bridge line wheel..bridge */
#define ZF_NECK_LEN 1024         /* >= fs / lowest string (C2 at 44.1 kHz: 675) */
#define ZF_BRIDGE_LEN 256
#define ZF_BODY_MODES 24        /* a wooden box: many modes, densest above ~1 kHz */
#define ZF_DELAY_LEN 16384       /* per channel, int16: 0.37 s at 44.1 kHz, 64 KB in all */
#define ZF_REV_LINES 4
#define ZF_REV_MAX 2304          /* longest reverb line */
#define ZF_REV_AP 2              /* input diffusers */
#define ZF_REV_AP_MAX 512
#define ZF_SYMP 6                /* sympathetic strings */
#define ZF_SYMP_LEN 512          /* >= fs / lowest (G3: 225 at 44.1 kHz; room for a transpose down) */

enum { ZF_CHANT1, ZF_CHANT2, ZF_TROMP, ZF_MOUCHE, ZF_BOURDON, ZF_GBOURDON };   /* bourdon: the petit bourdon */

typedef struct {
    const char *name;
    int8_t midi[ZF_STRINGS];      /* each string's open pitch (MIDI note); -1 = absent */
    uint8_t on;                   /* the strings engaged by default (bit per string) */
} zf_tuning_t;

extern const zf_tuning_t zf_tunings[];
extern const int zf_ntunings;

typedef struct {
    /* playing */
    float pressure;          /* 0..1 the strings' pressure on the wheel (cotton, SELECT knob) */
    float chien;             /* 0..1 chien threshold (tirant): 0 buzzes at once, 1 only on hard strokes */
    float wheel_gain;        /* rev/s -> wheel surface speed (bow velocity units); 1 = default */
    float stroke_gain;       /* extra chien drive from the crank's acceleration (0 = physics only) */
    int tuning;              /* index into zf_tunings */
    float transpose;         /* semitones, whole instrument */
    float melody_transpose;  /* semitones, the melody strings only (the drones stay) */
    uint8_t strings_on;      /* bit per string: engaged on the wheel */
    float detune_cents;      /* chanterelle 2 against 1 */
    float attack;            /* s: a new melody note slides in and swells over about this long */
    float bridge_pos;        /* 0.05..0.3 the wheel's position, as a fraction of the open string from the bridge */
    float bridge_track;      /* 0..1 how far the wheel position follows the stopped length (see zanfona.c) */
    float brightness;        /* 0..1 string loss filter */
    /* the imperfections that make it sound played, not synthesized (0 = an ideal instrument) */
    float cotton;            /* 0..1 the cotton wrapped on the strings at the wheel: damps the upper harmonics */
    float soft;              /* 0..1 the wheel's contact is soft (cotton, rosin): it can't pin the string rigidly */
    float rosin;             /* 0..1 friction noise while the string slips on the wheel */
    float rough;             /* 0..1 the wheel's irregularity: out of round, uneven rosin */
    float couple;            /* 0..1 the strings push one another through the shared bridge */
    float rattle;            /* 0..1 the chien's rattle on each landing, besides its click */
    /* mix */
    float melody_level, drone_level, tromp_level, buzz_level;
    float mouche_level, bourdon_level;   /* each drone within drone_level (1: as drone_level) */
    float symp_level;        /* 0..1 the sympathetic strings (unbowed, ringing along with what matches them) */
    float body_size;         /* 0..1 the body's modes lower (bigger) or higher (smaller); 0.5 as built */
    float body_wood;         /* 0..1 the wood's damping: 0 soft and dead, 1 hard and ringing; 0.5 as built */
    float body;              /* 0..1 body resonance vs the dry strings */
    float delay_mix, delay_time_s, delay_fb;
    float reverb_mix, reverb_size;   /* size 0..1 */
    float volume;            /* 0..1 master */
} zf_params_t;

typedef struct {
    float neck[ZF_NECK_LEN];
    float bridge[ZF_BRIDGE_LEN];
    int wn, wb;               /* write indices */
    float len_neck, len_bridge;    /* current delays, samples */
    float len_neck_to;        /* the neck delay the tangent sets (len_neck follows at once) */
    float lp;                 /* loss filter state */
    float out;                /* the wave arriving at the bridge this sample */
    float nz;                 /* friction noise state */
    float gain;               /* output level */
    float dk1, dk2;           /* the wound bass strings' darkness (two one-poles on their output) */
    int open_midi, on;
} zf_string_t;

typedef struct {
    float x, u;               /* the chien's lift and velocity */
    float hp1, lp1, lp2;      /* impact click shaping */
    float drive;              /* extra lift force from the crank's acceleration */
    uint32_t impacts;         /* landings so far (statistics) */
    float rat;                /* the rattle's envelope */
} zf_chien_t;

typedef struct {
    float a1[ZF_BODY_MODES], a2[ZF_BODY_MODES], g[ZF_BODY_MODES];
    float y1[ZF_BODY_MODES], y2[ZF_BODY_MODES];
    float x1, x2;
} zf_body_t;

typedef struct {
    int16_t buf[2][ZF_DELAY_LEN];
    int w;
    float lp[2];
} zf_delay_t;

typedef struct {
    float line[ZF_REV_LINES][ZF_REV_MAX];
    int len[ZF_REV_LINES], w[ZF_REV_LINES];
    float lp[ZF_REV_LINES];
    float ap[ZF_REV_AP][ZF_REV_AP_MAX];
    int ap_len[ZF_REV_AP], ap_w[ZF_REV_AP];
    float fb, damp;
} zf_reverb_t;

typedef struct {
    float line[ZF_SYMP][ZF_SYMP_LEN];
    float len[ZF_SYMP], fb[ZF_SYMP], lp[ZF_SYMP];
    int w;
} zf_symp_t;

typedef struct {
    zf_params_t p;
    float fs;
    zf_string_t s[ZF_STRINGS];
    zf_chien_t chien;
    zf_body_t body;
    zf_delay_t delay;
    zf_reverb_t rev;
    zf_symp_t symp;
    float body_size_now, body_wood_now;   /* the body's modes were set for these */
    /* control state, set by zf_control */
    float v_bow, v_bow_to, v_step;   /* wheel speed, ramped over the block */
    float slope;              /* friction curve slope from pressure */
    float loss_g, loss_p;     /* string loss filter gain and pole */
    float cot_p, cot1, cot2;  /* the cotton's pole and two states */
    float chien_T;            /* threshold force */
    float chien_a1, chien_a2; /* the foot's resonance */
    float delay_d;            /* delay time, samples (ramped) */
    float dc_x[2], dc_y[2];
    int melody_semi;          /* the melody strings' stopped pitch: semitones above open (0 = open) */
    int melody_prev;          /* the last block's, to see a new note */
    float mel_env;            /* the melody's onset envelope, 0..1 */
    float env_k;              /* per-sample coefficient from attack */
    float meter;              /* output peak, for a level display */
    uint32_t rng;             /* xorshift32 */
    float wheel_ph, rough_lp; /* the wheel's turn (for its eccentricity) and slow roughness */
    float bridge_u;           /* the shared bridge's motion (last sample) */
} zf_t;

void zf_params_default(zf_params_t *p);
void zf_init(zf_t *zf, float fs);                      /* also loads zf->p defaults */
void zf_melody(zf_t *zf, int semi);                     /* the tangent: semitones above open, 0 = open */
void zf_control(zf_t *zf, float speed_rps, float accel); /* once per ZF_BLOCK, before zf_render */
void zf_render(zf_t *zf, float *outl, float *outr, int n);   /* n <= ZF_BLOCK, adds nothing: writes */

#endif

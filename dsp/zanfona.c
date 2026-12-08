/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña engine: see zanfona.h for the signal flow. */
#include "zanfona.h"
#include "zmath.h"

#ifndef BODY_LOW
#define BODY_LOW 1.5f               /* the broad low body mode's gain */
#endif
#ifndef SYMP_IN
#define SYMP_IN 0.0035f             /* the bridge's drive into the sympathetic strings: at 0.3, -19 dB under the playing, -28 after */
#endif
#ifndef SYMP_OUT
#define SYMP_OUT 1.0f
#endif
#ifndef DRONE_DK
#define DRONE_DK 0.06f              /* one-pole coefficient, ~430 Hz at 44.1 kHz, twice */
#endif
#ifndef BODY_QLO
#define BODY_QLO 12.0f
#endif
#ifndef BODY_QSPAN
#define BODY_QSPAN 23.0f
#endif

/* ---- tunings (docs/TUNINGS.md has the sources) ---------------------------------------------- */

#define ON(s) (1u << (s))
const zf_tuning_t zf_tunings[] = {
    /*                chant1 chant2 tromp mouche bourdon gros-bourdon */
    {"G/C", {67, 67, 60, 55, 48, 43}, ON(ZF_CHANT1) | ON(ZF_CHANT2) | ON(ZF_TROMP) | ON(ZF_BOURDON)},
    /* in G, fitted to a recorded solo the user chose (a modern instrument, as Cordiola's G/C in
     * docs/TUNINGS.md): chanterelles in octaves G4 + G3 (every melody note sounds in both; their
     * levels move together in the solo), gros bourdon G2, mouche G3 and the trompette on G4 (the
     * solo keeps G4 at -5 dB re G2 under the melody) */
    {"G/C in G", {67, 55, 67, 55, 48, 43}, ON(ZF_CHANT1) | ON(ZF_CHANT2) | ON(ZF_TROMP) | ON(ZF_MOUCHE) | ON(ZF_GBOURDON)},
    {"D/G", {74, 62, 62, 55, 50, 43}, ON(ZF_CHANT1) | ON(ZF_CHANT2) | ON(ZF_TROMP) | ON(ZF_BOURDON)},
};
const int zf_ntunings = (int)(sizeof zf_tunings / sizeof zf_tunings[0]);

/* ---- body: modal resonances of the soundboard and box (by ear; no measured instrument) ------- */

/* the two strong low ones (the air cavity ~230 Hz, the first top-plate mode ~450 Hz), then a
 * spread of plate modes up to ~8 kHz: geometric spacing with a fixed pseudo-random jitter, Q 12-35,
 * weaker going up. Not a measured instrument: a plausible wooden box. */
static void body_modes(float *f, float *bw, float *g)
{
    uint32_t r = 0x2545F491u;
    int i;
    f[0] = 230.0f; bw[0] = 22.0f; g[0] = 1.3f;
    f[1] = 455.0f; bw[1] = 30.0f; g[1] = 1.0f;
    f[2] = 640.0f; bw[2] = 90.0f; g[2] = 0.8f;       /* a recorded G/C instrument peaks at ~600 Hz, dips at 1-1.3 kHz */
    f[3] = 115.0f; bw[3] = 90.0f; g[3] = BODY_LOW;   /* broad: the box still radiates the low drones (recordings) */
    for (i = 4; i < ZF_BODY_MODES; i++) {
        float j, q;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        j = (float)(r & 0xFFFF) * (1.0f / 65535.0f);          /* 0..1 */
        f[i] = 520.0f * zm_exp2f((float)(i - 4) * 0.21f + 0.15f * (j - 0.5f));
        q = BODY_QLO + BODY_QSPAN * j;
        bw[i] = f[i] / q;
        g[i] = (0.55f + 0.6f * (1.0f - j)) / (1.0f + f[i] * (1.0f / 2500.0f));
    }
}

#define BODY_OUT 0.6f

/* the reverb's line lengths at 44.1 kHz (mutually prime), scaled by size */
static const int REV_LEN[ZF_REV_LINES] = {1433, 1601, 1867, 2053};
static const int REV_AP_LEN[ZF_REV_AP] = {142, 379};

void zf_params_default(zf_params_t *p)
{
    p->pressure = 0.7f;             /* clean (Helmholtz) up to ~4 rev/s on every string, measured */
    p->chien = 0.5f;
    p->wheel_gain = 1.0f;
    p->stroke_gain = 0.0f;
    p->tuning = 1;                  /* G/C in G: the set-up of the recorded solo the user chose */
    p->transpose = 0.0f;
    p->melody_transpose = 0.0f;
    p->strings_on = zf_tunings[1].on;
    p->detune_cents = 0.0f;         /* 4 beat like a chorus LFO (heard on the device) */
    p->attack = 0.04f;
    p->bridge_pos = 0.08f;
    p->bridge_track = 0.75f;        /* all 27 keys stable (tools/zf_render sweeps, 2026-12-02) */
    p->brightness = 0.6f;
    p->soft = 0.2f;                 /* drone harmonics fall smoothly (no ~1.2 kHz cluster); 0.4+: slow cranking goes silent */
    p->cotton = 0.3f;               /* with soft 0.2, fitted to a recorded solo: 500 Hz-12.8 kHz ~3.5 dB rms (was 4.8) */
    p->rosin = 0.15f;
    p->rough = 0.2f;
    p->couple = 0.0f;               /* at 0.3 the drones swelled and dipped up to 17 dB with the melody note */
    p->rattle = 0.5f;
    p->melody_level = 0.7f;         /* the recorded solo: the melody about level with the low G drone */
    p->drone_level = 0.6f;
    p->mouche_level = 1.0f;
    p->bourdon_level = 1.0f;
    p->symp_level = 0.3f;
    p->body_size = 0.5f;
    p->body_wood = 0.5f;
    p->tromp_level = 1.5f;          /* on G4 (G/C in G): the recorded solo's steady G4 */
    p->buzz_level = 0.8f;
    p->body = 0.85f;                /* the sound reaches us through the body; 1: only through it */
    p->delay_mix = 0.0f;
    p->delay_time_s = 0.3f;
    p->delay_fb = 0.35f;
    p->reverb_mix = 0.2f;
    p->reverb_size = 0.5f;
    p->volume = 0.8f;
}

/* the body's modes for its size and wood: size moves them all (a bigger box, lower), wood their damping */
static void body_set(zf_t *zf)
{
    float bf[ZF_BODY_MODES], bbw[ZF_BODY_MODES], bg[ZF_BODY_MODES], fs = zf->fs;
    float size = zm_clampf(zf->p.body_size, 0.0f, 1.0f), wood = zm_clampf(zf->p.body_wood, 0.0f, 1.0f);
    float fk = zm_exp2f((0.5f - size) * 0.8f), qk = zm_exp2f((wood - 0.5f) * 1.6f);   /* x0.76..1.32; Q x0.57..1.74 */
    int i;
    body_modes(bf, bbw, bg);
    for (i = 0; i < ZF_BODY_MODES; i++) {
        float f = bf[i] * fk, r = zm_expf(-ZM_PI * bbw[i] * fk / qk / fs), ff = f < 0.45f * fs ? f : 0.45f * fs;
        zf->body.a1[i] = 2.0f * r * zm_cosf(2.0f * ZM_PI * ff / fs);
        zf->body.a2[i] = r * r;
        zf->body.g[i] = bg[i] * 0.5f * (1.0f - r * r);    /* band-pass x - x[n-2]: peak gain ~g */
    }
    zf->body_size_now = size;
    zf->body_wood_now = wood;
}

static float midi_period(float fs, float midi)
{
    return fs / (440.0f * zm_exp2f((midi - 69.0f) * (1.0f / 12.0f)));
}

void zf_init(zf_t *zf, float fs)
{
    int i;
    char *c = (char *)zf;
    for (i = 0; i < (int)sizeof *zf; i++)
        c[i] = 0;
    zf->fs = fs;
    zf->rng = 0x9E3779B9u;
    zf_params_default(&zf->p);
    body_set(zf);
    {
        float r = zm_expf(-ZM_PI * 900.0f / fs);
        zf->chien_a1 = 2.0f * r * zm_cosf(2.0f * ZM_PI * 2500.0f / fs);
        zf->chien_a2 = r * r;
    }
    for (i = 0; i < ZF_REV_AP; i++)
        zf->rev.ap_len[i] = (int)(REV_AP_LEN[i] * fs / 44100.0f);
    zf_control(zf, 0.0f, 0.0f);
    zf->delay_d = zf->p.delay_time_s * fs;
}

void zf_melody(zf_t *zf, int semi)
{
    zf->melody_semi = semi < 0 ? 0 : (semi > 36 ? 36 : semi);
}

/* ---- control: once per block ------------------------------------------------------------------ */

void zf_control(zf_t *zf, float speed_rps, float accel)
{
    const zf_params_t *p = &zf->p;
    const zf_tuning_t *tu = &zf_tunings[p->tuning >= 0 && p->tuning < zf_ntunings ? p->tuning : 0];
    float fs = zf->fs;
    int i, semi = 0;

    semi = zf->melody_semi;
    /* a new melody note: the string's swell (zf_render). No pitch slide: a tangent stops the
     * string at once (the user, on the device: "it shouldn't have pitch slides") */
    {
        float a = zm_maxf(p->attack, 0.001f);
        zf->env_k = 1.0f - zm_expf(-1.0f / (fs * a));
        if (semi != zf->melody_prev && p->attack > 0.001f)
            zf->mel_env = 0.3f;
        zf->melody_prev = semi;
    }

    /* the wheel */
    /* 0.045 per rev/s keeps the fastest cranking (~3 rev/s, measured) in Helmholtz motion at
     * the default pressure; faster, the string breaks into a raucous slip */
    zf->v_bow_to = 0.045f * p->wheel_gain * zm_fabsf(speed_rps);
    /* the wheel is not perfect: a little out of round (once per turn; the crank drives it
     * directly) and unevenly rosined (slow random, ~10 Hz) */
    {
        uint32_t x = zf->rng;
        float nz;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        zf->rng = x;
        nz = (float)(int32_t)x * (1.0f / 2147483648.0f);
        zf->rough_lp += 0.05f * (nz - zf->rough_lp);
        zf->wheel_ph += zm_fabsf(speed_rps) * (float)ZF_BLOCK / fs;
        zf->wheel_ph -= zm_floorf(zf->wheel_ph);
        zf->v_bow_to *= 1.0f + zm_clampf(p->rough, 0.0f, 1.0f) *
                        (0.012f * zm_sinf(2.0f * ZM_PI * zf->wheel_ph) + 0.08f * zf->rough_lp);
    }
    zf->v_step = (zf->v_bow_to - zf->v_bow) * (1.0f / ZF_BLOCK);
    zf->slope = 5.0f - 4.0f * zm_clampf(p->pressure, 0.0f, 1.0f);

    /* string loss: a one-pole low-pass (pole loss_p) and a gain, both from brightness */
    zf->loss_p = 0.55f - 0.35f * zm_clampf(p->brightness, 0.0f, 1.0f);   /* darker: notes die out (measured) */
    zf->loss_g = 0.985f + 0.012f * p->brightness;
    zf->cot_p = 0.8f * zm_clampf(p->cotton, 0.0f, 1.0f);

    for (i = 0; i < ZF_STRINGS; i++) {
        zf_string_t *s = &zf->s[i];
        float open, note, P, Pn, w, pd;
        s->on = tu->midi[i] >= 0 && (p->strings_on & (1u << i));
        if (tu->midi[i] < 0)
            continue;
        open = (float)tu->midi[i] + p->transpose;
        /* the drones and the trompette are tuned pure to the open chanterelle, by ear as players do
         * (equal temperament beats: G4 against C3's third harmonic, every ~2 s) */
        if (i >= ZF_TROMP) {
            static const float JUST[12] = {1.0f, 16.0f / 15, 9.0f / 8, 6.0f / 5, 5.0f / 4, 4.0f / 3,
                                           45.0f / 32, 3.0f / 2, 8.0f / 5, 5.0f / 3, 9.0f / 5, 15.0f / 8};
            int d = tu->midi[ZF_CHANT1] - tu->midi[i];
            if (d >= 0)
                open = (float)tu->midi[ZF_CHANT1] + p->transpose - 12.0f * (float)(d / 12) -
                       12.0f * zm_log2f(JUST[d % 12]);
        }
        while (i > ZF_CHANT2 && open < 36.0f)     /* no drone below C2: G1 does not speak (measured) */
            open += 12.0f;
        if (i <= ZF_CHANT2)
            open += p->melody_transpose;    /* (the drones were tuned to the untransposed one) */
        note = open;
        if (i == ZF_CHANT1 || i == ZF_CHANT2)
            note += (float)semi;
        if (i == ZF_CHANT2)
            note += p->detune_cents * 0.01f;
        P = midi_period(fs, open);                  /* the open string: wheel..bridge is fixed */
        Pn = midi_period(fs, note);
        /* the loss filter's phase delay at the note's frequency, taken out of the loop */
        w = 2.0f * ZM_PI / Pn;
        pd = zm_atanf(zf->loss_p * zm_sinf(w) / (1.0f - zf->loss_p * zm_cosf(w))) / w;
        /* the wheel..bridge stretch: fixed (bridge_track 0, the real instrument) or following the
         * vibrating length (1, the usual bowed-string model): the fixed one goes unstable high up */
        s->len_bridge = zm_clampf(p->bridge_pos * P * zm_powf(Pn / P, p->bridge_track), 2.0f, (float)(ZF_BRIDGE_LEN - 2));
        s->len_neck_to = zm_clampf(Pn - s->len_bridge - pd, 2.0f, (float)(ZF_NECK_LEN - 2));
        s->len_neck = s->len_neck_to;
        s->gain = i <= ZF_CHANT2 ? p->melody_level : i == ZF_TROMP ? p->tromp_level
                  : p->drone_level * (i == ZF_MOUCHE ? p->mouche_level : p->bourdon_level);
        /* a stopped string speaks more weakly (the wheel nears its middle): level it out */
        if (i <= ZF_CHANT2)
            s->gain *= zm_powf(P / Pn, 0.25f);   /* measured: 0.25 levels the 27 keys within ~±3 dB */
    }

    /* the body's modes, when its size or wood changed */
    if (zm_fabsf(p->body_size - zf->body_size_now) > 0.002f || zm_fabsf(p->body_wood - zf->body_wood_now) > 0.002f)
        body_set(zf);

    /* the sympathetic strings: tuned pure to the open chanterelle in octaves and fifths (G3 D4 G4 D5 G5 D6
     * on a G instrument: they ring with every mode played over the drones), ringing ~2.5 s */
    {
        static const float RATIO[ZF_SYMP] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f};
        float f0 = 440.0f * zm_exp2f(((float)tu->midi[ZF_CHANT1] + p->transpose - 69.0f) * (1.0f / 12.0f));
        for (i = 0; i < ZF_SYMP; i++) {
            float L = zm_clampf(fs / (f0 * RATIO[i]) - 0.6f, 2.0f, (float)(ZF_SYMP_LEN - 2));   /* (- the loss filter's delay) */
            zf->symp.len[i] = L;
            zf->symp.fb[i] = zm_exp2f(-9.97f * L / (fs * 2.5f));     /* 10^(-3 L / (fs T60)) */
        }
    }

    /* the chien: the threshold force, and the crank's acceleration as extra lift */
    /* the trompette's bridge wave peaks at ~0.26 per rev/s: chien 0.5 starts buzzing at ~1.5 rev/s */
    zf->chien_T = 0.05f + 0.7f * zm_clampf(p->chien, 0.0f, 1.0f);
    zf->chien.drive = p->stroke_gain * 0.1f * accel;

    /* the reverb */
    {
        float size = zm_clampf(p->reverb_size, 0.0f, 1.0f), avg = 0.0f, rt;
        for (i = 0; i < ZF_REV_LINES; i++) {
            int L = (int)(REV_LEN[i] * (0.6f + 0.5f * size) * fs / 44100.0f);
            if (L > ZF_REV_MAX)
                L = ZF_REV_MAX;
            zf->rev.len[i] = L;
            avg += (float)L;
        }
        avg *= 1.0f / ZF_REV_LINES;
        rt = 0.5f + 3.0f * size;                    /* RT60, s */
        zf->rev.fb = zm_exp2f(-3.0f * 3.32192809f * avg / (fs * rt));
        zf->rev.damp = 0.3f;
    }
}

/* ---- per sample ------------------------------------------------------------------------------ */

/* the line's value written d samples ago, read before this sample's write (w is the last write) */
static inline float rd(const float *buf, int mask, int w, float d)
{
    int di = (int)d;
    float fr = d - (float)di;
    float a = buf[(w - di + 1) & mask], b = buf[(w - di) & mask];
    return a + fr * (b - a);
}

/* the friction curve (STK's BowTable): the share of the velocity difference the wheel imposes */
static inline float friction(float dv, float slope)
{
    float a = zm_fabsf(dv * slope) + 0.75f, t;
    a *= a;
    t = 1.0f / (a * a);
    return t > 1.0f ? 1.0f : (t < 0.01f ? 0.01f : t);
}

void zf_render(zf_t *zf, float *outl, float *outr, int n)
{
    const zf_params_t *p = &zf->p;
    zf_chien_t *ch = &zf->chien;
    zf_body_t *bo = &zf->body;
    zf_delay_t *de = &zf->delay;
    zf_reverb_t *rv = &zf->rev;
    float lp_p = zf->loss_p, lp_g = zf->loss_g, slope = zf->slope, cp = zf->cot_p;
    float grip = 1.0f - 0.8f * zm_clampf(p->soft, 0.0f, 1.0f);
    float rosin = 0.6f * zm_clampf(p->rosin, 0.0f, 1.0f), couple = 0.006f * zm_clampf(p->couple, 0.0f, 1.0f);
    float rattle = 3.0f * zm_clampf(p->rattle, 0.0f, 1.0f);
    float symp = SYMP_OUT * zm_clampf(p->symp_level, 0.0f, 1.0f);
    uint32_t rng = zf->rng;
    float body = zm_clampf(p->body, 0.0f, 1.0f), dry = 1.0f - body;
    float vol = p->volume * p->volume * 1.75f;   /* ~-20 dBFS RMS at volume 0.8, 1 rev/s, all strings */
    float d_to = zm_clampf(p->delay_time_s * zf->fs, 64.0f, (float)(ZF_DELAY_LEN - 2));
    int i, k;

    for (k = 0; k < n; k++) {
        float v = zf->v_bow, mix = 0.0f, tromp = 0.0f, buzz = 0.0f, l, r, wn, bsum = 0.0f;
        zf->v_bow += zf->v_step;
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        wn = (float)(int32_t)rng * (1.0f / 2147483648.0f);   /* white, -1..1, shared this sample */

        for (i = 0; i < ZF_STRINGS; i++) {
            zf_string_t *s = &zf->s[i];
            float nut;
            nut = -rd(s->neck, ZF_NECK_LEN - 1, s->wn, s->len_neck);
            float b = rd(s->bridge, ZF_BRIDGE_LEN - 1, s->wb, s->len_bridge);
            float bref, nv = 0.0f;
            s->lp = (1.0f - lp_p) * b + lp_p * s->lp;
            /* the bridge: each string's reflection plus the motion the others give it */
            bref = -lp_g * s->lp + couple * (zf->bridge_u - b);
            bsum += b;
            if (s->on) {
                float dv = v - (bref + nut), f = friction(dv, slope);
                nv = dv * f * grip;   /* a rigid grip would make wheel..bridge ring on its own (~1.2 kHz) */
                /* rosin: the friction force is rough while the string slips (1 - f), a little
                 * different per string (each sees the shared noise through its own filter) */
                s->nz += (0.15f + 0.04f * (float)i) * (wn - s->nz);   /* darker: white was fizzy */
                nv += rosin * v * (1.0f - f) * s->nz;
            }
            s->wn = (s->wn + 1) & (ZF_NECK_LEN - 1);
            s->wb = (s->wb + 1) & (ZF_BRIDGE_LEN - 1);
            s->neck[s->wn] = bref + nv;
            s->bridge[s->wb] = nut + nv;
            s->out = b;
            if (i >= ZF_BOURDON || i == ZF_TROMP) {  /* heavy wound strings: dark (the recorded solo's G2 */
                s->dk1 += DRONE_DK * (b - s->dk1);  /* has almost no 5th or 7th harmonic) */
                s->dk2 += DRONE_DK * (s->dk1 - s->dk2);
                b = s->dk2;
            }
            mix += s->gain * (i <= ZF_CHANT2 ? zf->mel_env : 1.0f) * b;
            if (i == ZF_TROMP)
                tromp = s->out;                     /* the string's own motion drives the chien (not the radiated tone) */
        }

        zf->bridge_u = bsum;
        /* the cotton: what the strings give the bridge loses its upper harmonics (two poles; in
         * the string loops it would detune and destabilise the high notes, measured) */
        zf->cot1 += (1.0f - cp) * (mix - zf->cot1);
        zf->cot2 += (1.0f - cp) * (zf->cot1 - zf->cot2);
        mix = zf->cot2;

        /* the sympathetic strings: driven by the bridge, they ring where what is played matches them */
        if (symp > 0.0f) {
            zf_symp_t *sy = &zf->symp;
            float in = SYMP_IN * bsum, so = 0.0f;
            int w = sy->w, j;
            for (j = 0; j < ZF_SYMP; j++) {
                float x = rd(sy->line[j], ZF_SYMP_LEN - 1, w, sy->len[j]);
                sy->lp[j] += 0.6f * (x - sy->lp[j]);               /* (their loss: a mild low-pass) */
                sy->line[j][(w + 1) & (ZF_SYMP_LEN - 1)] = in + sy->fb[j] * sy->lp[j];
                so += sy->lp[j];
            }
            sy->w = (w + 1) & (ZF_SYMP_LEN - 1);
            mix += symp * so;
        }
        zf->mel_env += zf->env_k * (1.0f - zf->mel_env);

        /* the chien: lifted by the trompette's pull at the bridge, held down by the tirant; each
         * landing is an impact, about once per string period when the string plays loud enough */
        if (zf->s[ZF_TROMP].on) {
            float F = tromp + ch->drive - zf->chien_T;
            if (ch->x > 0.0f || F > 0.0f) {
                ch->u = zm_clampf(ch->u + 0.05f * F, -1.0f, 1.0f);
                ch->x += ch->u;
                if (ch->x <= 0.0f) {
                    buzz = -ch->u;            /* the landing speed */
                    ch->rat += buzz;
                    ch->impacts++;
                    ch->x = 0.0f;
                    ch->u = 0.0f;
                }
            }
        } else {
            ch->x = ch->u = 0.0f;
        }
        /* the click: the impact rings the chien's foot on the soundboard (~2.5 kHz, short) */
        {
            float y = buzz + zf->chien_a1 * ch->lp1 - zf->chien_a2 * ch->lp2;
            ch->lp2 = ch->lp1;
            ch->lp1 = y;
            /* the rattle: the foot chatters on the board after each landing (~5 ms, noisy) */
            ch->rat *= 0.9955f;
            buzz = ((y - ch->lp2) + rattle * ch->rat * wn) * p->buzz_level * 4.0f;
        }
        mix += buzz;

        /* the body */
        {
            float bl = 0.0f, br = 0.0f;
            for (i = 0; i < ZF_BODY_MODES; i++) {
                float y = bo->g[i] * (mix - bo->x2) + bo->a1[i] * bo->y1[i] - bo->a2[i] * bo->y2[i];
                bo->y2[i] = bo->y1[i];
                bo->y1[i] = y;
                if (i & 1) {
                    bl += 0.6f * y;
                    br += y;
                } else {
                    bl += y;
                    br += 0.6f * y;
                }
            }
            bo->x2 = bo->x1;
            bo->x1 = mix;
            l = dry * mix + body * BODY_OUT * bl;
            r = dry * mix + body * BODY_OUT * br;
        }

        /* DC block */
        {
            float yl = l - zf->dc_x[0] + 0.995f * zf->dc_y[0], yr = r - zf->dc_x[1] + 0.995f * zf->dc_y[1];
            zf->dc_x[0] = l;
            zf->dc_x[1] = r;
            zf->dc_y[0] = l = yl;
            zf->dc_y[1] = r = yr;
        }

        /* ping-pong delay (int16 lines, +-4 full scale) */
        if (p->delay_mix > 0.0f) {
            float dl, dr, d;
            int w = de->w;
            zf->delay_d += 0.0005f * (d_to - zf->delay_d);
            d = zf->delay_d;
            {
                int di = (int)d;
                float fr = d - (float)di;
                float a0 = de->buf[0][(w - di) & (ZF_DELAY_LEN - 1)], b0 = de->buf[0][(w - di - 1) & (ZF_DELAY_LEN - 1)];
                float a1 = de->buf[1][(w - di) & (ZF_DELAY_LEN - 1)], b1 = de->buf[1][(w - di - 1) & (ZF_DELAY_LEN - 1)];
                dl = (a0 + fr * (b0 - a0)) * (1.0f / 8192.0f);
                dr = (a1 + fr * (b1 - a1)) * (1.0f / 8192.0f);
            }
            de->lp[0] += 0.4f * (0.5f * (l + r) + p->delay_fb * dr - de->lp[0]);
            de->lp[1] += 0.4f * (p->delay_fb * dl - de->lp[1]);
            w = (w + 1) & (ZF_DELAY_LEN - 1);
            de->buf[0][w] = (int16_t)(zm_clampf(de->lp[0], -3.99f, 3.99f) * 8192.0f);
            de->buf[1][w] = (int16_t)(zm_clampf(de->lp[1], -3.99f, 3.99f) * 8192.0f);
            de->w = w;
            l += p->delay_mix * dl;
            r += p->delay_mix * dr;
        }

        /* reverb: two input diffusers, then a 4-line feedback delay network (Hadamard) */
        if (p->reverb_mix > 0.0f) {
            float x = 0.5f * (l + r), o[ZF_REV_LINES], h0, h1, h2, h3;
            for (i = 0; i < ZF_REV_AP; i++) {
                float dd = rv->ap[i][rv->ap_w[i]], y = dd - 0.6f * x;
                rv->ap[i][rv->ap_w[i]] = x + 0.6f * y;
                if (++rv->ap_w[i] >= rv->ap_len[i])
                    rv->ap_w[i] = 0;
                x = y;
            }
            for (i = 0; i < ZF_REV_LINES; i++) {
                int w = rv->w[i];
                if (w >= rv->len[i])
                    w = rv->w[i] = 0;
                rv->lp[i] += (1.0f - rv->damp) * (rv->line[i][w] - rv->lp[i]);
                o[i] = rv->lp[i];
            }
            h0 = 0.5f * (o[0] + o[1] + o[2] + o[3]);
            h1 = 0.5f * (o[0] - o[1] + o[2] - o[3]);
            h2 = 0.5f * (o[0] + o[1] - o[2] - o[3]);
            h3 = 0.5f * (o[0] - o[1] - o[2] + o[3]);
            rv->line[0][rv->w[0]] = x + rv->fb * h0;
            rv->line[1][rv->w[1]] = x + rv->fb * h1;
            rv->line[2][rv->w[2]] = x + rv->fb * h2;
            rv->line[3][rv->w[3]] = x + rv->fb * h3;
            for (i = 0; i < ZF_REV_LINES; i++)
                rv->w[i]++;
            l += p->reverb_mix * (o[0] + 0.5f * o[1]);
            r += p->reverb_mix * (o[2] + 0.5f * o[3]);
        }

        l = zm_softclip(l * vol);
        r = zm_softclip(r * vol);
        outl[k] = l;
        outr[k] = r;
        {
            float a = zm_fabsf(l) > zm_fabsf(r) ? zm_fabsf(l) : zm_fabsf(r);
            zf->meter = a > zf->meter ? a : zf->meter * 0.99995f;
        }
    }
    zf->rng = rng;
}

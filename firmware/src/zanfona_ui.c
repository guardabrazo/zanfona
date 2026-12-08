/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña on the FM-1, the main-loop side (the audio side: zanfona_dev.c): the knobs, the buttons,
 * the Play page (zanfona_scene.c) and the `zf` console command. Integers only: no float in the main loop.
 *
 *   SELECT     pressure (the strings on the wheel)      K1  brightness
 *   ALGORITHM  chien threshold                          K2  drones level
 *   PRESETS    the crank                                K3  buzz (chien) level
 *   MASTER     volume                                   K4  reverb
 *   OCT- OCT+  the melody down / up an octave (the drones stay; it starts with its open note G4)   HOME  next tuning
 * A knob turned shows its name and value in the header for a moment. */
#if ZANFONA

#include "zanfona_scene.c"                 /* the Play page drawing (and zf_dec, zf_cat) */

static struct {
    uint8_t drawn, shown, phase;       /* the page is up; the setting last turned (ZP_*); the strings' shimmer */
    uint32_t btn_prev, t_draw, t_shown;
    zs_t z;                            /* what the screen shows */
    uint32_t head, foot;               /* what the header and footer show (a hash) */
} zfu;

static const uint8_t ZF_KNOB[NE] = {ZP_PRESSURE, ZP_CHIEN, 0xFFu, ZP_BRIGHT, ZP_DRONE, ZP_BUZZ, ZP_REVERB};

static uint32_t zf_hash(const char *s, uint32_t h)
{
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

/* the Play page: the whole screen once, then what changed: the strings, wheel and crank band while
 * anything there moves, the keys when the key changes, the header and footer when their text does */
static void zfd_draw(void)
{
    zs_t z;
    char right[24], *e;
    uint32_t i, notes = fm1_in.notes, head, foot, moving = 0;
    int32_t k = -1;
    if (notes) {
        k = 26;
        while (k > 0 && !(notes & (1u << k)))
            k--;
    }
    z.angle = zfd.angle;
    z.key = (int8_t)k;
    z.tangent = (int8_t)(k >= 3 ? k - 2 : 0);             /* (keys F, F# and G: the open string) */
    for (i = 0; i < ZF_STRINGS; i++) {
        z.amp[i] = zfd.amp[i];
        moving |= z.amp[i];
    }
    z.on = zf_tunings[zfd.tuning].on;
    z.chien = zfd.lift;
    if (moving)
        zfu.phase++;
    z.phase = zfu.phase;
    z.tab = 0;
    z.octave = (int8_t)(zfd.octave - ZF_OCT0);
    z.tuning = zf_tunings[zfd.tuning].name;
    z.pressure = zfd.par[ZP_PRESSURE];
    z.chien_t = zfd.par[ZP_CHIEN];
    z.right = 0;
    if (zfu.t_shown && fm1_ms - zfu.t_shown < 1500u) {     /* a knob just turned: its name and value, a moment */
        e = zf_cat(right, ZP[zfu.shown].name);
        e = zf_cat(e, " ");
        zf_dec(e, zfd.par[zfu.shown] / 10, 0);
        z.right = right;
    }

    head = zf_hash(z.tuning, zf_hash(z.right ? z.right : "", 2166136261u)) ^ (uint32_t)(z.octave + 8) * 0x9E3779B9u;
    foot = (uint32_t)z.pressure << 16 ^ z.chien_t;
    if (!zfu.drawn) {
        zs_full(&z);
        zfu.drawn = 1;
    } else {
        if (head != zfu.head)
            zs_draw(&z, 0, 0, 240, ZS_TOP);
        if (foot != zfu.foot)
            zs_draw(&z, 0, ZS_FOOT, 240, 240 - ZS_FOOT);
        if (z.key != zfu.z.key)
            zs_draw(&z, ZS_NUT - 4, ZS_KB_Y0 - 28, ZS_KB_X1 - ZS_NUT + 8, 24);
        if (moving || z.angle != zfu.z.angle || z.chien != zfu.z.chien || z.tangent != zfu.z.tangent || z.on != zfu.z.on ||
            zfu.z.amp[0] | zfu.z.amp[2])                    /* (once more as they come to rest) */
            zs_draw(&z, 0, ZS_BAND_Y, 240, ZS_BAND_H);
    }
    zfu.z = z;
    zfu.head = head;
    zfu.foot = foot;
}

/* the main loop, in place of ui_input / ui_leds / ui_draw while the engine plays */
static void zfd_ui(void)
{
    uint32_t role, btn = fm1_in.buttons, press = btn & ~zfu.btn_prev;
    uint32_t dn = 1u << panel.btn[B_OCTDN], up = 1u << panel.btn[B_OCTUP], home = 1u << panel.btn[B_HOME];
    zfu.btn_prev = btn;
    for (role = 0; role < NE; role++) {
        int32_t d = panel_enc(role), v;
        uint32_t k = ZF_KNOB[role];
        if (!d || k == 0xFFu)                               /* (PRESETS: the crank; its steps dropped) */
            continue;
        v = (int32_t)zfd.par[k] + d * (int32_t)(ZP[k].max / 50u);
        zfd.par[k] = (uint16_t)(v < 0 ? 0 : v > (int32_t)ZP[k].max ? ZP[k].max : v);
        zfu.shown = (uint8_t)k;
        zfu.t_shown = fm1_ms | 1u;
    }
    if ((press & dn) && !(btn & up) && zfd.octave > ZF_OCT0 - 1)  /* the melody's open note down to G3 */
        zfd.octave--;
    if ((press & up) && !(btn & dn) && zfd.octave < 1)
        zfd.octave++;
    if (press & home)
        zfd.tuning = (uint8_t)((zfd.tuning + 1u) % (uint32_t)zf_ntunings);
    if (ui.uboot) {                                         /* the UPDATE MODE countdown (main.c) */
        zfu.drawn = 0;
        ui_draw();
        return;
    }
    if (fm1_ms - zfu.t_draw >= 50u) {
        zfu.t_draw = fm1_ms;
        zfd_draw();
    }
}

#if FELUCCA_CDC
static void con_zf(const char *p)
{
    int ok;
    uint32_t i;
    if (con_word(&p, "on")) {
        zfd.on = 1;
        zfu.drawn = 0;
    } else if (con_word(&p, "off")) {
        zfd.on = 0;                                         /* Felucca again */
        ui.force = 1;
    } else if (con_word(&p, "tuning")) {
        uint32_t t = con_num(&p, &ok);
        if (ok && t < (uint32_t)zf_ntunings)
            zfd.tuning = (uint8_t)t;
    } else if (con_word(&p, "zero")) {
        zfd.ticks_max = 0;
        zfd.lost = 0;
    } else if (con_word(&p, "set")) {                       /* zf set NAME MILLI */
        for (i = 0; i < ZP_N; i++)
            if (con_word(&p, ZP[i].name)) {
                uint32_t v = con_num(&p, &ok);
                if (ok)
                    zfd.par[i] = (uint16_t)(v > ZP[i].max ? ZP[i].max : v);
                break;
            }
        if (i == ZP_N)
            con_puts("names: PRESSURE CHIEN BRIGHT DRONES TROMPETTE BUZZ MELODY REVERB ROOM BODY DELAY DTIME DFEEDBACK WHEEL STROKE DETUNE VOLUME WEIGHT ROSIN ROUGH COUPLE RATTLE ATTACK SOFT COTTON\r\n");
    }
    con_kv("on", zfd.on);
    con_kv("tuning", zfd.tuning);
    con_kv("octave", zfd.octave);
    con_kv("cpu_pct", (int32_t)(song.cpu_q8 * 100u / 256u));
    con_kv("block_us_last", (int32_t)(zfd.ticks_last / FM1_TICKS_PER_US));
    con_kv("block_us_max", (int32_t)(zfd.ticks_max / FM1_TICKS_PER_US));
    con_kv("block_budget_us", (int32_t)(ZF_BLOCK * 22u + ZF_BLOCK * 667u / 1000u));   /* 32 / 44117.6 Hz */
    con_kv("audio_max_us", (int32_t)audio_max_us);
    con_kv("speed_mrps", zfd.speed_m);
    con_kv("note", zfd.note);
    con_kv("level_milli", zfd.meter);
    con_kv("chien_impacts", (int32_t)zfd.impacts);
    con_kv("strokes", (int32_t)zfd.strokes);
    con_kv("crank_lost", (int32_t)zfd.lost);
    for (i = 0; i < ZP_N; i++)
        con_kv(ZP[i].name, zfd.par[i]);
}
#endif

#endif

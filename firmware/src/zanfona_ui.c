/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña on the FM-1, the main-loop side (the audio side: zanfona_dev.c): the knobs, the buttons,
 * the Play page (zanfona_scene.c) and the `zf` console command. Integers only: no float in the main loop.
 *
 *   SELECT     pressure (the strings on the wheel)      K1..K4  the page's four (ZF_PAGE below)
 *   ALGORITHM  chien threshold                          HOME    next page (PLAY WHEEL DRONES BODY FX); FX: FX
 *   PRESETS    the crank                                EDIT    held: the page's second layer (FX: K1 feedback)
 *   MASTER     volume
 *   OCT- OCT+  the melody down / up an octave (the drones stay; it starts with its open note G4)
 * A knob turned shows its name and value in the header for a moment. */
#if ZANFONA

#include "zanfona_scene.c"                 /* the Play page drawing (and zf_dec, zf_cat) */

/* the pages: HOME (a press) steps through them, FX jumps to FX; K1..K4 are the page's, EDIT held their
 * second layer where there is one. SELECT and ALGORITHM stay pressure and chien, PRESETS is the crank. */
enum { PG_PLAY, PG_WHEEL, PG_DRONES, PG_BODY, PG_FX, PG_N };
enum { ZK_TUNING = 0xF0, ZK_SPACE = 0xF1, ZK_NONE = 0xFF };   /* knobs that are not a ZP setting */
typedef struct { const char *name; uint8_t p; } zf_knob_t;
static const zf_knob_t ZF_PAGE[PG_N][4] = {
    {{"TUNING", ZK_TUNING}, {"DRONES", ZP_DRONE}, {"BUZZ", ZP_BUZZ}, {"VOLUME", ZP_VOLUME}},
    {{"ROSIN", ZP_ROSIN}, {"COTTON", ZP_COTTON}, {"WEIGHT", ZP_WEIGHT}, {"ROUGH", ZP_ROUGH}},
    {{"BOURDON", ZP_BOURDON}, {"MOUCHE", ZP_MOUCHE}, {"TROMPETTE", ZP_TROMP}, {"SYMPATHETIC", ZP_SYMP}},
    {{"SIZE", ZP_SIZE}, {"WOOD", ZP_WOOD}, {"BODY", ZP_BODY}, {"BRIGHT", ZP_BRIGHT}},
    {{"SPACE", ZK_SPACE}, {"REVERB", ZP_REVERB}, {"DELAY", ZP_DELAY}, {"TIME", ZP_DTIME}},
};
static const zf_knob_t ZF_EDIT_FX[4] = {{"FEEDBACK", ZP_DFB}, {0, ZK_NONE}, {0, ZK_NONE}, {0, ZK_NONE}};
static const uint8_t ZF_PAGE_HL[PG_N] = {ZS_P_ALL, ZS_P_WHEEL | ZS_P_CRANK, ZS_P_DRONES, ZS_P_BODY, ZS_P_BODY};
/* the spaces: the reverb's size (ROOM) for each */
static const char *const ZF_SPACE[4] = {"TABERNA", "CAPILLA", "CLAUSTRO", "CATEDRAL"};
static const uint16_t ZF_SPACE_ROOM[4] = {250, 500, 750, 1000};

static struct {
    uint8_t drawn, page, phase;        /* the page is up; which; the strings' shimmer */
    int8_t hot;                        /* the knob turned last (0..3), -1 none */
    uint32_t btn_prev, t_draw, t_hot, t_home;
    zs_t z;                            /* what the screen shows */
    uint32_t head, foot, gauge;        /* what the header, footer and gauges show (hashes) */
} zfu;

static uint32_t zf_hash(const char *s, uint32_t h)
{
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

static const zf_knob_t *zf_knobs(void)     /* the page's knobs, EDIT's layer when held and there is one */
{
    if (zfu.page == PG_FX && (fm1_in.buttons & (1u << panel.btn[B_EDIT])))
        return ZF_EDIT_FX;
    return ZF_PAGE[zfu.page];
}

static uint32_t zf_space(void)             /* the space nearest the reverb's size */
{
    uint32_t i, best = 0;
    for (i = 1; i < 4; i++)
        if ((zfd.par[ZP_RSIZE] > ZF_SPACE_ROOM[i] ? zfd.par[ZP_RSIZE] - ZF_SPACE_ROOM[i] : ZF_SPACE_ROOM[i] - zfd.par[ZP_RSIZE]) <
            (zfd.par[ZP_RSIZE] > ZF_SPACE_ROOM[best] ? zfd.par[ZP_RSIZE] - ZF_SPACE_ROOM[best] : ZF_SPACE_ROOM[best] - zfd.par[ZP_RSIZE]))
            best = i;
    return best;
}

/* the page: the whole screen when it changes, then what changed: the strings, wheel and crank band while
 * anything there moves, the keys when the key changes, the gauges, header and footer when their text does */
static void zfd_draw(void)
{
    zs_t z;
    const zf_knob_t *kn = zf_knobs();
    uint32_t i, notes = fm1_in.notes, head, foot, gauge = 2166136261u, moving = 0;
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
    z.tab = zfu.page;
    z.hl = ZF_PAGE_HL[zfu.page];
    z.octave = (int8_t)(zfd.octave - ZF_OCT0);
    z.tuning = zf_tunings[zfd.tuning].name;
    z.pressure = zfd.par[ZP_PRESSURE];
    z.chien_t = zfd.par[ZP_CHIEN];
    z.right = 0;
    z.g_hot = (int8_t)(zfu.t_hot && fm1_ms - zfu.t_hot < 1500u ? zfu.hot : -1);
    for (i = 0; i < 4; i++) {                               /* the gauges */
        uint32_t p = kn[i].p;
        z.g_name[i] = kn[i].name;
        z.g_val[i][0] = 0;
        z.g_fill[i] = 0;
        if (p == ZK_TUNING) {
            zf_cat(z.g_val[i], zf_tunings[zfd.tuning].name);
            z.g_fill[i] = (uint8_t)(zf_ntunings > 1 ? zfd.tuning * 255u / (uint32_t)(zf_ntunings - 1) : 255u);
        } else if (p == ZK_SPACE) {
            zf_cat(z.g_val[i], ZF_SPACE[zf_space()]);
            z.g_fill[i] = (uint8_t)(zf_space() * 85u);
        } else if (p < ZP_N) {
            char *e = zf_dec(z.g_val[i], p == ZP_DTIME ? zfd.par[p] : zfd.par[p] / 10, 0);
            if (p == ZP_DTIME)
                zf_cat(e, " MS");
            z.g_fill[i] = (uint8_t)(zfd.par[p] * 255u / ZP[p].max);
        }
        if (z.g_name[i])
            gauge = zf_hash(z.g_name[i], zf_hash(z.g_val[i], gauge)) ^ z.g_fill[i];
    }
    gauge ^= (uint32_t)(z.g_hot + 2) * 0x9E3779B9u;

    head = zf_hash(z.tuning, 2166136261u) ^ (uint32_t)(z.octave + 8) * 0x9E3779B9u ^ (uint32_t)z.tab << 24;
    foot = (uint32_t)z.pressure << 16 ^ z.chien_t;
    if (!zfu.drawn || z.tab != zfu.z.tab) {
        zs_full(&z);
        zfu.drawn = 1;
    } else {
        if (head != zfu.head)
            zs_draw(&z, 0, 0, 240, ZS_TOP);
        if (gauge != zfu.gauge)
            zs_draw(&z, 0, ZS_TOP, 240, ZS_GAUGE_Y1 - ZS_TOP);
        if (foot != zfu.foot)
            zs_draw(&z, 0, ZS_FOOT, 240, 240 - ZS_FOOT);
        if (z.key != zfu.z.key)
            zs_draw(&z, ZS_NUT - 4, ZS_GAUGE_Y1, ZS_KB_X1 - ZS_NUT + 8, ZS_KB_Y0 - 4 - ZS_GAUGE_Y1);
        if (moving || z.angle != zfu.z.angle || z.chien != zfu.z.chien || z.tangent != zfu.z.tangent || z.on != zfu.z.on ||
            zfu.z.amp[0] | zfu.z.amp[2])                    /* (once more as they come to rest) */
            zs_draw(&z, 0, ZS_BAND_Y, 240, ZS_BAND_H);
    }
    zfu.z = z;
    zfu.head = head;
    zfu.foot = foot;
    zfu.gauge = gauge;
}

/* the main loop, in place of ui_input / ui_leds / ui_draw while the engine plays */
static void zfd_ui(void)
{
    uint32_t role, btn = fm1_in.buttons, press = btn & ~zfu.btn_prev, release = zfu.btn_prev & ~btn;
    uint32_t dn = 1u << panel.btn[B_OCTDN], up = 1u << panel.btn[B_OCTUP], home = 1u << panel.btn[B_HOME];
    uint32_t fx = 1u << panel.btn[B_FX];
    const zf_knob_t *kn = zf_knobs();
    zfu.btn_prev = btn;
    for (role = 0; role < NE; role++) {
        int32_t d = panel_enc(role), v;
        uint32_t p;
        if (!d || role == EN_PRESET)                        /* (PRESETS: the crank; its steps dropped) */
            continue;
        if (role == EN_SELECT)
            p = ZP_PRESSURE;
        else if (role == EN_ALGO)
            p = ZP_CHIEN;
        else {
            uint32_t slot = role - EN_K1;
            p = kn[slot].p;
            zfu.hot = (int8_t)slot;
            zfu.t_hot = fm1_ms | 1u;
        }
        if (p == ZK_TUNING) {
            v = (int32_t)zfd.tuning + (d > 0 ? 1 : -1);
            if (v >= 0 && v < zf_ntunings)
                zfd.tuning = (uint8_t)v;
        } else if (p == ZK_SPACE) {
            v = (int32_t)zf_space() + (d > 0 ? 1 : -1);
            if (v >= 0 && v < 4)
                zfd.par[ZP_RSIZE] = ZF_SPACE_ROOM[v];
        } else if (p < ZP_N) {
            v = (int32_t)zfd.par[p] + d * (int32_t)(ZP[p].max / 50u);
            zfd.par[p] = (uint16_t)(v < 0 ? 0 : v > (int32_t)ZP[p].max ? ZP[p].max : v);
        }
    }
    if ((press & dn) && !(btn & up) && zfd.octave > ZF_OCT0 - 1)  /* the melody's open note down to G3 */
        zfd.octave--;
    if ((press & up) && !(btn & dn) && zfd.octave < 1)
        zfd.octave++;
    if (press & home)
        zfu.t_home = fm1_ms | 1u;
    if ((release & home) && zfu.t_home && fm1_ms - zfu.t_home < 600u) {   /* a press: the next page (a hold: MENU, later) */
        zfu.page = (uint8_t)((zfu.page + 1u) % PG_N);
        zfu.hot = -1;
    }
    if (release & home)
        zfu.t_home = 0;
    if (press & fx) {
        zfu.page = PG_FX;
        zfu.hot = -1;
    }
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
            con_puts("names: PRESSURE CHIEN BRIGHT DRONES TROMPETTE BUZZ MELODY REVERB ROOM BODY DELAY DTIME DFEEDBACK WHEEL STROKE DETUNE VOLUME WEIGHT ROSIN ROUGH COUPLE RATTLE ATTACK SOFT COTTON BOURDON MOUCHE SYMPATHETIC SIZE WOOD\r\n");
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

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña on the FM-1, the main-loop side (the audio side: zanfona_dev.c): the knobs, the buttons,
 * a text screen and the `zf` console command. Integers only: no float in the main loop.
 *
 *   SELECT     pressure (the strings on the wheel)      K1  brightness
 *   ALGORITHM  chien threshold                          K2  drones level
 *   PRESETS    the crank                                K3  buzz (chien) level
 *   MASTER     volume                                   K4  reverb
 *   OCT- OCT+  the melody down / up an octave (the drones stay; it starts with its open note G3)   HOME  next tuning
 * (Phase 3: a minimal page. The drawing of the instrument comes in Phase 4.) */
#if ZANFONA

static struct {
    uint8_t drawn, shown;              /* the page is up; the setting last turned (ZP_*) */
    uint32_t btn_prev, t_draw, t_shown;
    int32_t sig[6];                    /* what each line showed */
} zfu;

static const uint8_t ZF_KNOB[NE] = {ZP_PRESSURE, ZP_CHIEN, 0xFFu, ZP_BRIGHT, ZP_DRONE, ZP_BUZZ, ZP_REVERB};
static const char *const ZF_NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static char *zf_dec(char *d, int32_t v, uint32_t frac)   /* v / 10^frac as text, d's end returned */
{
    char t[12];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0)
        *d++ = '-';
    do {
        t[n++] = (char)('0' + u % 10u);
        u /= 10u;
        if (n == frac)
            t[n++] = '.';
    } while (u || n <= frac + (frac ? 1u : 0u));    /* "0.05": the leading zero too */
    while (n)
        *d++ = t[--n];
    *d = 0;
    return d;
}

static char *zf_cat(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}

static void zf_line(uint32_t i, uint32_t y, const aafont_t *f, const char *s, uint16_t c, int32_t sig)
{
    if (zfu.drawn && zfu.sig[i] == sig)
        return;
    zfu.sig[i] = sig;
    draw_text_line(0, y, 240, f, s, c, T_BG, 1);
}

static int32_t zf_hash(const char *s)
{
    uint32_t h = 2166136261u;
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return (int32_t)h;
}

static void zfd_draw(void)
{
    char s[40], *e;
    if (!zfu.drawn) {
        lcd_fill(0, 0, 240, 240, T_BG);
        zfu.sig[0] = zfu.sig[1] = zfu.sig[2] = zfu.sig[3] = zfu.sig[4] = zfu.sig[5] = 0x7FFFFFFF;
    }
    zf_line(0, 14, &AF_L, "ZANFONA", T_THEME, 1);

    e = zf_cat(s, zf_tunings[zfd.tuning].name);
    e = zf_cat(e, "   OCT ");
    if (zfd.octave >= ZF_OCT0)
        e = zf_cat(e, "+");
    zf_dec(e, zfd.octave - ZF_OCT0, 0);
    zf_line(1, 62, &AF_M, s, T_TEXT, zf_hash(s));

    e = zf_dec(s, zfd.speed_m / 10, 2);                     /* turns per second, 2 decimals */
    zf_cat(e, " TURNS/S");
    zf_line(2, 96, &AF_M, s, T_TEXT, zf_hash(s));

    if (zfd.note < 0) {
        int open = zf_tunings[zfd.tuning].midi[ZF_CHANT1] + 12 * zfd.octave;   /* (the octave moves it) */
        e = zf_cat(s, "OPEN ");
        e = zf_cat(e, ZF_NOTE[open % 12]);
        zf_dec(e, open / 12 - 1, 0);
    } else {
        e = zf_cat(s, ZF_NOTE[zfd.note % 12]);
        zf_dec(e, zfd.note / 12 - 1, 0);
    }
    zf_line(3, 130, &AF_L, s, T_THEME, zf_hash(s));

    e = zf_cat(s, ZP[zfu.shown].name);
    e = zf_cat(e, " ");
    zf_dec(e, zfd.par[zfu.shown] / 10, 0);
    zf_line(4, 176, &AF_M, s, T_TEXT, zf_hash(s));

    e = zf_cat(s, "CPU ");
    e = zf_dec(e, (int32_t)(song.cpu_q8 * 100u / 256u), 0);
    e = zf_cat(e, "%   LEVEL ");
    zf_dec(e, zfd.meter / 10, 0);
    zf_line(5, 210, &AF_S, s, T_DIM, zf_hash(s));
    zfu.drawn = 1;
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
    }
    if ((press & dn) && !(btn & up) && zfd.octave > ZF_OCT0 - 1)  /* the melody's open note down to G2 */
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

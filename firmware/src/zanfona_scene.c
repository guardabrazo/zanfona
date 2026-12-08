/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña's Play page: a top-down line drawing of the hurdy-gurdy, driven by the engine (ZANFONA_PROMPT
 * section 5). Thin anti-aliased strokes on black; parchment lines, red for what is active now.
 *
 *   head and pegbox on the left, the keybox with its keys along its top edge, the body, the wheel seen on
 *   edge under the strings (it turns across them: its marks sweep up and down with the crank angle), the
 *   tailpiece and the crank at the tail (its handle swings with the angle). A pressed key and its tangent
 *   are red; the strings shake with their amplitude in the model; the chien jumps when it buzzes; strings
 *   that are off are dim.
 *
 * Drawn on gfx.c's canvas, no framebuffer: zs_draw(x, y, w, h) draws the whole scene clipped to that box
 * and sends it, so a part of the screen is redrawn by drawing everything over it (a few hundred strokes).
 * zs_frame redraws what changed: the strings, wheel and crank every frame, the keys, the header and the
 * footer when they change. Integers only (main loop). The host preview: tools/zf_screen.c. */

#define ZS_BG RGB(11, 11, 11)
#define ZS_INK RGB(232, 224, 204)       /* parchment */
#define ZS_RED RGB(200, 69, 47)
#define ZS_DIM RGB(138, 133, 122)
#define ZS_FAINT RGB(66, 63, 57)        /* the parts another page is not about */

typedef struct {
    uint16_t angle;          /* the wheel (and crank), 65536 a turn */
    int8_t key;              /* the key held (0..26, the highest), -1 none */
    int8_t tangent;          /* the semitone the tangent stops (1..24), 0 the open string */
    uint8_t amp[6];          /* each string's motion, 0..255 */
    uint8_t on;              /* the strings engaged (bit per string, zanfona.h order) */
    uint8_t chien;           /* the chien's lift, 0..255 */
    uint8_t phase;           /* the strings' shimmer (a frame counter) */
    uint8_t tab;             /* the page */
    int8_t octave;
    const char *tuning;
    const char *right;       /* the header's right side (a knob just turned), 0: the octave */
    uint8_t hl;              /* the parts drawn bright (ZS_P_*), the rest faint */
    /* the page's four knobs (K1..K4): name, value, how full (0..255), the one turned last red (-1 none) */
    const char *g_name[4];
    char g_val[4][12];
    uint8_t g_fill[4];
    int8_t g_hot;
    uint16_t pressure, chien_t;   /* the two fixed knobs, 0..1000 */
} zs_t;

static const int16_t ZS_SIN[256] = {
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767, 32757, 32728, 32678, 32609, 32521, 32412, 32285, 32137, 31971, 31785, 31580, 31356, 31113, 30852, 30571,
    30273, 29956, 29621, 29268, 28898, 28510, 28105, 27683, 27245, 26790, 26319, 25832, 25329, 24811, 24279, 23731,
    23170, 22594, 22005, 21403, 20787, 20159, 19519, 18868, 18204, 17530, 16846, 16151, 15446, 14732, 14010, 13279,
    12539, 11793, 11039, 10278, 9512, 8739, 7962, 7179, 6393, 5602, 4808, 4011, 3212, 2410, 1608, 804,
    0, -804, -1608, -2410, -3212, -4011, -4808, -5602, -6393, -7179, -7962, -8739, -9512, -10278, -11039, -11793,
    -12539, -13279, -14010, -14732, -15446, -16151, -16846, -17530, -18204, -18868, -19519, -20159, -20787, -21403, -22005, -22594,
    -23170, -23731, -24279, -24811, -25329, -25832, -26319, -26790, -27245, -27683, -28105, -28510, -28898, -29268, -29621, -29956,
    -30273, -30571, -30852, -31113, -31356, -31580, -31785, -31971, -32137, -32285, -32412, -32521, -32609, -32678, -32728, -32757,
    -32767, -32757, -32728, -32678, -32609, -32521, -32412, -32285, -32137, -31971, -31785, -31580, -31356, -31113, -30852, -30571,
    -30273, -29956, -29621, -29268, -28898, -28510, -28105, -27683, -27245, -26790, -26319, -25832, -25329, -24811, -24279, -23731,
    -23170, -22594, -22005, -21403, -20787, -20159, -19519, -18868, -18204, -17530, -16846, -16151, -15446, -14732, -14010, -13279,
    -12539, -11793, -11039, -10278, -9512, -8739, -7962, -7179, -6393, -5602, -4808, -4011, -3212, -2410, -1608, -804,
};
static int32_t zs_sin(uint32_t a) { return ZS_SIN[(a >> 8) & 255u]; }          /* a: 65536 a turn; Q15 */
static int32_t zs_cos(uint32_t a) { return ZS_SIN[((a >> 8) + 64u) & 255u]; }

/* the geometry, px (the canvas: 240 x 240) */
enum {
    ZS_CY = 130,                       /* the keybox's centre line */
    ZS_NUT = 46, ZS_BRIDGE = 196, ZS_TAIL = 204,
    ZS_KB_X1 = 162, ZS_KB_Y0 = 116, ZS_KB_Y1 = 144,   /* the keybox */
    ZS_WX = 176, ZS_WY = 145, ZS_WR = 30, ZS_WT = 4,   /* the wheel: centre, radius, half thickness */
    ZS_CRX = 224, ZS_CRR = 24,         /* the crank's arm: where, how long */
    ZS_TOP = 44, ZS_FOOT = 216,        /* the drawing between the header and the footer */
    ZS_GAUGE_Y1 = 88,                  /* the knobs' gauges above the instrument (ZS_TOP..) */
    ZS_BAND_Y = 108, ZS_BAND_H = 74,   /* what moves: the strings, the wheel, the chien, the crank */
};
static const uint8_t ZS_STR_Y[6] = {126, 134, 151, 158, 165, 172};   /* chanterelles (in the keybox); trompette, mouche, bourdons */
static const uint8_t ZS_PEG_X[6] = {24, 32, 38, 30, 22, 14};         /* each string's peg along the pegbox */

enum { ZS_P_HEAD = 1, ZS_P_KEYS = 2, ZS_P_BODY = 4, ZS_P_WHEEL = 8, ZS_P_MELODY = 16, ZS_P_DRONES = 32, ZS_P_CRANK = 64, ZS_P_ALL = 127 };
#define ZS_C(part, c) (z->hl & (part) ? (c) : ZS_FAINT)

/* the tangent's place for a semitone (1..24): the vibrating length from the bridge halves an octave up */
static int32_t zs_tangent_x16(int32_t s)
{
    static const uint16_t P[13] = {65535, 61857, 58385, 55108, 52015, 49096, 46340, 43739, 41284, 38967, 36780, 34716, 32768};
    int32_t l = (ZS_BRIDGE - ZS_NUT) * 16, oct = s / 12;
    l = (int32_t)(((uint32_t)l * P[s % 12]) >> 16) >> oct;
    return ZS_BRIDGE * 16 - l;
}

/* ---- text helpers (zanfona_ui.c too) ---- */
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

/* ---- strokes on the canvas, clipped to the box drawn (zs_ox, zs_oy, cv_w x cv_h) ---- */
static int32_t zs_ox, zs_oy;

static void zs_plot(int32_t x, int32_t y, uint16_t c, uint32_t cov)   /* cov 0..256: the ink's share; brighter wins */
{
    uint16_t *p, d;
    uint32_t r, g, b, dr, dg, db;
    x -= zs_ox;
    y -= zs_oy;
    if ((uint32_t)x >= cv_w || (uint32_t)y >= cv_h)
        return;
    p = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    d = swap16(*p);
    r = ((uint32_t)(c >> 11) * cov) >> 8;
    g = ((uint32_t)((c >> 5) & 63u) * cov) >> 8;
    b = ((uint32_t)(c & 31u) * cov) >> 8;
    dr = d >> 11;
    dg = (d >> 5) & 63u;
    db = d & 31u;
    *p = swap16((uint16_t)(((r > dr ? r : dr) << 11) | ((g > dg ? g : dg) << 5) | (b > db ? b : db)));
}

/* an anti-aliased line (Wu), ends in 1/16 px */
static void zs_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 - x0, dy = y1 - y0, steep = (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx), t;
    int32_t bx0 = (x0 < x1 ? x0 : x1) >> 4, bx1 = (x0 > x1 ? x0 : x1) >> 4;
    int32_t by0 = (y0 < y1 ? y0 : y1) >> 4, by1 = (y0 > y1 ? y0 : y1) >> 4;
    int32_t i, a, b, grad, pos;
    if (bx1 + 1 < zs_ox || bx0 - 1 >= zs_ox + (int32_t)cv_w || by1 + 1 < zs_oy || by0 - 1 >= zs_oy + (int32_t)cv_h)
        return;                                         /* outside the box: nothing to draw */
    if (steep) {
        t = x0; x0 = y0; y0 = t;
        t = x1; x1 = y1; y1 = t;
    }
    if (x0 > x1) {
        t = x0; x0 = x1; x1 = t;
        t = y0; y0 = y1; y1 = t;
    }
    dx = x1 - x0;
    dy = y1 - y0;
    grad = dx ? (dy << 16) / dx : 0;                    /* 1/65536 px per px */
    a = (x0 + 8) >> 4;
    b = (x1 + 8) >> 4;
    pos = (y0 << 12) + (int32_t)(((int64_t)grad * ((a << 4) - x0)) >> 4);   /* y at x = a, 1/65536 px */
    for (i = a; i <= b; i++) {
        int32_t yi = pos >> 16;
        uint32_t f = ((uint32_t)pos >> 8) & 255u;
        if (steep) {
            zs_plot(yi, i, c, 256u - f);
            zs_plot(yi + 1, i, c, f);
        } else {
            zs_plot(i, yi, c, 256u - f);
            zs_plot(i, yi + 1, c, f);
        }
        pos += grad;
    }
}
#define ZS_L(x0, y0, x1, y1, c) zs_line((x0) * 16, (y0) * 16, (x1) * 16, (y1) * 16, (c))

static void zs_ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)   /* px */
{
    uint32_t a;
    int32_t px = cx * 16 + rx * 16, py = cy * 16;
    for (a = 2048u; a <= 65536u; a += 2048u) {
        int32_t x = cx * 16 + ((rx * 16 * zs_cos(a)) >> 15), y = cy * 16 + ((ry * 16 * zs_sin(a)) >> 15);
        zs_line(px, py, x, y, c);
        px = x;
        py = y;
    }
}

static void zs_box(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)       /* an outline, px */
{
    ZS_L(x0, y0, x1, y0, c);
    ZS_L(x1, y0, x1, y1, c);
    ZS_L(x1, y1, x0, y1, c);
    ZS_L(x0, y1, x0, y0, c);
}

static void zs_clear(int32_t x0, int32_t y0, int32_t x1, int32_t y1)                 /* the background, px */
{
    int32_t x, y;
    uint16_t s = swap16(ZS_BG);
    for (y = y0 - zs_oy; y < y1 - zs_oy; y++)
        for (x = x0 - zs_ox; x < x1 - zs_ox; x++)
            if ((uint32_t)x < cv_w && (uint32_t)y < cv_h)
                cv_px[(uint32_t)y * cv_w + (uint32_t)x] = s;
}

/* ---- the instrument ---- */
static const int16_t ZS_BODY[][2] = {   /* the body's outline, 1/16 px: upper bout, waist, lower bout (a Catmull-Rom curve) */
    {1536, 2112},
    {1562, 2074},
    {1587, 2035},
    {1612, 1996},
    {1638, 1958},
    {1666, 1922},
    {1696, 1888},
    {1729, 1855},
    {1764, 1822},
    {1800, 1790},
    {1838, 1762},
    {1878, 1741},
    {1920, 1728},
    {1964, 1728},
    {2010, 1740},
    {2058, 1758},
    {2107, 1777},
    {2157, 1790},
    {2208, 1792},
    {2259, 1782},
    {2311, 1764},
    {2364, 1741},
    {2418, 1715},
    {2472, 1688},
    {2528, 1664},
    {2586, 1639},
    {2645, 1611},
    {2706, 1582},
    {2766, 1556},
    {2825, 1534},
    {2880, 1520},
    {2933, 1513},
    {2985, 1511},
    {3035, 1514},
    {3083, 1522},
    {3127, 1534},
    {3168, 1552},
    {3205, 1576},
    {3239, 1605},
    {3269, 1640},
    {3297, 1678},
    {3322, 1719},
    {3344, 1760},
    {3364, 1803},
    {3380, 1848},
    {3394, 1895},
    {3405, 1944},
    {3415, 1995},
    {3424, 2048},
    {3431, 2103},
    {3436, 2161},
    {3440, 2220},
    {3442, 2280},
    {3445, 2341},
    {3448, 2400},
    {3445, 2459},
    {3442, 2520},
    {3440, 2580},
    {3436, 2639},
    {3431, 2697},
    {3424, 2752},
    {3415, 2805},
    {3405, 2856},
    {3394, 2905},
    {3380, 2952},
    {3364, 2997},
    {3344, 3040},
    {3322, 3081},
    {3297, 3122},
    {3269, 3160},
    {3239, 3195},
    {3205, 3224},
    {3168, 3248},
    {3127, 3266},
    {3083, 3278},
    {3035, 3286},
    {2985, 3289},
    {2933, 3287},
    {2880, 3280},
    {2825, 3266},
    {2766, 3244},
    {2706, 3218},
    {2645, 3189},
    {2586, 3161},
    {2528, 3136},
    {2472, 3112},
    {2418, 3085},
    {2364, 3059},
    {2311, 3036},
    {2259, 3018},
    {2208, 3008},
    {2157, 3010},
    {2107, 3023},
    {2058, 3042},
    {2010, 3060},
    {1964, 3072},
    {1920, 3072},
    {1878, 3059},
    {1838, 3038},
    {1800, 3010},
    {1764, 2978},
    {1729, 2945},
    {1696, 2912},
    {1666, 2878},
    {1638, 2842},
    {1612, 2804},
    {1587, 2765},
    {1562, 2726},
    {1536, 2688}
};

static int zs_is_sharp(int32_t k) { int32_t n = (65 + k) % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

static void zs_scene(const zs_t *z)
{
    uint32_t i;
    int32_t k;

    /* the body, then the keybox laid over it (the soundboard does not show through) */
    for (i = 1; i < sizeof ZS_BODY / sizeof ZS_BODY[0]; i++)
        zs_line(ZS_BODY[i - 1][0], ZS_BODY[i - 1][1], ZS_BODY[i][0], ZS_BODY[i][1], ZS_C(ZS_P_BODY, ZS_INK));
    zs_clear(ZS_NUT, ZS_KB_Y0, ZS_KB_X1 + 1, ZS_KB_Y1 + 1);
    zs_box(ZS_NUT, ZS_KB_Y0, ZS_KB_X1, ZS_KB_Y1, ZS_C(ZS_P_KEYS, ZS_INK));

    /* the head: a carved knob and the pegbox */
    zs_ellipse(7, ZS_CY, 5, 5, ZS_C(ZS_P_HEAD, ZS_INK));
    zs_box(12, ZS_CY - 8, ZS_NUT, ZS_CY + 8, ZS_C(ZS_P_HEAD, ZS_INK));

    /* the wheel's cover (dim) and the wheel on edge under the strings: its rim marks sweep across as it turns */
    zs_box(ZS_WX - 10, ZS_WY - ZS_WR - 4, ZS_WX + 10, ZS_WY + ZS_WR + 4, ZS_C(ZS_P_WHEEL, ZS_DIM));
    zs_clear(ZS_WX - ZS_WT, ZS_WY - ZS_WR, ZS_WX + ZS_WT + 1, ZS_WY + ZS_WR + 1);
    zs_box(ZS_WX - ZS_WT, ZS_WY - ZS_WR, ZS_WX + ZS_WT, ZS_WY + ZS_WR, ZS_C(ZS_P_WHEEL, ZS_INK));
    for (k = 0; k < 6; k++) {
        uint32_t a = (uint32_t)z->angle + (uint32_t)k * 10923u;
        if (zs_cos(a) > 0) {                            /* the half facing up */
            int32_t y = ZS_WY * 16 + ((ZS_WR * 16 * zs_sin(a)) >> 15);
            zs_line((ZS_WX - ZS_WT + 1) * 16, y, (ZS_WX + ZS_WT - 1) * 16, y, ZS_C(ZS_P_WHEEL, k ? ZS_DIM : ZS_RED));
        }
    }

    /* the strings: from their pegs to the tailpiece, each shaking with its amplitude */
    for (i = 0; i < 6; i++) {
        int32_t y = ZS_STR_Y[i] * 16, x0 = (i < 2 ? ZS_NUT : ZS_NUT + 10) * 16, xs, n, px, py;
        int32_t peg = ZS_PEG_X[i], shake;
        uint16_t c = ZS_C(i < 2 ? ZS_P_MELODY : ZS_P_DRONES, z->on & (1u << i) ? ZS_INK : ZS_DIM);
        shake = z->on & (1u << i) ? ((int32_t)z->amp[i] * 48 / 255) * zs_sin((uint32_t)(z->phase + i * 37u) * 9000u) >> 15 : 0;
        /* the peg: a short stub out of the pegbox (chanterelles up, drones down), the string off it */
        ZS_L(peg, i < 2 ? ZS_CY - 8 : ZS_CY + 8, peg, i < 2 ? ZS_CY - 13 : ZS_CY + 13, ZS_C(ZS_P_HEAD, ZS_INK));
        zs_line(peg * 16, (ZS_CY + (i < 2 ? -3 : 3)) * 16, x0, y, c);
        /* the stopped part (melody: nut..tangent) is still; the rest vibrates up to the bridge */
        xs = i < 2 && z->tangent > 0 ? zs_tangent_x16(z->tangent) : x0;
        if (xs > x0)
            zs_line(x0, y, xs, y, c);
        px = xs;
        py = y;
        for (n = 1; n <= 16; n++) {
            int32_t x = xs + (ZS_BRIDGE * 16 - xs) * n / 16;
            int32_t yy = y + ((shake * zs_sin((uint32_t)n * 2048u)) >> 15);   /* the fundamental's shape */
            zs_line(px, py, x, yy, c);
            px = x;
            py = yy;
        }
        zs_line(ZS_BRIDGE * 16, y, ZS_TAIL * 16, y, c);
    }

    /* the bridges (melody, drones) and the tailpiece */
    ZS_L(ZS_BRIDGE, ZS_STR_Y[0] - 4, ZS_BRIDGE, ZS_STR_Y[1] + 4, ZS_C(ZS_P_MELODY, ZS_INK));
    ZS_L(ZS_BRIDGE, ZS_STR_Y[2] - 4, ZS_BRIDGE, ZS_STR_Y[5] + 4, ZS_C(ZS_P_DRONES, ZS_INK));
    ZS_L(ZS_TAIL, ZS_STR_Y[0] - 6, ZS_TAIL, ZS_STR_Y[5] + 6, ZS_C(ZS_P_BODY, ZS_INK));

    /* the chien: a small block on the trompette by its bridge, red while it plays; it jumps when it buzzes */
    {
        int32_t lift = (int32_t)z->chien * 3 / 255, y = ZS_STR_Y[2] - 1 - lift;
        uint16_t c = ZS_C(ZS_P_DRONES, z->on & 4u ? ZS_RED : ZS_DIM);
        zs_clear(ZS_BRIDGE - 8, y, ZS_BRIDGE - 1, y + 4);
        zs_box(ZS_BRIDGE - 8, y, ZS_BRIDGE - 2, y + 3, c);
    }

    /* the keys, out of the keybox's top edge: naturals long, sharps short; the one held and its tangent red */
    for (k = 3; k < 27; k++) {
        int32_t x = (zs_tangent_x16(k - 2) + 8) >> 4, top = zs_is_sharp(k) ? ZS_KB_Y0 - 14 : ZS_KB_Y0 - 24;
        uint16_t c = ZS_C(ZS_P_KEYS, k == z->key ? ZS_RED : ZS_INK);
        ZS_L(x, ZS_KB_Y0, x, top, c);
        ZS_L(x - 1, top, x + 1, top, c);
    }
    if (z->tangent > 0) {
        int32_t x = zs_tangent_x16(z->tangent);
        zs_line(x, (ZS_STR_Y[0] - 4) * 16, x, (ZS_STR_Y[1] + 4) * 16, ZS_C(ZS_P_KEYS, ZS_RED));
    }

    /* the crank: its axle out of the tail, the arm turning about it (from above: the handle swings across) */
    {
        int32_t hy = ZS_WY * 16 + ((ZS_CRR * 16 * zs_sin(z->angle)) >> 15);
        uint16_t c = ZS_C(ZS_P_CRANK, zs_cos(z->angle) > 0 ? ZS_RED : ZS_DIM);   /* the handle on top: red */
        ZS_L(ZS_TAIL, ZS_WY, ZS_CRX, ZS_WY, ZS_C(ZS_P_CRANK, ZS_INK));
        zs_line(ZS_CRX * 16, ZS_WY * 16, ZS_CRX * 16, hy, ZS_C(ZS_P_CRANK, ZS_INK));
        zs_line(ZS_CRX * 16, hy, (ZS_CRX + 10) * 16, hy, c);
        zs_ellipse(ZS_CRX + 12, (hy + 8) >> 4, 2, 2, c);
    }
}

/* the page's four knobs, K1..K4 left to right, top to bottom: name and value over a line gauge */
static void zs_gauges(const zs_t *z)
{
    int32_t i;
    for (i = 0; i < 4; i++) {
        int32_t x = 6 + (i & 1) * 118, y = 48 + (i >> 1) * 21, w = 110, f;
        uint16_t c = i == z->g_hot ? ZS_RED : ZS_INK;
        if (!z->g_name[i])
            continue;
        cv_text(x - zs_ox, y - zs_oy, &AF_S, z->g_name[i], i == z->g_hot ? ZS_RED : ZS_DIM);
        cv_text_r(x + w - zs_ox, y - zs_oy, &AF_S, z->g_val[i], c, ZS_BG);
        f = (w * z->g_fill[i] + 127) / 255;
        ZS_L(x, y + 16, x + w, y + 16, ZS_FAINT);
        if (f > 0)
            ZS_L(x, y + 16, x + f, y + 16, c);
        ZS_L(x + f, y + 14, x + f, y + 18, c);          /* the pointer */
    }
}

/* the header: the pages, the active one red and underlined; the instrument's name and tuning */
static const char *const ZS_TABS[5] = {"PLAY", "WHEEL", "DRONES", "BODY", "FX"};
static void zs_header(const zs_t *z)
{
    int32_t x = 6, i;
    char s[48], *e;
    for (i = 0; i < 5; i++) {
        uint16_t c = i == z->tab ? ZS_RED : ZS_DIM;
        int32_t w = text_w(&AF_S, ZS_TABS[i]);
        cv_text(x - zs_ox, 3 - zs_oy, &AF_S, ZS_TABS[i], c);
        if (i == z->tab)
            ZS_L(x, 18, x + w, 18, ZS_RED);
        x += w + 12;
    }
    e = zf_cat(s, "Zanfo\xf1" "a \xb7 ");
    e = zf_cat(e, z->tuning);
    cv_text(6 - zs_ox, 24 - zs_oy, &AF_M, s, ZS_INK);
    if (z->right) {
        cv_text_r(234 - zs_ox, 26 - zs_oy, &AF_S, z->right, ZS_RED, ZS_BG);
        return;
    }
    e = zf_cat(s, "OCT ");
    if (z->octave >= 0)
        e = zf_cat(e, "+");
    zf_dec(e, z->octave, 0);
    cv_text_r(234 - zs_ox, 26 - zs_oy, &AF_S, s, ZS_DIM, ZS_BG);
}

/* the footer: the two fixed knobs, readable from every page */
static void zs_footer(const zs_t *z)
{
    char s[24], *e;
    ZS_L(6, 220, 234, 220, ZS_DIM);
    e = zf_cat(s, "PRESSURE ");
    zf_dec(e, z->pressure / 10, 0);
    cv_text(6 - zs_ox, 224 - zs_oy, &AF_S, s, ZS_INK);
    e = zf_cat(s, "CHIEN ");
    zf_dec(e, z->chien_t / 10, 0);
    cv_text_r(234 - zs_ox, 224 - zs_oy, &AF_S, s, ZS_INK, ZS_BG);
}

/* draw everything that falls in the box (x, y, w x h) and send it to the screen */
static void zs_draw(const zs_t *z, int32_t x, int32_t y, int32_t w, int32_t h)
{
    cv_begin((uint32_t)w, (uint32_t)h, ZS_BG);
    zs_ox = x;
    zs_oy = y;
    if (y < ZS_TOP)
        zs_header(z);
    if (y + h > ZS_TOP && y < ZS_GAUGE_Y1)
        zs_gauges(z);
    if (y + h > ZS_GAUGE_Y1 && y < ZS_FOOT)
        zs_scene(z);
    if (y + h > ZS_FOOT)
        zs_footer(z);
    cv_blit((uint32_t)x, (uint32_t)y);
}

/* the whole screen, in strips the canvas holds */
static void zs_full(const zs_t *z)
{
    int32_t y;
    for (y = 0; y < 240; y += 120)
        zs_draw(z, 0, y, 240, 120);
}

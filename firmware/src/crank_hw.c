/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña crank sampler: the PRESETS encoder (matrix encoder 6, row PB7) as the
 * hurdy-gurdy crank. Included before fm1_input.h: it defines the scan's crank hooks.
 *
 * The encoder's A contact is read on column 0 and B on column 1, row PB7 (bit 5 of
 * the packed rows). The 595 word of column 0 also pulls output 11 low, and column 1
 * also pulls output 12 (Felucca and M-VAVE's scan both do; why is not documented).
 *
 * Modes (console `crank scan|test|fast`):
 *   scan  A and B from the normal scan: each pin read once per 11-tick frame (~1.1 ms).
 *   test  scan's edges, plus output 11 (A) or 12 (B) pulled low on every other column's
 *         tick. Those extra readings feed only counters: `agree` / `disagree` compare each
 *         scan reading of a pin with its latest extra reading. Everything agreeing while
 *         cranking means A/B sit on outputs 11/12 alone.
 *   fast  the extra readings feed the edges too: each pin read every ~0.2 ms.
 * `stray` counts PB7 closed on a column >= 2 tick with no extra output (expected 0).
 *
 * Each change of the (A, B) state goes into a ring with its TIMER4 tick (24 MHz) at the
 * read; the main loop streams it over the USB serial console (crank_con.c). */
#define CRANK_RING 1024u               /* a power of two */
#define CRANK_ROWBIT 5u                /* PB7 in fm1__rows() */
#define FM1_NCOL_CRANK 11u             /* = FM1_NCOL (fm1_input.h comes after this file) */
#define CRANK_PUBLISH() __asm__ volatile("" ::: "memory")   /* slot store before the index update */

enum { CRANK_SCAN = 0, CRANK_TEST = 1, CRANK_FAST = 2 };

static struct {
    uint32_t t[CRANK_RING];
    uint8_t s[CRANK_RING];
    volatile uint32_t w;               /* the ISR always writes; each reader keeps its own index */
    uint32_t r;                        /* the console stream's reader (main loop) */
    volatile uint32_t overflow;        /* edges the stream missed (it fell more than a ring behind) */
    volatile uint8_t mode;
    uint8_t a, b, state, started;
    uint8_t flip;
    uint8_t sel[FM1_NCOL_CRANK];       /* the extra pin column n's word pulled: 0 none, 1 A, 2 B */
    uint8_t xa, xb, xa_ok, xb_ok;      /* the latest extra readings of A and B */
    volatile uint32_t edges, agree, disagree, stray, extra_n;
} crank;

/* held: a key on column 0 or 1 is down. Pulling output 11/12 then could make it read on column n
 * too (a ghost note), so the extra read is skipped while it is held */
static uint32_t crank_extra(uint32_t n, uint32_t held)
{
    if (crank.mode == CRANK_SCAN || held) {
        crank.sel[n] = 0;
        return 0;
    }
    crank.flip ^= 1u;
    crank.sel[n] = crank.flip ? 1u : 2u;
    return crank.flip ? 1u << 11 : 1u << 12;
}

static void crank_push(uint32_t t)
{
    uint32_t s = (uint32_t)crank.a << 1 | crank.b;
    if (crank.started && s == crank.state)
        return;
    crank.state = (uint8_t)s;
    if (!crank.started) {              /* the first reading: a state, not an edge */
        crank.started = 1;
        return;
    }
    crank.edges++;
    crank.t[crank.w & (CRANK_RING - 1u)] = t;
    crank.s[crank.w & (CRANK_RING - 1u)] = (uint8_t)s;
    CRANK_PUBLISH();
    crank.w++;
}

static void crank_sample(uint32_t p, uint32_t rows, uint32_t t)
{
    uint32_t v = (rows >> CRANK_ROWBIT) & 1u, which;
    if (p < 2u) {
        which = p + 1u;                /* column 0: A, column 1: B */
        if (crank.mode != CRANK_SCAN) {
            uint32_t ok = which == 1u ? crank.xa_ok : crank.xb_ok;
            uint32_t x = which == 1u ? crank.xa : crank.xb;
            if (ok) {
                if (x == v)
                    crank.agree++;
                else
                    crank.disagree++;
            }
        }
    } else {
        which = crank.sel[p];
        if (!which) {
            if (v)
                crank.stray++;
            return;
        }
        crank.extra_n++;
        if (which == 1u) {
            crank.xa = (uint8_t)v;
            crank.xa_ok = 1;
        } else {
            crank.xb = (uint8_t)v;
            crank.xb_ok = 1;
        }
        if (crank.mode != CRANK_FAST)
            return;
    }
    if (which == 1u)
        crank.a = (uint8_t)v;
    else
        crank.b = (uint8_t)v;
    crank_push(t);
}

#define FM1_CRANK_SAMPLE(p, rows, t) crank_sample((p), (rows), (t))
#define FM1_CRANK_EXTRA(n) crank_extra((n), (fm1_in.raw[0] | fm1_in.raw[1]) & 0x1Fu)

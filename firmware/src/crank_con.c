/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña crank debug over the USB serial console (after console.c).
 *
 *   crank                 status: mode, edges, counters, the A/B state
 *   crank scan|test|fast  sampling mode (crank_hw.c)
 *   crank stream          stream edges until any key is typed (tools/crank_log.py)
 *
 * Stream format (one line each, '\n'), times are TIMER4 ticks at 24 MHz in 8 hex digits,
 * wrapping every ~179 s (the host unwraps):
 *   #zanfona-crank 1 hz=24000000 mode=<m>      header
 *   e<tttttttt><s>                             an edge: the new state s = A<<1|B (0..3)
 *   h<tttttttt>                                heartbeat every ~10 ms (time passes with no edge)
 *   o<xxxxxxxx>                                edges lost so far (ring full), when it grows
 */
static struct {
    uint8_t on;
    uint32_t last_h, lost_seen;
} crank_st;

static uint32_t crank_room(void)
{
    return CO_N - (co_w - co_r);
}

static void crank_raw(const char *s)                    /* no waiting: the caller checked the room */
{
    while (*s) {
        cdc_out[co_w % CO_N] = (uint8_t)*s++;
        RING_PUBLISH();
        co_w++;
    }
}

static void crank_line(char tag, uint32_t v, int state)
{
    char b[12];
    uint32_t i, n = 9;
    b[0] = tag;
    for (i = 0; i < 8u; i++)
        b[1 + i] = "0123456789abcdef"[(v >> (28u - 4u * i)) & 15u];
    if (state >= 0)
        b[n++] = (char)('0' + state);
    b[n++] = '\n';
    b[n] = 0;
    crank_raw(b);
}

static const char *const CRANK_MODE[3] = {"scan", "test", "fast"};

static void crank_stream_task(void)                     /* main loop, after cdc_task */
{
    uint32_t now;
    if (!crank_st.on)
        return;
    if (!cdc.dtr) {                                     /* the host closed the port */
        crank_st.on = 0;
        return;
    }
    if (ci_r != ci_w) {                                 /* any key typed: stop (cdc_task reads it) */
        crank_st.on = 0;
        return;
    }
    if (crank.w - crank.r > CRANK_RING) {              /* fell a ring behind: the oldest are gone */
        crank.overflow += crank.w - crank.r - CRANK_RING;
        crank.r = crank.w - CRANK_RING;
    }
    while (crank.r != crank.w && crank_room() > 32u) {
        uint32_t i = crank.r & (CRANK_RING - 1u);
        uint32_t t = crank.t[i], s = crank.s[i];
        RING_PUBLISH();
        crank.r++;
        crank_line('e', t, (int)s);
    }
    if (crank.overflow != crank_st.lost_seen && crank_room() > 32u) {
        crank_st.lost_seen = crank.overflow;
        crank_line('o', crank_st.lost_seen, -1);
    }
    now = fm1_ticks();
    if (now - crank_st.last_h >= 10u * 1000u * FM1_TICKS_PER_US && crank_room() > 32u) {
        crank_st.last_h = now;
        crank_line('h', now, -1);
    }
}

static void con_crank(const char *p)
{
    if (con_word(&p, "scan"))
        crank.mode = CRANK_SCAN;
    else if (con_word(&p, "test"))
        crank.mode = CRANK_TEST;
    else if (con_word(&p, "fast"))
        crank.mode = CRANK_FAST;
    else if (con_word(&p, "zero")) {
        crank.agree = crank.disagree = crank.stray = crank.extra_n = 0;
        crank.edges = 0;
    } else if (con_word(&p, "stream")) {
        crank.r = crank.w;                              /* only edges from now on */
        crank_st.lost_seen = crank.overflow;
        crank_st.last_h = fm1_ticks();
        con_puts("#zanfona-crank 1 hz=24000000 mode=");
        con_puts(CRANK_MODE[crank.mode]);
        con_puts("\n");
        crank_st.on = 1;
        return;
    }
    con_puts("mode ");
    con_puts(CRANK_MODE[crank.mode]);
    con_puts("\r\n");
    con_kv("state", (int32_t)crank.state);
    con_kv("edges", (int32_t)crank.edges);
    con_kv("lost", (int32_t)crank.overflow);
    con_kv("agree", (int32_t)crank.agree);
    con_kv("disagree", (int32_t)crank.disagree);
    con_kv("extra_reads", (int32_t)crank.extra_n);
    con_kv("stray", (int32_t)crank.stray);
}

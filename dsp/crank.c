/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Crank speed estimator. See crank.h for the pipeline. */
#include "crank.h"
#include "zmath.h"     /* no libm on the device */

/* Gray order of the states A<<1|B going one way: 00 01 11 10 */
static const int8_t GRAY_POS[4] = {0, 1, 3, 2};
static const int8_t GRAY_STATE[4] = {0, 1, 3, 2};

void crank_cfg_default(crank_cfg_t *cfg)
{
    cfg->detents = 24;               /* the FM-1 PRESETS encoder, counted 2026-12-02 */
    cfg->bounce_s = 0.002f;           /* measured: bounces undo within 0.1-0.5 ms */
    cfg->tau_s = 0.015f;
    cfg->tau_stop_s = 0.005f;
    cfg->inertia = 2.0f;             /* chosen by ear on the device over 0 and 1 (2026-12-02); slow-take pulsing 7.3 % -> ~2.5 % */
    cfg->window_s = 0.025f;
    cfg->tracker = 0;
    cfg->ab_alpha = 0.5f;
    cfg->ab_beta = 0.1f;
    cfg->stop_k = 6.0f;
    cfg->stop_min_s = 0.030f;
    cfg->stop_max_s = 0.120f;
    cfg->cal_enable = 1;
    cfg->cal_rate = 0.01f;
    cfg->cal_rev = 1;
    cfg->rev_rate = 0.05f;
    cfg->cal_steady = 0.15f;
    cfg->stroke_ratio = 1.8f;
    cfg->stroke_min_rps = 0.5f;
    cfg->stroke_fast_s = 0.010f;
    cfg->stroke_slow_s = 0.150f;
    cfg->stroke_refractory_s = 0.100f;
    cfg->stroke_floor_rps = 0.3f;
}

void crank_init(crank_t *c, const crank_cfg_t *cfg, float tick_hz)
{
    int i;
    char *p = (char *)c;
    for (i = 0; i < (int)sizeof *c; i++)
        p[i] = 0;
    c->cfg = *cfg;
    if (c->cfg.detents < 1)
        c->cfg.detents = 1;
    c->tick_s = 1.0f / tick_hz;
    if (c->cfg.detents > CRANK_MAX_DETENTS)
        c->cfg.detents = CRANK_MAX_DETENTS;
    c->arc_nom = 1.0f / (4.0f * (float)c->cfg.detents);
    for (i = 0; i < 4; i++)
        c->cal[i] = 1.0f;
    for (i = 0; i < CRANK_MAX_DETENTS; i++)
        c->rev_cal[i] = 1.0f;
}

void crank_cal_get(const crank_t *c, float out[4])
{
    int i;
    for (i = 0; i < 4; i++)
        out[i] = c->cal[i];
}

void crank_cal_set(crank_t *c, const float in[4])
{
    int i;
    float m = 0.0f;
    for (i = 0; i < 4; i++)
        m += in[i] > 0.05f ? in[i] : 0.05f;
    m *= 0.25f;
    for (i = 0; i < 4; i++)
        c->cal[i] = (in[i] > 0.05f ? in[i] : 0.05f) / m;
}

static void cal_learn(crank_t *c, float dt, int s_left, int dir)
{
    int i;
    float T = 0.0f;
    if (dir != c->cyc_dir) {               /* a reversal: start again */
        c->cyc_dir = dir;
        c->cyc_n = 0;
    }
    for (i = 3; i > 0; i--) {
        c->cyc_dt[i] = c->cyc_dt[i - 1];
        c->cyc_s[i] = c->cyc_s[i - 1];
    }
    c->cyc_dt[0] = dt;
    c->cyc_s[0] = s_left;
    if (c->cyc_n < 4) {
        c->cyc_n++;
        if (c->cyc_n < 4)
            return;
    }
    for (i = 0; i < 4; i++)
        T += c->cyc_dt[i];
    if (c->cyc_last > 0.0f) {
        float r = T / c->cyc_last;
        int steady = r > 1.0f - c->cfg.cal_steady && r < 1.0f + c->cfg.cal_steady;
        if (steady && c->cfg.cal_enable && T < 1.0f) {
            float m = 0.0f;
            for (i = 0; i < 4; i++) {
                float frac = 4.0f * c->cyc_dt[i] / T;
                float *k = &c->cal[c->cyc_s[i]];
                *k += c->cfg.cal_rate * (frac - *k);
            }
            for (i = 0; i < 4; i++)
                m += c->cal[i];
            m *= 0.25f;
            for (i = 0; i < 4; i++)
                c->cal[i] /= m;
        }
        c->cyc_last += 0.25f * (T - c->cyc_last);   /* smoothed cycle length */
    } else {
        c->cyc_last = T;
    }
}

/* a whole detent cycle ended (state 0 entered, the same way round as the last time): learn its
 * length against the mean of the last turn's cycles */
static void rev_learn(crank_t *c, uint32_t t, int dir)
{
    int D = c->cfg.detents, i;
    float Tc = (float)(uint32_t)(t - c->t_cyc) * c->tick_s;
    c->t_cyc = t;
    c->rev_i = (c->rev_i + dir + D) % D;
    if (!c->cyc_ok) {                      /* the first entry: a start time only */
        c->cyc_ok = 1;
        c->rev_n = 0;
        return;
    }
    if (Tc > 0.5f) {                       /* too slow to be a steady turn */
        c->rev_n = 0;
        return;
    }
    {
        int k = (c->rev_i - dir + D) % D;  /* the cycle just finished */
        c->rev_dt[k] = Tc;
        if (c->rev_n < D) {
            c->rev_n++;
            return;
        }
        if (c->cfg.cal_rev) {
            float mean = 0.0f, m = 0.0f;
            for (i = 0; i < D; i++)
                mean += c->rev_dt[i];
            mean /= (float)D;
            if (Tc > (1.0f - c->cfg.cal_steady) * mean && Tc < (1.0f + c->cfg.cal_steady) * mean) {
                c->rev_cal[k] += c->cfg.rev_rate * (Tc / mean - c->rev_cal[k]);
                for (i = 0; i < D; i++)
                    m += c->rev_cal[i];
                m /= (float)D;
                for (i = 0; i < D; i++)
                    c->rev_cal[i] /= m;
            }
        }
    }
}

/* push this edge; the speed over the last k edges (k: the smallest multiple of 4, or 1..3 when
 * fewer edges exist since the crank started, spanning window_s) */
static float window_speed(crank_t *c, uint32_t t, float arc, float dt)
{
    int k, n;
    float sum = 0.0f;
    c->h_i = (c->h_i + 1) & (CRANK_HIST - 1);
    c->h_t[c->h_i] = t;
    c->h_arc[c->h_i] = arc;
    if (c->h_n < CRANK_HIST - 1)
        c->h_n++;
    if (c->cfg.window_s <= 0.0f || c->h_n < 2)
        return arc / dt;
    /* h_n entries hold h_n - 1 intervals (the first entry is only a start time) */
    n = c->h_n - 1;
    for (k = 1; k <= n; k++) {
        int j = (c->h_i - k + 1) & (CRANK_HIST - 1);
        float span;
        sum += c->h_arc[j];
        span = (float)(uint32_t)(t - c->h_t[(c->h_i - k) & (CRANK_HIST - 1)]) * c->tick_s;
        if ((k & 3) == 0 && span >= c->cfg.window_s)
            return sum / span;
        if (k == n || span > 4.0f * c->cfg.window_s) {   /* not enough edges yet, or slow: what there is */
            int k4 = k & ~3;
            if (k4 >= 4 && k4 < k) {                   /* prefer whole cycles */
                float s4 = 0.0f;
                int q;
                for (q = 1; q <= k4; q++)
                    s4 += c->h_arc[(c->h_i - q + 1) & (CRANK_HIST - 1)];
                return s4 / ((float)(uint32_t)(t - c->h_t[(c->h_i - k4) & (CRANK_HIST - 1)]) * c->tick_s);
            }
            return sum / span;
        }
    }
    return arc / dt;
}

static void edge_apply(crank_t *c, uint32_t t, int s)
{
    int d, old = c->state;
    float arc;
    s &= 3;
    if (!c->have_state) {
        c->state = s;
        c->have_state = 1;
        return;
    }
    d = (GRAY_POS[s] - GRAY_POS[old]) & 3;
    if (d == 0)
        return;
    if (d == 2) {                          /* a state skipped: two arcs, the way it was going */
        int dir = c->dir ? c->dir : 1;
        int mid = GRAY_STATE[(GRAY_POS[old] + dir) & 3];
        arc = c->arc_nom * (c->cal[old] + c->cal[mid]) * c->rev_cal[c->rev_i];
        c->bad_edges++;
        c->cyc_n = 0;                      /* no calibration across it */
        c->cyc_ok = 0;
        if (!c->dir)
            c->dir = 1;
    } else {
        int ndir = d == 1 ? 1 : -1;
        if (ndir != c->dir)
            c->cyc_ok = 0;                 /* a reversal: the cycle timing restarts */
        c->dir = ndir;
        arc = c->arc_nom * c->cal[old] * c->rev_cal[c->rev_i];
        if (s == 0 && c->have_edge)
            rev_learn(c, t, c->dir);
        else if (s == 0)
            c->rev_i = (c->rev_i + c->dir + c->cfg.detents) % c->cfg.detents;
    }
    if (c->have_edge) {
        float dt = (float)(uint32_t)(t - c->t_edge) * c->tick_s;
        if (dt < 1e-6f)
            dt = 1e-6f;
        c->v_edge = window_speed(c, t, arc, dt);
        c->dt_last = dt;
        if (d != 2)
            cal_learn(c, dt, old, c->dir);
        c->pos += arc;
        if (c->cfg.tracker) {
            float pred = c->ab_pos + c->ab_v * dt;
            float r = c->pos - pred;
            c->ab_pos = pred + c->cfg.ab_alpha * r;
            c->ab_v += c->cfg.ab_beta * r / dt;
            if (c->ab_v < 0.0f)
                c->ab_v = 0.0f;
        }
    } else {                               /* the first edge: a position, no interval yet */
        c->h_n = 1;
        c->h_t[c->h_i] = t;
        c->h_arc[c->h_i] = arc;
        c->pos += arc;
        c->ab_pos = c->pos;
        c->ab_v = 0.0f;
        c->v_edge = 0.0f;
        c->dt_last = 0.0f;
    }
    if (c->pos > 1024.0f) {                /* keep the floats small */
        c->pos -= 1024.0f;
        c->ab_pos -= 1024.0f;
        c->ang_u -= 1024.0f;
    }
    c->have_edge = 1;
    c->t_edge = t;
    c->state = s;
    c->edges++;
}

/* Contact bounce: the encoder flickers forward-back-forward within a fraction of a millisecond
 * (measured on the FM-1). A step against the current direction is held; if the next edge undoes
 * it within bounce_s, both are dropped, otherwise it is applied at its own time. */
void crank_edge(crank_t *c, uint32_t t, int s)
{
    uint32_t win = (uint32_t)(c->cfg.bounce_s / c->tick_s);
    int d;
    s &= 3;
    if (c->pend) {
        c->pend = 0;
        if (s == c->state && (uint32_t)(t - c->pend_t) <= win) {
            c->bounces++;
            return;
        }
        edge_apply(c, c->pend_t, c->pend_s);
    }
    if (c->have_state && c->dir && win) {
        d = (GRAY_POS[s] - GRAY_POS[c->state]) & 3;
        if ((d == 1 || d == 3) && (d == 1 ? 1 : -1) != c->dir) {
            c->pend = 1;
            c->pend_s = s;
            c->pend_t = t;
            return;
        }
    }
    edge_apply(c, t, s);
}

void crank_update(crank_t *c, uint32_t t_now)
{
    float dt_u = 0.0f, v, a;
    c->stroke = 0.0f;
    if (c->pend && (uint32_t)(t_now - c->pend_t) > (uint32_t)(c->cfg.bounce_s / c->tick_s)) {
        c->pend = 0;
        edge_apply(c, c->pend_t, c->pend_s);
    }
    if (c->have_upd)
        dt_u = (float)(uint32_t)(t_now - c->t_upd) * c->tick_s;
    c->t_upd = t_now;
    c->have_upd = 1;

    if (!c->have_edge) {
        c->v_raw = 0.0f;
    } else {
        float idle = (float)(uint32_t)(t_now - c->t_edge) * c->tick_s;
        float arc = c->arc_nom * c->cal[c->state] * c->rev_cal[c->rev_i];
        float tmo = c->cfg.stop_k * c->dt_last, cap = idle > 1e-6f ? arc / idle : 1e9f;
        if (c->h_n >= 5) {
            /* Judge by whole detent cycles: the knob snaps through a click and rests in it
             * (measured: ~45 % of the cycle in state 0), so the last interval alone says little.
             * Expect this state to last its share of the last cycle; cap the speed at what the
             * 4-edge window would read if the next edge came right now. */
            const int M = CRANK_HIST - 1;
            float cyc = (float)(uint32_t)(c->t_edge - c->h_t[(c->h_i - 4) & M]) * c->tick_s;
            float span = (float)(uint32_t)(t_now - c->h_t[(c->h_i - 3) & M]) * c->tick_s;
            tmo = c->cfg.stop_k * 0.25f * cyc * c->cal[c->state];
            c->click_s = cyc;
            cap = (c->h_arc[c->h_i] + c->h_arc[(c->h_i - 1) & M] + c->h_arc[(c->h_i - 2) & M] + arc) / span;
        }
        if (tmo < c->cfg.stop_min_s)
            tmo = c->cfg.stop_min_s;
        if (tmo > c->cfg.stop_max_s)
            tmo = c->cfg.stop_max_s;
        v = c->cfg.tracker ? c->ab_v : c->v_edge;
        if (v > cap)
            v = cap;                       /* no faster than reaching the next edge just now */
        if (idle > tmo || c->dt_last == 0.0f) {
            v = 0.0f;                      /* stopped (or only one edge so far) */
            if (idle > tmo) {
                c->cyc_ok = 0;
                c->v_edge = 0.0f;
                c->have_edge = 0;          /* the next edge starts a new motion (no stale window) */
                c->ab_v = 0.0f;
                c->ab_pos = c->pos;
            }
        }
        c->v_raw = v;
    }

    /* stopped: release with tau_stop_s, so the stop is heard promptly after the timeout */
    /* the wheel's inertia: slow cranking moves click by click (snap, rest), so the smoothing
     * spans a share of a click there (inertia x the last click's duration), tau_s when fast */
    {
        float tau = c->cfg.tau_s;
        if (c->have_edge && c->h_n >= 5 && c->cfg.inertia * c->click_s > tau)
            tau = c->cfg.inertia * c->click_s;
        a = dt_u > 0.0f ? 1.0f - zm_expf(-dt_u / (c->have_edge ? tau : c->cfg.tau_stop_s)) : 1.0f;
    }
    c->speed += a * (c->v_raw - c->speed);
    if (c->speed < 1e-4f && c->v_raw == 0.0f)
        c->speed = 0.0f;

    /* angle for drawing: advance with the speed, never past the next edge nor two arcs behind */
    c->ang_u += c->speed * dt_u;
    {
        float lo = c->pos - 2.0f * c->arc_nom, hi = c->pos + c->arc_nom * c->cal[c->state];
        if (c->ang_u < lo)
            c->ang_u = lo;
        if (c->ang_u > hi)
            c->ang_u = hi;
        c->angle = c->ang_u - zm_floorf(c->ang_u);
    }

    /* wrist strokes */
    if (dt_u > 0.0f) {
        float af = 1.0f - zm_expf(-dt_u / c->cfg.stroke_fast_s);
        float as = 1.0f - zm_expf(-dt_u / c->cfg.stroke_slow_s);
        float floor_v = c->cfg.stroke_floor_rps;
        c->v_fast += af * (c->v_raw - c->v_fast);
        c->v_slow += as * (c->v_raw - c->v_slow);
        c->since_stroke += dt_u;
        c->accel = c->v_fast > c->v_slow ? (c->v_fast - c->v_slow) /
                                               (c->v_slow > floor_v ? c->v_slow : floor_v)
                                         : 0.0f;
        if (c->v_slow > floor_v && c->v_fast > c->cfg.stroke_ratio * c->v_slow &&
            c->v_fast - c->v_slow > c->cfg.stroke_min_rps &&
            c->since_stroke > c->cfg.stroke_refractory_s && !c->stroke_held) {
            c->stroke = (c->v_fast - c->v_slow) / c->v_slow;
            c->strokes++;
            c->since_stroke = 0.0f;
            c->stroke_held = 1;
        }
        /* re-armed once the burst has fallen back halfway: one stroke per burst, however long */
        if (c->v_fast < (1.0f + 0.5f * (c->cfg.stroke_ratio - 1.0f)) * c->v_slow)
            c->stroke_held = 0;
    }
}

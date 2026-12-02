/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Crank speed estimator: quadrature edges with timestamps in, wheel speed, angle and
 * wrist strokes out. Portable C99, single-precision float, no allocation, no libc
 * beyond <math.h> expf. Shared by the firmware, the browser prototype and the host tools.
 *
 * Times are uint32 ticks of a free-running clock (tick_hz: 24 MHz on the FM-1, 1 MHz on
 * the web); differences are taken wrap-safe, so the clock may wrap.
 *
 * Pipeline, per edge:
 *   arc       = nominal edge angle x the learned spacing of the state just left
 *   v_edge    = arc / (t - t_prev_edge)                       (rev/s)
 *   optional alpha-beta tracker on the edge positions          (cfg.tracker)
 * per update (control rate, any rate):
 *   v_raw     = min(v, arc of the current state / time since the last edge)
 *               -> decays like 1/t when the crank stops; 0 after the stop timeout
 *   speed     = one-pole(v_raw, tau)                           (cfg.tau_s, "crank response")
 *   strokes   = sudden accelerations: v_fast against v_slow     (cfg.stroke_*)
 *
 * Spacing calibration: quadrature states do not occupy equal arcs. In steady cranking each
 * full cycle (4 edges) gives each state's share of the cycle; cal[] follows it slowly and is
 * normalised to a mean of 1. Persist cal[] (crank_cal_get / crank_cal_set).
 * Direction is tracked; speed is |speed| (reverse cranking still bows). */
#pragma once
#include <stdint.h>

#define CRANK_MAX_DETENTS 64
#define CRANK_HIST 64            /* edges kept for the window (a power of two) */

typedef struct {
    int detents;              /* detents per turn; 4 edges each */
    float bounce_s;           /* a step back undone within this is contact bounce: both dropped */
    float tau_s;              /* output one-pole time constant (crank response) */
    float tau_stop_s;         /* the same once stopped (a quick release) */
    float inertia;            /* slow cranking: smoothing of at least this x one click's duration */
    float window_s;           /* speed over the last k edges spanning at least this (k a multiple of 4
                                 from 4 up: the state spacing cancels); 0 = per edge */
    int tracker;              /* 0: per-edge speed; 1: alpha-beta tracker */
    float ab_alpha, ab_beta;  /* tracker gains (0..1; beta < alpha) */
    float stop_k;             /* stop when idle > stop_k x the last edge interval ... */
    float stop_min_s, stop_max_s; /* ... clamped to this range */
    int cal_enable;           /* learn the state spacing */
    int cal_rev;              /* also learn each detent cycle's length around the turn (needs detents exact) */
    float cal_rate;           /* learning rate of the state spacing, per edge */
    float rev_rate;           /* learning rate of the turn table, per turn */
    float cal_steady;         /* a cycle counts when its length is within this ratio of the last (0.15) */
    float stroke_ratio;       /* v_fast / v_slow to fire a stroke */
    float stroke_min_rps;     /* and v_fast - v_slow at least this (rev/s) */
    float stroke_fast_s, stroke_slow_s; /* the two speed time constants */
    float stroke_refractory_s;
    float stroke_floor_rps;   /* no strokes below this slow speed (starting from rest is not a stroke) */
} crank_cfg_t;

typedef struct {
    crank_cfg_t cfg;
    float tick_s;             /* seconds per tick */
    float arc_nom;            /* rev per edge = 1 / (4 detents) */
    float cal[4];             /* arc share of each state (mean 1) */
    float rev_cal[CRANK_MAX_DETENTS]; /* each detent cycle's share of the turn (mean 1) */
    float rev_dt[CRANK_MAX_DETENTS];  /* the last turn's cycle lengths, s */
    int rev_i, rev_n;         /* the current cycle; cycles measured in a row */
    uint32_t t_cyc;           /* tick of entering state 0 the last time */
    float click_s;            /* the last click (4 edges) took this long, s */
    int cyc_ok;
    /* edge state */
    int state, have_state, have_edge;
    int dir;                  /* +1 / -1, the last edge's */
    uint32_t t_edge;          /* the last edge's tick */
    float dt_last;            /* seconds between the last two edges */
    float v_edge;             /* rev/s, >= 0: the window's (or the last edge's) speed */
    uint32_t h_t[CRANK_HIST]; /* the last edges' ticks and arcs, for the window */
    float h_arc[CRANK_HIST];
    int h_n, h_i;
    /* tracker */
    float ab_pos, ab_v;       /* revolutions (unwrapped, |motion|), rev/s */
    float pos;                /* edge-measured position, revolutions (|motion| accumulated) */
    /* calibration: the last 4 edges, the state each left and its interval */
    float cyc_dt[4];
    int cyc_s[4], cyc_n, cyc_dir;
    float cyc_last;
    /* output */
    uint32_t t_upd;
    int have_upd;
    float v_raw, speed;       /* rev/s */
    float angle;              /* revolutions, 0..1, for drawing (follows speed, snapped to edges) */
    float ang_u;              /* the same, unwrapped, in pos's frame */
    float v_fast, v_slow;
    float since_stroke;
    int stroke_held;          /* a stroke fired; waiting for the burst to fall back */
    float stroke;             /* this update: stroke strength (0 = none), cleared on the next update */
    float accel;              /* continuous: max(0, v_fast - v_slow) / max(v_slow, floor) */
    int pend, pend_s;         /* a step back held until bounce_s shows it is real */
    uint32_t pend_t;
    uint32_t strokes, edges, bad_edges, bounces;
} crank_t;

void crank_cfg_default(crank_cfg_t *cfg);
void crank_init(crank_t *c, const crank_cfg_t *cfg, float tick_hz);
void crank_edge(crank_t *c, uint32_t t, int state);    /* state = A<<1 | B */
void crank_update(crank_t *c, uint32_t t_now);         /* control rate */
void crank_cal_get(const crank_t *c, float out[4]);
void crank_cal_set(crank_t *c, const float in[4]);

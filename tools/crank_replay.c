/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Replay a crank edge log through dsp/crank.c.
 *
 *   cc -O2 -std=c99 -Idsp tools/crank_replay.c dsp/crank.c -lm -o build/crank_replay
 *   build/crank_replay take.csv [--rate HZ] [--set key=value ...] > speed.csv
 *
 * Input CSV (tools/crank_log.py, tools/crank_sim.py): a header line, then
 *   ticks,state            ticks: unwrapped integer ticks of a tick_hz clock (# tick_hz=N
 *                          in a comment line sets it; default 24000000); state 0..3 for an
 *                          edge, -1 for a heartbeat (time passing), -2 for a lost-edges mark
 * Output CSV: t_s,v_edge,v_raw,speed,angle,stroke,accel,cal0,cal1,cal2,cal3
 * The estimator is updated at --rate Hz (default 1378.7: every 32 samples at 44.1 kHz),
 * edges are fed at their own times in between. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "crank.h"

static int set_cfg(crank_cfg_t *c, const char *kv)
{
    char key[64];
    const char *eq = strchr(kv, '=');
    double v;
    size_t n;
    if (!eq)
        return -1;
    n = (size_t)(eq - kv);
    if (n >= sizeof key)
        return -1;
    memcpy(key, kv, n);
    key[n] = 0;
    v = atof(eq + 1);
#define F(name) if (!strcmp(key, #name)) { c->name = (float)v; return 0; }
#define I(name) if (!strcmp(key, #name)) { c->name = (int)v; return 0; }
    I(detents) F(bounce_s) F(tau_s) F(tau_stop_s) F(inertia) F(window_s) I(tracker) F(ab_alpha) F(ab_beta) F(stop_k) F(stop_min_s) F(stop_max_s)
    I(cal_enable) I(cal_rev) F(cal_rate) F(rev_rate) F(cal_steady) F(stroke_ratio) F(stroke_min_rps) F(stroke_fast_s)
    F(stroke_slow_s) F(stroke_refractory_s) F(stroke_floor_rps)
#undef F
#undef I
    return -1;
}

int main(int argc, char **argv)
{
    const char *path = NULL;
    double rate = 44100.0 / 32.0, tick_hz = 24e6;
    crank_cfg_t cfg;
    crank_t c;
    FILE *f;
    char line[256];
    long long t0 = -1, next_upd = 0, step, t = 0;
    int i, inited = 0;

    crank_cfg_default(&cfg);
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--rate") && i + 1 < argc)
            rate = atof(argv[++i]);
        else if (!strcmp(argv[i], "--set") && i + 1 < argc) {
            if (set_cfg(&cfg, argv[++i])) {
                fprintf(stderr, "unknown setting: %s\n", argv[i]);
                return 2;
            }
        } else
            path = argv[i];
    }
    if (!path) {
        fprintf(stderr, "usage: crank_replay LOG.csv [--rate HZ] [--set key=value]...\n");
        return 2;
    }
    f = fopen(path, "r");
    if (!f) {
        perror(path);
        return 1;
    }
    printf("t_s,v_edge,v_raw,speed,angle,stroke,accel,cal0,cal1,cal2,cal3\n");
    while (fgets(line, sizeof line, f)) {
        long long tk;
        int st;
        if (line[0] == '#') {
            const char *h = strstr(line, "tick_hz=");
            if (h)
                tick_hz = atof(h + 8);
            continue;
        }
        if (sscanf(line, "%lld,%d", &tk, &st) != 2)
            continue;                                     /* the header, or junk */
        if (!inited) {
            crank_init(&c, &cfg, (float)tick_hz);
            step = (long long)(tick_hz / rate + 0.5);
            if (step < 1)
                step = 1;
            t0 = tk;
            next_upd = tk;
            inited = 1;
        }
        while (next_upd <= tk) {                          /* the updates before this event */
            crank_update(&c, (uint32_t)next_upd);
            printf("%.6f,%.5f,%.5f,%.5f,%.5f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n",
                   (double)(next_upd - t0) / tick_hz, c.v_edge, c.v_raw, c.speed, c.angle,
                   c.stroke, c.accel, c.cal[0], c.cal[1], c.cal[2], c.cal[3]);
            next_upd += step;
        }
        t = tk;
        if (st >= 0)
            crank_edge(&c, (uint32_t)tk, st);
    }
    fclose(f);
    if (!inited) {
        fprintf(stderr, "no events in %s\n", path);
        return 1;
    }
    fprintf(stderr, "edges %u, skipped-state edges %u, bounces %u, strokes %u, %.2f s, cal %.3f %.3f %.3f %.3f\n",
            c.edges, c.bad_edges, c.bounces, c.strokes, (double)(t - t0) / tick_hz, c.cal[0], c.cal[1],
            c.cal[2], c.cal[3]);
    return 0;
}

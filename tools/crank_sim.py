#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Synthetic crank takes in tools/crank_log.py's format, with the ground truth beside them.

    tools/crank_sim.py OUT.csv [--scenario steady|stop|strokes|slow|all] [--mode scan|fast]
                       [--detents 20] [--seed 1]

Writes OUT.csv (ticks,state; 24 MHz ticks) and OUT.truth.csv (t_s,rps,steady,stroke):
  rps     the true wheel speed;  steady  1 in steady stretches (no strokes, no ramps)
  stroke  1 at the peak of each wrist stroke

The encoder model: `detents` detents per turn, 4 states per detent occupying unequal arcs
(STATE_ARCS), a small once-per-turn eccentricity, contact bounce, and the FM-1's sampling:
scan mode reads A on column 0 and B on column 1 of an 11-tick, 10 kHz scan (each pin every
1.1 ms, B 0.1 ms after A); fast mode also reads A or B on every other tick (each ~0.2 ms).
"""
import argparse
import math

import numpy as np

TICK_HZ = 24_000_000
SCAN_HZ = 10_000
STATE_ARCS = {0: 1.22, 1: 0.83, 3: 1.12, 2: 0.83}   # share of a detent cycle, mean 1
GRAY = [0, 1, 3, 2]


def profile(scenario, rng):
    """Piecewise speed profile: list of (duration_s, rps_start, rps_end, steady, strokes_per_s)."""
    if scenario == "steady":
        return [(0.5, 0, 0, 0, 0), (0.6, 0, 1.5, 0, 0), (6.0, 1.5, 1.5, 1, 0), (0.5, 1.5, 0, 0, 0), (0.5, 0, 0, 0, 0)]
    if scenario == "slow":
        return [(0.5, 0, 0, 0, 0), (1.0, 0, 0.5, 0, 0), (5.0, 0.5, 0.5, 1, 0), (0.5, 0.5, 0, 0, 0), (0.5, 0, 0, 0, 0)]
    if scenario == "stop":
        segs = [(0.5, 0, 0, 0, 0)]
        for v in (0.8, 1.5, 2.5):
            segs += [(0.4, 0, v, 0, 0), (1.5, v, v, 1, 0), (0.04, v, 0, 0, 0), (0.8, 0, 0, 0, 0)]
        return segs
    if scenario == "strokes":
        return [(0.5, 0, 0, 0, 0), (0.6, 0, 1.5, 0, 0), (3.0, 1.5, 1.5, 1, 0), (6.0, 1.5, 1.5, 0, 2.0),
                (3.0, 1.5, 1.5, 1, 0), (0.5, 1.5, 0, 0, 0), (0.3, 0, 0, 0, 0)]
    if scenario == "fast":
        return [(0.5, 0, 0, 0, 0), (0.5, 0, 5.0, 0, 0), (4.0, 5.0, 5.0, 1, 0), (0.3, 5.0, 0, 0, 0), (0.5, 0, 0, 0, 0)]
    raise SystemExit(f"unknown scenario {scenario}")


def build_speed(segs, dt, rng, wobble=0.04, stroke_gain=(2.0, 4.0), stroke_w=(0.06, 0.12)):
    n = int(sum(s[0] for s in segs) / dt) + 1
    t = np.arange(n) * dt
    rps = np.zeros(n)
    steady = np.zeros(n, dtype=np.int8)
    strokes = []
    t0 = 0.0
    # slow human wobble of the hand: a few % at ~0.7 Hz and ~1.9 Hz
    hand = 1 + wobble * (0.7 * np.sin(2 * math.pi * 0.7 * t + rng.uniform(0, 6)) +
                         0.3 * np.sin(2 * math.pi * 1.9 * t + rng.uniform(0, 6)))
    for dur, a, b, st, sps in segs:
        m = (t >= t0) & (t < t0 + dur)
        x = (t[m] - t0) / dur
        base = a + (b - a) * (0.5 - 0.5 * np.cos(math.pi * x)) if a != b else np.full(m.sum(), float(a))
        v = base * (hand[m] if a and b else 1.0)
        if sps:
            k = t0 + 0.25
            while k < t0 + dur - 0.1:
                strokes.append(k)
                k += 1.0 / sps
        rps[m] = v
        steady[m] = st
        t0 += dur
    # raised-cosine accelerations; size and length as measured on the first real strokes take
    # (2026-12-02: peaks 2.9-7x the base speed, 60-250 ms wide after the estimator's smoothing)
    for k in strokes:
        g, w = rng.uniform(*stroke_gain), rng.uniform(*stroke_w)
        m = np.abs(t - k) < w
        rps[m] *= 1 + g * (0.5 + 0.5 * np.cos(math.pi * (t[m] - k) / w))
    return t, rps, steady, strokes


def encoder_states(t, rps, detents, rng):
    """The (A,B) state as a function of the true angle (unequal arcs + eccentricity)."""
    ang = np.cumsum(rps) * (t[1] - t[0])                # revolutions
    ecc = 0.02 * np.sin(2 * math.pi * ang + 0.4)        # once-per-turn angle error
    pos = (ang + ecc / (2 * math.pi)) * detents         # detent cycles
    arcs = np.array([STATE_ARCS[s] for s in GRAY]) / 4.0
    edges = np.concatenate([[0.0], np.cumsum(arcs)])    # 0 .. 1
    frac = pos - np.floor(pos)
    idx = np.searchsorted(edges, frac, side="right") - 1
    idx = np.clip(idx, 0, 3)
    return np.array(GRAY)[idx]


def sample(t, state, mode, rng, bounce_p=0.05):
    """The FM-1 scan: returns a list of (ticks, state) where the read state changed."""
    dt = t[1] - t[0]
    a_true = (state >> 1) & 1
    b_true = state & 1
    tick_s = 1.0 / SCAN_HZ
    n_ticks = int(t[-1] / tick_s)
    out = []
    a = b = None
    cur = None
    flip = 0
    # contact bounce: right after a true change a pin may read the old value once more
    change_a = np.flatnonzero(np.diff(a_true)) * dt
    change_b = np.flatnonzero(np.diff(b_true)) * dt
    bounce_until_a = {round(x, 6): x + rng.uniform(0, 0.0004) for x in change_a if rng.random() < bounce_p}
    bounce_until_b = {round(x, 6): x + rng.uniform(0, 0.0004) for x in change_b if rng.random() < bounce_p}
    ba = sorted(bounce_until_a.items())
    bb = sorted(bounce_until_b.items())

    def read(pin_true, changes, bounces, ts):
        i = min(int(ts / dt), len(pin_true) - 1)
        v = pin_true[i]
        for start, end in bounces:                      # few: linear scan is fine for tests
            if start <= ts < end:
                return 1 - v
        return v

    ia = ib = 0
    for k in range(n_ticks):
        ts = k * tick_s + rng.normal(0, 3e-6)
        col = k % 11
        which = None
        if col == 0:
            which = "a"
        elif col == 1:
            which = "b"
        elif mode == "fast":
            flip ^= 1
            which = "a" if flip else "b"
        if which is None:
            continue
        # keep only the bounces near this time for speed
        while ia < len(ba) and ba[ia][1] < ts - 0.01:
            ia += 1
        while ib < len(bb) and bb[ib][1] < ts - 0.01:
            ib += 1
        if which == "a":
            a = read(a_true, change_a, ba[ia:ia + 4], ts)
        else:
            b = read(b_true, change_b, bb[ib:ib + 4], ts)
        if a is None or b is None:
            continue
        s = (a << 1) | b
        if s != cur:
            if cur is not None:
                out.append((int(ts * TICK_HZ), s))
            cur = s
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--scenario", default="all")
    ap.add_argument("--mode", default="scan", choices=["scan", "fast"])
    ap.add_argument("--detents", type=int, default=20)
    ap.add_argument("--seed", type=int, default=1)
    args = ap.parse_args()
    rng = np.random.default_rng(args.seed)
    if args.scenario == "all":
        segs = []
        for s in ("steady", "stop", "strokes", "slow", "fast"):
            segs += profile(s, rng)
    else:
        segs = profile(args.scenario, rng)
    dt = 1e-5
    t, rps, steady, strokes = build_speed(segs, dt, rng)
    state = encoder_states(t, rps, args.detents, rng)
    ev = sample(t, state, args.mode, rng)
    with open(args.out, "w") as f:
        f.write(f"# zanfona crank log (simulated {args.scenario} {args.mode} detents={args.detents}) tick_hz={TICK_HZ}\n")
        f.write("ticks,state\n")
        hb = 0.0
        for tk, s in ev:
            while hb * TICK_HZ < tk:
                f.write(f"{int(hb * TICK_HZ)},-1\n")
                hb += 0.01
            f.write(f"{tk},{s}\n")
        while hb < t[-1]:
            f.write(f"{int(hb * TICK_HZ)},-1\n")
            hb += 0.01
    truth = args.out.rsplit(".", 1)[0] + ".truth.csv"
    step = int(0.001 / dt)                               # 1 kHz truth
    stroke_idx = set(int(round(k / dt / step)) for k in strokes)
    with open(truth, "w") as f:
        f.write("t_s,rps,steady,stroke\n")
        for j, i in enumerate(range(0, len(t), step)):
            f.write(f"{t[i]:.4f},{rps[i]:.5f},{steady[i]},{1 if j in stroke_idx else 0}\n")
    print(f"{args.out}: {len(ev)} edges, {t[-1]:.1f} s, {len(strokes)} strokes; truth in {truth}")


if __name__ == "__main__":
    main()

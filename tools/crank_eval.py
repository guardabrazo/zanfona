#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Replay a crank log through the estimator (dsp/crank.c), measure it, plot it.

    tools/crank_eval.py TAKE.csv [--plot out.png] [--set key=value ...] [--steady T0:T1 ...]
                        [--stops T ...]

With TAKE.truth.csv beside it (tools/crank_sim.py), the steady stretches, the stops and the
wrist strokes come from there. For a real take give them by hand: --steady 2.0:8.0 (seconds)
and --stops 9.3 (the time the hand stopped the crank, roughly: the last edge after it is used).

Acceptance (ZANFONA_PROMPT.md, crank):
  ripple   steady cranking: speed ripple above 5 Hz, RMS, % of the mean speed      (< 2 %)
           and the largest periodic component above 5 Hz                           (< 1 %)
  stop     the last edge -> speed below 2 % of the speed before it                 (< 150 ms)
  strokes  hits within 80 ms of a true stroke; false strokes in steady stretches    (0)
"""
import argparse
import os
import subprocess
import sys

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(ROOT, "build", "crank_replay")


def build_replay():
    srcs = [os.path.join(ROOT, "tools", "crank_replay.c"), os.path.join(ROOT, "dsp", "crank.c"),
            os.path.join(ROOT, "dsp", "crank.h")]
    if os.path.exists(BIN) and all(os.path.getmtime(BIN) > os.path.getmtime(s) for s in srcs):
        return
    os.makedirs(os.path.dirname(BIN), exist_ok=True)
    subprocess.check_call(["cc", "-O2", "-std=c99", "-Wall", "-I" + os.path.join(ROOT, "dsp"),
                           srcs[0], srcs[1], "-lm", "-o", BIN])


def replay(log, sets, rate):
    cmd = [BIN, log, "--rate", str(rate)]
    for s in sets:
        cmd += ["--set", s]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"crank_replay failed: {r.stderr.strip()}")
    lines = r.stdout.strip().split("\n")
    names = lines[0].split(",")
    data = np.array([[float(x) for x in l.split(",")] for l in lines[1:]])
    return {n: data[:, i] for i, n in enumerate(names)}, r.stderr.strip()


def edges_of(log):
    tick_hz = 24e6
    ts = []
    t0 = None
    with open(log) as f:
        for line in f:
            if line.startswith("#"):
                if "tick_hz=" in line:
                    tick_hz = float(line.split("tick_hz=")[1].split()[0])
                continue
            p = line.strip().split(",")
            if len(p) != 2 or not p[1].lstrip("-").isdigit():
                continue
            tk, st = int(p[0]), int(p[1])
            if t0 is None:
                t0 = tk
            if st >= 0:
                ts.append((tk - t0) / tick_hz)
    return np.array(ts)


def ripple(t, x, mask, ref=None):
    """Per steady run: RMS of x above 5 Hz and its largest line above 5 Hz, in % of the mean
    of ref (default x). x is the speed, or the speed's error against the truth."""
    if ref is None:
        ref = x
    idx = np.flatnonzero(mask)
    if len(idx) < 200:
        return None
    runs = np.split(idx, np.flatnonzero(np.diff(idx) > 1) + 1)
    fs = 1.0 / np.median(np.diff(t))
    rows = []
    for r in runs:
        r = r[int(fs * 0.3):]                    # let the smoothing settle
        if len(r) < int(fs * 1.0):
            continue
        mean = ref[r].mean()
        if mean <= 0:
            continue
        y = x[r] - np.polyval(np.polyfit(np.arange(len(r)), x[r], 2), np.arange(len(r)))
        w = np.hanning(len(y))
        spec = np.fft.rfft(y * w)
        f = np.fft.rfftfreq(len(y), 1 / fs)
        hi = f > 5
        # RMS above 5 Hz (Parseval, Hann power correction)
        p = np.abs(spec[hi]) ** 2
        rms = np.sqrt(2 * p.sum() / (len(y) * (w ** 2).sum()))
        amp = np.abs(spec[hi]) / (w.sum() / 2)
        j = int(np.argmax(amp))
        rows.append((100 * rms / mean, 100 * amp[j] / mean, f[hi][j], mean))
    if not rows:
        return None
    worst = max(rows, key=lambda q: q[0])
    return worst[0], max(q[1] for q in rows), max(rows, key=lambda q: q[1])[2], rows


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log")
    ap.add_argument("--plot")
    ap.add_argument("--set", action="append", default=[])
    ap.add_argument("--rate", type=float, default=44100 / 32)
    ap.add_argument("--steady", action="append", default=[])
    ap.add_argument("--stops", action="append", type=float, default=[])
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args()

    build_replay()
    r, info = replay(args.log, args.set, args.rate)
    t, v = r["t_s"], r["speed"]
    edges = edges_of(args.log)
    truth_path = args.log.rsplit(".", 1)[0] + ".truth.csv"
    truth = None
    if os.path.exists(truth_path):
        truth = np.genfromtxt(truth_path, delimiter=",", names=True)

    res = {"info": info}
    # steady stretches
    if truth is not None:
        steady = np.interp(t, truth["t_s"], truth["steady"]) > 0.99
    else:
        steady = np.zeros(len(t), bool)
        for s in args.steady:
            a, b = (float(x) for x in s.split(":"))
            steady |= (t >= a) & (t <= b)
    if truth is not None:                       # the estimation error, on the truth's mean
        tv_i = np.interp(t, truth["t_s"], truth["rps"])
        rp = ripple(t, v - tv_i, steady, ref=tv_i)
    else:
        rp = ripple(t, v, steady)
    res["ripple"] = rp

    # stops: the true stop times, or the given ones
    stops = []
    if truth is not None:
        tv = truth["rps"]
        moving = tv > 1e-3
        for i in np.flatnonzero(moving[:-1] & ~moving[1:]):
            stops.append(truth["t_s"][i + 1])
    else:
        stops = args.stops
    decays = []
    for ts in stops:
        if truth is None:                             # by hand: from the last edge near it
            before = edges[edges <= ts + 0.02]
            if not len(before):
                continue
            ts = before[-1]
        pre = v[(t > ts - 1.0) & (t < ts)]
        if not len(pre):
            continue
        thr = max(0.02, 0.02 * pre.max())             # "zero": 2 % of the speed it was cranked at
        after = np.flatnonzero((t > ts) & (v < thr))
        if len(after):
            decays.append((t[after[0]] - ts) * 1000)
    res["stop_ms"] = decays

    # strokes
    st_t = t[r["stroke"] > 0]
    if truth is not None:
        true_st = truth["t_s"][truth["stroke"] > 0]
        hits = sum(1 for k in true_st if np.any(np.abs(st_t - k) < 0.08))
        # steady stretches, from 0.3 s after they begin (the acceleration into them is not steady)
        tt, ts_ = truth["t_s"], truth["steady"] > 0.5
        settled = ts_.copy()
        for i in np.flatnonzero(ts_[1:] & ~ts_[:-1]) + 1:
            settled[(tt >= tt[i]) & (tt < tt[i] + 0.3)] = False
        false_steady = sum(1 for k in st_t if np.interp(k, tt, settled.astype(float)) > 0.5)
        res["strokes"] = (hits, len(true_st), false_steady, len(st_t))
    else:
        res["strokes"] = (None, None, int(np.sum(np.interp(st_t, t, steady.astype(float)) > 0.5)), len(st_t))

    if not args.quiet:
        print(info)
        if rp:
            for q in rp[3]:
                print(f"         at {q[3]:.2f} rev/s: RMS>5Hz {q[0]:.2f} %, largest line {q[1]:.2f} % at {q[2]:.0f} Hz")
            print(f"ripple   RMS>5Hz {rp[0]:.2f} %   largest line {rp[1]:.2f} % at {rp[2]:.1f} Hz"
                  f"   {'PASS' if rp[0] < 2 and rp[1] < 1 else 'FAIL'}")
        else:
            print("ripple   (no steady stretch)")
        if decays:
            print(f"stop     {', '.join(f'{d:.0f}' for d in decays)} ms   {'PASS' if max(decays) < 150 else 'FAIL'}")
        h, n, fs_, tot = res["strokes"]
        if h is not None:
            print(f"strokes  {h}/{n} detected, {fs_} false in steady cranking, {tot} total"
                  f"   {'PASS' if h == n and fs_ == 0 else 'FAIL'}")
        else:
            print(f"strokes  {tot} detected, {fs_} inside the given steady stretches")

    if args.plot:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        fig, ax = plt.subplots(3, 1, figsize=(14, 9), sharex=True)
        if truth is not None:
            ax[0].plot(truth["t_s"], truth["rps"], color="#8a857a", lw=1, label="true")
        ax[0].plot(t, r["v_edge"], color="#d9cfb4", lw=0.5, label="per-edge")
        ax[0].plot(t, v, color="#c8452f", lw=1, label="estimate")
        for k in st_t:
            ax[0].axvline(k, color="#c8452f", lw=0.5, alpha=0.5)
        ax[0].set_ylabel("rev/s")
        ax[0].legend(loc="upper right")
        ax[1].plot(t, r["accel"], color="#c8452f", lw=0.8)
        ax[1].set_ylabel("accel (chien drive)")
        for i in range(4):
            ax[2].plot(t, r[f"cal{i}"], lw=0.8, label=f"state {i}")
        ax[2].set_ylabel("spacing cal")
        ax[2].legend(loc="upper right")
        ax[2].set_xlabel("s")
        fig.suptitle(os.path.basename(args.log))
        fig.tight_layout()
        fig.savefig(args.plot, dpi=110)
        print(f"plot     {args.plot}")
    return res


if __name__ == "__main__":
    main()

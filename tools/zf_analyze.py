#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pitch (autocorrelation), level and spectral centroid of a WAV from zf_render, per window.
    .venv/bin/python tools/zf_analyze.py OUT.wav [--from 1.0] [--to 3.0] [--expect HZ]"""
import argparse, wave, numpy as np

def load(path):
    w = wave.open(path)
    x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).reshape(-1, 2).astype(float) / 32768
    return x[:, 0], w.getframerate()

def f0(x, fs, lo=50, hi=1500):
    x = x - x.mean()
    n = len(x)
    X = np.fft.rfft(x * np.hanning(n), 2 * n)
    ac = np.fft.irfft(np.abs(X) ** 2)[:n]
    a, b = int(fs / hi), int(fs / lo)
    k = a + np.argmax(ac[a:b])
    # the first peak within 90 % of the best (avoid octave-down picks)
    for j in range(a, b):
        if ac[j] > 0.9 * ac[k] and ac[j] >= ac[j - 1] and ac[j] >= ac[j + 1]:
            k = j
            break
    y0, y1, y2 = ac[k - 1], ac[k], ac[k + 1]
    d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2)
    return fs / (k + d), ac[k] / ac[0]

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("wav"); ap.add_argument("--from", dest="t0", type=float, default=1.0)
    ap.add_argument("--to", dest="t1", type=float, default=None); ap.add_argument("--expect", type=float)
    a = ap.parse_args()
    x, fs = load(a.wav)
    seg = x[int(a.t0 * fs): int(a.t1 * fs) if a.t1 else None]
    f, clar = f0(seg, fs)
    S = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))); fr = np.fft.rfftfreq(len(seg), 1 / fs)
    cent = (S * fr).sum() / S.sum()
    msg = f"f0 {f:7.2f} Hz (clarity {clar:.2f})  rms {20*np.log10(np.sqrt((seg**2).mean())+1e-9):6.1f} dBFS  peak {np.abs(seg).max():.3f}  centroid {cent:6.0f} Hz"
    if a.expect:
        msg += f"  {1200*np.log2(f/a.expect):+6.1f} cents vs {a.expect}"
    print(msg)

if __name__ == "__main__":
    main()

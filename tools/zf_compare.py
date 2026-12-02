#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare a reference recording with an engine render: long-term spectrum (1/3 octave, level-
matched), spectral flatness and the fluctuation of the level (how 'alive' the sound is).
    .venv/bin/python tools/zf_compare.py REF.wav OURS.wav [--ref-from S --ref-to S] [--png OUT]"""
import argparse, wave, numpy as np

def load(p):
    w = wave.open(p); n = w.getnchannels()
    x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).reshape(-1, n).astype(float).mean(1) / 32768
    return x, w.getframerate()

def bands(x, fs):
    n = 8192; hop = n // 2; win = np.hanning(n); P = 0; k = 0
    for i in range(0, len(x) - n, hop):
        seg = x[i:i+n]
        if np.sqrt((seg**2).mean()) < 1e-3: continue          # skip silence
        P = P + np.abs(np.fft.rfft(seg * win))**2; k += 1
    P /= max(k, 1); f = np.fft.rfftfreq(n, 1/fs)
    cs = 100 * 2 ** (np.arange(0, 22) / 3)                     # 1/3-octave centres 100 Hz..~13 kHz
    L = np.array([10*np.log10(P[(f >= c/2**(1/6)) & (f < c*2**(1/6))].sum() + 1e-20) for c in cs])
    return cs, L

def alive(x, fs):
    """the level's fluctuation 2-30 Hz (amplitude modulation), relative, and the spectral flatness above 3 kHz"""
    hop = int(fs * 0.005); e = np.sqrt(np.convolve(x**2, np.ones(hop)/hop, 'same'))[::hop]
    e = e[e > 0.1 * e.max()]
    E = np.abs(np.fft.rfft((e - e.mean()) * np.hanning(len(e))))**2; fe = np.fft.rfftfreq(len(e), 0.005)
    am = np.sqrt(E[(fe > 2) & (fe < 30)].sum() / max(E[fe > 0].sum(), 1e-20))
    n = 4096; S = np.abs(np.fft.rfft(x[len(x)//2:len(x)//2+n] * np.hanning(n))) + 1e-12; f = np.fft.rfftfreq(n, 1/fs)
    h = S[f > 3000]; flat = np.exp(np.log(h).mean()) / h.mean()
    return am, flat

ap = argparse.ArgumentParser(); ap.add_argument("ref"); ap.add_argument("ours")
ap.add_argument("--ref-from", type=float, default=0); ap.add_argument("--ref-to", type=float)
ap.add_argument("--png")
a = ap.parse_args()
r, fr = load(a.ref); r = r[int(a.ref_from*fr): int(a.ref_to*fr) if a.ref_to else None]
o, fo = load(a.ours)
cs, Lr = bands(r, fr); _, Lo = bands(o, fo)
ref_lvl = Lr[(cs > 300) & (cs < 2000)].mean(); our_lvl = Lo[(cs > 300) & (cs < 2000)].mean()
Lr -= ref_lvl; Lo -= our_lvl
print("band Hz   ref dB   ours dB   ours-ref")
for c, x, y in zip(cs, Lr, Lo):
    print(f"{c:7.0f}  {x:7.1f}  {y:8.1f}  {y-x:+8.1f}")
for name, x in (("ref", r), ("ours", o)):
    am, fl = alive(x, fr)
    print(f"{name}: level fluctuation 2-30 Hz {am:.3f}   spectral flatness >3 kHz {fl:.3f} (1 = noise, 0 = pure tones)")
if a.png:
    import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
    plt.figure(figsize=(9, 4)); plt.semilogx(cs, Lr, "o-", label="reference"); plt.semilogx(cs, Lo, "o-", label="Zanfoña")
    plt.xlabel("Hz (1/3 octave)"); plt.ylabel("dB (matched 300-2000 Hz)"); plt.grid(True, which="both", alpha=.3); plt.legend()
    plt.tight_layout(); plt.savefig(a.png, dpi=110)

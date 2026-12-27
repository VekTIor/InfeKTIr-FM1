#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""compare.py SET_DIR REF.wav NAME=X.wav [NAME=Y.wav ..]: each test read the same way in every recording, the distance
to REF by group and by test. Readings: spectra in third octaves (dB, the reference's quiet bands left out), levels over
time (dB), the pitch contour (cents) and the filter peak over time. One gain (the first saw's level) and one time offset
(the first sine's start) for each whole recording."""
import json, sys
import numpy as np, soundfile as sf
from scipy import signal
S = sys.argv[1]; J = json.load(open(S + '/set.json')); T = J['tests']
class Rec:
    def __init__(s, p):
        s.x, s.fs = sf.read(p, always_2d=True); t = T[0]['t']; m = np.abs(s.x[int((t - .3) * s.fs):int((t + .6) * s.fs)]).max(1)
        s.off = np.argmax(m > .05 * m.max()) / s.fs - .3
        s.g = 1.; q = s.cut(T[1], .3, 1.3); s.g = .1 / max(1e-9, np.sqrt((q ** 2).mean()))
    def cut(s, t, a, b):
        i = int((t['t'] + s.off + a) * s.fs); n = int((b - a) * s.fs); q = s.x[max(i, 0):i + n] * s.g
        return np.pad(q, ((0, n - len(q)), (0, 0)))
C = 1000 * 2 ** (np.arange(-14, 13) / 3)
def spec(r, t, a, b):
    x = r.cut(t, a, b); f, P = signal.welch(x, r.fs, 'hann', min(8192, len(x)), axis=0); P = P.sum(1); d = f[1]
    return 10 * np.log10(np.array([P[(f >= c / 2 ** (1 / 6)) & (f < c * 2 ** (1 / 6))].sum() * d for c in C]) + 1e-11)
def level(r, t, step=.02):
    x = r.cut(t, 0, t['len']); n = int(step * r.fs); k = len(x) // n; return 10 * np.log10((x[:k * n].reshape(k, -1) ** 2).mean(1) + 1e-10)
def pitch(r, t, step=.005):
    x = r.cut(t, 0, t['ev'][0][3]).mean(1); f0 = 440 * 2 ** ((t['ev'][0][1] - 69) / 12)
    p = np.unwrap(np.angle(signal.hilbert(x))); n = int(step * r.fs); k = (len(p) - 1) // n
    f = (p[n:k * n + 1:n] - p[:(k - 1) * n + 1:n][:k]) * r.fs / n / 2 / np.pi; return 1200 * np.log2(np.maximum(f, 20) / f0)[6:-4]
def peak(r, t, step=.05):
    out = []
    for a in np.arange(.1, t['ev'][0][3] - .1, step):
        x = r.cut(t, a, a + .1).mean(1); f, P = signal.welch(x, r.fs, 'hann', len(x) // 2); q = (f > 60) & (f < 16000); out.append(12 * np.log2(f[q][np.argmax(P[q])] / 1000) * 100)
    return np.array(out)
def contour_d(a, b, lag):            # rms after the best small time shift (the systems' own latency)
    n = min(len(a), len(b)); best = 1e9
    for k in range(-lag, lag + 1):
        u, v = a[max(0, k):n + min(0, k)], b[max(0, -k):n + min(0, -k)]; best = min(best, float(np.sqrt(np.mean((u - v) ** 2))))
    return best
def spec_d(a, b): q = a > a.max() - 60; return float(np.sqrt(np.mean((np.maximum(b[q], a.max() - 80) - a[q]) ** 2)))
def lev_d(a, b): f = a.max() - 70; return contour_d(np.maximum(a, f), np.maximum(b, f), 1)
def read(r, t):
    g, h = t['group'], t['ev'][0][3]
    if g == 'ref': return spec(r, t, .2, h)
    if g in ('noise', 'noise fm', 'lfo 3 pulse width'): return spec(r, t, .3, h)
    if g in ('analog filter', 'velocity filter 2', 'velocity amp'): return spec(r, t, .2, h)
    if g in ('envelope', 'delay', 'reverb'): return level(r, t)
    if g == 'lfo cutoff': return peak(r, t)
    if t['name'].startswith('LFO 3'): return np.sort(pitch(r, t))       # (LFO 3 runs free: how far, not when)
    return pitch(r, t)
def dist(t, a, b):
    g = t['group']
    if g in ('envelope', 'delay', 'reverb'): return lev_d(a, b)
    if g == 'lfo cutoff': return contour_d(a, b, 1)
    if g.startswith('lfo') and g != 'lfo 3 pulse width': return contour_d(a, b, 0 if t['name'].startswith('LFO 3') else 4)
    return spec_d(a, b)
UNIT = lambda g: 'cents' if g.startswith('lfo') and g != 'lfo 3 pulse width' else 'dB'
if __name__ == '__main__':
    R = Rec(sys.argv[2]); X = {a.split('=')[0]: Rec(a.split('=', 1)[1]) for a in sys.argv[3:]}; G = {}
    print('start offset s:', round(R.off, 4), {n: round(r.off, 4) for n, r in X.items()})
    for t in T:
        a = read(R, t); d = {n: dist(t, a, read(r, t)) for n, r in X.items() if not (t.get('ours_only') and n == 'his')}; G.setdefault(t['group'], []).append((t['name'], d))
    for g, v in G.items():
        print(f"\n{g} ({UNIT(g)})  " + '  '.join(f"{n}: mean {np.mean([d[n] for _, d in v if n in d] or [np.nan]):.2f} worst {np.max([d[n] for _, d in v if n in d] or [np.nan]):.2f}" for n in X))
        if '-v' in sys.argv or len(v) <= 80:
            for nm, d in sorted(v, key=lambda q: -max(q[1].values() or [0]))[:12]: print('   ', nm.ljust(30), '  '.join(f'{n} {q:.2f}' for n, q in d.items()))

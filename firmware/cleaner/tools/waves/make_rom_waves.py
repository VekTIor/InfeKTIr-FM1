#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# InfeKTIr-FM1: engine/sy_rom_waves.h from two sets of measured harmonics (recordings of the reference's audio output:
# nothing of its firmware). make_rom_waves.py WAVES.npz OUT.h
#   WAVES.npz: "c2" .. "c63" the classic digital waves, "TT_k" frame k of table TT: complex harmonics 1.. (cosine phase, the
#   wave's start at 0), as amplitudes in the engine's own scale
# A record: bits, the low ones first: 8 the last harmonic, 8 the gain (-0.25 dB a step), 8 and 8 the ceilings of the harmonics
# 33-64 and 65-127 (-0.5 dB a step); then for each harmonic a bit, 1: its level and its phase follow: 7 (0.5 dB a step under the
# top) and 5, 6 (1 dB under the ceiling) and 4, 5 (2 dB) and 2 bits. Records start at even bytes
#   EDGES.npy (optional, third; edges.py): each frame's jumps (place in turns, height as the saw's that falls as far, share left):
#   ROM_EN how many a frame has, ROM_ED three bytes each: the place in 12 bits, the height's sign, 7 bits of 0.5 dB under ROM_EH
import sys, numpy as np
Z = np.load(sys.argv[1]); D = np.load(sys.argv[3], allow_pickle=True).item() if len(sys.argv) > 3 else {}; CAP = 48; FLOOR = np.r_[[-60.] * 32, [-54.] * 32, [-48.] * 63]   # (what is under these, dB from the top, is left out)
def rec(c):
    c = np.asarray(c)[:127]; a = abs(c); top = a.max(); L = 20 * np.log10(np.maximum(a / top, 1e-9)); P = (np.angle(c) / 2 / np.pi + .25) % 1
    keep = L > FLOOR[:len(L)]; last = int(np.where(keep)[0].max()) + 1; g = int(round(np.clip(-20 * np.log10(top) / .25, 0, 255)))
    ce = [int(np.clip(np.floor(-(L[s].max() if len(L[s]) else -127) / .5), 0, 255)) for s in (slice(32, 64), slice(64, 127))]
    acc = nb = 0; o = bytearray()
    def put(v, n):
        nonlocal acc, nb
        acc |= int(v) << nb; nb += n
        while nb >= 8: o.append(acc & 255); acc >>= 8; nb -= 8
    for v in (last, g, *ce): put(v, 8)
    for n in range(1, last + 1):
        l, p = L[n - 1], P[n - 1]
        if n <= 32: q, w, pb = 127 + round(l / .5), 7, 5
        elif n <= 64: q, w, pb = 63 + round(l + ce[0] * .5), 6, 4
        else: q, w, pb = 31 + round((l + ce[1] * .5) / 2), 5, 2
        if not keep[n - 1] or q < 0: put(0, 1); continue
        put(1, 1); put(min(q, (1 << w) - 1), w); put(round(p * (1 << pb)) % (1 << pb), pb)
    if nb: o.append(acc & 255)
    if len(o) & 1: o.append(0)
    return bytes(o)
R = [rec(Z[f'c{k}']) for k in range(2, 64)]; ek = []; first = []; num = []; tot = 0
for t in range(100):
    n = sum(1 for k in Z.files if k.split('_')[0] == str(t)) if t else 1
    idx = [round(j * (n - 1) / (min(n, CAP) - 1)) for j in range(min(n, CAP))] if n > 1 else [0, 0]
    first.append(tot); num.append(len(idx)); tot += len(idx); R += [rec(Z[f'{t}_{k}']) for k in idx]; ek += [f'{t}_{k}' for k in idx]
EH = max([abs(h).max() for _, h, _ in D.values() if len(h)] or [1.]); en = []; ed = bytearray()
for k in ek:
    P, h, _ = D.get(k, ((), (), 0)); q = [(int(round(a * 4096)) % 4096, int(round(-2 * 20 * np.log10(abs(b) / EH))), b < 0) for a, b in zip(P, h)]; q = [x for x in q if x[1] < 128]
    en.append(len(q))
    for a, l, g in q: ed += bytes([a & 255, a >> 8 | (8 if g else 0) << 4, l])
off = [0]
for x in R: off.append(off[-1] + len(x) // 2)
assert off[-1] < 65536
W = lambda v: ''.join(('\n    ' if i % 24 == 0 else '') + f'{x},' for i, x in enumerate(v))
open(sys.argv[2], 'w').write(f'''/* SPDX-License-Identifier: GPL-3.0-only */
/* made by tools/waves/make_rom_waves.py (the format there): the classic digital waves 2 .. 63 and the 100 tables' frames.
 * {len(R)} waves, {2 * off[-1]} bytes */
#define SY_ROM_TABLES 100
static const uint16_t ROM_FIRST[SY_ROM_TABLES] = {{{W(first)}}};   /* a table's first frame (behind the 62 waves) */
static const uint8_t ROM_NUM[SY_ROM_TABLES] = {{{W(num)}}};   /* and how many it has */
#define SY_ROM_FRAMES {tot}
static const uint16_t ROM_OFF[{len(off)}] = {{{W(off)}}};   /* the records' starts / 2 */
static const uint8_t ROM_REC[{2 * off[-1]}] = {{{W(b''.join(R))}}};
#define ROM_EH {EH:.6f}f                /* the highest jump */
static const uint8_t ROM_EN[SY_ROM_FRAMES] = {{{W(en)}}};   /* a frame's jumps */
static const uint8_t ROM_ED[{max(len(ed), 1)}] = {{{W(ed)}}};
''')
print(len(R), 'waves', 2 * off[-1], 'bytes; most frames', max(num))

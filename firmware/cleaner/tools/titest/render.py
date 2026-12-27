#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""render.py ENGINE RAW_DIR SET_DIR OUT.wav: the set through a host engine on titest.mid's timeline (46,875 Hz, 24 bit)"""
import json, pathlib, subprocess, sys, tempfile, wave
import numpy as np
from concurrent.futures import ThreadPoolExecutor
E, R, S, O = sys.argv[1:]; J = json.load(open(S + '/set.json')); FS, BL, PRE = 46875, 128, 40
out = np.zeros((int((J['length'] + 1) * FS), 2), np.int32)
def one(x):
    ev = sorted([(s, 'on', k, v) for s, k, v, h in x['ev']] + [(s + h, 'off', k, 0) for s, k, v, h in x['ev']]); n = 0; a = ['run', str(PRE)]
    for s, c, k, v in ev + [(x['len'], '', 0, 0)]:
        q = round(s * FS / BL)
        if q > n: a += ['run', str(q - n)]; n = q
        if c: a += [c, str(k)] + ([str(v)] if c == 'on' else [])
    with tempfile.NamedTemporaryFile(suffix='.wav') as t:
        cb=x.get('c') or {}; pre=['arpuser', ','.join(str(cb.get(str(127+i),0)) for i in range(97))] if '127' in cb else []
        subprocess.run([E, t.name] + pre + ['preset', f"{R}/{x['id']:03d}.raw"] + a, check=True, capture_output=True)
        w = wave.open(t.name); b = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    v = ((b[:, 0] | b[:, 1] << 8 | b[:, 2] << 16) << 8 >> 8).reshape(-1, 2)[PRE * BL:]
    i = int(round(x['t'] * FS)); out[i:i + len(v)] = v
with ThreadPoolExecutor(2) as ex: list(ex.map(one, J['tests']))
b = out.reshape(-1); d = np.stack([b & 255, b >> 8 & 255, b >> 16 & 255], 1).astype(np.uint8).tobytes()
w = wave.open(O, 'wb'); w.setnchannels(2); w.setsampwidth(3); w.setframerate(FS); w.writeframes(d); w.close(); print(O, 'peak', abs(out).max() / 2**23)

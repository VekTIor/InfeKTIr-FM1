# do a note's unison voices start in step (osc init phase on)? detune 0: the level against one voice says it (1.0.26)
_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
t('ref', 'sine first'); t('ref', 'saw first', {17: 64}); E4 = tuple((s * .62, 48, 100, .45) for s in range(5))
SW = {17: 64, 36: 40}; O2 = {22: 64, 33: 64}
def pair(nm, d, us=(3,), iph=1, e={}, base=None):
    for u in (0,) + tuple(us): t('step', f'{nm} | {u + 1}', {**d, 128 + 35: iph}, {248: u, 249: 0, 250: 0, **e}, ev=E4, tail=.15, **({'base': base} if base else {}))
pair('saw', SW, (1, 2, 3, 4, 5, 7)); pair('saw, init 0', SW, (3, 7), 0); pair('saw, init 48', SW)
pair('saw, spread 64', SW, (3,), 1, {250: 64}); pair('saw, spread 127', SW, (3,), 1, {250: 127})
pair('two saws', {**SW, **O2}, (3, 6)); pair('two saws, sync', {**SW, **O2, 28: 1, 25: 71}, (3, 6)); pair('two saws, fm', {**SW, **O2, 27: 40}, (3, 6))
pair('two saws, sub', {**SW, **O2, 34: 100}); pair('two saws, noise', {**SW, **O2, 37: 20}); pair('two saws, ring', {**SW, **O2, 38: 60, 25: 71})
pair('two saws, osc 3', {**SW, **O2, 169: 2}); pair('two waves', {17: 0, 19: 20, 22: 0, 24: 30, 33: 64, 36: 40}); pair('two pulses', {**SW, 17: 127, 18: 30, 22: 127, 33: 64})
for m in (1, 2, 3): pair(f'saw, filter 1 mode {m}', {**SW, 51: m, 40: 40 if m == 1 else 64})
pair('saw, filter 2', {**SW, 52: 0, 41: 60, 43: 40, 53: 0}); pair('saw, analog', {**SW, 51: 4}, (1, 3, 6)); pair('saw, saturation', {**SW, 49: 3})
for n in (25, 75, 93, 14, 96, 126):
    a, c = P(n); u = c[248]
    if u: pair(f'patch {n}', {112: 0, 113: 0, 225: 0, 228: 0, 229: 0, 103: 0, 105: 0, 213: 0}, (u,), a[163], {1: 0, 2: 0, 19: 0, 20: 0, 26: 0}, (a, c))
t('ref', 'sine last')

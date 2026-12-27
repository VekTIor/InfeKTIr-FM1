# which part of a patch takes its unison voices out of step: a group of its settings put back to the bare patch's (1.0.26)
_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
t('ref', 'sine first'); t('ref', 'saw first', {17: 64}); E4 = tuple((s * .62, 48, 100, .45) for s in range(4))
NA = [N.get(i, v) for i, v in enumerate(INIT)]
G = {'nothing': [], 'porta..10': range(1, 17), 'osc 17-39': range(17, 40), 'filters 40-53': range(40, 54), 'envelopes 54-63': range(54, 64), 'lfo 64-90': range(64, 91), 'amp uni 91-111': [i for i in range(91, 112) if i not in (97,)],
     'fx 112-127': range(112, 128), 'B 0-31': range(128, 160), 'B 32-63': [i for i in range(160, 192) if i != 163], 'matrix B 64-111': range(192, 240), 'B 122-127': range(250, 256)}
for n in (25, 93, 75):
    a, c = P(n); u = c[248]; D = {112: 0, 113: 0, 225: 0, 228: 0, 229: 0, 103: 0, 105: 0, 213: 0}; E = {1: 0, 2: 0, 19: 0, 20: 0, 26: 0, 249: 0, 250: 0}
    for nm, r in G.items():
        d = {**D, **{i: NA[i] for i in r}, 63: 4}
        for q in (0, u): t('grp', f'patch {n} without {nm} | {q + 1}', d, {**E, 248: q}, ev=E4, tail=.15, base=(a, c))
    for q in (0, u): t('grp', f'patch {n} without block 2 | {q + 1}', D, {**{i: C0[i] for i in range(256)}, 248: q, 249: 0, 250: 0}, ev=E4, tail=.15, base=(a, c))
    for q in (0, u): t('grp', f'patch {n} bare, its block 2 | {q + 1}', {17: 64, 163: 1}, {**{i: c[i] for i in range(256)}, **E, 248: q}, ev=E4, tail=.15)
t('ref', 'sine last')

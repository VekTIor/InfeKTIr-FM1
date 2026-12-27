# 32 and 8 with the osc init phase fixed: no chance left in the level (1.0.26)
_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
t('ref', 'sine first'); t('ref', 'saw first', {17: 64}); I = 163
DR = {225: 0, 220: 64, 223: 64, 224: 64, 213: 0, 112: 0, 113: 0, 228: 0, 229: 0, 103: 0, 105: 0}
N3 = tuple((s * 1.3, 48, 100, .9) for s in range(3)); C3 = tuple((s * 1.3, k, 100, .9) for s in range(3) for k in (60, 64, 67))
for n in (32, 8):
    a, c = P(n)
    for ph in (1, 32, 64, 96):
        for nm, d in (('as it is', {}), ('dry', DR)): t(f'patch {n}', f'init {ph} {nm} | note', {**d, I: ph}, ev=N3, base=(a, c)); t(f'patch {n}', f'init {ph} {nm} | chord', {**d, I: ph}, ev=C3, base=(a, c))
a, c = P(8); OP = {40: 127, 41: 127, 42: 0, 43: 0, 44: 0, 45: 0, 51: 0, 52: 0, 53: 0}
for u in (0, 1, 3, 7):
    for nm, d in (('dry', DR), ('dry open', {**DR, **OP}), ('dry filter 1 only', {**DR, 41: 127, 43: 0, 45: 0}), ('dry filter 1 mode 0', {**DR, 51: 0})): t('patch 8', f'voices {u + 1} {nm} | chord', {**d, I: 64}, {248: u}, ev=C3, base=(a, c))
for cu in (0, 8, 16, 24, 32, 48): t('analog low', f'mode 4 cut {cu}', {17: 64, 51: 4, 40: cu, 42: 11}, ev=((0, 48, 100, .8),), tail=.2); t('analog low', f'mode 0 cut {cu}', {17: 64, 51: 0, 40: cu, 42: 11}, ev=((0, 48, 100, .8),), tail=.2)
t('ref', 'sine last')

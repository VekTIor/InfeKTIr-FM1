# patch 8's delay, reverb and filter bank one at a time; the delay types as it sets them, on a saw (1.0.26)
_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
t('ref', 'sine first'); t('ref', 'saw first', {17: 64}); I = 163
a, c = P(8); C3 = tuple((s * 1.3, k, 100, .9) for s in range(4) for k in (60, 64, 67)); N3 = tuple((s * 1.3, 48, 100, .9) for s in range(4))
DR = {225: 0, 220: 64, 223: 64, 224: 64, 213: 0, 112: 0, 113: 0, 228: 0, 229: 0, 103: 0, 105: 0}; DC = {1: 0, 2: 0, 19: 0, 20: 0, 26: 0}
D8 = {i: a[i] for i in range(112, 120)}; DR2 = {k: v for k, v in DR.items() if k not in (112, 113)}
for nm, d, e in (('as it is', {}, {}), ('no delay', {112: 0, 113: 0}, {}), ('no reverb', {}, {1: 0, 2: 0}), ('no filter bank', {}, {19: 0, 20: 0}), ('no distortion', {228: 0, 229: 0}, {}),
                 ('dry', DR, DC), ('dry and delay', DR2, DC), ('dry and reverb', DR, {19: 0, 20: 0, 26: 0}), ('dry and filter bank', DR, {1: 0, 2: 0, 26: 0}), ('dry and distortion', {**{k: v for k, v in DR.items() if k not in (228, 229)}}, DC)):
    t('patch 8', nm + ' | note', {**d, I: 64}, {**e, 248: 3}, ev=N3, base=(a, c), tail=2.5); t('patch 8', nm + ' | chord', {**d, I: 64}, {**e, 248: 3}, ev=C3, base=(a, c), tail=2.5)
SW = {17: 64}
for nm, d, e in (('dry', {}, {}), ('delay of 8', D8, {}), ('reverb of 8', {}, {i: c[i] for i in range(1, 10)}), ('filter bank of 8', {}, {i: c[i] for i in range(19, 26)})): t('saw', nm, {**SW, **d}, e, ev=((0, 48, 100, 2.),), tail=2.5)
t('ref', 'sine last')

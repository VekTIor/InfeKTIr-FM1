_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
NT, CH = ((0, 48, 100, 1.4),), tuple((0, k, 100, 1.4) for k in (60, 64, 67)); SAW = {17: 64}
t('ref', 'sine first'); t('ref', 'saw first', SAW)
K = [36, 43, 48, 41, 36, 48, 43, 39] * 2
for n in (102, 96, 8, 17, 112, 89, 106, 90):
    b = P(n)
    t('fast', f'patch {n} low note', ev=((0, 36, 120, 1.),), tail=.8, base=b)
    t('fast', f'patch {n} fast single', ev=[(i * .09, k, 120, .07) for i, k in enumerate(K)], tail=.8, base=b)
    t('fast', f'patch {n} fast overlap', ev=[(i * .09, k, 120, .3) for i, k in enumerate(K)], tail=.8, base=b)
    t('fast', f'patch {n} handful', ev=[(i * .01, k, 120, 1.) for i, k in enumerate((36, 40, 43, 48, 52))], tail=.8, base=b)
    for v in (40, 80, 127): t('fast', f'patch {n} velocity {v}', ev=((0, 48, v, .8),), tail=.6, base=b)
t('ref', 'sine last')

# the loud patches, several takes each, one part off at a time (1.0.26); soundset.mid: the owner's, not in the repository
_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
t('ref', 'sine first'); t('ref', 'saw first', {17: 64})
EV = ((0, 48, 100, .9), (1.3, 48, 100, .9), (2.6, 48, 100, .9)) + tuple((s, k, 100, .9) for s in (3.9, 5.2) for k in (60, 64, 67))
for n in (8, 70, 96, 76, 32, 103, 93, 108, 75, 14, 126, 25):
    a, c = P(n); DRY = ({112: 0, 113: 0, 225: 0, 220: 64, 223: 64, 224: 64, 228: 0, 229: 0, 103: 0, 105: 0, 128 + 85: 0}, {1: 0, 2: 0, 19: 0, 20: 0, 26: 0})
    V = [('as it is', {}, {}), ('dry', *DRY)] + [('dry, ' + nm, {**DRY[0], **d}, {**DRY[1], **e}) for nm, d, e in (
        ('no unison', {97: 0}, {}), ('no saturation', {49: 0}, {}), ('filters open', {40: 127, 41: 127, 42: 0, 43: 0, 44: 64 if 0 else 0, 45: 0, 51: 0, 52: 0, 53: 0}, {}),
        ('no sub noise ring', {34: 0, 37: 0, 38: 0}, {}), ('osc 1 alone', {33: 0, 34: 0, 37: 0, 38: 0, 169: 0}, {}), ('osc 2 alone', {33: 127, 34: 0, 37: 0, 38: 0, 169: 0}, {}),
        ('no lfo, matrix', {**{i: 64 for i in (74, 75, 76, 77, 78, 86, 87, 88, 89, 90)}, 140: 0, **{128 + i: 64 for i in (66, 69, 71, 74, 76, 78, 80, 82)}}, {}))]
    for nm, d, e in V: t(f'patch {n}', nm, d, e, base=(a, c), ev=EV, tail=.4)
for s, k in ((35, 48), (35, 72), (80, 48), (80, 72)): t('portamento', f'time {s} key {k}', {17: 64, 5: s}, ev=((0, k, 100, 1.2),))
t('ref', 'sine last')

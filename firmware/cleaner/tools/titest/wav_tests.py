# every spectral wave alone and half mixed with the saw (level, the sign against the saw); loud patches with one voice a note (1.0.26)
_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
t('ref', 'sine first'); t('ref', 'saw first', {17: 64}); E1 = ((0, 48, 100, .6),)
for w in range(64):
    t('wave', f'{w}', {33: 127, 22: 0, 24: w}, ev=E1, tail=.15); t('half', f'{w}', {33: 127, 22: 32, 24: w}, ev=E1, tail=.15)
EV = tuple((s, 48, 100, .9) for s in (0, 1.3, 2.6)) + tuple((s, k, 100, .9) for s in (3.9, 5.2) for k in (60, 64, 67))
for n in (8, 70, 25, 75, 93, 96, 14, 126):
    a, c = P(n); D = {112: 0, 113: 0, 225: 0, 220: 64, 223: 64, 224: 64, 228: 0, 229: 0, 103: 0, 105: 0, 128 + 85: 0}; E = {1: 0, 2: 0, 19: 0, 20: 0, 26: 0}
    for nm, d, e in (('dry, one voice', {97: 0}, {248: 0}), ('dry, one voice, filters open', {97: 0, 40: 127, 41: 127, 42: 0, 43: 0, 44: 0, 45: 0, 51: 0, 52: 0, 53: 0}, {248: 0}), ('dry, one voice, osc 2 alone', {97: 0, 33: 127, 34: 0, 37: 0, 38: 0, 169: 0}, {248: 0})):
        t(f'patch {n}', nm, {**D, **d}, {**E, **e}, base=(a, c), ev=EV, tail=.4)
t('ref', 'sine last')

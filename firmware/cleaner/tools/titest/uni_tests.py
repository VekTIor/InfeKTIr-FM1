_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
NT, CH = ((0, 48, 100, 1.4),), tuple((0, k, 100, 1.4) for k in (60, 64, 67)); SAW = {17: 64}
t('ref', 'sine first'); t('ref', 'saw first', SAW)
def both(g, n, a, c, **k): t(g, n + ' note', a, c, ev=NT, tail=.5, **k); t(g, n + ' chord', a, c, ev=CH, tail=.5, **k)
for u in range(8): both('saw unison', f'voices {u + 1} detune 48', SAW, {248: u, 249: 48, 250: 64})
for u in (3, 7):
    for d in (0, 16, 127): both('saw unison', f'voices {u + 1} detune {d}', SAW, {248: u, 249: d, 250: 64})
for u in (0, 1, 3, 5, 7): both('two oscillators unison', f'voices {u + 1}', {**SAW, 22: 64, 26: 20, 33: 64, 34: 64}, {248: u, 249: 48, 250: 64})
for u in (0, 1, 3, 5, 7): both('analog filter unison', f'voices {u + 1}', {**SAW, 51: 4, 40: 70, 42: 20}, {248: u, 249: 48, 250: 64})
for u in (0, 1, 3, 5, 7): both('loud unison', f'voices {u + 1} osc vol 127', {**SAW, 36: 127, 91: 127}, {248: u, 249: 48, 250: 64})
for n in (8, 34, 106, 90, 76):
    a, c = P(n); q = 'patch %d ' % n
    both('patches', q + 'as it is', {}, {}, base=(a, c))
    for u in (0, 1, 3, 5): both('patches', q + f'voices {u + 1}', {}, {248: u}, base=(a, c))
    for nm, da, dc in (('no distortion', {228: 0, 229: 0}, {}), ('no character', {225: 0}, {26: 0}), ('flat eq', {220: 64, 223: 64, 224: 64}, {}), ('no ring', {50: 0}, {}), ('no sub', {34: 0}, {}), ('no osc 3', {169: 0}, {}),
                       ('no filter bank', {}, {19: 0, 20: 0}), ('no delay reverb', {112: 0, 113: 0}, {1: 0, 2: 0}), ('no saturation', {49: 0}, {}), ('plain filter', {51: 0, 52: 0, 40: 127, 41: 127, 42: 0, 43: 0}, {}),
                       ('no matrix', {128 + 64: 0, 128 + 67: 0, 128 + 72: 0, 128 + 103: 0, 128 + 106: 0, 128 + 109: 0}, {})): both('patches', q + nm, da, dc, base=(a, c))
t('ref', 'sine last')

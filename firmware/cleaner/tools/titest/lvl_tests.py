_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
NT, CH = ((0, 48, 100, 1.4),), tuple((0, k, 100, 1.4) for k in (60, 64, 67)); SAW = {17: 64}
t('ref', 'sine first'); t('ref', 'saw first', SAW)
def both(g, n, a, c, **k): t(g, n + ' note', a, c, ev=NT, tail=.5, **k); t(g, n + ' chord', a, c, ev=CH, tail=.5, **k)

H = lambda n: tuple((0, k, 100, 1.) for k in (48, 55, 60, 64, 67, 72)[:n])
def lv(g, n, a, c={}):                    # one input level after another: 1, 3 and 6 notes, and 6 with the osc volume up
    for k in (1, 3, 6): t(g, f'{n} notes {k}', {**SAW, **a}, c, ev=H(k), tail=.35)
    t(g, f'{n} notes 6 hot', {**SAW, 36: 110, **a}, c, ev=H(6), tail=.35)
lv('plain', 'plain', {})
for i in (40, 80, 127):
    for tu in (0, 32, 60, 100, 127): lv('boost', f'intensity {i} tune {tu}', {B + 97: i, B + 98: tu})
for nm, d in (('mid 101 high 103', {B + 92: 101, B + 96: 103}), ('mid 120 high 127', {B + 92: 120, B + 96: 127}), ('low 99', {B + 95: 99}), ('high 127', {B + 96: 127}), ('mid 127', {B + 92: 127})):
    lv('eq', nm, d); lv('eq and boost', nm, {**d, B + 97: 127, B + 98: 32})
for sa in range(1, 15): lv('saturation', f'type {sa}', {49: sa})
for sa in (1, 3, 8): lv('saturation, sub and ring', f'type {sa}', {49: sa, 22: 64, 28: 1, 33: 64, 34: 127, 50: 100})
lv('saturation, sub and ring', 'type 0', {22: 64, 28: 1, 33: 64, 34: 127, 50: 100})
for v in (40, 80, 110, 127): lv('patch volume', f'volume {v}', {91: v})
for n in (32, 40, 70, 96, 103, 90):
    a, c = P(n); q = 'patch %d ' % n
    both('patches', q + 'as it is', {}, {}, base=(a, c))
    for nm, da, dc in (('no boost', {225: 0}, {26: 0}), ('flat eq', {220: 64, 223: 64, 224: 64}, {}), ('no boost, flat eq', {225: 0, 220: 64, 223: 64, 224: 64}, {26: 0}), ('no distortion', {228: 0, 229: 0}, {}), ('no saturation', {49: 0}, {}),
                       ('no chorus phaser', {103: 0, 105: 0, 128 + 85: 0}, {}), ('no sub ring', {34: 0, 50: 0}, {}), ('dry', {112: 0, 113: 0, 225: 0, 220: 64, 223: 64, 224: 64, 228: 0, 229: 0, 103: 0, 105: 0, 128 + 85: 0}, {1: 0, 2: 0, 19: 0, 20: 0, 26: 0})): both('patches', q + nm, da, dc, base=(a, c))
t('ref', 'sine last')

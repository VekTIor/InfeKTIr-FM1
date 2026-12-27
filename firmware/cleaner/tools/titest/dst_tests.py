_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
NT, CH = ((0, 48, 100, 1.4),), tuple((0, k, 100, 1.4) for k in (60, 64, 67)); SAW = {17: 64}
t('ref', 'sine first'); t('ref', 'saw first', SAW)
def both(g, n, a, c, **k): t(g, n + ' note', a, c, ev=NT, tail=.5, **k); t(g, n + ' chord', a, c, ev=CH, tail=.5, **k)


H = lambda n: tuple((0, k, 100, .9) for k in (48, 55, 60, 64, 67, 72)[:n])
def two(g, n, a, c={}):
    for k in (1, 6): t(g, f'{n} notes {k}', {**SAW, **a}, c, ev=H(k), tail=.3)
two('plain', 'plain', {})
for ty in range(1, 26):
    for i in (0, 32, 64, 127): two('distortion', f'type {ty} intensity {i}', {B + 100: ty, B + 101: i}, {72: 127})
    two('distortion mix 48', f'type {ty} intensity 48', {B + 100: ty, B + 101: 48}, {72: 48})
    two('distortion mix 0', f'type {ty} intensity 48', {B + 100: ty, B + 101: 48}, {72: 0})
t('ref', 'sine last')

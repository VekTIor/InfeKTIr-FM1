# the phaser with feedback (noise, a saw), patch 8's effects one off at a time, many takes of 32, unison with the init phase off (1.0.26)
_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
t('ref', 'sine first'); t('ref', 'saw first', {17: 64}); NZ = {36: 0, 37: 100}; L4 = ((0, 60, 100, 4.),)
def ph(nm, st=5, mix=127, rate=0, depth=0, freq=81, fb=64, spr=0, src=NZ, ev=L4): t('phaser', nm, {**src, 212: st, 213: mix, 214: rate, 215: depth, 216: freq, 217: fb, 218: spr}, ev=ev)
t('phaser', 'noise alone', NZ, ev=L4)
for f in (0, 32, 64, 80, 96, 104, 112, 127): ph(f'feedback {f}', fb=f)
for m in (32, 64, 96): ph(f'mix {m} feedback 104', mix=m, fb=104)
for s in range(6): ph(f'stages {s} feedback 104', st=s, fb=104)
for f in (40, 64, 100): ph(f'freq {f} feedback 104', freq=f, fb=104)
ph('as patch 8', rate=63, depth=58, freq=81, fb=104, spr=29, ev=((0, 60, 100, 9.),))
SW = {17: 64, 36: 40}
for k in (36, 48, 60, 72): t('phaser saw', f'key {k} dry', SW, ev=((0, k, 100, 5.),)); ph(f'key {k} as patch 8', rate=63, depth=58, freq=81, fb=104, spr=29, src=SW, ev=((0, k, 100, 5.),)); T[-1]['group'] = 'phaser saw'
N6 = tuple((s * 1.3, 48, 100, .9) for s in range(6)); C6 = tuple((s * 1.3, k, 100, .9) for s in range(6) for k in (60, 64, 67))
a, c = P(8)
for nm, d in (('as it is', {}), ('no phaser', {213: 0}), ('no boost', {225: 0}), ('flat eq', {220: 64, 223: 64, 224: 64}), ('no phaser, boost, eq', {213: 0, 225: 0, 220: 64, 223: 64, 224: 64})):
    t('patch 8', nm + ' | note', d, ev=N6, base=(a, c)); t('patch 8', nm + ' | chord', d, ev=C6, base=(a, c))
a, c = P(32); N12 = tuple((s * 1.3, 48, 100, .9) for s in range(16))
for nm, d in (('as it is', {}), ('no boost, flat eq', {225: 0, 220: 64, 223: 64, 224: 64}), ('no boost', {225: 0})): t('patch 32', nm + ' | note', d, ev=N12, base=(a, c))
E4 = tuple((s * .62, 48, 100, .45) for s in range(16))
for u in (0, 1, 3, 7): t('init 0', f'saw | {u + 1}', SW, {248: u, 249: 0, 250: 0}, ev=E4, tail=.15)
t('ref', 'sine last')

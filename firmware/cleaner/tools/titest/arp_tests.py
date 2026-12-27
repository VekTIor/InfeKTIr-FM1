# what starts the reference's arpeggiator: B 1, B 15 or both, on a bare patch and on three patches that carry B 15; its clock, patterns, modes (1.0.27)
_b = open('soundset.mid', 'rb').read(); _S = []; _i = 0
while (_j := _b.find(b'\x00\x20\x33\x01', _i)) >= 0:
    _k = _b.find(b'\xf7', _j); _f = b'\xf0' + _b[_j:_k + 1]; _i = _k
    if len(_f) == 524: _S.append(_f)
P = lambda n: (_S[n - 1][9:265], _S[n - 1][266:522])
t('ref', 'sine first'); t('ref', 'saw first', {17: 64}); CH = tuple((0, k, 100, 3.) for k in (48, 55, 64))
AR = {17: 64, 59: 0, 60: 40, 61: 0, B + 2: 1, B + 3: 0, B + 4: 0, B + 5: 64, B + 6: 0, B + 16: 57, B + 17: 4}
def ar(nm, **k): d = {**AR}; d.update({B + int(q[1:]): v for q, v in k.items()}); t('arp', nm, d, ev=CH, tail=.3)
ar('off')
for m in range(1, 8): ar(f'B1 {m}', b1=m)
for m in range(1, 8): ar(f'B15 {m}', b15=m)
for m in (1, 3): ar(f'B1 {m} B15 {m}', b1=m, b15=m)
for q in range(0, 20):
    if q not in (1, 15, 2, 3, 4, 5, 6, 16, 17): ar(f'B{q} 1', **{f'b{q}': 1})
for c in (1, 2, 3, 5, 6, 8, 12): ar(f'B1 1 B15 1 clock {c}', b1=1, b15=1, b17=c)
for p in (0, 2, 5, 20, 40, 63): ar(f'B1 1 B15 1 pattern {p}', b1=1, b15=1, b2=p)
for n in (91, 2, 24, 98):
    a, c = P(n)
    for nm, d in (('as it is', {}), ('B1 as B15', {B + 1: a[B + 15]}), ('B15 0', {B + 15: 0})): t(f'patch {n}', nm, d, base=(a, c), ev=CH, tail=.3)
t('ref', 'sine last')

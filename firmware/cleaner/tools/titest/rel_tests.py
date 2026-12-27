# osc 2's phase against osc 1's at a note's start with the init phase off (two sines an octave apart), over many patch loads (1.0.26)
t('ref', 'sine first'); t('ref', 'saw first', {17: 64})
for i in range(30): t('rel', f'load {i}', {17: 0, 19: 0, 22: 0, 24: 0, 25: 76, 33: 64, 36: 64, 128 + 35: 0}, ev=((0, 48 + (i % 5) * 5, 100, .4), (.6, 48 + (i % 3) * 7, 100, .4), (1.2 + .037 * i, 60, 100, .4)), tail=.15 + .013 * i)
for i in range(8): t('rel chord', f'load {i}', {17: 0, 19: 0, 22: 0, 24: 0, 25: 76, 33: 64, 36: 64, 128 + 35: 0}, ev=tuple((0, k, 100, .6) for k in (48, 55, 62, 70)), tail=.2 + .021 * i)
t('ref', 'sine last')
_r = T.pop(); E5 = tuple((s * .62, 48, 100, .45) for s in range(4))
for i in range(6):
    for u in (0, 3, 7): t('uni0', f'saw {i} | {u + 1}', {17: 64, 36: 40, 128 + 35: 0}, {248: u, 249: 0, 250: 0}, ev=E5, tail=.15 + .017 * i)
T.append(_r)

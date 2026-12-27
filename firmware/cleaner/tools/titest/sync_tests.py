# oscillator sync on a bare patch (1.0.26), osc 2 alone and both; and the loud patches without their unison
t('ref', 'sine first'); t('ref', 'saw first', {17: 64})
O2 = {33: 127, 28: 1}; E1 = ((0, 48, 100, 1.),)
S = {'saw': {22: 64}, 'pulse 50': {22: 127, 23: 0}, 'pulse 30': {22: 127, 23: 40}, 'sine': {22: 0, 24: 0}, 'triangle': {22: 0, 24: 1}, 'wave 13': {22: 0, 24: 13}, 'half wave 13': {22: 32, 24: 13}, 'saw-pulse': {22: 96, 23: 0}}
for w, d in S.items():
    for se in (52, 56, 64, 67, 71, 76, 83): t('sync', f'{w} semi {se}', {**O2, **d, 25: se}, ev=E1, tail=.25)
    t('no sync', f'{w} semi 64', {**O2, **d, 28: 0, 25: 64}, ev=E1, tail=.25)
for se1, se2, de in ((88, 76, 107), (88, 76, 0), (76, 64, 0), (76, 64, 64), (64, 52, 107)): t('sync low', f'osc 1 {se1} osc 2 {se2} detune {de}', {**O2, 22: 127, 23: 0, 20: se1, 25: se2, 26: de}, ev=E1, tail=.25)
for se in (56, 64, 71): t('sync mix', f'saw and saw semi {se}', {28: 1, 17: 64, 22: 64, 25: se, 33: 64}, ev=E1, tail=.25)
t('ref', 'sine last')

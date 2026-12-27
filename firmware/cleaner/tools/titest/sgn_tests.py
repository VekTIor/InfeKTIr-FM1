# which of a wave's two turns: its level under sync (the start in the cycle counts), 1.0.26
t('ref', 'sine first'); t('ref', 'saw first', {17: 64}); E1 = ((0, 48, 100, .5),)
for w in range(64):
    for se in (57, 61, 69, 73): t('sgn', f'{w} semi {se}', {33: 127, 28: 1, 22: 0, 24: w, 25: se}, ev=E1, tail=.12)
t('ref', 'sine last')

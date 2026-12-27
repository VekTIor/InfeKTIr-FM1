# the reference's arpeggiator, second set (1.0.27): user patterns, octaves, order, note length, swing, hold, chord mode, presets; which matrix source follows it
t('ref', 'sine first'); t('ref', 'saw first', {17: 64})
AR = {17: 64, 59: 0, 60: 40, 61: 0, 62: 64, 63: 0, B + 1: 1, B + 2: 1, B + 3: 0, B + 4: 0, B + 5: 64, B + 6: 0, B + 16: 57, B + 17: 4}
K3 = (55, 48, 64)
def held(k, d=3., v=100): return tuple((.02 * i, q, v, d - .02 * i) for i, q in enumerate(k))
def ar(g, nm, d={}, c={}, ev=None, **k): t(g, nm, {**AR, **{B + q: v for q, v in d.items()}}, dict(c), ev=ev or held(K3), tail=.3, **k)
def up(end, steps):
    c = {127: end}
    for i in range(32):
        l, v, o = steps[i] if i < len(steps) else (64, 100, 0); c[128 + 3 * i] = l; c[129 + 3 * i] = v; c[130 + 3 * i] = o
    return c
one = held((60,))
S8 = [(64, 100, 1)] * 8
ar('user', 'eight steps', {2: 0}, up(7, S8), one)
ar('user', 'end 2 of 8', {2: 0}, up(2, S8), one)
ar('user', 'off steps', {2: 0}, up(7, [(64, 100, int(o)) for o in '10110010']), one)
ar('user', 'lengths', {2: 0}, up(7, [(l, 100, 1) for l in (0, 16, 32, 48, 64, 80, 96, 127)]), one)
ar('user', 'lengths, slow', {2: 0, 17: 6}, up(7, [(l, 100, 1) for l in (0, 32, 64, 96, 127, 127, 16, 80)]), held((60,), 4.4))
ar('user', 'long then off', {2: 0}, up(7, [(127, 100, 1), (64, 100, 0), (64, 100, 0), (96, 100, 1), (64, 100, 0), (64, 100, 1), (64, 100, 0), (64, 100, 0)]), one)
ar('user', 'velocities', {2: 0, 60: 127}, up(7, [(64, v, 1) for v in (127, 100, 80, 64, 48, 32, 16, 1)]), one)
ar('user', 'velocities, played 50', {2: 0, 60: 127}, up(7, [(64, v, 1) for v in (127, 100, 80, 64, 48, 32, 16, 1)]), held((60,), v=50))
for l in (0, 32, 96, 127): ar('note length', f'user, B5 {l}', {2: 0, 5: l}, up(7, S8), one)
for l in (0, 32, 96, 127): ar('note length', f'preset 1, B5 {l}', {5: l}, ev=one)
for o in (1, 2, 3): ar('octaves', f'{o + 1} octaves up', {3: o})
for m in (2, 3, 4): ar('octaves', f'mode {m}, 2 octaves', {1: m, 3: 1})
for m in (1, 2, 3, 4, 5, 6): ar('order', f'mode {m}', {1: m})
for s in (10, 24, 50, 80, 127): ar('swing', f'swing {s}', {6: s}, ev=one)
ar('swing', 'user, swing 80', {2: 0, 6: 80}, up(7, S8), one)
ar('hold', 'hold', {4: 1}, ev=((0, 55, 100, .4), (.02, 48, 100, .38), (1.6, 64, 100, .2)), )
for p in (3, 7, 12, 30, 50, 61, 62, 63): ar('preset', f'pattern {p}', {2: p}, ev=held((60,), 4.4))
F = {40: 40, 42: 40, B + 1: 7, B + 2: 0, B + 64: 0, B + 65: 24, B + 66: 127}
VP = up(7, [(64, v, 1) for v in (1, 127, 1, 127, 64, 127, 1, 1)])
def mx(nm, s, m=7): t('matrix', nm, {**AR, **F, B + 1: m, B + 64: s}, dict(VP), ev=((0, 48, 100, 1.1),), tail=.15)
for s in range(0, 48): mx(f'source {s}', s)
mx('source 0, mode 1', 0, 1)
t('ref', 'sine last')

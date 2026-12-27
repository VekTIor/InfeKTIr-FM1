#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""logo_colours.py IN_DIR OUT_DIR: the logo's three pictures (boot_logo_infektir2*.png, the owner's drawing: fill 3B3F43,
white outline) in the owner's two gradients (1.0.18; the fill A8A8A8 to 101010 since 1.0.20): the fill, and all that was white (outline and letters), each top
to bottom over the emblem and over the name. The ground stays. Then mk_splash.py (its command: fm1/splash_logo_infektir.h)."""
import sys
import cv2
import numpy as np
from PIL import Image
FILL = ((168, 168, 168), (16, 16, 16))
LINE = ((206, 206, 207), (183, 183, 185))
PARTS = {'': ((0, 802, 0, 1254), (802, 1254, 0, 1254)), '_crop': ((0, 705, 0, 419), (705, 1090, 0, 419)),
         '_stacked': ((0, 720, 0, 460), (0, 720, 460, 590))}
for n, parts in PARTS.items():
    a = np.asarray(Image.open(f'{sys.argv[1]}/boot_logo_infektir2{n}.png').convert('RGB')).astype(float)
    y = a.mean(2)
    f = cv2.morphologyEx((abs(y - 62) < 9).astype('uint8'), cv2.MORPH_OPEN, np.ones((5, 5), 'uint8'))
    k, lab, st, _ = cv2.connectedComponentsWithStats(f)
    f = np.isin(lab, [i for i in range(1, k) if st[i][4] > 500]).astype('uint8')
    near = cv2.distanceTransform(1 - f, cv2.DIST_L2, 5) < 10         # the fill and its outline (the letters are farther)
    g = [np.zeros_like(a), np.zeros_like(a)]
    for x0, x1, y0, y1 in parts:
        r = np.where((near & (y > 40))[y0:y1, x0:x1].any(1))[0]
        t = np.clip((np.arange(y0, y1) - y0 - r.min()) / (r.max() - r.min()), 0, 1)[:, None, None]
        for q, (c0, c1) in zip(g, (FILL, LINE)):
            q[y0:y1, x0:x1] = np.array(c0) + (np.array(c1, float) - c0) * t
    # a pixel by its lightness: ground .. fill .. outline (outside the fill's edge: ground .. outline)
    inside = cv2.dilate(f, np.ones((7, 7), 'uint8')) > 0
    v = np.clip((y - 62) / (250 - 62), 0, 1)[..., None]
    mix = g[0] * (1 - v) + g[1] * v
    w = np.clip((y - 8) / (250 - 8), 0, 1)[..., None]
    out = np.where(inside[..., None], mix, a * (1 - w) + g[1] * w)
    out = np.maximum(out, np.minimum(a, g[0]))                       # (a sharp corner's fill: not darker than it was)
    out = np.where((y > 12)[..., None], out, a)
    Image.fromarray(out.round().clip(0, 255).astype('uint8')).save(f'{sys.argv[2]}/boot_logo_infektir2{n}.png')

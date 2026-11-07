# Draws the soft washes of the final UI (样张 Version 3, 定稿) into PNGs for ui_assets.py to import.
# Plain Python with numpy and Pillow: py -I Scripts/ue/ui_textures.py <out_dir>
# Every texture is white with the shape in alpha; the game tints it, so depth and colour stay adjustable in code.
import os
import sys

import numpy as np
from PIL import Image

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Saved', 'EchoUI')
os.makedirs(OUT, exist_ok=True)
RNG = np.random.default_rng(11)


def save(name, alpha):
    alpha = np.clip(alpha, 0.0, 1.0)
    rgba = np.zeros(alpha.shape + (4,), np.uint8)
    rgba[..., :3] = 255
    rgba[..., 3] = np.round(alpha * 255).astype(np.uint8)
    Image.fromarray(rgba, 'RGBA').save(os.path.join(OUT, name + '.png'))
    print('wrote', name, alpha.shape[1], 'x', alpha.shape[0])


def smooth_noise(h, w, cells_x, cells_y, octaves=4):
    """Fractal value noise in 0..1, like feTurbulence fractalNoise at a low base frequency."""
    total = np.zeros((h, w))
    amp, norm = 1.0, 0.0
    for o in range(octaves):
        cx, cy = cells_x * 2 ** o, cells_y * 2 ** o
        grid = RNG.random((cy + 2, cx + 2))
        img = Image.fromarray((grid * 255).astype(np.uint8), 'L').resize((w, h), Image.BICUBIC)
        total += amp * np.asarray(img, float) / 255.0
        norm += amp
        amp *= 0.5
    return total / norm


def gaussian_blur(a, sigma):
    radius = int(sigma * 3)
    x = np.arange(-radius, radius + 1)
    k = np.exp(-x * x / (2 * sigma * sigma))
    k /= k.sum()
    pad = np.pad(a, radius, mode='constant')
    rows = np.apply_along_axis(lambda r: np.convolve(r, k, mode='valid'), 1, pad)
    return np.apply_along_axis(lambda c: np.convolve(c, k, mode='valid'), 0, rows)


def ink_wash():
    """The dark wash under in-scene words: a stadium with a noisy, blurred edge.

    Sample values at 1080p: shape height about 79 px (one 42 px line plus padding 12 and inset 4),
    corner radius 50 so the ends are round, edge displacement 30 (+-15 px) and blur 10.
    Here the shape is 128 px tall, so lengths scale by 1.62. The 64 px border leaves room for the
    blur to spill; the game draws the brush that much larger than the words' box.
    """
    w, h, margin = 512, 256, 64
    scale = 128 / 79.0
    yy, xx = np.mgrid[0:h, 0:w].astype(float)
    shift = 15 * scale
    dx = (smooth_noise(h, w, 5, 3) - 0.5) * 2 * shift
    dy = (smooth_noise(h, w, 5, 3) - 0.5) * 2 * shift
    px, py = xx + dx, yy + dy
    top, bottom, r = margin, h - margin, (h - 2 * margin) / 2
    cx = np.clip(px, margin + r, w - margin - r)
    inside = ((px - cx) ** 2 + (py - (top + r)) ** 2) <= r * r
    save('T_UI_Common_InkWash_Default', gaussian_blur(inside.astype(float), 10 * scale))


def radial(name, stops, size=256):
    """Ellipse gradient filling the square, like CSS radial-gradient(closest-side, ...)."""
    yy, xx = np.mgrid[0:size, 0:size].astype(float)
    c = (size - 1) / 2
    t = np.sqrt(((xx - c) / c) ** 2 + ((yy - c) / c) ** 2)
    pos = [s[0] for s in stops]
    val = [s[1] for s in stops]
    save(name, np.interp(t, pos, val, right=0.0))


ink_wash()
# Menu: rgba(24,34,68,.62) at the centre, .42 at 55%, gone at the edge. Stored relative to .62; the game tints with .62.
radial('T_UI_Menu_Wash_Default', [(0.0, 1.0), (0.55, 0.42 / 0.62), (1.0, 0.0)])
# Title halo: rgba(24,34,68,.55) fading straight to nothing. Stored relative to .55.
radial('T_UI_Common_Halo_Default', [(0.0, 1.0), (1.0, 0.0)])

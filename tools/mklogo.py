#!/usr/bin/env python3
"""The logo (src/ui/fonts/logo_pixels.h): the horned II, and FRANK and QUAKE II
in embossed slab capitals on dog tags, all drawn here after the forms of the
game's title and menus.

A pixel is 0 clear, or 1 + 32 * ramp + tone (ramp 0 steel, 1 the dried blood
on it; tone 0..31 dark to light). src/ui/quake2logo.c colours them.

    python3 tools/mklogo.py        (numpy, scipy, Pillow)

Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
SPDX-License-Identifier: GPL-3.0-or-later
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

HERE = os.path.dirname(os.path.abspath(__file__))
SS = 4


def noise(shape, s, seed):
    n = ndimage.gaussian_filter(np.random.default_rng(seed).standard_normal(shape), s, mode="wrap")
    return n / (n.std() + 1e-9)


def light(height, k):
    """lit from the top left: + towards the light"""
    gy, gx = np.gradient(height)
    return k * (gx * 0.6 + gy * 0.8)


def down(val, mask, blood=None, fine=True):
    H, W = val.shape[0] // SS, val.shape[1] // SS
    box = lambda a: a[:H * SS, :W * SS].reshape(H, SS, W, SS).mean(axis=(1, 3))
    m = box(mask.astype(float))
    v = box(np.where(mask, np.clip(val, 0.0, 1), 0))        # clear counts as black: the edge is smooth
    q = np.clip(np.round(v * 31), 0, 31).astype(int)
    r = (box(np.where(mask, blood, 0)) > 0.5) if blood is not None else np.zeros((H, W), bool)
    return np.where(m < 0.3, 0, 1 + 32 * r + q)


# ---- slab capitals: strokes in a cell 0.8 wide, 1 high (y down), as a typewriter's

SERIF = 0.15


def arc(cx, cy, rx, ry, a0, a1, n=40):
    return [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + ry * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
            for i in range(n + 1)]


def bar(x, y, a=SERIF, b=SERIF): return [(x - a, y), (x + b, y)]


def glyph(c):
    if c == "Q": return [arc(0.40, 0.48, 0.37, 0.48, 0, 360), [(0.40, 0.72), (0.52, 0.80), (0.74, 1.08)]], 0.80
    if c == "U": return [[(0.12, 0), (0.12, 0.66)] + arc(0.40, 0.68, 0.28, 0.32, 180, 0) + [(0.68, 0)], bar(0.12, 0), bar(0.68, 0)], 0.80
    if c == "A": return [[(0.08, 1), (0.40, 0), (0.72, 1)], [(0.19, 0.64), (0.61, 0.64)], [(0.22, 0), (0.40, 0)], bar(0.08, 1, .12), bar(0.72, 1, b=.12)], 0.80
    if c == "K": return [[(0.14, 0), (0.14, 1)], [(0.70, 0), (0.14, 0.60)], [(0.33, 0.42), (0.72, 1)], bar(0.14, 0, .12), bar(0.14, 1, .12), bar(0.66, 0, .13, .1), bar(0.70, 1, .13, .1)], 0.82
    if c == "E": return [[(0.02, 0), (0.68, 0), (0.68, 0.22)], [(0.14, 0), (0.14, 1)], [(0.14, 0.48), (0.48, 0.48)], [(0.48, 0.36), (0.48, 0.60)], [(0.02, 1), (0.71, 1), (0.71, 0.76)]], 0.76
    if c == "F": return [[(0.02, 0), (0.70, 0), (0.70, 0.22)], [(0.14, 0), (0.14, 1)], [(0.14, 0.48), (0.50, 0.48)], [(0.50, 0.36), (0.50, 0.60)], bar(0.14, 1, .12, .2)], 0.74
    if c == "R": return [[(0.02, 0), (0.42, 0)] + arc(0.42, 0.26, 0.24, 0.26, -90, 90) + [(0.14, 0.52)], [(0.14, 0), (0.14, 1)], [(0.40, 0.52), (0.68, 1), (0.80, 1)], bar(0.14, 1, .12)], 0.80
    if c == "N": return [[(0.02, 0), (0.14, 0), (0.66, 1), (0.66, 0)], [(0.14, 0), (0.14, 1)], bar(0.14, 1, .12), bar(0.66, 0, .15, .13)], 0.80
    if c == "I": return [[(0.26, 0), (0.26, 1)], bar(0.26, 0, .22, .22), bar(0.26, 1, .22, .22)], 0.52
    if c == " ": return [], 0.30
    raise KeyError(c)


def letters(s, h, pen, gap):
    """a mask at SS times the size, with the room of the pen round it"""
    ws = [glyph(c)[1] * h for c in s]
    W, H = int(sum(ws) + gap * (len(s) - 1) + pen + 2), int(h * 1.1 + pen + 2)
    im = Image.new("L", (W * SS, H * SS))
    d = ImageDraw.Draw(im)
    x = pen / 2 + 1
    for c, w in zip(s, ws):
        for st in glyph(c)[0]:
            p = [((x + a * h) * SS, (pen / 2 + 1 + b * h) * SS) for a, b in st]
            d.line(p, fill=255, width=round(pen * SS), joint="curve")
            r = pen * SS / 2
            for q in (p[0], p[-1]):
                d.ellipse([q[0] - r, q[1] - r, q[0] + r, q[1] + r], fill=255)
        x += w + gap
    return np.array(im) > 127


def emboss(mask, pen, base, seed):
    """raised letters: round shoulders, a bright edge, scratches"""
    d = ndimage.distance_transform_edt(mask) / SS
    ht = np.sqrt(np.clip(1 - (1 - np.clip(d / (pen * 0.5), 0, 1)) ** 2, 0, 1))
    ht = ndimage.gaussian_filter(ht, SS * 0.3)
    return base + 0.42 * np.clip(light(ht, SS * pen * 0.42), -1, 1) + 0.03 * noise(mask.shape, (0.5 * SS, 0.8 * SS), seed)


def tag(s, h, pen, gap, w, ht):
    """the letters on a plate w x ht with a hole at the left"""
    H, W = ht * SS, w * SS
    y, x = np.mgrid[0:H, 0:W].astype(float) / SS
    r = ht * 0.42
    qx, qy = np.abs(x - w / 2) - (w / 2 - r - 0.5), np.abs(y - ht / 2) - (ht / 2 - r - 0.5)
    sd = np.hypot(np.clip(qx, 0, None), np.clip(qy, 0, None)) + np.minimum(np.maximum(qx, qy), 0) - r
    hole = np.hypot(x - ht * 0.36, y - ht / 2) - ht * 0.09
    plate = (sd < 0) & (hole > 0)
    edge = np.minimum(-sd, np.where(hole > 0, hole, 0))
    rim = np.clip(edge / 2.4, 0, 1)
    v = 0.20 + 0.035 * noise((H, W), (0.35 * SS, 7 * SS), 5) + 0.03 * noise((H, W), 9 * SS, 6)
    v += 0.30 * np.clip(light(ndimage.gaussian_filter(np.where(plate, rim, 0), SS * 0.5), SS * 2.0), -0.6, 1)
    v += 0.05 * (1 - y / ht)
    m = letters(s, h, pen, gap)
    lh, lw = m.shape
    ink = np.zeros((H, W), bool)
    y0, x0 = (H - int((h + pen + 2) * SS)) // 2, (W - lw) // 2 + int(ht * 0.16 * SS)
    ink[y0:y0 + lh, x0:x0 + lw] = m[:max(0, H - y0)]
    sh = ndimage.gaussian_filter(np.roll(np.roll(ink.astype(float), int(pen * 0.45 * SS), 0), int(pen * 0.35 * SS), 1), SS * pen * 0.25)
    v *= 1 - 0.62 * sh
    v = np.where(ink, emboss(ink, pen, 0.60, 7), v)
    return down(v, plate)


def emblem(size):
    """the horned ring, broken at the top, and the II whose legs are spikes, `size` across"""
    W, H = int(size * SS), int(size * 1.17 * SS)
    y, x = np.mgrid[0:H, 0:W].astype(float)
    R = W / 2
    u, v = (x - R) / R, (y - R * 0.98) / R                      # the ring's middle; 1: its rim
    ang = np.degrees(np.arctan2(u, v))                          # 0 at the bottom, 180 at the top
    a = np.abs(ang)
    rough = noise((H, W), size * 0.012 * SS, 21)
    outer = 0.965 - 0.012 * np.clip(rough, -1.2, 1.2)
    thick = 0.225 * np.clip((157 - a) / 120, 0, 1) ** 0.72
    rr = np.hypot(u, v * 1.03)
    ring = (rr < outer) & (rr > outer - thick) & (a < 157)
    # notches where the plates of the ring meet
    for at, dep in ((62, 0.4), (-78, 0.5), (105, 0.35), (-38, 0.3), (-118, 0.4)):
        ring &= ~((np.abs(ang - at - 14 * (rr - 0.85)) < 0.8) & (rr < outer - thick * (1 - dep)))
    im = Image.new("L", (W, H))
    d = ImageDraw.Draw(im)
    P = lambda pts: d.polygon([(R + px * R, R * 0.98 + py * R) for px, py in pts], fill=255)
    P([(-0.34, 0.30), (0.34, 0.30), (0.27, 0.40), (-0.27, 0.40)])
    P([(-0.30, 0.30), (0.30, 0.30), (0.22, 0.36), (-0.22, 0.36)])
    for s in (-1, 1):
        P([(s * 0.235, 0.36), (s * 0.055, 0.36), (s * 0.055, 0.86), (s * 0.145, 1.34), (s * 0.255, 0.86)])
    P([(-0.36, 0.70), (0.36, 0.64), (0.33, 0.80), (-0.33, 0.87)])
    P([(-0.06, 0.58), (0.06, 0.58), (0.06, 0.84), (0.0, 0.92), (-0.06, 0.84)])
    two = np.array(im) > 127
    two &= ndimage.gaussian_filter(two.astype(float), size * 0.006 * SS) + 0.05 * rough > 0.45
    mask = ring | two

    def relief(m, w, k, seed):
        dist = ndimage.distance_transform_edt(m) / (size * SS)
        hgt = np.clip(dist / w, 0, 1) ** 0.7
        pit = noise((H, W), size * 0.006 * SS, seed)
        hgt = ndimage.gaussian_filter(hgt + 0.055 * pit + 0.05 * rough, SS * 0.45)
        return light(hgt, size * SS * w * k)

    val = np.where(ring, 0.33 + 0.36 * np.clip(relief(ring, 0.030, 0.75, 22), -0.9, 1.2) + 0.05 * rough, 0)
    sh = ndimage.gaussian_filter(np.roll(two.astype(float), int(size * 0.012 * SS), 0), size * 0.014 * SS)
    val *= 1 - 0.75 * sh
    val = np.where(two, 0.38 + 0.40 * np.clip(relief(two, 0.024, 0.75, 23), -0.9, 1.2) + 0.05 * rough, val)
    blood = two & (0.75 * noise((H, W), (size * 0.05 * SS, size * 0.022 * SS), 31) + 1.5 * np.exp(-((v - 0.62) / 0.28) ** 2) > 0.95)
    val = np.where(blood, val * 0.92, val)
    return down(val, mask, blood)


def main():
    out = ["/* Made by tools/mklogo.py: 0 clear, 1 + 32 * ramp + tone */",
           "/* SPDX-License-Identifier: GPL-3.0-or-later */", "#pragma once", "#include <stdint.h>", ""]
    pics = [("emblem_big", emblem(236)), ("quake2_big", tag("QUAKE II", 40, 5.6, 12, 400, 74)), ("frank_big", tag("FRANK", 19, 2.9, 7, 176, 38)),
            ("emblem_small", emblem(38)), ("frank_small", tag("FRANK", 16, 2.4, 5, 130, 34)), ("quake2_small", tag("QUAKE II", 16, 2.4, 5, 184, 34))]
    for name, a in pics:
        h, w = a.shape
        data = a.ravel()
        print(name, w, h)
        out += [f"#define {name.upper()}_W {w}", f"#define {name.upper()}_H {h}", f"static const uint8_t {name}_px[{len(data)}] = {{"]
        out += ["    " + ", ".join(str(v) for v in data[i:i + 28]) + "," for i in range(0, len(data), 28)]
        out += ["};", ""]
    with open(os.path.join(HERE, "../src/ui/fonts/logo_pixels.h"), "w") as f:
        f.write("\n".join(out))


if __name__ == "__main__":
    main()

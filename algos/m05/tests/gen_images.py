#!/usr/bin/env python3
"""Génère les images de test du lot M05 (déterministes, sans dépendance).

- tests/images/gray256.pgm  : 256x256, P5 — dégradé + formes nettes + bruit
  (permet de voir le lissage, le flou des contours et l'accentuation).
- tests/images/color128.ppm : 128x128, P6 — motifs colorés.

Le bruit utilise le xorshift32 imposé (§4), graine 1234.
Usage : python3 tests/gen_images.py   (depuis algos/m05/)
"""
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "images")


class Rng:
    def __init__(self, seed=1234):
        self.s = seed or 1234

    def next_u32(self):
        x = self.s
        x ^= (x << 13) & 0xFFFFFFFF
        x ^= x >> 17
        x ^= (x << 5) & 0xFFFFFFFF
        self.s = x
        return x

    def next_f64(self):
        return self.next_u32() / 4294967296.0


def clamp(v):
    return max(0, min(255, int(v + 0.5)))


def gray256():
    w = h = 256
    rng = Rng()
    px = bytearray()
    for y in range(h):
        for x in range(w):
            v = 40 + 0.5 * x                                   # dégradé horizontal
            if 40 <= x < 120 and 40 <= y < 120:                # carré clair
                v = 220
            if (x - 180) ** 2 + (y - 80) ** 2 < 40 ** 2:       # disque sombre
                v = 30
            if 150 <= y < 230 and (x // 8) % 2 == 0 and x < 120:  # barres verticales
                v = 255 - v
            v += 20 * math.sin(x / 6.0) * (y > 200)            # texture fine en bas
            v += (rng.next_f64() - 0.5) * 30                   # bruit uniforme ±15
            px.append(clamp(v))
    with open(os.path.join(OUT, "gray256.pgm"), "wb") as f:
        f.write(b"P5\n256 256\n255\n" + bytes(px))


def color128():
    w = h = 128
    px = bytearray()
    for y in range(h):
        for x in range(w):
            r = 2 * x
            g = 2 * y
            b = 200 if (x - 64) ** 2 + (y - 64) ** 2 < 30 ** 2 else 50
            if (x // 16 + y // 16) % 2 == 0:
                r, g = g, r
            px += bytes((clamp(r), clamp(g), clamp(b)))
    with open(os.path.join(OUT, "color128.ppm"), "wb") as f:
        f.write(b"P6\n128 128\n255\n" + bytes(px))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    gray256()
    color128()
    print("images générées dans", OUT)

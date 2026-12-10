#!/usr/bin/env python3
"""Génère les deux images de test du lot M10 (déterministe, sans dépendance).

  tests/images/test_gray_256.pgm   256x256, niveaux de gris : formes claires sur fond
                                   sombre, éclairage non uniforme, bruit léger
  tests/images/test_color_128.ppm  128x128, couleur : trois zones colorées + bruit
"""
import math, pathlib

OUT = pathlib.Path(__file__).resolve().parent / "images"
OUT.mkdir(exist_ok=True)

state = 1234
def rnd():                      # xorshift32, comme le RNG imposé du projet
    global state
    x = state
    x ^= (x << 13) & 0xFFFFFFFF
    x ^= x >> 17
    x ^= (x << 5) & 0xFFFFFFFF
    state = x
    return x / 4294967296.0

def clamp(v):
    return max(0, min(255, int(v + 0.5)))

# --- gris 256x256 -----------------------------------------------------------
W = H = 256
gray = bytearray()
for y in range(H):
    for x in range(W):
        light = 30 + 50 * (x / (W - 1))                    # gradient d'éclairage
        v = light
        if (x - 80) ** 2 + (y - 90) ** 2 < 40 ** 2:        # disque
            v += 110
        if 150 <= x < 220 and 40 <= y < 110:               # rectangle
            v += 90
        if abs(x - 128) + abs(y - 200) < 35:               # losange
            v += 130
        v += (rnd() - 0.5) * 24                            # bruit
        gray.append(clamp(v))
(OUT / "test_gray_256.pgm").write_bytes(b"P5\n256 256\n255\n" + bytes(gray))

# --- couleur 128x128 --------------------------------------------------------
W = H = 128
rgb = bytearray()
for y in range(H):
    for x in range(W):
        if y < 48:
            base = (200, 50, 40)
        elif x < 64:
            base = (40, 160, 70)
        else:
            base = (50, 70, 190)
        if (x - 64) ** 2 + (y - 80) ** 2 < 22 ** 2:
            base = (230, 220, 60)
        for ch in range(3):
            rgb.append(clamp(base[ch] + (rnd() - 0.5) * 20))
(OUT / "test_color_128.ppm").write_bytes(b"P6\n128 128\n255\n" + bytes(rgb))
print("OK -> tests/images/")

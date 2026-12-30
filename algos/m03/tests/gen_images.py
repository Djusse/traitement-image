#!/usr/bin/env python3
"""Génère les images de test du lot M03 (déterministe, bibliothèque standard).

    python3 tests/gen_images.py

  scene_a / scene_b   même scène grise 256×256, le disque clair s'est déplacé
                      (détection de mouvement avec `sub`)
  mask_a / mask_b     masques binaires 256×256 qui se recouvrent en partie
  noisy_1 … noisy_4   scene_a + bruit gaussien (sigma 25), pour `average`
  color_a / color_b   images couleur 128×128
  small               image 8×8 en ASCII (P2) : dimensions incompatibles

Aucune image ne commence par un pixel valant 9, 10, 13, 32 ou 35 : la version
de référence de `imgio.c` ne sait pas les relire (voir README, limitations).
"""

import math
from pathlib import Path

OUT = Path(__file__).resolve().parent / "images"
SIZE = 256
CSIZE = 128


def clamp(v):
    return max(0, min(255, int(v + 0.5)))


def write_pnm(name, width, height, channels, values):
    data = bytes(values)
    assert len(data) == width * height * channels
    assert data[0] not in (9, 10, 13, 32, 35), f"{name} : premier pixel illisible par imgio"
    magic = "P5" if channels == 1 else "P6"
    (OUT / name).write_bytes(f"{magic}\n{width} {height}\n255\n".encode() + data)


class Rng:
    """xorshift32 imposé par le cahier des charges (§4)."""

    def __init__(self, seed=1234):
        self.x = seed

    def uniform(self):
        x = self.x
        x ^= (x << 13) & 0xFFFFFFFF
        x ^= x >> 17
        x ^= (x << 5) & 0xFFFFFFFF
        self.x = x
        return x / 4294967296.0

    def gauss(self):
        u1, u2 = self.uniform(), self.uniform()
        return math.sqrt(-2 * math.log(u1)) * math.cos(2 * math.pi * u2)


def scene(disc_x, disc_y):
    px = []
    for y in range(SIZE):
        for x in range(SIZE):
            v = 50 + 90 * x / (SIZE - 1)                      # fond en dégradé
            if 30 <= x < 90 and 150 <= y < 220:
                v = 25                                        # rectangle sombre fixe
            if (x - disc_x) ** 2 + (y - disc_y) ** 2 <= 32 ** 2:
                v = 215                                       # disque clair mobile
            px.append(clamp(v))
    return px


def main():
    OUT.mkdir(parents=True, exist_ok=True)

    scene_a, scene_b = scene(90, 80), scene(150, 105)
    write_pnm("scene_a.pgm", SIZE, SIZE, 1, scene_a)
    write_pnm("scene_b.pgm", SIZE, SIZE, 1, scene_b)

    grid = [(x, y) for y in range(SIZE) for x in range(SIZE)]
    write_pnm("mask_a.pgm", SIZE, SIZE, 1,
              [255 if (x - 105) ** 2 + (y - 128) ** 2 <= 70 ** 2 else 0 for x, y in grid])
    write_pnm("mask_b.pgm", SIZE, SIZE, 1,
              [255 if 110 <= x < 220 and 70 <= y < 190 else 0 for x, y in grid])

    rng = Rng()
    for k in range(1, 5):
        write_pnm(f"noisy_{k}.pgm", SIZE, SIZE, 1,
                  [clamp(v + 25 * rng.gauss()) for v in scene_a])

    color_a, color_b = [], []
    for y in range(CSIZE):
        for x in range(CSIZE):
            color_a += [clamp(2 * x), clamp(2 * y), 128]
            inside = (x - 64) ** 2 + (y - 64) ** 2 <= 40 ** 2
            color_b += [220, 60, 40] if inside else [40, 90, clamp(200 - x)]
    write_pnm("color_a.ppm", CSIZE, CSIZE, 3, color_a)
    write_pnm("color_b.ppm", CSIZE, CSIZE, 3, color_b)

    rows = [" ".join(str(16 * x + 2 * y) for x in range(8)) for y in range(8)]
    (OUT / "small.pgm").write_text("P2\n# image 8x8 ASCII\n8 8\n255\n" + "\n".join(rows) + "\n")


if __name__ == "__main__":
    main()

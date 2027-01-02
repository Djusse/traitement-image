#!/usr/bin/env python3
"""Génère les images de test du lot M05 (déterministes, sans dépendance).

    python3 tests/gen_images.py

- tests/images/gray.pgm  : 256×256, gris. Dégradé + disque clair + carré
  sombre (contours nets) + texture sinusoïdale + léger bruit : de quoi voir
  l'effet d'un lissage (bruit/texture atténués) et d'une accentuation
  (contours renforcés).
- tests/images/color.ppm : 128×128, couleur.

Le pixel (0,0) n'est jamais un caractère « blanc » (9, 10, 13, 32) ni '#' (35) :
les images ont été créées avant la correction de imgio.c (M01, 302048e), qui
rejetait alors ces valeurs. Cette contrainte n'est plus nécessaire mais elle
est gardée pour que les images restent identiques.
Ce script sert seulement à fabriquer les fichiers : il n'est pas livré dans
le binaire.
"""
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent / "images"


def xorshift32(state):
    state ^= (state << 13) & 0xFFFFFFFF
    state ^= state >> 17
    state ^= (state << 5) & 0xFFFFFFFF
    return state


def gray(w=256, h=256):
    rng = 1234
    px = bytearray()
    for y in range(h):
        for x in range(w):
            v = 60 + 0.35 * x + 0.15 * y                      # dégradé
            if (x - 150) ** 2 + (y - 110) ** 2 < 45 ** 2:     # disque clair
                v += 50
            if 30 <= x < 90 and 160 <= y < 220:               # carré sombre
                v -= 25
            v += 12 * math.sin(x / 6.0)                        # texture
            rng = xorshift32(rng)
            v += (rng % 9) - 4                                 # léger bruit
            px.append(max(40, min(200, int(v + 0.5))))
    return b"P5\n%d %d\n255\n" % (w, h) + bytes(px)


def color(w=128, h=128):
    px = bytearray()
    for y in range(h):
        for x in range(w):
            r = 2 * x
            g = 2 * y
            b = 230 if (x - 64) ** 2 + (y - 64) ** 2 < 30 ** 2 else 50
            px += bytes((min(255, r + 40), min(255, g + 20), b))
    return b"P6\n%d %d\n255\n" % (w, h) + bytes(px)


if __name__ == "__main__":
    HERE.mkdir(parents=True, exist_ok=True)
    (HERE / "gray.pgm").write_bytes(gray())
    (HERE / "color.ppm").write_bytes(color())
    print("OK ->", HERE)

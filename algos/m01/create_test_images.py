#!/usr/bin/env python3
"""Création des images de test pour M01"""

# Image 8x8 en dégradé (gris)
width, height = 8, 8
pixels = []
for y in range(height):
    for x in range(width):
        val = int((x + y) * 255 / (width + height - 2))
        pixels.append(val)

# Écriture PGM P5
with open('tests/images/test_gray.pgm', 'wb') as f:
    f.write(f'P5\n{width} {height}\n255\n'.encode())
    f.write(bytes(pixels))

print(f"✓ Created test_gray.pgm ({width}x{height})")

# Image 4x4 couleur
width, height = 4, 4
pixels_rgb = []
for y in range(height):
    for x in range(width):
        r = x * 85  # 0, 85, 170, 255
        g = y * 85
        b = 128
        pixels_rgb.extend([r, g, b])

# Écriture PPM P6
with open('tests/images/test_color.ppm', 'wb') as f:
    f.write(f'P6\n{width} {height}\n255\n'.encode())
    f.write(bytes(pixels_rgb))

print(f"✓ Created test_color.ppm ({width}x{height})")

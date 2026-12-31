#!/usr/bin/env python3
"""Génère les images, cases.json et les sorties attendues du lot M01.

Les sorties attendues sont calculées ici, à partir des formules du cahier des
charges, sans appeler les binaires : un bug du C ou du Rust ne peut donc pas se
glisser dans les références. Bibliothèque standard uniquement.

    python3 tests/gen_cases.py            # réécrit images/, expected/, cases.json
    python3 tests/gen_cases.py --shared   # réécrit aussi shared/images/*
"""
import json
import math
import statistics
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
LUMA = (0.299, 0.587, 0.114)


def half_up(v):
    """Arrondi du projet (§4) : au plus proche, demi vers le haut, saturé."""
    return min(max(int(v + 0.5), 0), 255)


# ------------------------------------------------------------------ images

def save(path, w, h, channels, pixels, ascii_format=False):
    assert len(pixels) == w * h * channels
    path.parent.mkdir(parents=True, exist_ok=True)
    if ascii_format:
        magic = "P2" if channels == 1 else "P3"
        rows = [pixels[i:i + 12] for i in range(0, len(pixels), 12)]
        text = "\n".join(" ".join(map(str, row)) for row in rows)
        path.write_text(f"{magic}\n# variante ASCII\n{w} {h}\n255\n{text}\n")
    else:
        magic = "P5" if channels == 1 else "P6"
        path.write_bytes(f"{magic}\n{w} {h}\n255\n".encode() + bytes(pixels))


def gray_ramp(w, h):
    return [(x + y) * 255 // (w + h - 2) for y in range(h) for x in range(w)]


def scene_gray(w, h):
    """Dégradé, disque clair, rectangle sombre et damier fin."""
    out = []
    for y in range(h):
        for x in range(w):
            u, v = x / w, y / h
            level = 50 + 90 * u
            if (u - 0.35) ** 2 + (v - 0.32) ** 2 < 0.03:
                level = 215
            if 0.1 < u < 0.35 and 0.6 < v < 0.88:
                level = 25
            if 0.6 < u < 0.9 and 0.6 < v < 0.9:
                level = 200 if (x // 4 + y // 4) % 2 else 60
            out.append(half_up(level))
    return out


def scene_color(w, h):
    """Dégradé bicolore, disque rouge et bande jaune."""
    out = []
    for y in range(h):
        for x in range(w):
            u, v = x / w, y / h
            rgb = (40 + 160 * u, 90 + 120 * v, 210 - 150 * u)
            if (u - 0.4) ** 2 + (v - 0.4) ** 2 < 0.05:
                rgb = (220, 60, 40)
            if 0.75 < v < 0.88:
                rgb = (240, 210, 50)
            out += [half_up(c) for c in rgb]
    return out


IMAGES = {
    # nom : (largeur, hauteur, canaux, pixels, ASCII ?)
    "test_gray.pgm": (8, 8, 1, gray_ramp(8, 8), False),
    "test_color.ppm": (
        4, 4, 3, [c for y in range(4) for x in range(4) for c in (x * 85, y * 85, 128)], False),
    # dimensions impaires : ceil(w/f) et médiane d'un effectif impair
    "scene_gray.pgm": (61, 47, 1, scene_gray(61, 47), False),
    "scene_color.ppm": (45, 33, 3, scene_color(45, 33), False),
    "ascii_gray.pgm": (9, 5, 1, scene_gray(9, 5), True),
    "ascii_color.ppm": (5, 7, 3, scene_color(5, 7), True),
    # premiers octets ressemblant à des blancs puis à un commentaire
    "premier_pixel_blanc.pgm": (3, 2, 1, [10, 32, 35, 9, 13, 200], False),
}


# ------------------------------------------------------ calculs de référence

def plane(image, channel):
    _, _, channels, px, _ = image
    if channels == 1:
        return px
    if channel == "gray":
        return [half_up(sum(k * v for k, v in zip(LUMA, px[i:i + 3])))
                for i in range(0, len(px), 3)]
    return px["rgb".index(channel)::3]


def info(image):
    w, h, channels, px, _ = image
    return {"width": w, "height": h, "channels": channels,
            "type": "grayscale" if channels == 1 else "rgb",
            "min": min(px), "max": max(px), "size_bytes": len(px)}


def histogram(image, channel="gray"):
    px = plane(image, channel)
    counts = [px.count(v) for v in range(256)]
    return {"histogram": counts, "cumulative": [sum(counts[:v + 1]) for v in range(256)]}


def stats(image, channel="gray"):
    px = plane(image, channel)
    mean = math.fsum(px) / len(px)
    deviation = math.sqrt(math.fsum((v - mean) ** 2 for v in px) / len(px))
    return {"mean": round(mean, 2), "min": min(px), "max": max(px),
            "stddev": round(deviation, 2), "median": round(float(statistics.median(px)), 2),
            "range": max(px) - min(px)}


def quantize(image, bits=4):
    top = 2 ** bits - 1
    return image[0], image[1], [half_up(int(v / 255 * top + 0.5) * 255 / top)
                                for v in plane(image, "gray")]


def downsample(image, factor=2):
    w, h = image[:2]
    px = plane(image, "gray")
    return (math.ceil(w / factor), math.ceil(h / factor),
            [px[y * w + x] for y in range(0, h, factor) for x in range(0, w, factor)])


ORACLES = {
    "info": info,
    "histogram": histogram,
    "stats": stats,
    "gray_from_rgb": lambda image: (*image[:2], plane(image, "gray")),
    "channel_extract": lambda image, channel="r": (*image[:2], plane(image, channel)),
    "quantize": quantize,
    "downsample": downsample,
}
OUTPUTS = {name: f"{name}.json" for name in ("info", "histogram", "stats")}

CASES = [
    # (algorithme, image, paramètres, description)
    ("info", "test_gray.pgm", {}, "image grise"),
    ("info", "test_color.ppm", {}, "image couleur"),
    ("info", "ascii_gray.pgm", {}, "PGM ASCII (P2)"),
    ("info", "ascii_color.ppm", {}, "PPM ASCII (P3)"),
    ("info", "premier_pixel_blanc.pgm", {}, "premier pixel valant 10"),
    ("histogram", "test_gray.pgm", {"channel": "gray"}, "canal gray"),
    ("histogram", "test_color.ppm", {"channel": "r"}, "canal r"),
    ("histogram", "scene_color.ppm", {}, "luminance d'une image couleur"),
    ("histogram", "scene_color.ppm", {"channel": "b"}, "canal b"),
    ("stats", "test_gray.pgm", {}, "image grise"),
    ("stats", "test_color.ppm", {"channel": "gray"}, "luminance d'une image couleur"),
    ("stats", "scene_gray.pgm", {}, "effectif impair"),
    ("stats", "scene_color.ppm", {"channel": "g"}, "canal g"),
    ("gray_from_rgb", "test_color.ppm", {}, "BT.601"),
    ("gray_from_rgb", "scene_color.ppm", {}, "scène"),
    ("gray_from_rgb", "scene_gray.pgm", {}, "identité sur une image grise"),
    ("gray_from_rgb", "ascii_color.ppm", {}, "PPM ASCII (P3)"),
    ("channel_extract", "scene_color.ppm", {}, "canal r par défaut"),
    ("channel_extract", "test_color.ppm", {"channel": "g"}, "canal g"),
    ("channel_extract", "scene_color.ppm", {"channel": "b"}, "canal b"),
    ("quantize", "scene_gray.pgm", {}, "4 bits par défaut"),
    ("quantize", "scene_gray.pgm", {"bits": 1}, "1 bit"),
    ("quantize", "test_gray.pgm", {"bits": 2}, "2 bits"),
    ("quantize", "scene_color.ppm", {"bits": 3}, "3 bits, entrée couleur"),
    ("quantize", "scene_gray.pgm", {"bits": 8}, "8 bits, identité"),
    ("downsample", "test_gray.pgm", {}, "facteur 2 par défaut"),
    ("downsample", "scene_gray.pgm", {"factor": 1}, "facteur 1, identité"),
    ("downsample", "scene_gray.pgm", {"factor": 3}, "dimensions non multiples du facteur"),
    ("downsample", "scene_color.ppm", {"factor": 16}, "facteur 16, entrée couleur"),
]


def main():
    for name, image in IMAGES.items():
        save(HERE / "images" / name, *image)

    expected_dir = HERE / "expected"
    expected_dir.mkdir(exist_ok=True)
    for old in expected_dir.iterdir():
        old.unlink()
    cases = []
    for number, (algo, image, params, what) in enumerate(CASES, 1):
        result = ORACLES[algo](IMAGES[image], **params)
        output = OUTPUTS.get(algo, "result.pgm")
        reference = f"{number:02d}_{algo}{Path(output).suffix}"
        if isinstance(result, dict):
            (expected_dir / reference).write_text(json.dumps(result) + "\n")
        else:
            save(expected_dir / reference, *result[:2], 1, result[2])
        cases.append({"name": f"{algo} — {what}", "algo": algo, "input": f"tests/images/{image}",
                      "params": params, "expected": {output: f"tests/expected/{reference}"},
                      "tolerance": 0})
    (HERE / "cases.json").write_text(json.dumps(cases, ensure_ascii=False, indent=2) + "\n")

    if "--shared" in sys.argv[1:]:
        shared = HERE.parents[2] / "shared" / "images"
        save(shared / "scene_gray.pgm", 256, 256, 1, scene_gray(256, 256))
        save(shared / "scene_color.ppm", 128, 128, 3, scene_color(128, 128))
        save(shared / "scene_ascii.pgm", 32, 32, 1, scene_gray(32, 32), True)
    print(f"{len(IMAGES)} images, {len(cases)} cas")


if __name__ == "__main__":
    main()

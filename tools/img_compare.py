#!/usr/bin/env python3
"""
tools/img_compare.py — Compare deux images PGM/PPM pixel à pixel.

Sans dépendance externe : lecture/écriture Netpbm (P2/P3/P5/P6) maison.

Usage :
    python3 tools/img_compare.py a.pgm b.pgm --tolerance 2
    python3 tools/img_compare.py a.pgm b.pgm --max-report 10

Codes retour : 0 = identiques (ou écart ≤ tolérance), 1 = différentes, 2 = erreur.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

# Types autorisés à l'import (utilisable comme module dans validate.py / run_tests.py)
__all__ = ["PnmImage", "read_pnm", "compare_images", "format_report"]


class PnmImage:
    """Image Netpbm 8 bits (magic, width, height, channels, maxval, pixels)."""

    __slots__ = ("magic", "width", "height", "channels", "maxval", "pixels")

    def __init__(self, magic: str, width: int, height: int, channels: int,
                 maxval: int, pixels: bytearray) -> None:
        self.magic = magic
        self.width = width
        self.height = height
        self.channels = channels
        self.maxval = maxval
        self.pixels = pixels

    @property
    def size(self) -> int:
        return self.width * self.height * self.channels

    def at(self, x: int, y: int, c: int = 0) -> int:
        return self.pixels[(y * self.width + x) * self.channels + c]

    def __repr__(self) -> str:
        kind = "gray" if self.channels == 1 else "rgb"
        return f"<PnmImage {self.magic} {self.width}x{self.height} {kind} maxval={self.maxval}>"


class PnmError(Exception):
    """Erreur de lecture d'un fichier Netpbm."""


def _read_token(data: bytes, pos: int) -> tuple[bytes, int]:
    """Lit le prochain token Netpbm en sautant les blancs et commentaires `#`."""
    n = len(data)
    while pos < n:
        ch = data[pos]
        if ch in b" \t\r\n\v\f":
            pos += 1
        elif ch == 0x23:  # '#'
            while pos < n and data[pos] not in b"\r\n":
                pos += 1
        else:
            break
    start = pos
    while pos < n and data[pos] not in b" \t\r\n\v\f":
        pos += 1
    return data[start:pos], pos


def read_pnm(path: str | Path) -> PnmImage:
    """Lit un fichier PGM (P2/P5) ou PPM (P3/P6) 8 bits."""
    path = Path(path)
    data = path.read_bytes()
    if len(data) < 2:
        raise PnmError(f"{path} : fichier trop court")

    magic = data[:2].decode("ascii", "replace")
    binary = magic in ("P5", "P6")
    text = magic in ("P2", "P3")
    if not (binary or text):
        raise PnmError(f"{path} : format non supporté ({magic!r}), attendu P2/P3/P5/P6")

    channels = 1 if magic in ("P2", "P5") else 3
    pos = 2
    try:
        width_tok, pos = _read_token(data, pos)
        height_tok, pos = _read_token(data, pos)
        maxval_tok, pos = _read_token(data, pos)
        width = int(width_tok)
        height = int(height_tok)
        maxval = int(maxval_tok)
    except (ValueError, IndexError) as exc:
        raise PnmError(f"{path} : en-tête illisible ({exc})") from exc

    if width <= 0 or height <= 0:
        raise PnmError(f"{path} : dimensions invalides {width}x{height}")
    if not 0 < maxval <= 255:
        raise PnmError(f"{path} : maxval {maxval} non supporté (attendu 1..255)")

    if binary:
        pos += 1  # un seul blanc après maxval
        expected = width * height * channels
        body = data[pos:]
        if len(body) < expected:
            raise PnmError(
                f"{path} : données tronquées ({len(body)} octets, {expected} attendus)"
            )
        pixels = bytearray(body[:expected])
    else:
        values: list[int] = []
        while len(values) < width * height * channels:
            tok, pos = _read_token(data, pos)
            if not tok:
                break
            try:
                values.append(int(tok))
            except ValueError as exc:
                raise PnmError(f"{path} : valeur non numérique {tok!r}") from exc
        expected = width * height * channels
        if len(values) < expected:
            raise PnmError(f"{path} : données tronquées ({len(values)} valeurs, {expected} attendues)")
        pixels = bytearray(v & 0xFF for v in values[:expected])

    return PnmImage(magic, width, height, channels, maxval, pixels)


def compare_images(a: PnmImage, b: PnmImage, tolerance: int = 0) -> dict:
    """Compare deux images. Retourne un rapport détaillé (dict)."""
    report: dict = {
        "identical": False,
        "dimensions_match": True,
        "channels_match": True,
        "shape_a": (a.width, a.height, a.channels),
        "shape_b": (b.width, b.height, b.channels),
        "tolerance": tolerance,
        "max_diff": None,
        "mean_diff": None,
        "differing_pixels": None,
        "total_pixels": None,
        "first_differences": [],
    }
    if (a.width, a.height) != (b.width, b.height):
        report["dimensions_match"] = False
        report["identical"] = False
        return report
    if a.channels != b.channels:
        report["channels_match"] = False
        report["identical"] = False
        return report

    total = a.size
    max_diff = 0
    sum_diff = 0
    differing = 0
    first: list[dict] = []
    width, height, channels = a.width, a.height, a.channels

    for idx in range(total):
        diff = abs(a.pixels[idx] - b.pixels[idx])
        if diff:
            sum_diff += diff
            if diff > max_diff:
                max_diff = diff
            if diff > tolerance:
                differing += 1
                if len(first) < 20:
                    pixel = idx // channels
                    first.append({
                        "x": pixel % width,
                        "y": pixel // width,
                        "channel": idx % channels,
                        "a": a.pixels[idx],
                        "b": b.pixels[idx],
                        "diff": diff,
                    })

    report.update({
        "max_diff": max_diff,
        "mean_diff": round(sum_diff / total, 4) if total else 0.0,
        "differing_pixels": differing,
        "total_pixels": total // channels,
        "first_differences": first,
        "identical": max_diff <= tolerance,
    })
    return report


def format_report(report: dict, path_a: str, path_b: str, max_report: int = 10) -> str:
    """Rend le rapport lisible en console."""
    lines = [f"A : {path_a}", f"B : {path_b}"]
    if not report["dimensions_match"]:
        lines.append(f"❌ dimensions différentes : {report['shape_a'][:2]} ≠ {report['shape_b'][:2]}")
        return "\n".join(lines)
    if not report["channels_match"]:
        lines.append(f"❌ canaux différents : {report['shape_a'][2]} ≠ {report['shape_b'][2]}")
        return "\n".join(lines)

    w, h, c = report["shape_a"]
    lines.append(f"Format : {w}x{h} × {c} canal(aux) — {report['total_pixels']} pixels")
    lines.append(f"Écart max : {report['max_diff']} | écart moyen : {report['mean_diff']}")
    lines.append(f"Pixels au-delà de la tolérance {report['tolerance']} : {report['differing_pixels']}")
    if report["identical"]:
        lines.append("✅ Images identiques (dans la tolérance)")
    else:
        lines.append("❌ Images différentes")
        for diff in report["first_differences"][:max_report]:
            lines.append(
                f"   ({diff['x']},{diff['y']}) canal {diff['channel']} : "
                f"{diff['a']} ≠ {diff['b']} (écart {diff['diff']})"
            )
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Compare deux images PGM/PPM.")
    parser.add_argument("image_a", type=Path)
    parser.add_argument("image_b", type=Path)
    parser.add_argument("--tolerance", type=int, default=0, help="écart max autorisé par pixel (défaut 0)")
    parser.add_argument("--max-report", type=int, default=10, help="nombre de différences affichées")
    parser.add_argument("--quiet", action="store_true")
    parser.add_argument("--json", action="store_true", help="sortie JSON")
    args = parser.parse_args(argv)

    try:
        img_a = read_pnm(args.image_a)
        img_b = read_pnm(args.image_b)
    except (OSError, PnmError) as exc:
        print(f"❌ {exc}", file=sys.stderr)
        return 2

    report = compare_images(img_a, img_b, args.tolerance)
    if args.json:
        import json
        payload = dict(report)
        payload["shape_a"] = list(payload["shape_a"])
        payload["shape_b"] = list(payload["shape_b"])
        print(json.dumps(payload, ensure_ascii=False, indent=2))
    elif not args.quiet:
        print(format_report(report, str(args.image_a), str(args.image_b), args.max_report))
    return 0 if report["identical"] else 1


if __name__ == "__main__":
    sys.exit(main())

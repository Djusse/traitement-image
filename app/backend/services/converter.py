"""Conversion d'images : PNG/JPEG/PGM/PPM → PGM/PPM 8 bits, et PGM/PPM → PNG.

Le parseur Netpbm est écrit à la main afin de gérer proprement les variantes
ASCII (P2/P3), les commentaires `#` et les maxval 16 bits, ce que Pillow ne
fait pas de façon fiable.
"""

from __future__ import annotations

import logging
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from PIL import Image, UnidentifiedImageError

from config import Config

logger = logging.getLogger("traitimg.converter")

PNM_MAGICS = {"P2", "P3", "P5", "P6"}


class ConversionError(Exception):
    """Échec de conversion d'image."""


@dataclass
class PnmImage:
    magic: str
    width: int
    height: int
    channels: int
    maxval: int
    data: np.ndarray  # uint8, shape (h, w) ou (h, w, 3)

    @property
    def is_color(self) -> bool:
        return self.channels == 3

    def describe(self) -> dict:
        return {
            "width": self.width,
            "height": self.height,
            "channels": self.channels,
            "format": self.magic,
            "type": "rgb" if self.is_color else "gray",
            "maxval": self.maxval,
        }


# --------------------------------------------------------------------- lecture PNM

def _tokens(raw: bytes, start: int = 0):
    """Génère les tokens Netpbm.

    Retourne `(token, index)` où `index` pointe sur le caractère qui SUIT le
    token (souvent un blanc, parfois `#`). Le token est consommé, pas le
    séparateur : les formats binaires peuvent ainsi sauter exactement un
    unique blanc après `maxval` (indispensable puisqu'un pixel peut valoir
    0x09, 0x0A ou 0x20).
    """
    i, n = start, len(raw)
    while i < n:
        ch = raw[i:i + 1]
        if ch in b" \t\r\n\v\f":
            i += 1
            continue
        if ch == b"#":
            while i < n and raw[i:i + 1] not in b"\r\n":
                i += 1
            continue
        token_start = i
        while i < n and raw[i:i + 1] not in b" \t\r\n\v\f":
            i += 1
        yield raw[token_start:i], i


def _skip_separator(raw: bytes, pos: int) -> int:
    """Saute exactement un séparateur (CRLF compte pour un seul)."""
    if raw[pos:pos + 2] == b"\r\n":
        return pos + 2
    if pos < len(raw) and raw[pos:pos + 1] in b" \t\r\n\v\f":
        return pos + 1
    return pos


def read_pnm(path: Path) -> PnmImage:
    """Lit un PGM/PPM (P2, P3, P5, P6) et retourne des pixels uint8."""
    path = Path(path)
    try:
        raw = path.read_bytes()
    except OSError as exc:
        raise ConversionError(f"lecture impossible : {exc}") from exc

    if len(raw) < 2:
        raise ConversionError(f"{path.name} : fichier vide ou tronqué")

    magic = raw[:2].decode("ascii", "replace")
    if magic not in PNM_MAGICS:
        raise ConversionError(
            f"{path.name} : format inconnu ({magic!r}), attendu P2/P3/P5/P6"
        )
    channels = 1 if magic in ("P2", "P5") else 3

    header: list[int] = []
    pos = 2
    for token, pos in _tokens(raw, start=2):
        try:
            header.append(int(token))
        except ValueError as exc:
            raise ConversionError(
                f"{path.name} : en-tête non numérique ({token[:20]!r})"
            ) from exc
        if len(header) == 3:
            break
    if len(header) != 3:
        raise ConversionError(f"{path.name} : en-tête incomplet")

    width, height, maxval = header
    if width <= 0 or height <= 0:
        raise ConversionError(f"{path.name} : dimensions invalides {width}×{height}")
    if maxval <= 0 or maxval > 65535:
        raise ConversionError(f"{path.name} : maxval invalide ({maxval})")

    if magic in ("P5", "P6"):
        # `pos` pointe sur le séparateur suivant maxval : on en saute un seul.
        body = raw[_skip_separator(raw, pos):]
        count = width * height * channels
        if maxval < 256:
            expected = count
            if len(body) < expected:
                raise ConversionError(
                    f"{path.name} : données tronquées ({len(body)} octets, {expected} attendus)"
                )
            arr = np.frombuffer(body[:expected], dtype=np.uint8)
        else:
            expected = count * 2
            if len(body) < expected:
                raise ConversionError(
                    f"{path.name} : données tronquées ({len(body)} octets, {expected} attendus)"
                )
            arr16 = np.frombuffer(body[:expected], dtype=">u2")
            arr = np.round(arr16.astype(np.float64) * 255.0 / maxval).astype(np.uint8)
    else:
        values: list[int] = []
        count = width * height * channels
        for token, _ in _tokens(raw, start=pos):
            if len(values) >= count:
                break
            try:
                values.append(int(token))
            except ValueError as exc:
                raise ConversionError(
                    f"{path.name} : valeur non numérique {token[:20]!r}"
                ) from exc
        if len(values) < count:
            raise ConversionError(
                f"{path.name} : données tronquées ({len(values)} valeurs, {count} attendues)"
            )
        arr8 = np.array(values[:count], dtype=np.float64)
        if maxval != 255:
            arr8 = np.round(arr8 * 255.0 / maxval)
        arr = np.clip(arr8, 0, 255).astype(np.uint8)

    shape = (height, width) if channels == 1 else (height, width, 3)
    return PnmImage(magic, width, height, channels, maxval, arr.reshape(shape))


def write_pnm(image: PnmImage, path: Path) -> Path:
    """Écrit une image 8 bits en P5 (gris) ou P6 (couleur)."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    magic = "P5" if image.channels == 1 else "P6"
    header = f"{magic}\n{image.width} {image.height}\n{Config.PGM_PPM_MAXVAL}\n".encode("ascii")
    data = np.ascontiguousarray(image.data, dtype=np.uint8).tobytes()
    path.write_bytes(header + data)
    return path


def needs_ascii_copy(path: Path) -> bool:
    """Vrai si le `imgio.c` de référence ne saurait pas relire ce P5/P6.

    Il saute *tous* les blancs (et commentaires `#`) après maxval, y compris
    ceux qui sont en réalité les premiers pixels.
    """
    with Path(path).open("rb") as handle:
        raw = handle.read(1024)
    if raw[:2] not in (b"P5", b"P6"):
        return False
    pos = 2
    for index, (_, pos) in enumerate(_tokens(raw, start=2)):
        if index == 2:
            break
    start = _skip_separator(raw, pos)
    return raw[start:start + 1] in (b"\t", b"\n", b"\r", b" ", b"#")


def write_pnm_ascii(image: PnmImage, path: Path) -> Path:
    """Écrit une image 8 bits en P2 (gris) ou P3 (couleur)."""
    magic = "P2" if image.channels == 1 else "P3"
    rows = image.data.reshape(image.height, -1).tolist()
    body = "\n".join(" ".join(map(str, row)) for row in rows)
    Path(path).write_text(f"{magic}\n{image.width} {image.height}\n255\n{body}\n",
                          encoding="ascii")
    return Path(path)


# ----------------------------------------------------------------------- service

class ImageConverter:
    """Service de conversion d'images pour l'interface web."""

    # ---------------------------------------------------------------- entrées

    def load_any(self, path: Path) -> PnmImage:
        """Charge PNG/JPEG/PGM/PPM en mémoire, toujours en 8 bits."""
        path = Path(path)
        if not path.is_file():
            raise ConversionError(f"fichier introuvable : {path.name}")

        try:
            with path.open("rb") as handle:
                magic = handle.read(2)
        except OSError as exc:
            raise ConversionError(f"lecture impossible : {exc}") from exc

        if magic.decode("ascii", "replace") in PNM_MAGICS:
            image = read_pnm(path)
        else:
            image = self._load_with_pillow(path)

        if image.width > Config.MAX_IMAGE_DIMENSION or image.height > Config.MAX_IMAGE_DIMENSION:
            raise ConversionError(
                f"image trop grande ({image.width}×{image.height}), "
                f"maximum {Config.MAX_IMAGE_DIMENSION}px"
            )
        return image

    @staticmethod
    def _load_with_pillow(path: Path) -> PnmImage:
        try:
            with Image.open(path) as img:
                img.load()
                if img.mode in ("RGBA", "LA", "P"):
                    # Aplatit la transparence sur fond blanc
                    rgba = img.convert("RGBA")
                    background = Image.new("RGBA", rgba.size, (255, 255, 255, 255))
                    img = Image.alpha_composite(background, rgba).convert("RGB")
                elif img.mode in ("I;16", "I", "F"):
                    arr = np.array(img, dtype=np.float64)
                    maxv = arr.max() if arr.size else 0
                    if maxv > 0:
                        arr = arr * 255.0 / maxv
                    gray = np.clip(arr, 0, 255).astype(np.uint8)
                    return PnmImage("P5", gray.shape[1], gray.shape[0], 1, 255, gray)
                elif img.mode not in ("L", "RGB"):
                    img = img.convert("RGB" if img.mode in ("CMYK", "YCbCr") else "L")

                arr = np.array(img, dtype=np.uint8)
        except (UnidentifiedImageError, OSError, ValueError) as exc:
            raise ConversionError(f"image illisible ({exc})") from exc

        if arr.ndim == 2:
            return PnmImage("P5", arr.shape[1], arr.shape[0], 1, 255, arr)
        if arr.ndim == 3 and arr.shape[2] >= 3:
            return PnmImage("P6", arr.shape[1], arr.shape[0], 3, 255,
                            np.ascontiguousarray(arr[:, :, :3]))
        raise ConversionError("format de pixels non supporté")

    # --------------------------------------------------------------- sorties

    def to_pgm_ppm(
        self,
        input_path: Path,
        output_path: Path,
        force_gray: bool = False,
    ) -> dict:
        """Convertit une image quelconque en PGM/PPM 8 bits.

        Retourne un descripteur {width, height, channels, format, bytes}.
        """
        image = self.load_any(input_path)
        if force_gray and image.is_color:
            image = self.to_grayscale(image)
        write_pnm(image, output_path)
        info = image.describe()
        info["bytes"] = Path(output_path).stat().st_size
        info["path"] = str(output_path)
        return info

    @staticmethod
    def to_grayscale(image: PnmImage) -> PnmImage:
        """Conversion BT.601 (0.299R + 0.587G + 0.114B), arrondi."""
        if not image.is_color:
            return image
        rgb = image.data.astype(np.float64)
        gray = 0.299 * rgb[:, :, 0] + 0.587 * rgb[:, :, 1] + 0.114 * rgb[:, :, 2]
        arr = np.clip(np.round(gray), 0, 255).astype(np.uint8)
        return PnmImage("P5", image.width, image.height, 1, 255, arr)

    def to_png(self, pnm_path: Path, png_path: Path, scale: int = 1) -> Path:
        """Convertit un PGM/PPM en PNG pour l'affichage navigateur."""
        image = read_pnm(pnm_path)
        png_path = Path(png_path)
        png_path.parent.mkdir(parents=True, exist_ok=True)

        if scale > 1 and min(image.width, image.height) * scale <= 4096:
            arr = np.repeat(np.repeat(image.data, scale, axis=0), scale, axis=1)
        else:
            arr = image.data

        mode = "L" if image.channels == 1 else "RGB"
        Image.fromarray(arr, mode=mode).save(png_path, format="PNG", optimize=True)
        return png_path

    def to_thumbnail(self, pnm_path: Path, png_path: Path, size: int = 512) -> Path:
        """Produit une vignette PNG (utile pour l'historique)."""
        image = read_pnm(pnm_path)
        mode = "L" if image.channels == 1 else "RGB"
        thumb = Image.fromarray(image.data, mode=mode)
        thumb.thumbnail((size, size), Image.Resampling.LANCZOS)
        png_path = Path(png_path)
        png_path.parent.mkdir(parents=True, exist_ok=True)
        thumb.save(png_path, format="PNG", optimize=True)
        return png_path

    # ------------------------------------------------------------------ infos

    def inspect(self, path: Path) -> dict:
        """Retourne les métadonnées d'une image sans écrire de fichier."""
        image = self.load_any(path)
        info = image.describe()
        info["bytes"] = Path(path).stat().st_size
        return info

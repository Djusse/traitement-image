"""Configuration du journal applicatif."""

from __future__ import annotations

import logging
import sys
from logging.handlers import RotatingFileHandler

from config import Config


def setup_logging(debug: bool = False) -> logging.Logger:
    """Configure un logger console + fichier rotatif dans app/backend/logs."""
    Config.ensure_dirs()
    level = logging.DEBUG if debug else logging.INFO
    logger = logging.getLogger("traitimg")
    logger.setLevel(level)
    if logger.handlers:
        return logger

    formatter = logging.Formatter(
        "%(asctime)s %(levelname)-7s %(name)s — %(message)s",
        datefmt="%H:%M:%S",
    )

    console = logging.StreamHandler(sys.stderr)
    console.setFormatter(formatter)
    logger.addHandler(console)

    try:
        file_handler = RotatingFileHandler(
            Config.LOG_DIR / "backend.log",
            maxBytes=2 * 1024 * 1024,
            backupCount=3,
            encoding="utf-8",
        )
        file_handler.setFormatter(formatter)
        logger.addHandler(file_handler)
    except OSError:
        logger.warning("Impossible d'ouvrir le fichier de log")

    logger.propagate = False
    return logger

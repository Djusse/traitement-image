"""Configuration centrale du backend.

Tous les chemins sont dérivés de la racine du dépôt afin que l'application
fonctionne quel que soit le répertoire courant.
"""

from __future__ import annotations

import os
from pathlib import Path


class Config:
    # app/backend/config.py -> parents[2] == racine du dépôt
    BASE_DIR = Path(__file__).resolve().parents[2]
    APP_DIR = BASE_DIR / "app"
    ALGOS_DIR = BASE_DIR / "algos"
    SHARED_IMAGES_DIR = BASE_DIR / "shared" / "images"
    TOOLS_DIR = BASE_DIR / "tools"
    REGISTRY_PATH = BASE_DIR / "registry.json"

    UPLOAD_DIR = APP_DIR / "uploads"
    WORKDIR = APP_DIR / "workdir"
    RESULTS_DIR = APP_DIR / "results"
    DATABASE_DIR = APP_DIR / "database"
    DATABASE_PATH = DATABASE_DIR / "app.db"
    LOG_DIR = APP_DIR / "backend" / "logs"
    FRONTEND_DIST = APP_DIR / "frontend" / "dist"

    # Limites de sécurité
    MAX_UPLOAD_SIZE = 10 * 1024 * 1024
    EXECUTION_TIMEOUT = 10
    MAX_IMAGE_DIMENSION = 2048
    ALLOWED_UPLOAD_FORMATS = {"png", "jpg", "jpeg", "pgm", "ppm", "pnm"}
    PGM_PPM_MAXVAL = 255

    # Divers
    MAX_JSON_PREVIEW_BYTES = 512 * 1024
    MAX_STDERR_CHARS = 4000
    HISTORY_LIMIT = 200

    HOST = os.environ.get("TRAITIMG_HOST", "127.0.0.1")
    PORT = int(os.environ.get("TRAITIMG_PORT", "5000"))
    DEBUG = os.environ.get("TRAITIMG_DEBUG", "0") == "1"
    SECRET_KEY = os.environ.get("SECRET_KEY") or "traitimg-dev-secret-change-me"
    # Origines autorisées, séparées par des virgules (`*` : toutes)
    CORS_ORIGINS = [
        origin.strip() for origin in os.environ.get(
            "TRAITIMG_CORS", "http://localhost:3000,http://127.0.0.1:3000"
        ).split(",") if origin.strip()
    ]

    @classmethod
    def ensure_dirs(cls) -> None:
        """Crée les dossiers de travail nécessaires au démarrage."""
        for directory in (
            cls.UPLOAD_DIR,
            cls.WORKDIR,
            cls.RESULTS_DIR,
            cls.DATABASE_DIR,
            cls.LOG_DIR,
        ):
            directory.mkdir(parents=True, exist_ok=True)

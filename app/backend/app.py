#!/usr/bin/env python3
"""Point d'entrée du backend Flask — interface de test des algorithmes.

Lancement (développement) :
    cd app/backend
    ./venv/bin/python app.py
    # ou : ./venv/bin/flask --app app run --port 5000

Lancement (production légère, sert aussi le build React) :
    cd app/frontend && npm run build
    cd ../backend && ./venv/bin/python app.py --serve-frontend
"""

from __future__ import annotations

import argparse
import logging
import sys
from pathlib import Path
from urllib.parse import urlsplit

# Permet `python app.py` depuis app/backend sans package installé
sys.path.insert(0, str(Path(__file__).resolve().parent))

from flask import Flask, jsonify, request, send_from_directory
from flask_cors import CORS

from config import Config
from models.database import Database
from services.converter import ImageConverter
from services.errors import ApiError
from services.executor import BinaryExecutor
from services.lots import LotService, scan_registry
from services.registry import RegistryService
from utils.logger import setup_logging

logger = setup_logging(Config.DEBUG)


class AppContext:
    """Conteneur de services partagés (registry, DB, converter, executor)."""

    def __init__(self) -> None:
        Config.ensure_dirs()
        self.registry = RegistryService(Config.REGISTRY_PATH)
        self.db = Database(Config.DATABASE_PATH)
        self.converter = ImageConverter()
        self.executor = BinaryExecutor(self.converter)
        self.lots = LotService()


def create_app(serve_frontend: bool = False) -> Flask:
    """Application factory Flask."""
    app = Flask(__name__, static_folder=None)
    app.config["MAX_CONTENT_LENGTH"] = Config.MAX_UPLOAD_SIZE + 1024
    app.config["JSON_SORT_KEYS"] = False
    app.secret_key = Config.SECRET_KEY
    app.extensions["traitimg"] = AppContext()

    CORS(app, resources={r"/api/*": {"origins": Config.CORS_ORIGINS}})

    from api import algorithms, execute, history, images, lots, pipeline, results

    for module in (algorithms, images, execute, results, history, pipeline, lots):
        app.register_blueprint(module.bp, url_prefix="/api")

    @app.before_request
    def reject_foreign_origin():
        """Une page web tierce ne doit pas pouvoir piloter l'application locale."""
        origin = request.headers.get("Origin")
        if request.method in ("GET", "HEAD", "OPTIONS") or not origin:
            return None
        allowed = Config.CORS_ORIGINS
        host = urlsplit(origin).hostname
        if (host in ("localhost", "127.0.0.1") or urlsplit(origin).netloc == request.host
                or "*" in allowed or origin in allowed):
            return None
        raise ApiError(f"origine refusée : {origin}", status=403, code="forbidden_origin")

    # ------------------------------------------------------------------ errors

    @app.errorhandler(ApiError)
    def handle_api_error(error: ApiError):
        payload = {"error": error.message, "code": error.code}
        if error.details is not None:
            payload["details"] = error.details
        return jsonify(payload), error.status

    @app.errorhandler(404)
    def handle_404(error):
        if request.path.startswith("/api/"):
            return jsonify({"error": "route inconnue", "code": "not_found",
                            "path": request.path}), 404
        return _serve_spa(request.path)

    @app.errorhandler(413)
    def handle_413(error):
        return jsonify({
            "error": f"fichier trop volumineux (max {Config.MAX_UPLOAD_SIZE // (1024 * 1024)} Mo)",
            "code": "file_too_large",
        }), 413

    @app.errorhandler(Exception)
    def handle_unexpected(error: Exception):
        logger.exception("Erreur non gérée sur %s", request.path)
        return jsonify({"error": "erreur interne du serveur", "code": "internal",
                        "details": str(error)}), 500

    # ------------------------------------------------------------------- infos

    @app.get("/api/health")
    def health():
        ctx: AppContext = app.extensions["traitimg"]
        return jsonify({
            "status": "ok",
            "registry": ctx.registry.summary(),
            "database": str(Config.DATABASE_PATH),
            "execution_timeout": Config.EXECUTION_TIMEOUT,
            "max_upload_mb": Config.MAX_UPLOAD_SIZE // (1024 * 1024),
        })

    @app.get("/api")
    def api_index():
        return jsonify({
            "name": "Traitement d'Image — API de test",
            "version": "1.0",
            "endpoints": [
                "GET  /api/health",
                "GET  /api/algorithms",
                "GET  /api/algorithms/<id>",
                "GET  /api/registry",
                "POST /api/registry/refresh",
                "POST /api/images/upload",
                "GET  /api/images",
                "GET  /api/images/<id>",
                "GET  /api/images/<id>/preview",
                "GET  /api/images/<id>/download",
                "POST /api/execute",
                "POST /api/execute/batch",
                "GET  /api/results/<run>/<file>",
                "GET  /api/results/<run>/download.zip",
                "GET  /api/samples",
                "POST /api/samples/import",
                "GET  /api/lots",
                "POST /api/lots/<lot>/<build|tests|validate>",
                "GET  /api/history",
                "GET  /api/history/<id>",
                "GET  /api/stats",
                "GET  /api/report",
                "GET  /api/pipelines",
                "POST /api/pipelines",
                "POST /api/pipelines/run",
            ],
        })

    # ------------------------------------------------------- frontend statique

    if serve_frontend and Config.FRONTEND_DIST.is_dir():
        @app.get("/")
        def index():
            return send_from_directory(Config.FRONTEND_DIST, "index.html")

        @app.get("/<path:path>")
        def assets(path: str):
            return _serve_spa(path)

    def _serve_spa(path: str):
        # Une route /api/... inconnue doit rester une erreur JSON, pas du HTML
        if path == "api" or path.startswith("api/"):
            return jsonify({"error": "route inconnue", "code": "not_found",
                            "path": request.path}), 404
        dist = Config.FRONTEND_DIST
        if not dist.is_dir():
            return jsonify({
                "error": "frontend non compilé",
                "code": "frontend_missing",
                "hint": "cd app/frontend && npm install && npm run build",
            }), 404
        candidate = (dist / path).resolve()
        if candidate.is_file() and dist.resolve() in candidate.parents:
            return send_from_directory(dist, path)
        return send_from_directory(dist, "index.html")

    return app


def main() -> None:
    parser = argparse.ArgumentParser(description="Backend Flask de l'interface web")
    parser.add_argument("--serve-frontend", action="store_true",
                        help="sert aussi app/frontend/dist (build Vite)")
    parser.add_argument("--host", default=Config.HOST)
    parser.add_argument("--port", type=int, default=Config.PORT)
    parser.add_argument("--debug", action="store_true", default=Config.DEBUG)
    args = parser.parse_args()

    scan_registry()  # prend en compte les lots compilés depuis le dernier lancement
    flask_app = create_app(serve_frontend=args.serve_frontend)
    logger.info("API prête : http://%s:%d/api  (registry=%s)",
                args.host, args.port, Config.REGISTRY_PATH)
    if args.serve_frontend:
        logger.info("Frontend servi depuis %s", Config.FRONTEND_DIST)
    flask_app.run(host=args.host, port=args.port, debug=args.debug, threaded=True)


if __name__ == "__main__":
    main()

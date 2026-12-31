"""Accès SQLite (historique des images, exécutions et pipelines)."""

from __future__ import annotations

import json
import sqlite3
import threading
from pathlib import Path
from typing import Any

from config import Config
from utils.filemanager import iso_now, new_id

SCHEMA = """
CREATE TABLE IF NOT EXISTS images (
    id                TEXT PRIMARY KEY,
    filename          TEXT NOT NULL,
    upload_timestamp  TEXT NOT NULL,
    width             INTEGER,
    height            INTEGER,
    channels          INTEGER,
    format            TEXT,
    pgm_path          TEXT NOT NULL,
    original_path     TEXT,
    file_size         INTEGER
);

CREATE TABLE IF NOT EXISTS executions (
    id                TEXT PRIMARY KEY,
    timestamp         TEXT NOT NULL,
    image_id          TEXT,
    input_path        TEXT,
    algorithm_id      TEXT NOT NULL,
    algorithm_label   TEXT,
    algorithm_group   TEXT,
    params_json       TEXT,
    execution_time_ms REAL,
    status            TEXT NOT NULL,
    error_code        INTEGER,
    error_message     TEXT,
    work_dir          TEXT,
    outputs_json      TEXT,
    FOREIGN KEY (image_id) REFERENCES images (id)
);

CREATE TABLE IF NOT EXISTS pipelines (
    id                TEXT PRIMARY KEY,
    name              TEXT NOT NULL,
    description       TEXT,
    created_at        TEXT NOT NULL,
    steps_json        TEXT NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_executions_timestamp ON executions (timestamp DESC);
CREATE INDEX IF NOT EXISTS idx_executions_algorithm ON executions (algorithm_id);
CREATE INDEX IF NOT EXISTS idx_images_timestamp ON images (upload_timestamp DESC);
"""


class Database:
    """Connexion SQLite sérialisée (thread-safe pour Flask en dev)."""

    def __init__(self, path: Path | None = None) -> None:
        self.path = Path(path) if path else Config.DATABASE_PATH
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self._lock = threading.Lock()
        self._conn = sqlite3.connect(self.path, check_same_thread=False)
        self._conn.row_factory = sqlite3.Row
        self._conn.execute("PRAGMA foreign_keys = ON")
        self._conn.executescript(SCHEMA)
        self._conn.commit()

    def close(self) -> None:
        with self._lock:
            self._conn.close()

    # ------------------------------------------------------------------ images

    def add_image(
        self,
        *,
        filename: str,
        width: int,
        height: int,
        channels: int,
        fmt: str,
        pgm_path: str,
        original_path: str | None,
        file_size: int | None,
        image_id: str | None = None,
    ) -> str:
        image_id = image_id or new_id("img_")
        with self._lock:
            self._conn.execute(
                """INSERT INTO images
                   (id, filename, upload_timestamp, width, height, channels,
                    format, pgm_path, original_path, file_size)
                   VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)""",
                (
                    image_id, filename, iso_now(), width, height, channels,
                    fmt, pgm_path, original_path, file_size,
                ),
            )
            self._conn.commit()
        return image_id

    def get_image(self, image_id: str) -> dict | None:
        with self._lock:
            row = self._conn.execute(
                "SELECT * FROM images WHERE id = ?", (image_id,)
            ).fetchone()
        return dict(row) if row else None

    def list_images(self, limit: int = 50) -> list[dict]:
        with self._lock:
            rows = self._conn.execute(
                "SELECT * FROM images ORDER BY upload_timestamp DESC LIMIT ?",
                (limit,),
            ).fetchall()
        return [dict(r) for r in rows]

    def delete_image(self, image_id: str) -> None:
        """Supprime une image ; ses exécutions restent dans l'historique."""
        with self._lock:
            self._conn.execute(
                "UPDATE executions SET image_id = NULL WHERE image_id = ?", (image_id,)
            )
            self._conn.execute("DELETE FROM images WHERE id = ?", (image_id,))
            self._conn.commit()

    # -------------------------------------------------------------- executions

    def add_execution(
        self,
        *,
        execution_id: str,
        image_id: str | None,
        input_path: str,
        algorithm_id: str,
        algorithm_label: str,
        algorithm_group: str,
        params: dict,
        execution_time_ms: float | None,
        status: str,
        error_code: int | None = None,
        error_message: str | None = None,
        work_dir: str | None = None,
        outputs: list[dict] | None = None,
    ) -> str:
        with self._lock:
            self._conn.execute(
                """INSERT OR REPLACE INTO executions
                   (id, timestamp, image_id, input_path, algorithm_id,
                    algorithm_label, algorithm_group, params_json,
                    execution_time_ms, status, error_code, error_message,
                    work_dir, outputs_json)
                   VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)""",
                (
                    execution_id, iso_now(), image_id, input_path, algorithm_id,
                    algorithm_label, algorithm_group,
                    json.dumps(params, ensure_ascii=False),
                    execution_time_ms, status, error_code, error_message,
                    work_dir, json.dumps(outputs or [], ensure_ascii=False),
                ),
            )
            self._conn.commit()
        return execution_id

    def get_execution(self, execution_id: str) -> dict | None:
        with self._lock:
            row = self._conn.execute(
                "SELECT * FROM executions WHERE id = ?", (execution_id,)
            ).fetchone()
        return self._decode_execution(row) if row else None

    def list_executions(self, limit: int = 50, offset: int = 0) -> tuple[list[dict], int]:
        with self._lock:
            rows = self._conn.execute(
                "SELECT * FROM executions ORDER BY timestamp DESC, rowid DESC LIMIT ? OFFSET ?",
                (limit, offset),
            ).fetchall()
            total = self._conn.execute("SELECT COUNT(*) FROM executions").fetchone()[0]
        return [self._decode_execution(r) for r in rows], int(total)

    def delete_execution(self, execution_id: str) -> bool:
        with self._lock:
            cur = self._conn.execute("DELETE FROM executions WHERE id = ?", (execution_id,))
            self._conn.commit()
        return cur.rowcount > 0

    @staticmethod
    def _decode_execution(row: sqlite3.Row) -> dict:
        data = dict(row)
        data["params"] = json.loads(data.pop("params_json") or "{}")
        data["outputs"] = json.loads(data.pop("outputs_json") or "[]")
        return data

    # ---------------------------------------------------------------- pipelines

    def add_pipeline(self, name: str, description: str, steps: list[dict]) -> str:
        pipeline_id = new_id("pipe_")
        with self._lock:
            self._conn.execute(
                """INSERT INTO pipelines (id, name, description, created_at, steps_json)
                   VALUES (?, ?, ?, ?, ?)""",
                (pipeline_id, name, description, iso_now(),
                 json.dumps(steps, ensure_ascii=False)),
            )
            self._conn.commit()
        return pipeline_id

    def list_pipelines(self, limit: int = 50) -> list[dict]:
        with self._lock:
            rows = self._conn.execute(
                "SELECT * FROM pipelines ORDER BY created_at DESC LIMIT ?", (limit,)
            ).fetchall()
        result = []
        for row in rows:
            item = dict(row)
            item["steps"] = json.loads(item.pop("steps_json") or "[]")
            result.append(item)
        return result

    def get_pipeline(self, pipeline_id: str) -> dict | None:
        with self._lock:
            row = self._conn.execute(
                "SELECT * FROM pipelines WHERE id = ?", (pipeline_id,)
            ).fetchone()
        if not row:
            return None
        item = dict(row)
        item["steps"] = json.loads(item.pop("steps_json") or "[]")
        return item

    def delete_pipeline(self, pipeline_id: str) -> bool:
        with self._lock:
            cur = self._conn.execute("DELETE FROM pipelines WHERE id = ?", (pipeline_id,))
            self._conn.commit()
        return cur.rowcount > 0

    # -------------------------------------------------------------------- stats

    def stats(self) -> dict[str, Any]:
        with self._lock:
            total_exec = self._conn.execute("SELECT COUNT(*) FROM executions").fetchone()[0]
            ok_exec = self._conn.execute(
                "SELECT COUNT(*) FROM executions WHERE status = 'ok'"
            ).fetchone()[0]
            total_images = self._conn.execute("SELECT COUNT(*) FROM images").fetchone()[0]
            avg_ms = self._conn.execute(
                "SELECT AVG(execution_time_ms) FROM executions WHERE status = 'ok'"
            ).fetchone()[0]
        return {
            "executions": int(total_exec),
            "successful": int(ok_exec),
            "failed": int(total_exec) - int(ok_exec),
            "images": int(total_images),
            "average_ms": round(avg_ms, 1) if avg_ms is not None else None,
        }

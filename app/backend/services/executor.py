"""Exécution des binaires `traitimg-mXX` en sous-processus sécurisé."""

from __future__ import annotations

import json
import logging
import subprocess
import time
from dataclasses import dataclass, field
from pathlib import Path

from config import Config
from services.converter import ImageConverter
from utils.filemanager import new_id, remove_tree

logger = logging.getLogger("traitimg.executor")


class ExecutorError(Exception):
    def __init__(self, message: str, code: int = 5, stderr: str = "", run_id: str | None = None):
        super().__init__(message)
        self.message = message
        self.code = code
        self.stderr = stderr
        self.run_id = run_id


@dataclass
class ExecutionResult:
    status: str
    run_id: str
    work_dir: Path
    execution_time_ms: float
    outputs: list[dict] = field(default_factory=list)
    stdout: str = ""
    stderr: str = ""
    command: list[str] = field(default_factory=list)

    def to_dict(self) -> dict:
        return {
            "status": self.status,
            "run_id": self.run_id,
            "work_dir": str(self.work_dir),
            "execution_time_ms": round(self.execution_time_ms, 2),
            "outputs": self.outputs,
            "command": self.command,
        }


class BinaryExecutor:
    """Lance un algorithme et collecte ses sorties.

    Le protocole stdout est strict : une seule ligne JSON
    `{"status":"ok","outputs":[...],"ms":...}` ou
    `{"status":"error","code":N,"message":"..."}`.
    """

    def __init__(self, converter: ImageConverter | None = None) -> None:
        self.converter = converter or ImageConverter()

    # ---------------------------------------------------------------- public

    def execute(
        self,
        *,
        binary_path: Path,
        algo_id: str,
        input_path: Path,
        params: dict[str, str] | None = None,
        timeout: float | None = None,
        run_id: str | None = None,
    ) -> ExecutionResult:
        binary_path = Path(binary_path)
        input_path = Path(input_path)
        if not binary_path.is_file():
            raise ExecutorError(
                f"binaire introuvable : {binary_path.relative_to(Config.BASE_DIR)}",
                code=5,
            )
        if not input_path.is_file():
            raise ExecutorError(f"image d'entrée introuvable : {input_path.name}", code=3)

        run_id = run_id or new_id("run_")
        work_dir = Config.WORKDIR / run_id
        work_dir.mkdir(parents=True, exist_ok=True)

        command = [
            str(binary_path),
            algo_id,
            "--in", str(input_path),
            "--out", str(work_dir),
        ]
        for name, value in (params or {}).items():
            command.extend(["--param", f"{name}={value}"])

        started = time.perf_counter()
        try:
            proc = subprocess.run(
                command,
                capture_output=True,
                text=True,
                timeout=timeout if timeout is not None else Config.EXECUTION_TIMEOUT,
                cwd=str(binary_path.parent.parent),
                shell=False,
                env={
                    "PATH": "/usr/local/bin:/usr/bin:/bin",
                    "HOME": str(Config.WORKDIR),
                    "LC_ALL": "C.UTF-8",
                },
            )
        except subprocess.TimeoutExpired:
            elapsed = (time.perf_counter() - started) * 1000
            raise ExecutorError(
                f"délai de {Config.EXECUTION_TIMEOUT}s dépassé pour `{algo_id}`",
                code=5,
                run_id=run_id,
            ) from None
        except OSError as exc:
            raise ExecutorError(f"exécution impossible : {exc}", code=5) from exc

        elapsed = (time.perf_counter() - started) * 1000
        logger.info("run %s : %s → code %d (%.1f ms)",
                    run_id, algo_id, proc.returncode, elapsed)

        payload = self._parse_stdout(proc.stdout)

        if proc.returncode != 0 or (payload and payload.get("status") == "error"):
            code = (payload or {}).get("code", proc.returncode or 5)
            message = (payload or {}).get("message") or f"échec de `{algo_id}`"
            raise ExecutorError(
                message,
                code=int(code),
                stderr=(proc.stderr or "")[-Config.MAX_STDERR_CHARS:],
                run_id=run_id,
            )

        outputs = self._collect_outputs(work_dir, payload)
        # `ms` n'est utilisé que s'il est renseigné (certains binaires renvoient 0) ;
        # on retombe sinon sur la mesure murale du subprocess.
        reported_ms = (payload or {}).get("ms")
        duration_ms = reported_ms if isinstance(reported_ms, (int, float)) and reported_ms > 0 \
            else elapsed
        return ExecutionResult(
            status="ok",
            run_id=run_id,
            work_dir=work_dir,
            execution_time_ms=duration_ms,
            outputs=outputs,
            stdout=(proc.stdout or "")[:2000],
            stderr=(proc.stderr or "")[-Config.MAX_STDERR_CHARS:],
            command=command,
        )

    # --------------------------------------------------------------- helpers

    @staticmethod
    def _parse_stdout(stdout: str) -> dict | None:
        """Extrait la ligne JSON du stdout (la dernière ligne non vide)."""
        lines = [line.strip() for line in (stdout or "").splitlines() if line.strip()]
        if not lines:
            return None
        for line in reversed(lines):
            if line.startswith("{"):
                try:
                    return json.loads(line)
                except json.JSONDecodeError:
                    continue
        return None

    def _collect_outputs(self, work_dir: Path, payload: dict | None) -> list[dict]:
        """Liste les fichiers produits, convertit les images en PNG."""
        declared = (payload or {}).get("outputs") or []
        files: list[Path] = []

        if declared:
            for name in declared:
                candidate = (work_dir / Path(str(name)).name).resolve()
                if candidate.is_file() and work_dir.resolve() in candidate.parents:
                    files.append(candidate)
        if not files:
            files = sorted(
                (p for p in work_dir.iterdir() if p.is_file() and not p.name.startswith(".")),
                key=lambda p: p.name,
            )

        outputs: list[dict] = []
        for path in files:
            suffix = path.suffix.lower()
            entry = {
                "filename": path.name,
                "type": "file",
                "size": path.stat().st_size,
                "path": str(path),
            }
            if suffix in (".pgm", ".ppm", ".pnm"):
                entry["type"] = "image"
                entry["format"] = "ppm" if suffix == ".ppm" else "pgm"
                png_path = path.with_suffix(".png")
                try:
                    self.converter.to_png(path, png_path)
                    entry["png"] = png_path.name
                    entry["preview_url"] = (
                        f"/api/results/{work_dir.name}/{png_path.name}"
                    )
                except Exception as exc:  # conversion best-effort
                    logger.warning("PNG impossible pour %s : %s", path.name, exc)
            elif suffix == ".json":
                entry["type"] = "json"
                entry["download_url"] = f"/api/results/{work_dir.name}/{path.name}"
            outputs.append(entry)
        return outputs

    @staticmethod
    def cleanup(work_dir: Path) -> None:
        remove_tree(work_dir)

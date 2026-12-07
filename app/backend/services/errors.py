"""Exceptions métier traduites en réponses JSON par l'API."""

from __future__ import annotations

from typing import Any


class ApiError(Exception):
    """Erreur exposée au client avec un statut HTTP et un code stable."""

    def __init__(
        self,
        message: str,
        status: int = 400,
        code: str = "bad_request",
        details: Any = None,
    ) -> None:
        super().__init__(message)
        self.message = message
        self.status = status
        self.code = code
        self.details = details


class NotFoundError(ApiError):
    def __init__(self, message: str) -> None:
        super().__init__(message, status=404, code="not_found")


class ValidationError(ApiError):
    """Paramètres invalides : liste d'erreurs détaillées."""

    def __init__(self, errors: list[str]) -> None:
        super().__init__(
            "Paramètres invalides",
            status=400,
            code="invalid_params",
            details=errors,
        )
        self.errors = errors


class ExecutionError(ApiError):
    """Échec d'exécution d'un binaire (code retour 2..5)."""

    STATUS_BY_CODE = {
        2: 400,   # argument / paramètre invalide
        3: 422,   # image illisible
        4: 400,   # opération impossible
        5: 500,   # erreur interne
    }

    def __init__(
        self,
        message: str,
        code: int = 5,
        stderr: str = "",
        run_id: str | None = None,
    ) -> None:
        super().__init__(
            message,
            status=self.STATUS_BY_CODE.get(code, 500),
            code=f"binary_error_{code}",
            details={"stderr": stderr, "run_id": run_id},
        )
        self.binary_code = code
        self.stderr = stderr
        self.run_id = run_id

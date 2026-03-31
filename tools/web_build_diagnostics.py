from __future__ import annotations

import json
from pathlib import Path


def _repo_relative_path(repo_root: Path, value: Path) -> str:
    return value.resolve().relative_to(repo_root.resolve()).as_posix()


class WebBuildDiagnosticError(ValueError):
    def __init__(
        self,
        code: str,
        message: str,
        *,
        source_module: str | None = None,
        metadata_path: Path | None = None,
        field: str | None = None,
        page_path: Path | None = None,
    ) -> None:
        super().__init__(message)
        self.code = code
        self.message = message
        self.source_module = source_module
        self.metadata_path = metadata_path
        self.field = field
        self.page_path = page_path

    def to_record(self, repo_root: Path) -> dict:
        record = {
            "code": self.code,
            "message": self.message,
        }
        if self.source_module is not None:
            record["sourceModule"] = self.source_module
        if self.metadata_path is not None:
            record["metadataPath"] = _repo_relative_path(repo_root, self.metadata_path)
        if self.field is not None:
            record["field"] = self.field
        if self.page_path is not None:
            record["pagePath"] = _repo_relative_path(repo_root, self.page_path)
        return record


def write_diagnostics_file(repo_root: Path, target: str | None, errors: list[dict], generated_by: str) -> Path:
    output_path = repo_root / "web" / "src" / "modules" / "navigation-diagnostics.generated.json"
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "contractVersion": 1,
        "generatedBy": generated_by,
        "target": target,
        "errors": errors,
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    return output_path
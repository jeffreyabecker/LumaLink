#!/usr/bin/env python3
"""Generate emitted OpenAPI artifacts for firmware and web consumers."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

try:
    import yaml
except ImportError as exc:  # pragma: no cover
    raise SystemExit(f"[gen-http-openapi] PyYAML is required: {exc}") from exc

try:
    Import("env")
except Exception:
    env = None


DRAFT_PATH = Path("docs/backlog/plan/http-service-layer-openapi-draft.yaml")
JSON_OUTPUT_PATH = Path("web/generated/http-openapi.json")
HEADER_OUTPUT_PATH = Path("modules/http/firmware/generated/HttpOpenApiDocument.h")


def _load_draft(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return yaml.safe_load(handle)


def _render_cpp_header(json_text: str) -> str:
    lines = json_text.splitlines(keepends=True)
    body = "\n".join(f"    {json.dumps(line)}" for line in lines)
    if not body:
        body = '    ""'

    return (
        "#pragma once\n\n"
        "#include <string_view>\n\n"
        "namespace PicoLED\n"
        "{\n\n"
        "inline constexpr std::string_view HttpOpenApiDocumentJson =\n"
        f"{body};\n\n"
        "} // namespace PicoLED\n"
    )


def _write_if_changed(path: Path, content: str, check: bool) -> bool:
    existing = path.read_text(encoding="utf-8") if path.exists() else None
    if existing == content:
        return False

    if check:
        print(f"[gen-http-openapi] Drift detected in {path}", file=sys.stderr)
        raise SystemExit(1)

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    print(f"[gen-http-openapi] Wrote {path}")
    return True


def generate_openapi_artifacts(root: Path, check: bool = False) -> None:
    draft = _load_draft(root / DRAFT_PATH)
    json_text = json.dumps(draft, indent=2, ensure_ascii=True) + "\n"
    header_text = _render_cpp_header(json_text)

    _write_if_changed(root / JSON_OUTPUT_PATH, json_text, check)
    _write_if_changed(root / HEADER_OUTPUT_PATH, header_text, check)


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--check", action="store_true")
    return parser.parse_args()


if env is not None:
    generate_openapi_artifacts(Path(env.subst("$PROJECT_DIR")), check=False)


if __name__ == "__main__":
    arguments = _parse_args()
    generate_openapi_artifacts(arguments.root.resolve(), check=arguments.check)
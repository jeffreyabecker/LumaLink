#!/usr/bin/env python3
"""Generate the browser HTTP API surface from the emitted OpenAPI document."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys


SPEC_PATH = Path("web/generated/http-openapi.json")
OUTPUT_PATH = Path("web/src/api/catalog.api-spec.js")
GENERATED_MANIFEST_PATH = Path("web/src/api/generated-manifest.js")


def _camel_segment(value: str) -> str:
    parts = [part for part in value.replace("_", "-").split("-") if part]
    if not parts:
        return ""

    return parts[0] + "".join(part[:1].upper() + part[1:] for part in parts[1:])


def _message_id_to_proxy_path(message_id: str) -> str:
    parts = [part for part in str(message_id).split(".") if part]
    return ".".join(_camel_segment(part) for part in parts)


def _resolve_parameter(parameter: dict, components: dict) -> dict:
    if "$ref" not in parameter:
        return parameter

    ref = parameter["$ref"]
    prefix = "#/components/parameters/"
    if not ref.startswith(prefix):
        raise ValueError(f"Unsupported parameter reference: {ref}")

    return components[ref[len(prefix):]]


def _resolve_parameters(path_item: dict, operation: dict, components: dict) -> list[dict]:
    resolved = []
    for parameter in [*(path_item.get("parameters", []) or []), *(operation.get("parameters", []) or [])]:
        item = _resolve_parameter(parameter, components)
        location = item.get("in")
        if location not in {"path", "query"}:
            continue

        name = item.get("name")
        if not isinstance(name, str) or not name:
            continue

        resolved.append({
            "sourceKind": location,
            "sourceName": name,
            "payloadField": name,
        })

    return resolved


def _fallback_proxy_path(operation_id: str) -> str:
    return _camel_segment(operation_id) or operation_id


def _build_manifest(spec: dict) -> dict:
    components = ((spec.get("components") or {}).get("parameters")) or {}
    manifest = {}
    for path, path_item in (spec.get("paths") or {}).items():
        if not isinstance(path_item, dict):
            continue

        for method in ("get", "post", "put", "delete"):
            operation = path_item.get(method)
            if not isinstance(operation, dict):
                continue

            operation_id = operation.get("operationId") or f"{method}_{path}"
            message_id = ((operation.get("x-picoled-derived-from") or {}).get("messageId")) or ""
            manifest[operation_id] = {
                "operationId": operation_id,
                "proxyPath": _message_id_to_proxy_path(message_id) if message_id else _fallback_proxy_path(operation_id),
                "bindingKind": f"rest.{method.upper()}",
                "addressTemplate": path,
                "parameters": _resolve_parameters(path_item, operation, components),
                "hasBody": "requestBody" in operation,
            }

    return manifest


def _write_if_changed(path: Path, content: str, check: bool) -> bool:
    existing = path.read_text(encoding="utf-8") if path.exists() else None
    if existing == content:
        return False

    if check:
        print(f"[gen-web-http-api] Drift detected in {path}", file=sys.stderr)
        raise SystemExit(1)

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    print(f"[gen-web-http-api] Wrote {path}")
    return True


def generate_web_http_api(root: Path, check: bool = False) -> None:
    spec = json.loads((root / SPEC_PATH).read_text(encoding="utf-8"))
    manifest = _build_manifest(spec)
    manifest_json = json.dumps(manifest, indent=2, ensure_ascii=True)
    content = (
        "/* eslint-disable */\n"
        "// AUTO-GENERATED FILE. DO NOT EDIT MANUALLY.\n"
        "// Source: emitted OpenAPI document\n"
        "import { createApiFromManifest } from './catalog-runtime.js';\n\n"
        f"const catalogApiManifest = {manifest_json};\n\n"
        "export function createApi()\n"
        "{\n"
        "  return createApiFromManifest(catalogApiManifest);\n"
        "}\n"
    )
    _write_if_changed(root / OUTPUT_PATH, content, check)

    # Also write a generated manifest module for direct import by the frontend.
    manifest_module = (
        "// AUTO-GENERATED MANIFEST. DO NOT EDIT.\n"
        "// This file exports `catalogApiManifest` for static imports.\n"
        f"export const catalogApiManifest = {manifest_json};\n"
        "export default { catalogApiManifest };\n"
    )
    _write_if_changed(root / GENERATED_MANIFEST_PATH, manifest_module, check)


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--check", action="store_true")
    return parser.parse_args()


if __name__ == "__main__":
    arguments = _parse_args()
    generate_web_http_api(arguments.root.resolve(), check=arguments.check)
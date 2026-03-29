#!/usr/bin/env python3
from __future__ import annotations

import argparse
import json
from pathlib import Path
from typing import Any
from urllib.request import Request, urlopen


PROJECT_DIR = Path(__file__).resolve().parents[1]
DEFAULT_ENDPOINT = "http://localhost:6402/api/control/catalog"
DEFAULT_OUTPUT = PROJECT_DIR / "web" / "src" / "api" / "catalog.api-spec.js"


def to_pascal_case(value: str) -> str:
    parts: list[str] = []
    current: list[str] = []
    for ch in value:
        if ch.isalnum():
            current.append(ch)
            continue
        if current:
            parts.append("".join(current))
            current = []
    if current:
        parts.append("".join(current))

    if not parts:
        return "Generated"

    return "".join(part[:1].upper() + part[1:] for part in parts)


def to_camel_case(value: str) -> str:
    pascal = to_pascal_case(value)
    return pascal[:1].lower() + pascal[1:] if pascal else "generated"


def to_kebab_case(segment: str) -> str:
    out: list[str] = []
    for i, ch in enumerate(segment):
        if ch.isupper() and i > 0:
            out.append("-")
            out.append(ch.lower())
        else:
            out.append(ch.lower())
    return "".join(out)


def message_id_to_proxy_path(message_id: str) -> str:
    return ".".join(to_camel_case(part) for part in message_id.split("."))


def read_catalog_from_endpoint(endpoint: str) -> dict[str, Any]:
    request = Request(endpoint, headers={"Accept": "application/json"})
    with urlopen(request, timeout=10) as response:
        body = response.read().decode("utf-8")
    payload = json.loads(body)
    if not isinstance(payload, dict):
        raise ValueError("Catalog payload must be a JSON object")
    return payload


def read_catalog_from_file(path: Path) -> dict[str, Any]:
    payload = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(payload, dict):
        raise ValueError("Catalog payload must be a JSON object")
    return payload


class JsDocTypeBuilder:
    def __init__(self) -> None:
        self._typedef_lines: list[str] = []
        self._emitted_names: set[str] = set()

    def lines(self) -> list[str]:
        return self._typedef_lines

    def schema_to_type(self, schema: Any, suggested_name: str) -> str:
        if not isinstance(schema, dict) or not schema:
            return "Object"

        if "enum" in schema and isinstance(schema["enum"], list) and schema["enum"]:
            literals: list[str] = []
            for entry in schema["enum"]:
                if isinstance(entry, str):
                    literals.append(f"'{entry}'")
                elif entry is None:
                    literals.append("null")
                else:
                    literals.append(str(entry))
            return "|".join(literals)

        if "oneOf" in schema and isinstance(schema["oneOf"], list):
            union_types = [self.schema_to_type(entry, f"{suggested_name}Option{i + 1}") for i, entry in enumerate(schema["oneOf"])]
            return "|".join(union_types) if union_types else "*"

        schema_type = schema.get("type")

        if isinstance(schema_type, list):
            union_types = [self.schema_to_type({**schema, "type": item}, f"{suggested_name}{to_pascal_case(str(item))}") for item in schema_type]
            deduped = list(dict.fromkeys(union_types))
            return "|".join(deduped) if deduped else "*"

        if schema_type == "string":
            return "string"
        if schema_type == "integer" or schema_type == "number":
            return "number"
        if schema_type == "boolean":
            return "boolean"
        if schema_type == "null":
            return "null"
        if schema_type == "array":
            item_type = self.schema_to_type(schema.get("items", {}), f"{suggested_name}Item")
            return f"Array<{item_type}>"
        if schema_type == "object" or "properties" in schema:
            return self._emit_object_typedef(schema, suggested_name)

        return "*"

    def _emit_object_typedef(self, schema: dict[str, Any], typedef_name: str) -> str:
        if typedef_name in self._emitted_names:
            return typedef_name

        self._emitted_names.add(typedef_name)

        required = schema.get("required")
        required_set = set(required) if isinstance(required, list) else set()
        properties = schema.get("properties") if isinstance(schema.get("properties"), dict) else {}

        property_lines: list[str] = []
        if not properties:
            property_lines.append(" * @property {*=} _ Reserved object payload")
        else:
            for property_name, property_schema in properties.items():
                property_type = self.schema_to_type(property_schema, f"{typedef_name}{to_pascal_case(property_name)}")
                optional = "" if property_name in required_set else "="
                description = ""
                if isinstance(property_schema, dict) and isinstance(property_schema.get("description"), str):
                    description = f" - {property_schema['description']}"
                property_lines.append(
                    f" * @property {{{property_type}{optional}}} {property_name}{description}"
                )

        self._typedef_lines.append("/**")
        self._typedef_lines.append(f" * @typedef {{Object}} {typedef_name}")

        self._typedef_lines.extend(property_lines)

        self._typedef_lines.append(" */")
        self._typedef_lines.append("")

        return typedef_name


def first_http_binding(message: dict[str, Any]) -> dict[str, Any] | None:
    bindings = message.get("transportBindings")
    if not isinstance(bindings, list):
        return None
    for binding in bindings:
        if isinstance(binding, dict) and binding.get("transportId") == "http":
            return binding
    return None


def request_payload_optional(schema: Any) -> bool:
    if not isinstance(schema, dict) or not schema:
        return True
    required = schema.get("required")
    if isinstance(required, list) and required:
        return False
    properties = schema.get("properties")
    return not (isinstance(properties, dict) and properties)


def generate_jsdoc_spec(catalog: dict[str, Any], source_description: str) -> str:
    messages = catalog.get("messages")
    if not isinstance(messages, list):
        raise ValueError("Catalog is missing a valid 'messages' array")

    builder = JsDocTypeBuilder()
    method_lines: list[str] = []
    manifest_entries: list[str] = []

    for message in messages:
        if not isinstance(message, dict):
            continue

        message_id = message.get("messageId")
        if not isinstance(message_id, str) or not message_id:
            continue

        base_name = to_pascal_case(message_id)
        request_type = builder.schema_to_type(message.get("requestSchema", {}), f"{base_name}Request")
        response_type = builder.schema_to_type(message.get("responseSchema", {}), f"{base_name}Response")

        method_name = to_camel_case(message_id)
        optional_payload = "=" if request_payload_optional(message.get("requestSchema", {})) else ""

        binding = first_http_binding(message)
        binding_kind = "unknown"
        address_template = ""
        if binding is not None:
            binding_kind = str(binding.get("bindingKind") or "unknown")
            address_template = str(binding.get("addressTemplate") or "")

        method_lines.append(
            f" * @property {{(payload{optional_payload}: {request_type}) => Promise<{response_type}>}} {method_name} - {message_id} [{binding_kind} {address_template}]"
        )

        manifest_entries.append(
            "  "
            + json.dumps(method_name)
            + ": { messageId: "
            + json.dumps(message_id)
            + ", proxyPath: "
            + json.dumps(message_id_to_proxy_path(message_id))
            + ", bindingKind: "
            + json.dumps(binding_kind)
            + ", addressTemplate: "
            + json.dumps(address_template)
            + " },"
        )

    lines: list[str] = []
    lines.append("/* eslint-disable */")
    lines.append("// AUTO-GENERATED FILE. DO NOT EDIT MANUALLY.")
    lines.append(f"// Source: {source_description}")
    lines.append("import { createApi as createCatalogApi } from './catalog.js';")
    lines.append("")
    lines.extend(builder.lines())

    lines.append("/**")
    lines.append(" * Flat API manifest derived from control catalog message registrations.")
    lines.append(" * Each entry maps a callable helper name to message id and transport metadata.")
    lines.append(" */")
    lines.append("export const catalogApiManifest = {")
    lines.extend(manifest_entries)
    lines.append("};")
    lines.append("")

    lines.append("/**")
    lines.append(" * @typedef {Object} CatalogApiSpec")
    lines.extend(method_lines)
    lines.append(" */")
    lines.append("")

    lines.append("/**")
    lines.append(" * @returns {CatalogApiSpec}")
    lines.append(" */")
    lines.append("export function createApi()")
    lines.append("{")
    lines.append("  return createCatalogApi();")
    lines.append("}")
    lines.append("")
    lines.append("export { createCatalogApi };")
    lines.append("")

    return "\n".join(lines)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Generate a JSDoc API spec from /api/control/catalog"
    )
    parser.add_argument(
        "--endpoint",
        default=DEFAULT_ENDPOINT,
        help=f"Catalog endpoint URL (default: {DEFAULT_ENDPOINT})",
    )
    parser.add_argument(
        "--catalog-file",
        type=Path,
        default=None,
        help="Read catalog JSON from file instead of HTTP endpoint",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=DEFAULT_OUTPUT,
        help=f"Output JS file path (default: {DEFAULT_OUTPUT})",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()

    if args.catalog_file is not None:
        catalog = read_catalog_from_file(args.catalog_file)
        source = str(args.catalog_file)
    else:
        catalog = read_catalog_from_endpoint(args.endpoint)
        source = args.endpoint

    output_path: Path = args.output
    if not output_path.is_absolute():
        output_path = PROJECT_DIR / output_path
    output_path.parent.mkdir(parents=True, exist_ok=True)

    generated = generate_jsdoc_spec(catalog, source)
    output_path.write_text(generated, encoding="utf-8")

    print(f"[catalog-jsdoc] wrote {output_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

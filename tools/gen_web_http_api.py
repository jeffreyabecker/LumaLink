#!/usr/bin/env python3
"""Generate the browser HTTP API client from the emitted OpenAPI document."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys


SPEC_PATH = Path("web/build-generated/http-openapi.json")
GENERATED_CLIENT_PATH = Path("web/src/api/generated-client.ts")
LEGACY_MANIFEST_PATH = Path("web/src/api/generated-manifest.js")
LEGACY_OUTPUT_PATH = Path("web/src/api/catalog.api-spec.js")

HTTP_METHODS = ("get", "post", "put", "delete")

PRIMITIVE_TYPES = {
    "string": "string",
    "integer": "number",
    "number": "number",
    "boolean": "boolean",
    "null": "null",
}


def _camel_segment(value: str) -> str:
    parts = [part for part in value.replace("_", "-").split("-") if part]
    if not parts:
        return ""

    return parts[0] + "".join(part[:1].upper() + part[1:] for part in parts[1:])


def _pascal_identifier(value: str) -> str:
    parts = re.split(r"[^0-9A-Za-z]+", value)
    normalized = []
    for part in parts:
        if not part:
            continue
        normalized.append(part[:1].upper() + part[1:])

    result = "".join(normalized) or "GeneratedType"
    if result[:1].isdigit():
        result = f"Type{result}"

    return result


def _message_id_to_proxy_path(message_id: str) -> str:
    parts = [part for part in str(message_id).split(".") if part]
    return ".".join(_camel_segment(part) for part in parts)


def _fallback_proxy_path(operation_id: str) -> str:
    return _camel_segment(operation_id) or operation_id


def _resolve_parameter(parameter: dict, components: dict) -> dict:
    if "$ref" not in parameter:
        return parameter

    ref = parameter["$ref"]
    prefix = "#/components/parameters/"
    if not ref.startswith(prefix):
        raise ValueError(f"Unsupported parameter reference: {ref}")

    return components[ref[len(prefix):]]


def _resolve_schema_reference(ref: str, schemas: dict) -> tuple[str, dict]:
    prefix = "#/components/schemas/"
    if not ref.startswith(prefix):
        raise ValueError(f"Unsupported schema reference: {ref}")

    schema_name = ref[len(prefix):]
    return schema_name, schemas.get(schema_name) or {}


def _resolve_schema(schema: dict | None, schemas: dict) -> tuple[str | None, dict | None]:
    if not isinstance(schema, dict):
        return None, None

    if "$ref" in schema:
        return _resolve_schema_reference(schema["$ref"], schemas)

    return None, schema


def _literal_type(value) -> str:
    if value is None:
        return "null"
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, (int, float)):
        return str(value)

    escaped = str(value).replace("'", "\\'")
    return f"'{escaped}'"


def _schema_to_jsdoc_type(schema: dict | None, schemas: dict) -> str:
    schema_name, resolved = _resolve_schema(schema, schemas)
    if schema_name:
        return schema_name

    if not isinstance(resolved, dict):
        return "unknown"

    if "const" in resolved:
        return _literal_type(resolved["const"])

    if "enum" in resolved and isinstance(resolved["enum"], list) and resolved["enum"]:
        return "(" + "|".join(_literal_type(item) for item in resolved["enum"]) + ")"

    union_key = "oneOf" if "oneOf" in resolved else "anyOf" if "anyOf" in resolved else None
    if union_key:
        types = [_schema_to_jsdoc_type(item, schemas) for item in resolved.get(union_key, [])]
        return "(" + "|".join(type_name for type_name in types if type_name) + ")" if types else "unknown"

    if "type" in resolved and isinstance(resolved["type"], list):
        return "(" + "|".join(_schema_to_jsdoc_type({"type": item}, schemas) for item in resolved["type"]) + ")"

    schema_type = resolved.get("type")
    if schema_type == "array":
        return f"Array<{_schema_to_jsdoc_type(resolved.get('items') or {}, schemas)}>"

    if schema_type == "object":
        additional = resolved.get("additionalProperties")
        if isinstance(additional, dict):
            return f"Record<string, {_schema_to_jsdoc_type(additional, schemas)}>"
        if additional is True:
            return "Record<string, unknown>"
        return "object"

    return PRIMITIVE_TYPES.get(schema_type, "unknown")


def _property_path(name: str, required: bool) -> str:
    return name if required else f"[{name}]"


def _emit_typedef(name: str, schema: dict | None, schemas: dict) -> str:
    _, resolved = _resolve_schema(schema, schemas)
    resolved = resolved or {}

    if resolved.get("type") == "object" and isinstance(resolved.get("properties"), dict):
        required = set(resolved.get("required") or [])
        lines = [f"export interface {name} {{"]

        for property_name, property_schema in resolved.get("properties", {}).items():
            property_type = _schema_to_jsdoc_type(property_schema, schemas)
            optional_marker = "" if property_name in required else "?"
            lines.append(f"  {property_name}{optional_marker}: {property_type};")

        additional = resolved.get("additionalProperties")
        if isinstance(additional, dict):
            additional_type = _schema_to_jsdoc_type(additional, schemas)
            lines.append(f"  [key: string]: {additional_type};")
        elif additional is True:
            lines.append("  [key: string]: unknown;")

        lines.append("}")
        return "\n".join(lines)

    return f"export type {name} = {_schema_to_jsdoc_type(resolved, schemas)};"


def _resolve_parameters(path_item: dict, operation: dict, components: dict, schemas: dict) -> list[dict]:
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
            "required": bool(item.get("required")),
            "schema": item.get("schema") or {},
            "jsdocType": _schema_to_jsdoc_type(item.get("schema") or {}, schemas),
        })

    return resolved


def _resolve_request_body(operation: dict, schemas: dict) -> dict | None:
    request_body = operation.get("requestBody")
    if not isinstance(request_body, dict):
        return None

    content = request_body.get("content") or {}
    media_type = content.get("application/json") or {}
    schema_name, schema = _resolve_schema(media_type.get("schema") or {}, schemas)
    body_fields = []
    if isinstance(schema, dict) and schema.get("type") == "object" and isinstance(schema.get("properties"), dict):
        body_fields = list(schema.get("properties", {}).keys())

    return {
        "required": bool(request_body.get("required")),
        "schemaName": schema_name,
        "schema": schema or {},
        "jsdocType": _schema_to_jsdoc_type(media_type.get("schema") or {}, schemas),
        "bodyFields": body_fields,
    }


def _resolve_success_response(operation: dict, schemas: dict) -> dict:
    responses = operation.get("responses") or {}
    for status_code in sorted((str(code) for code in responses.keys()), key=lambda value: (len(value), value)):
        if not status_code.startswith("2"):
            continue

        response = responses.get(status_code) or {}
        content = response.get("content") or {}
        media_type = content.get("application/json") or {}
        schema_name, schema = _resolve_schema(media_type.get("schema") or {}, schemas)
        return {
            "statusCode": status_code,
            "schemaName": schema_name,
            "schema": schema,
            "jsdocType": _schema_to_jsdoc_type(media_type.get("schema") or {}, schemas) if media_type else "null",
        }

    return {
        "statusCode": None,
        "schemaName": None,
        "schema": None,
        "jsdocType": "null",
    }


def _build_operation(path: str, path_item: dict, method: str, operation: dict, components: dict, schemas: dict) -> dict:
    operation_id = operation.get("operationId") or f"{method}_{path}"
    message_id = ((operation.get("x-picoled-derived-from") or {}).get("messageId")) or ""
    proxy_path = _message_id_to_proxy_path(message_id) if message_id else _fallback_proxy_path(operation_id)
    parameters = _resolve_parameters(path_item, operation, components, schemas)
    request_body = _resolve_request_body(operation, schemas)
    success_response = _resolve_success_response(operation, schemas)

    request_typedef = f"{_pascal_identifier(operation_id)}Request"
    response_typedef = f"{_pascal_identifier(operation_id)}Response"
    has_payload = bool(parameters or request_body)
    body_fields = request_body.get("bodyFields") if request_body else []
    required_fields = {item["payloadField"] for item in parameters if item.get("required")}
    if request_body and request_body.get("schema"):
        if request_body.get("schema", {}).get("type") == "object":
            required_fields.update(request_body.get("schema", {}).get("required") or [])

    return {
        "operationId": operation_id,
        "proxyPath": proxy_path,
        "bindingKind": f"rest.{method.upper()}",
        "addressTemplate": path,
        "parameters": parameters,
        "summary": operation.get("summary") or operation_id,
        "description": operation.get("description") or "",
        "requestBody": request_body,
        "successResponse": success_response,
        "requestTypedef": request_typedef,
        "responseTypedef": response_typedef,
        "hasPayload": has_payload,
        "bodyFields": body_fields,
        "requiredFields": sorted(required_fields),
    }


def _build_operations(spec: dict) -> list[dict]:
    components = spec.get("components") or {}
    parameter_components = components.get("parameters") or {}
    schemas = components.get("schemas") or {}
    operations = []

    for path, path_item in (spec.get("paths") or {}).items():
        if not isinstance(path_item, dict):
            continue

        for method in HTTP_METHODS:
            operation = path_item.get(method)
            if not isinstance(operation, dict):
                continue

            operations.append(_build_operation(path, path_item, method, operation, parameter_components, schemas))

    return operations


def _emit_operation_request_typedef(operation: dict, schemas: dict) -> str:
    parameters = operation["parameters"]
    request_body = operation["requestBody"]
    typedef_name = operation["requestTypedef"]

    if not operation["hasPayload"]:
        return f"export type {typedef_name} = undefined;"

    if not parameters and request_body and request_body.get("schemaName"):
        return f"export type {typedef_name} = {request_body['schemaName']};"

    if not parameters and request_body:
        return f"export type {typedef_name} = {request_body['jsdocType']};"

    lines = [f"export interface {typedef_name} {{"]
    for parameter in parameters:
        optional_marker = "" if parameter["required"] else "?"
        lines.append(f"  {parameter['payloadField']}{optional_marker}: {parameter['jsdocType']};")

    if request_body and isinstance(request_body.get("schema"), dict):
        schema = request_body["schema"]
        if schema.get("type") == "object" and isinstance(schema.get("properties"), dict):
            required = set(schema.get("required") or [])
            for property_name, property_schema in schema.get("properties", {}).items():
                property_type = _schema_to_jsdoc_type(property_schema, schemas)
                optional_marker = "" if property_name in required else "?"
                lines.append(f"  {property_name}{optional_marker}: {property_type};")
        else:
            lines.append(f"  body: {request_body['jsdocType']};")

    lines.append("}")
    return "\n".join(lines)


def _emit_operation_response_typedef(operation: dict) -> str:
    response = operation["successResponse"]
    typedef_name = operation["responseTypedef"]
    if response.get("schemaName"):
        return f"export type {typedef_name} = {response['schemaName']};"

    return f"export type {typedef_name} = {response['jsdocType']};"


def _json_literal(value) -> str:
    return json.dumps(value, indent=2, ensure_ascii=True)


def _emit_operation_method(operation: dict) -> str:
    operation_id = operation["operationId"]
    request_typedef = operation["requestTypedef"]
    response_typedef = operation["responseTypedef"]
    has_payload = operation["hasPayload"]
    required_payload = bool(operation["requiredFields"])
    payload_signature = f"payload: {request_typedef}" if required_payload else f"payload: {request_typedef} | undefined = undefined"

    lines = []
    if has_payload:
        lines.append(f"  async {operation_id}({payload_signature})")
        lines.append("  {")
        lines.append(f"    return this._invokeOperation<{response_typedef}, {request_typedef}>(operationCatalog.{operation_id}, payload);")
        lines.append("  }")
    else:
        lines.append(f"  async {operation_id}()")
        lines.append("  {")
        lines.append(f"    return this._invokeOperation<{response_typedef}>(operationCatalog.{operation_id});")
        lines.append("  }")

    return "\n".join(lines)


def _build_client_module(spec: dict) -> str:
    schemas = ((spec.get("components") or {}).get("schemas")) or {}
    operations = _build_operations(spec)

    typedef_blocks = []
    for schema_name, schema in schemas.items():
        typedef_blocks.append(_emit_typedef(schema_name, schema, schemas))

    for operation in operations:
        typedef_blocks.append(_emit_operation_request_typedef(operation, schemas))
        typedef_blocks.append(_emit_operation_response_typedef(operation))

    operation_catalog = {}
    for operation in operations:
        operation_catalog[operation["operationId"]] = {
            "operationId": operation["operationId"],
            "proxyPath": operation["proxyPath"],
            "bindingKind": operation["bindingKind"],
            "addressTemplate": operation["addressTemplate"],
            "parameters": [
                {
                    "sourceKind": parameter["sourceKind"],
                    "sourceName": parameter["sourceName"],
                    "payloadField": parameter["payloadField"],
                }
                for parameter in operation["parameters"]
            ],
            "bodyFields": operation["bodyFields"],
        }

    methods = "\n\n".join(_emit_operation_method(operation) for operation in operations)
    typedef_section = "\n\n".join(typedef_blocks)

    return (
        "// AUTO-GENERATED API CLIENT. DO NOT EDIT.\n"
        "// Generated from web/build-generated/http-openapi.json.\n\n"
        "export type OperationParameterSourceKind = 'path' | 'query';\n\n"
        "export interface OperationParameterDescriptor\n"
        "{\n"
        "  sourceKind: OperationParameterSourceKind;\n"
        "  sourceName: string;\n"
        "  payloadField: string;\n"
        "}\n\n"
        "export interface OperationDescriptor\n"
        "{\n"
        "  operationId: string;\n"
        "  proxyPath: string;\n"
        "  bindingKind: string;\n"
        "  addressTemplate: string;\n"
        "  parameters: OperationParameterDescriptor[];\n"
        "  bodyFields: string[];\n"
        "}\n\n"
        "export interface GeneratedApiClientOptions\n"
        "{\n"
        "  fetchImpl?: typeof fetch;\n"
        "}\n\n"
        f"export const operationCatalog = {_json_literal(operation_catalog)} as const satisfies Record<string, OperationDescriptor>;\n\n"
        f"{typedef_section}\n\n"
        "type MutableRecord = Record<string, unknown>;\n"
        "type OperationInvoker = (...args: unknown[]) => Promise<unknown>;\n\n"
        "function buildUrl(addressTemplate: string, parameters: readonly OperationParameterDescriptor[], payload: unknown)\n"
        "{\n"
        "  const values = payload && typeof payload === 'object' ? payload : {};\n"
        "  const pathParameters = (parameters || []).filter((parameter) => parameter?.sourceKind === 'path');\n"
        "  const queryParameters = (parameters || []).filter((parameter) => parameter?.sourceKind === 'query');\n\n"
        "  let path = String(addressTemplate || '');\n"
        "  for (const parameter of pathParameters)\n"
        "  {\n"
        "    const fieldName = parameter.payloadField || parameter.sourceName;\n"
        "    const rawValue = values[fieldName];\n"
        "    path = path.replace(`{${parameter.sourceName}}`, encodeURIComponent(String(rawValue ?? '')));\n"
        "  }\n\n"
        "  const search = new URLSearchParams();\n"
        "  for (const parameter of queryParameters)\n"
        "  {\n"
        "    const fieldName = parameter.payloadField || parameter.sourceName;\n"
        "    const rawValue = values[fieldName];\n"
        "    if (rawValue === undefined || rawValue === null || rawValue === '')\n"
        "    {\n"
        "      continue;\n"
        "    }\n\n"
        "    search.set(parameter.sourceName, String(rawValue));\n"
        "  }\n\n"
        "  const query = search.toString();\n"
        "  return query ? `${path}?${query}` : path;\n"
        "}\n\n"
        "function buildRequestBody(operation: OperationDescriptor, payload: unknown)\n"
        "{\n"
        "  if (!operation?.bodyFields?.length)\n"
        "  {\n"
        "    return payload ?? {};\n"
        "  }\n\n"
        "  const values = payload && typeof payload === 'object' ? (payload as MutableRecord) : {};\n"
        "  const body: MutableRecord = {};\n"
        "  for (const fieldName of operation.bodyFields)\n"
        "  {\n"
        "    if (Object.prototype.hasOwnProperty.call(values, fieldName))\n"
        "    {\n"
        "      body[fieldName] = values[fieldName];\n"
        "    }\n"
        "  }\n"
        "  return body;\n"
        "}\n\n"
        "async function readResponse(response: Response): Promise<unknown>\n"
        "{\n"
        "  if (response.status === 204)\n"
        "  {\n"
        "    return null;\n"
        "  }\n\n"
        "  const contentType = response.headers?.get?.('content-type') || '';\n"
        "  if (contentType.includes('application/json') || (!contentType && typeof response.json === 'function'))\n"
        "  {\n"
        "    return response.json();\n"
        "  }\n\n"
        "  return response.text();\n"
        "}\n\n"
        "function assignOperation(root: MutableRecord, proxyPath: string, invoker: OperationInvoker)\n"
        "{\n"
        "  const segments = String(proxyPath || '').split('.').filter(Boolean);\n"
        "  if (segments.length === 0)\n"
        "  {\n"
        "    return;\n"
        "  }\n\n"
        "  let cursor = root;\n"
        "  for (let index = 0; index < segments.length - 1; index += 1)\n"
        "  {\n"
        "    const segment = segments[index];\n"
        "    const nextCursor = cursor[segment];\n"
        "    if (!nextCursor || typeof nextCursor !== 'object')\n"
        "    {\n"
        "      cursor[segment] = {};\n"
        "    }\n\n"
        "    cursor = cursor[segment] as MutableRecord;\n"
        "  }\n\n"
        "  cursor[segments[segments.length - 1]] = invoker;\n"
        "}\n\n"
        "export class GeneratedApiClient\n"
        "{\n"
        "  readonly fetchImpl: typeof fetch;\n\n"
        "  constructor(options: GeneratedApiClientOptions = {})\n"
        "  {\n"
        "    this.fetchImpl = options.fetchImpl || globalThis.fetch?.bind(globalThis);\n"
        "    if (typeof this.fetchImpl !== 'function')\n"
        "    {\n"
        "      throw new Error('createApi requires a fetch implementation.');\n"
        "    }\n\n"
        "    for (const operation of Object.values(operationCatalog))\n"
        "    {\n"
        "      const operationInvoker = (this as unknown as Record<string, OperationInvoker>)[operation.operationId];\n"
        "      assignOperation(this as MutableRecord, operation.proxyPath, operationInvoker.bind(this));\n"
        "    }\n"
        "  }\n\n"
        "  async _invokeOperation<TResponse, TPayload = undefined>(operation: OperationDescriptor, payload?: TPayload)\n"
        "  {\n"
        "    const method = String(operation.bindingKind || 'rest.GET').split('.').pop() || 'GET';\n"
        "    const url = buildUrl(operation.addressTemplate, operation.parameters, payload);\n"
        "    const init: RequestInit = {\n"
        "      method,\n"
        "      headers: {\n"
        "        Accept: 'application/json',\n"
        "      },\n"
        "    };\n\n"
        "    if (operation.bodyFields?.length)\n"
        "    {\n"
        "      init.headers['Content-Type'] = 'application/json';\n"
        "      init.body = JSON.stringify(buildRequestBody(operation, payload));\n"
        "    }\n\n"
        "    const response = await this.fetchImpl(url, init);\n"
        "    if (!response.ok)\n"
        "    {\n"
        "      let detail = '';\n"
        "      try\n"
        "      {\n"
        "        const body = await readResponse(response);\n"
        "        detail = typeof body === 'string' ? body : JSON.stringify(body);\n"
        "      }\n"
        "      catch\n"
        "      {\n"
        "        detail = '';\n"
        "      }\n\n"
        "      const error = new Error(`${method} ${url} -> HTTP ${response.status}${detail ? `: ${detail}` : ''}`) as Error & { status?: number };\n"
        "      error.status = response.status;\n"
        "      throw error;\n"
        "    }\n\n"
        "    return readResponse(response) as Promise<TResponse>;\n"
        "  }\n\n"
        f"{methods}\n"
        "}\n\n"
        "export async function createGeneratedApi(options: GeneratedApiClientOptions = {})\n"
        "{\n"
        "  return new GeneratedApiClient(options);\n"
        "}\n\n"
        "export default { GeneratedApiClient, createGeneratedApi, operationCatalog };\n"
    )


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


def _delete_if_exists(path: Path, check: bool) -> bool:
    if not path.exists():
        return False

    if check:
        print(f"[gen-web-http-api] Legacy generated file should be removed: {path}", file=sys.stderr)
        raise SystemExit(1)

    path.unlink()
    print(f"[gen-web-http-api] Removed {path}")
    return True


def generate_web_http_api(root: Path, check: bool = False) -> None:
    spec = json.loads((root / SPEC_PATH).read_text(encoding="utf-8"))
    _delete_if_exists(root / LEGACY_OUTPUT_PATH, check)
    _delete_if_exists(root / LEGACY_MANIFEST_PATH, check)

    client_module = _build_client_module(spec)
    _write_if_changed(root / GENERATED_CLIENT_PATH, client_module, check)


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--check", action="store_true")
    return parser.parse_args()


if __name__ == "__main__":
    arguments = _parse_args()
    generate_web_http_api(arguments.root.resolve(), check=arguments.check)
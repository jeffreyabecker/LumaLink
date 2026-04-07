#!/usr/bin/env python3
"""Exercise the running LumaLink HTTP API against the live OpenAPI document.

This smoke test fetches /api/openapi.json from a running app, verifies that the
script covers every advertised operation, and then exercises each non-disruptive
endpoint with runtime-derived fixtures.

By default the script skips reboot and shutdown because they terminate the app.
Pass --include-disruptive to exercise those endpoints as well.
"""

from __future__ import annotations

import argparse
import base64
import copy
import json
import sys
import time
from dataclasses import dataclass, field
from typing import Any
from urllib.error import HTTPError, URLError
from urllib.parse import urlencode
from urllib.request import Request, urlopen


JsonValue = Any


class ExerciseError(RuntimeError):
    pass


@dataclass(frozen=True)
class OperationSpec:
    operation_id: str
    method: str
    path_template: str
    response_codes: frozenset[int]


@dataclass
class HttpResult:
    operation_id: str
    method: str
    url: str
    status: int | None
    body_text: str
    json_body: JsonValue | None


def expect_status(result: HttpResult, expected_status: int) -> None:
    if result.status != expected_status:
        raise ExerciseError(
            f"{result.method} {result.url} returned HTTP {result.status}; expected HTTP {expected_status}"
        )


@dataclass
class ExerciseContext:
    base_url: str
    timeout_seconds: float
    verbose: bool
    operations: dict[str, OperationSpec]
    executed: set[str] = field(default_factory=set)
    skipped: set[str] = field(default_factory=set)
    temp_output_key: str = ""
    temp_segment_key: str = ""
    temp_preset_key: str = ""
    current_power_state: str = "on"
    current_brightness: int = 0
    output_template: dict[str, JsonValue] | None = None
    output_length: int = 1
    effect_stage: dict[str, JsonValue] | None = None
    palette_request: dict[str, JsonValue] | None = None
    temp_output_created: bool = False
    temp_segment_created: bool = False
    temp_preset_created: bool = False


DISRUPTIVE_OPERATION_IDS = {
    "requestSystemReboot",
    "requestSystemRuntimeShutdown",
}


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base-url", default="http://localhost:6402")
    parser.add_argument("--timeout", type=float, default=10.0)
    parser.add_argument("--include-disruptive", action="store_true")
    parser.add_argument("--verbose", action="store_true")
    return parser.parse_args()


def normalize_base_url(base_url: str) -> str:
    return base_url.rstrip("/")


def request_json(
    context: ExerciseContext,
    operation_id: str,
    *,
    path_params: dict[str, JsonValue] | None = None,
    query: dict[str, JsonValue] | None = None,
    body: JsonValue | None = None,
    allow_disconnect: bool = False,
    require_success: bool = False,
) -> HttpResult:
    operation = context.operations[operation_id]
    path = operation.path_template
    for key, value in (path_params or {}).items():
        path = path.replace("{" + key + "}", str(value))

    url = context.base_url + path
    filtered_query = {
        key: value
        for key, value in (query or {}).items()
        if value is not None
    }
    if filtered_query:
        url += "?" + urlencode(filtered_query, doseq=True)

    headers = {
        "User-Agent": "picoled-http-exerciser/1.0",
        "Accept": "application/json",
    }
    payload: bytes | None = None
    if body is not None:
        headers["Content-Type"] = "application/json"
        payload = json.dumps(body, separators=(",", ":")).encode("utf-8")

    request = Request(url, data=payload, headers=headers, method=operation.method)

    try:
        with urlopen(request, timeout=context.timeout_seconds) as response:
            status = response.getcode()
            raw_body = response.read().decode("utf-8")
    except HTTPError as error:
        status = error.code
        raw_body = error.read().decode("utf-8")
    except URLError as error:
        if allow_disconnect:
            result = HttpResult(operation_id, operation.method, url, None, str(error.reason), None)
            context.executed.add(operation_id)
            log_result(context, result)
            return result
        raise ExerciseError(f"{operation.method} {url} failed: {error}") from error

    json_body: JsonValue | None = None
    if raw_body:
        try:
            json_body = json.loads(raw_body)
        except json.JSONDecodeError as error:
            raise ExerciseError(f"{operation.method} {url} returned invalid JSON: {error}") from error

    if status not in operation.response_codes:
        expected = ", ".join(str(code) for code in sorted(operation.response_codes))
        raise ExerciseError(f"{operation.method} {url} returned HTTP {status}; expected one of {expected}")

    if require_success and (status is None or status < 200 or status >= 300):
        raise ExerciseError(f"{operation.method} {url} returned HTTP {status}; expected a success status")

    result = HttpResult(operation_id, operation.method, url, status, raw_body, json_body)
    context.executed.add(operation_id)
    log_result(context, result)
    return result


def log_result(context: ExerciseContext, result: HttpResult) -> None:
    status_text = "disconnect" if result.status is None else str(result.status)
    print(f"[ok] {result.operation_id}: {result.method} {result.url} -> {status_text}")
    if context.verbose and result.json_body is not None:
        print(json.dumps(result.json_body, indent=2, ensure_ascii=False))


def load_openapi(base_url: str, timeout_seconds: float) -> tuple[dict[str, JsonValue], dict[str, OperationSpec]]:
    url = f"{base_url}/api/openapi.json"
    request = Request(url, headers={"User-Agent": "picoled-http-exerciser/1.0", "Accept": "application/json"})
    try:
        with urlopen(request, timeout=timeout_seconds) as response:
            document = json.loads(response.read().decode("utf-8"))
    except Exception as error:
        raise ExerciseError(f"Failed to load OpenAPI document from {url}: {error}") from error

    operations: dict[str, OperationSpec] = {}
    for path, path_item in (document.get("paths") or {}).items():
        if not isinstance(path_item, dict):
            continue

        for method, operation in path_item.items():
            if not isinstance(operation, dict):
                continue

            operation_id = operation.get("operationId")
            if not isinstance(operation_id, str) or not operation_id:
                raise ExerciseError(f"Missing operationId for {method.upper()} {path}")

            responses = operation.get("responses") or {}
            response_codes = {
                int(code)
                for code in responses.keys()
                if isinstance(code, str) and code.isdigit()
            }
            if not response_codes:
                response_codes = {200}

            operations[operation_id] = OperationSpec(
                operation_id=operation_id,
                method=method.upper(),
                path_template=path,
                response_codes=frozenset(response_codes),
            )

    return document, operations


def clone_json(value: JsonValue) -> JsonValue:
    return copy.deepcopy(value)


def parameter_default(descriptor: dict[str, JsonValue]) -> JsonValue:
    if "initialValue" in descriptor:
        return clone_json(descriptor["initialValue"])

    options = descriptor.get("options")
    if isinstance(options, list) and options:
        first_option = options[0]
        if isinstance(first_option, dict) and "id" in first_option:
            return clone_json(first_option["id"])

    if "minValue" in descriptor:
        return clone_json(descriptor["minValue"])

    value_type = str(descriptor.get("valueType") or "")
    if value_type in {"boolean", "bool"}:
        return False
    if value_type in {"integer", "int"}:
        return 0
    if value_type in {"number", "float", "double"}:
        return 0
    return ""


def build_named_parameters(descriptors: list[dict[str, JsonValue]] | None) -> list[dict[str, JsonValue]]:
    parameters: list[dict[str, JsonValue]] = []
    for descriptor in descriptors or []:
        descriptor_id = descriptor.get("id")
        if not isinstance(descriptor_id, str) or not descriptor_id:
            continue
        parameters.append({
            "id": descriptor_id,
            "value": parameter_default(descriptor),
        })
    return parameters


def make_black_display_payload(pixel_count: int) -> str:
    pixel_count = max(1, pixel_count)
    payload = bytes([0] * pixel_count * 3)
    return "rgb8:" + base64.b64encode(payload).decode("ascii")


def prepare_context(context: ExerciseContext) -> None:
    runtime_result = request_json(context, "getSystemRuntimeStatus")
    hardware_result = request_json(context, "getSystemHardware")
    global_light_result = request_json(context, "getSystemGlobalLight")
    capabilities_result = request_json(context, "getRenderingOutputCapabilities")
    effects_result = request_json(context, "getEffectCatalog")
    palettes_result = request_json(context, "getPaletteCatalog")
    outputs_result = request_json(context, "getRenderingOutputs")
    overview_result = request_json(context, "getRenderingSegmentsOverview")
    segment_states_result = request_json(context, "getRenderingSegmentStates")
    preset_keys_result = request_json(context, "getPresetKeys", query={"startsWith": "palettes/"})

    if runtime_result.json_body is None or hardware_result.json_body is None or global_light_result.json_body is None:
        raise ExerciseError("System endpoints returned empty responses")

    capabilities = (capabilities_result.json_body or {}).get("capabilities") or []
    effects = (effects_result.json_body or {}).get("effects") or []
    palettes = (palettes_result.json_body or {}).get("palettes") or []
    outputs = (outputs_result.json_body or {}).get("outputs") or []
    if not outputs:
        raise ExerciseError("Expected at least one configured output so the smoke test can derive a valid output template")

    first_output = outputs[0]
    if not isinstance(first_output, dict):
        raise ExerciseError("First output definition is not an object")

    context.output_template = clone_json(first_output)
    context.output_length = max(1, int(first_output.get("length") or 1))
    context.current_power_state = str((global_light_result.json_body or {}).get("power") or "on")
    context.current_brightness = int((global_light_result.json_body or {}).get("brightness") or 0)

    context.effect_stage = {
        "effectId": "smoke.unknown-effect",
        "enabled": True,
        "parameters": [],
    }

    if palettes:
        first_palette = palettes[0]
        if isinstance(first_palette, dict):
            palette_id = first_palette.get("id")
            if isinstance(palette_id, str) and palette_id:
                context.palette_request = {
                    "paletteSource": palette_id,
                    "paletteParameters": [],
                }

    _ = capabilities
    _ = overview_result
    _ = segment_states_result
    _ = preset_keys_result


def build_temp_output_request(context: ExerciseContext) -> dict[str, JsonValue]:
    if context.output_template is None:
        raise ExerciseError("Output template is not available")

    output = clone_json(context.output_template)
    if not isinstance(output, dict):
        raise ExerciseError("Output template is not an object")

    output["outputKey"] = context.temp_output_key
    output["title"] = context.temp_output_key
    output["length"] = context.output_length
    if str(output.get("type") or "") == "print":
        output["config"] = {}
        return {"output": output}

    config = output.get("config")
    if isinstance(config, dict):
        for identity_key in ("id", "key", "outputKey", "title"):
            if identity_key in config:
                config[identity_key] = context.temp_output_key

    return {"output": output}


def choose_render_mode(current_mode: str) -> str:
    if current_mode == "effect":
        return "off"
    return "effect"


def exercise_mutations(context: ExerciseContext) -> None:
    request_json(context, "setSystemGlobalLightPower", body={"state": context.current_power_state}, require_success=True)
    request_json(context, "setSystemGlobalBrightness", body={"brightness": context.current_brightness}, require_success=True)

    request_json(context, "setPresetValue", body={"key": context.temp_preset_key, "value": "smoke-test"}, require_success=True)
    context.temp_preset_created = True
    request_json(context, "getPresetValue", query={"presetKey": context.temp_preset_key}, require_success=True)

    request_json(context, "addRenderingOutput", body=build_temp_output_request(context), require_success=True)
    context.temp_output_created = True
    request_json(context, "getRenderingOutput", path_params={"outputKey": context.temp_output_key}, require_success=True)

    request_json(
        context,
        "addRenderingSegmentDefinition",
        body={
            "segment": {
                "segmentKey": context.temp_segment_key,
                "title": context.temp_segment_key,
                "runs": [
                    {
                        "outputKey": context.temp_output_key,
                        "pixelStart": 0,
                        "pixelLength": context.output_length,
                    }
                ],
            }
        },
        require_success=True,
    )
    context.temp_segment_created = True
    request_json(context, "getRenderingSegmentDefinition", path_params={"segmentKey": context.temp_segment_key}, require_success=True)

    request_json(context, "upsertRenderingSegmentState", path_params={"segmentKey": context.temp_segment_key}, require_success=True)
    staged_state_result = request_json(
        context,
        "getRenderingSegmentState",
        path_params={"segmentKey": context.temp_segment_key},
        require_success=True,
    )

    segment_state = (staged_state_result.json_body or {}).get("segment") or {}
    current_enabled = bool(segment_state.get("enabled", True))
    current_mode = str(segment_state.get("renderMode") or "off")

    request_json(
        context,
        "setRenderingSegmentRenderMode",
        path_params={"segmentKey": context.temp_segment_key},
        body={"renderMode": choose_render_mode(current_mode)},
        require_success=True,
    )
    request_json(
        context,
        "setRenderingSegmentEnabled",
        path_params={"segmentKey": context.temp_segment_key},
        body={"enabled": not current_enabled},
        require_success=True,
    )

    if context.palette_request is None:
        raise ExerciseError("Expected at least one palette catalog entry so the palette endpoint can be exercised")
    request_json(
        context,
        "setRenderingSegmentPalette",
        path_params={"segmentKey": context.temp_segment_key},
        body=context.palette_request,
        require_success=True,
    )

    request_json(
        context,
        "setRenderingSegmentDisplay",
        path_params={"segmentKey": context.temp_segment_key},
        body={"colors": make_black_display_payload(context.output_length)},
        require_success=True,
    )

    if context.effect_stage is None:
        raise ExerciseError("Expected at least one effect catalog entry so the effect-stage endpoints can be exercised")

    request_json(
        context,
        "replaceRenderingSegmentEffectStages",
        path_params={"segmentKey": context.temp_segment_key},
        body={"effectStages": [context.effect_stage]},
        require_success=True,
    )

    updated_stage = clone_json(context.effect_stage)
    if not isinstance(updated_stage, dict):
        raise ExerciseError("Effect stage template is not an object")
    updated_stage["enabled"] = False

    request_json(
        context,
        "setRenderingSegmentEffectStage",
        path_params={"segmentKey": context.temp_segment_key, "stageIndex": 0},
        body={"effectStage": updated_stage},
        require_success=True,
    )
    request_json(
        context,
        "removeRenderingSegmentEffectStage",
        path_params={"segmentKey": context.temp_segment_key, "stageIndex": 0},
        require_success=True,
    )

    discarded_state_result = request_json(context, "discardRenderingDraft", require_success=True)
    expect_status(discarded_state_result, 200)
    segment_state_after_discard = request_json(
        context,
        "getRenderingSegmentState",
        path_params={"segmentKey": context.temp_segment_key},
    )
    expect_status(segment_state_after_discard, 404)

    request_json(context, "upsertRenderingSegmentState", path_params={"segmentKey": context.temp_segment_key}, require_success=True)
    request_json(
        context,
        "setRenderingSegmentRenderMode",
        path_params={"segmentKey": context.temp_segment_key},
        body={"renderMode": "effect"},
        require_success=True,
    )
    request_json(
        context,
        "setRenderingSegmentPalette",
        path_params={"segmentKey": context.temp_segment_key},
        body=context.palette_request,
        require_success=True,
    )
    request_json(
        context,
        "replaceRenderingSegmentEffectStages",
        path_params={"segmentKey": context.temp_segment_key},
        body={"effectStages": [context.effect_stage]},
        require_success=True,
    )

    applied_state_result = request_json(context, "applyRenderingDraft", require_success=True)
    expect_status(applied_state_result, 200)
    request_json(
        context,
        "getRenderingSegmentState",
        path_params={"segmentKey": context.temp_segment_key},
        require_success=True,
    )

    request_json(context, "removeRenderingSegmentState", path_params={"segmentKey": context.temp_segment_key}, require_success=True)
    staged_removed_state_result = request_json(
        context,
        "getRenderingSegmentState",
        path_params={"segmentKey": context.temp_segment_key},
    )
    expect_status(staged_removed_state_result, 404)
    request_json(context, "discardRenderingDraft", require_success=True)

    request_json(context, "removeRenderingSegmentState", path_params={"segmentKey": context.temp_segment_key}, require_success=True)
    request_json(context, "applyRenderingDraft", require_success=True)
    removed_state_result = request_json(
        context,
        "getRenderingSegmentState",
        path_params={"segmentKey": context.temp_segment_key},
    )
    expect_status(removed_state_result, 404)

    request_json(context, "removeRenderingSegmentDefinition", path_params={"segmentKey": context.temp_segment_key}, require_success=True)
    context.temp_segment_created = False
    request_json(context, "removeRenderingOutput", path_params={"outputKey": context.temp_output_key}, require_success=True)
    context.temp_output_created = False
    request_json(context, "removePresetValue", query={"key": context.temp_preset_key}, require_success=True)
    context.temp_preset_created = False


def cleanup(context: ExerciseContext) -> None:
    cleanup_errors: list[str] = []

    try:
        request_json(context, "discardRenderingDraft")
    except Exception as error:
        cleanup_errors.append(f"discardRenderingDraft cleanup failed: {error}")

    if context.temp_segment_created:
        try:
            request_json(context, "removeRenderingSegmentDefinition", path_params={"segmentKey": context.temp_segment_key})
            context.temp_segment_created = False
        except Exception as error:
            cleanup_errors.append(f"removeRenderingSegmentDefinition cleanup failed: {error}")

    if context.temp_output_created:
        try:
            request_json(context, "removeRenderingOutput", path_params={"outputKey": context.temp_output_key})
            context.temp_output_created = False
        except Exception as error:
            cleanup_errors.append(f"removeRenderingOutput cleanup failed: {error}")

    if context.temp_preset_created:
        try:
            request_json(context, "removePresetValue", query={"key": context.temp_preset_key})
            context.temp_preset_created = False
        except Exception as error:
            cleanup_errors.append(f"removePresetValue cleanup failed: {error}")

    if cleanup_errors:
        raise ExerciseError("; ".join(cleanup_errors))


def maybe_exercise_disruptive_operations(context: ExerciseContext, include_disruptive: bool) -> None:
    if not include_disruptive:
        context.skipped.update(DISRUPTIVE_OPERATION_IDS)
        return

    request_json(context, "requestSystemReboot", allow_disconnect=True)
    request_json(context, "requestSystemRuntimeShutdown", allow_disconnect=True)


def verify_coverage(context: ExerciseContext) -> None:
    covered = context.executed | context.skipped
    missing = sorted(set(context.operations.keys()) - covered)
    if missing:
        missing_text = ", ".join(missing)
        raise ExerciseError(f"OpenAPI coverage drift detected. Missing operation handlers: {missing_text}")


def main() -> int:
    args = parse_args()
    base_url = normalize_base_url(args.base_url)

    unique_suffix = f"{int(time.time())}-{abs(hash(base_url)) % 10000}"
    document, operations = load_openapi(base_url, args.timeout)
    if not document:
        raise ExerciseError("OpenAPI document is empty")

    context = ExerciseContext(
        base_url=base_url,
        timeout_seconds=args.timeout,
        verbose=args.verbose,
        operations=operations,
        temp_output_key=f"smoke-output-{unique_suffix}",
        temp_segment_key=f"smoke-segment-{unique_suffix}",
        temp_preset_key=f"testing/http-smoke/{unique_suffix}",
    )
    context.executed.add("getOpenApiDocument")
    print(f"[ok] getOpenApiDocument: GET {base_url}/api/openapi.json -> 200")

    try:
        prepare_context(context)
        exercise_mutations(context)
        maybe_exercise_disruptive_operations(context, args.include_disruptive)
        verify_coverage(context)
    except Exception:
        try:
            cleanup(context)
        except Exception as cleanup_error:
            print(f"cleanup failed: {cleanup_error}", file=sys.stderr)
        raise

    print(
        f"Exercised {len(context.executed)} operations"
        + (f"; skipped {len(context.skipped)} disruptive operations" if context.skipped else "")
        + "."
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except ExerciseError as error:
        print(f"error: {error}", file=sys.stderr)
        raise SystemExit(1)
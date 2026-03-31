#!/usr/bin/env python3
"""Generate validated web navigation metadata from modules.json and per-module module.json."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from module_config import has_selected_module, load_selected_modules
from web_build_diagnostics import WebBuildDiagnosticError, write_diagnostics_file


def _fail(
    code: str,
    message: str,
    *,
    source_module: str | None = None,
    metadata_path: Path | None = None,
    field: str | None = None,
) -> None:
    raise WebBuildDiagnosticError(
        code,
        message,
        source_module=source_module,
        metadata_path=metadata_path,
        field=field,
    )


def _load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


SHELL_ROOTS = [
    {
        "id": "root.home",
        "destinationId": "home",
        "label": "Home",
        "order": 10,
        "shellArea": "primary",
        "phoneNav": "bottom",
    },
    {
        "id": "root.effects",
        "destinationId": "effects",
        "label": "Effects",
        "order": 20,
        "shellArea": "primary",
        "phoneNav": "bottom",
    },
    {
        "id": "root.palettes",
        "destinationId": "palettes",
        "label": "Palettes",
        "order": 30,
        "shellArea": "primary",
        "phoneNav": "more",
    },
    {
        "id": "root.segments",
        "destinationId": "segments",
        "label": "Segments",
        "order": 40,
        "shellArea": "primary",
        "phoneNav": "bottom",
    },
    {
        "id": "root.library",
        "destinationId": "library",
        "label": "Library",
        "order": 50,
        "shellArea": "primary",
        "phoneNav": "bottom",
    },
    {
        "id": "root.settings",
        "destinationId": "settings",
        "label": "Settings",
        "order": 60,
        "shellArea": "settings",
        "phoneNav": "more",
    },
    {
        "id": "root.tools",
        "destinationId": "tools",
        "label": "Tools",
        "order": 70,
        "shellArea": "primary",
        "phoneNav": "more",
    },
]
SHELL_ROOT_IDS = frozenset(root["id"] for root in SHELL_ROOTS)


def _is_shell_root_navigation_id(value: str) -> bool:
    return value in SHELL_ROOT_IDS


def _append_shell_navigation_entries(entries: list[dict], entry_by_id: dict[str, dict], order_slots: dict[tuple[str, int], dict]) -> None:
    shell_entries = [
        {
            "id": "settings.overview",
            "label": "Settings",
            "parentId": "root.settings",
            "order": 10,
            "sourceModule": "shell",
        }
    ]

    for entry_record in shell_entries:
        navigation_id = entry_record["id"]
        parent_id = entry_record["parentId"]
        order = entry_record["order"]

        existing_entry = entry_by_id.get(navigation_id)
        if existing_entry is not None:
            _fail(
                "duplicate-navigation-id",
                "Duplicate navigation id "
                f"'{navigation_id}' declared by modules '{existing_entry['sourceModule']}' and the shell",
                source_module=existing_entry["sourceModule"],
                field="web.navigation[].id",
            )

        order_slot = (parent_id, order)
        existing_order = order_slots.get(order_slot)
        if existing_order is not None:
            _fail(
                "navigation-order-conflict",
                "Navigation ordering conflict under parent "
                f"'{parent_id}' at order {order}: modules '{existing_order['sourceModule']}' "
                "and the shell both declare that slot",
                source_module=existing_order["sourceModule"],
                field="web.navigation[].order",
            )

        entries.append(entry_record)
        entry_by_id[navigation_id] = entry_record
        order_slots[order_slot] = entry_record


def _validate_navigation_item(item: object, metadata_path: Path, index: int) -> dict:
    if not isinstance(item, dict):
        _fail(
            "invalid-navigation-item",
            f"Module navigation item {index} in {metadata_path} must be an object",
            metadata_path=metadata_path,
            field=f"web.navigation[{index}]",
        )

    required_fields = ("id", "label", "parentId", "order")
    for field in required_fields:
        if field not in item:
            _fail(
                "invalid-navigation-item",
                f"Module navigation item {index} in {metadata_path} is missing '{field}'",
                metadata_path=metadata_path,
                field=f"web.navigation[{index}].{field}",
            )

    entry_id = item.get("id")
    label = item.get("label")
    parent_id = item.get("parentId")
    order = item.get("order")

    if not isinstance(entry_id, str) or not entry_id:
        _fail(
            "invalid-navigation-item",
            f"Module navigation item {index} in {metadata_path} has invalid 'id'",
            metadata_path=metadata_path,
            field=f"web.navigation[{index}].id",
        )
    if not isinstance(label, str) or not label:
        _fail(
            "invalid-navigation-item",
            f"Module navigation item {index} in {metadata_path} has invalid 'label'",
            metadata_path=metadata_path,
            field=f"web.navigation[{index}].label",
        )
    if not isinstance(parent_id, str) or not parent_id:
        _fail(
            "invalid-navigation-item",
            f"Module navigation item {index} in {metadata_path} has invalid 'parentId'",
            metadata_path=metadata_path,
            field=f"web.navigation[{index}].parentId",
        )
    if not isinstance(order, int):
        _fail(
            "invalid-navigation-item",
            f"Module navigation item {index} in {metadata_path} has invalid 'order'",
            metadata_path=metadata_path,
            field=f"web.navigation[{index}].order",
        )

    return {
        "id": entry_id,
        "label": label,
        "parentId": parent_id,
        "order": order,
    }


def _collect_navigation_entries(repo_root: Path, target: str | None) -> list[dict]:
    _, selected_modules = load_selected_modules(repo_root, target)
    entries: list[dict] = []
    entry_by_id: dict[str, dict] = {}
    order_slots: dict[tuple[str, int], dict] = {}

    for spec in selected_modules:
        metadata_path = repo_root / spec.path / "module.json"
        if not metadata_path.exists():
            _fail(
                "missing-module-metadata",
                f"Missing module metadata for '{spec.name}': expected {metadata_path}",
                source_module=spec.name,
                metadata_path=metadata_path,
            )

        metadata = _load_json(metadata_path)
        web = metadata.get("web")
        if not isinstance(web, dict):
            continue

        navigation = web.get("navigation")
        if navigation is None:
            continue

        web_root = repo_root / spec.path / "web"
        if not web_root.exists() or not web_root.is_dir():
            _fail(
                "missing-web-root",
                f"Module '{spec.name}' declares web.navigation in {metadata_path} but has no modules/{spec.name}/web directory",
                source_module=spec.name,
                metadata_path=metadata_path,
                field="web.navigation",
            )
        if not isinstance(navigation, list):
            _fail(
                "invalid-navigation-item",
                f"Module '{spec.name}' has invalid web.navigation in {metadata_path}",
                source_module=spec.name,
                metadata_path=metadata_path,
                field="web.navigation",
            )

        for index, raw_item in enumerate(navigation):
            navigation_item = _validate_navigation_item(raw_item, metadata_path, index)
            navigation_id = navigation_item["id"]
            parent_id = navigation_item["parentId"]
            order = navigation_item["order"]

            existing_entry = entry_by_id.get(navigation_id)
            if existing_entry is not None:
                _fail(
                    "duplicate-navigation-id",
                    "Duplicate navigation id "
                    f"'{navigation_id}' declared by modules '{existing_entry['sourceModule']}' and '{spec.name}'"
                    ,
                    source_module=spec.name,
                    metadata_path=metadata_path,
                    field=f"web.navigation[{index}].id",
                )

            order_slot = (parent_id, order)
            existing_order = order_slots.get(order_slot)
            if existing_order is not None:
                _fail(
                    "navigation-order-conflict",
                    "Navigation ordering conflict under parent "
                    f"'{parent_id}' at order {order}: modules '{existing_order['sourceModule']}' "
                    f"and '{spec.name}' both declare that slot"
                    ,
                    source_module=spec.name,
                    metadata_path=metadata_path,
                    field=f"web.navigation[{index}].order",
                )

            entry_record = {
                **navigation_item,
                "sourceModule": spec.name,
            }
            entries.append(entry_record)
            entry_by_id[navigation_id] = entry_record
            order_slots[order_slot] = entry_record

    _append_shell_navigation_entries(entries, entry_by_id, order_slots)

    entry_ids = {entry["id"] for entry in entries}
    for entry in entries:
        parent_id = entry["parentId"]
        if parent_id == entry["id"]:
            _fail(
                "invalid-navigation-parent",
                f"Navigation entry '{entry['id']}' cannot parent itself",
                source_module=entry["sourceModule"],
            )
        if not _is_shell_root_navigation_id(parent_id) and parent_id not in entry_ids:
            _fail(
                "unknown-navigation-parent",
                f"Navigation entry '{entry['id']}' references unknown parent '{parent_id}'"
                ,
                source_module=entry["sourceModule"],
            )

    parent_map = {
        entry["id"]: entry["parentId"]
        for entry in entries
        if not _is_shell_root_navigation_id(entry["parentId"])
    }
    visited: dict[str, int] = {}

    def visit(entry_id: str) -> None:
        state = visited.get(entry_id, 0)
        if state == 1:
            entry = entry_by_id.get(entry_id, {})
            _fail(
                "navigation-cycle",
                f"Navigation cycle detected at '{entry_id}'",
                source_module=entry.get("sourceModule"),
            )
        if state == 2:
            return

        visited[entry_id] = 1
        parent_id = parent_map.get(entry_id)
        if parent_id is not None:
            visit(parent_id)
        visited[entry_id] = 2

    for entry_id in parent_map:
        visit(entry_id)

    return sorted(entries, key=lambda entry: (entry["parentId"], entry["order"], entry["id"]))


def generate_navigation_file(repo_root: Path, target: str | None = None) -> tuple[Path, bool]:
    resolved_target, web_frontend_selected = has_selected_module(repo_root, "web_frontend", target)
    entries: list[dict] = []
    try:
        if web_frontend_selected:
            entries = _collect_navigation_entries(repo_root, resolved_target)
    except WebBuildDiagnosticError as error:
        write_diagnostics_file(repo_root, resolved_target, [error.to_record(repo_root)], "tools/gen_web_navigation.py")
        raise

    output_path = repo_root / "web" / "generated" / "navigation.generated.json"
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "contractVersion": 1,
        "generatedBy": "tools/gen_web_navigation.py",
        "target": resolved_target,
        "roots": SHELL_ROOTS,
        "entries": entries,
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    write_diagnostics_file(repo_root, resolved_target, [], "tools/gen_web_navigation.py")
    return output_path, web_frontend_selected


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parents[1],
        help="Repository root. Defaults to parent of tools/.",
    )
    parser.add_argument(
        "--target",
        type=str,
        default=None,
        help="Active build target name. Defaults to PICOLED_BUILD_TARGET or PIOENV when set.",
    )
    return parser.parse_args()


def main() -> int:
    args = _parse_args()
    repo_root = args.root.resolve()
    try:
        output, web_frontend_selected = generate_navigation_file(repo_root, args.target)
        if web_frontend_selected:
            print(f"[gen-web-navigation] Wrote {output.relative_to(repo_root)}")
        else:
            print(
                "[gen-web-navigation] web_frontend is not selected; "
                f"wrote empty entries to {output.relative_to(repo_root)}"
            )
        return 0
    except WebBuildDiagnosticError as error:
        print(f"[gen-web-navigation] Error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
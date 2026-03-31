#!/usr/bin/env python3
"""Generate validated web navigation metadata from modules.json and per-module module.json."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from module_config import has_selected_module, load_selected_modules


def _fail(message: str) -> None:
    raise ValueError(message)


def _load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _is_shell_root_navigation_id(value: str) -> bool:
    return value.startswith("root.")


def _validate_navigation_item(item: object, metadata_path: Path, index: int) -> dict:
    if not isinstance(item, dict):
        _fail(f"Module navigation item {index} in {metadata_path} must be an object")

    required_fields = ("id", "label", "parentId", "order")
    for field in required_fields:
        if field not in item:
            _fail(f"Module navigation item {index} in {metadata_path} is missing '{field}'")

    entry_id = item.get("id")
    label = item.get("label")
    parent_id = item.get("parentId")
    order = item.get("order")

    if not isinstance(entry_id, str) or not entry_id:
        _fail(f"Module navigation item {index} in {metadata_path} has invalid 'id'")
    if not isinstance(label, str) or not label:
        _fail(f"Module navigation item {index} in {metadata_path} has invalid 'label'")
    if not isinstance(parent_id, str) or not parent_id:
        _fail(f"Module navigation item {index} in {metadata_path} has invalid 'parentId'")
    if not isinstance(order, int):
        _fail(f"Module navigation item {index} in {metadata_path} has invalid 'order'")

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
            _fail(f"Missing module metadata for '{spec.name}': expected {metadata_path}")

        metadata = _load_json(metadata_path)
        web = metadata.get("web")
        if not isinstance(web, dict):
            continue

        navigation = web.get("navigation")
        if navigation is None:
            continue

        entry = web.get("entry")
        if not isinstance(entry, str) or not entry:
            _fail(
                f"Module '{spec.name}' declares web.navigation in {metadata_path} but has no valid web.entry"
            )
        if not isinstance(navigation, list):
            _fail(f"Module '{spec.name}' has invalid web.navigation in {metadata_path}")

        for index, raw_item in enumerate(navigation):
            navigation_item = _validate_navigation_item(raw_item, metadata_path, index)
            navigation_id = navigation_item["id"]
            parent_id = navigation_item["parentId"]
            order = navigation_item["order"]

            existing_entry = entry_by_id.get(navigation_id)
            if existing_entry is not None:
                _fail(
                    "Duplicate navigation id "
                    f"'{navigation_id}' declared by modules '{existing_entry['sourceModule']}' and '{spec.name}'"
                )

            order_slot = (parent_id, order)
            existing_order = order_slots.get(order_slot)
            if existing_order is not None:
                _fail(
                    "Navigation ordering conflict under parent "
                    f"'{parent_id}' at order {order}: modules '{existing_order['sourceModule']}' "
                    f"and '{spec.name}' both declare that slot"
                )

            entry_record = {
                **navigation_item,
                "sourceModule": spec.name,
            }
            entries.append(entry_record)
            entry_by_id[navigation_id] = entry_record
            order_slots[order_slot] = entry_record

    entry_ids = {entry["id"] for entry in entries}
    for entry in entries:
        parent_id = entry["parentId"]
        if parent_id == entry["id"]:
            _fail(f"Navigation entry '{entry['id']}' cannot parent itself")
        if not _is_shell_root_navigation_id(parent_id) and parent_id not in entry_ids:
            _fail(
                f"Navigation entry '{entry['id']}' references unknown parent '{parent_id}'"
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
            _fail(f"Navigation cycle detected at '{entry_id}'")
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
    if web_frontend_selected:
        entries = _collect_navigation_entries(repo_root, resolved_target)

    output_path = repo_root / "web" / "src" / "modules" / "navigation.generated.json"
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "contractVersion": 1,
        "generatedBy": "tools/gen_web_navigation.py",
        "target": resolved_target,
        "entries": entries,
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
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
    except ValueError as error:
        print(f"[gen-web-navigation] Error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
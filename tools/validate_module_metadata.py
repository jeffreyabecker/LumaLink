#!/usr/bin/env python3
"""Validate parity across Module.cmake declarations, modules.json, and module.json files."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


def _load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _sorted_strings(values: list[str] | None) -> list[str]:
    if not values:
        return []
    return sorted(values)


def _format_values(values: list[str]) -> str:
    return ", ".join(values) if values else "<none>"


def validate(root: Path, declared_manifest_path: Path) -> list[str]:
    errors: list[str] = []

    declared_document = _load_json(declared_manifest_path)
    declared_items = declared_document.get("declaredModules")
    if not isinstance(declared_items, list):
        return [f"Declared-module manifest '{declared_manifest_path}' is missing 'declaredModules'."]

    modules_document = _load_json(root / "modules.json")
    catalog_items = modules_document.get("modules")
    if not isinstance(catalog_items, list):
        return [f"Catalog file '{root / 'modules.json'}' is missing 'modules'."]

    declared_by_name = {
        item["name"]: item
        for item in declared_items
        if isinstance(item, dict) and isinstance(item.get("name"), str)
    }
    catalog_by_name = {
        item["name"]: item
        for item in catalog_items
        if isinstance(item, dict) and isinstance(item.get("name"), str)
    }

    declared_names = set(declared_by_name)
    catalog_names = set(catalog_by_name)

    for missing_name in sorted(declared_names - catalog_names):
        errors.append(f"Declared module '{missing_name}' is missing from modules.json.")

    for extra_name in sorted(catalog_names - declared_names):
        errors.append(
            f"Catalog module '{extra_name}' exists in modules.json but has no matching Module.cmake declaration."
        )

    for module_name in sorted(declared_names & catalog_names):
        declared_item = declared_by_name[module_name]
        catalog_item = catalog_by_name[module_name]

        declared_path = declared_item.get("path")
        catalog_path = catalog_item.get("path")
        if declared_path != catalog_path:
            errors.append(
                f"Module '{module_name}' path mismatch: Module.cmake declares '{declared_path}', "
                f"modules.json declares '{catalog_path}'."
            )

        declared_targets = _sorted_strings(declared_item.get("targets"))
        catalog_targets = []
        raw_targets = catalog_item.get("targets")
        if raw_targets is not None:
            if not isinstance(raw_targets, dict):
                errors.append(f"Module '{module_name}' has non-object modules.json targets metadata.")
            else:
                raw_include = raw_targets.get("include")
                raw_exclude = raw_targets.get("exclude")
                if raw_exclude:
                    errors.append(
                        f"Module '{module_name}' uses modules.json targets.exclude, but CMake parity expects include-only compatibility metadata."
                    )
                if raw_include is not None:
                    if not isinstance(raw_include, list) or not all(isinstance(value, str) for value in raw_include):
                        errors.append(f"Module '{module_name}' has invalid modules.json targets.include metadata.")
                    else:
                        catalog_targets = _sorted_strings(raw_include)

        if declared_targets != catalog_targets:
            errors.append(
                f"Module '{module_name}' target compatibility mismatch: Module.cmake=[{_format_values(declared_targets)}], "
                f"modules.json=[{_format_values(catalog_targets)}]."
            )

        module_metadata_path = root / str(catalog_path) / "module.json"
        if not module_metadata_path.exists():
            errors.append(f"Module '{module_name}' is missing module metadata: {module_metadata_path}")
            continue

        module_metadata = _load_json(module_metadata_path)
        metadata_name = module_metadata.get("name")
        if metadata_name != module_name:
            errors.append(
                f"Module '{module_name}' metadata name mismatch in {module_metadata_path}: found '{metadata_name}'."
            )

        declared_depends = _sorted_strings(declared_item.get("depends"))
        metadata_depends_raw = module_metadata.get("dependencies")
        if not isinstance(metadata_depends_raw, list) or not all(
            isinstance(value, str) for value in metadata_depends_raw
        ):
            errors.append(f"Module '{module_name}' has invalid module.json dependencies metadata.")
            continue

        metadata_depends = _sorted_strings(metadata_depends_raw)
        if declared_depends != metadata_depends:
            errors.append(
                f"Module '{module_name}' dependency mismatch: Module.cmake=[{_format_values(declared_depends)}], "
                f"module.json=[{_format_values(metadata_depends)}]."
            )

    return errors


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True, help="Repository root.")
    parser.add_argument(
        "--declared-manifest",
        type=Path,
        required=True,
        help="CMake-generated declared-module manifest path.",
    )
    return parser.parse_args()


def main() -> int:
    args = _parse_args()
    errors = validate(args.root.resolve(), args.declared_manifest.resolve())
    if errors:
        print("[validate-module-metadata] Metadata parity validation failed:", file=sys.stderr)
        for error in errors:
            print(f"  - {error}", file=sys.stderr)
        return 1

    print("[validate-module-metadata] Module.cmake, modules.json, and module.json metadata are in sync.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
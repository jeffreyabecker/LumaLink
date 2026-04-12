#!/usr/bin/env python3
"""Compare a CMake-generated selected-module manifest against legacy modules.json selection."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from gen_module_list import _load_enabled_firmware_modules
from module_config import load_selected_modules


def compare_module_selection(
    root: Path,
    target: str,
    selection_manifest_path: Path,
    output_path: Path | None = None,
) -> tuple[Path, bool]:
    manifest_target, manifest_specs = load_selected_modules(
        root,
        target,
        selection_manifest_path=selection_manifest_path,
    )
    legacy_target, legacy_specs = load_selected_modules(root, target)

    manifest_registry_modules = _load_enabled_firmware_modules(
        root,
        target,
        selection_manifest_path,
    )
    legacy_registry_modules = _load_enabled_firmware_modules(root, target)

    manifest_names = [spec.name for spec in manifest_specs]
    legacy_names = [spec.name for spec in legacy_specs]
    manifest_registry_names = [module.spec.name for module in manifest_registry_modules]
    legacy_registry_names = [module.spec.name for module in legacy_registry_modules]

    selected_module_set_matches = set(manifest_names) == set(legacy_names)
    registry_order_matches = manifest_registry_names == legacy_registry_names
    matches = manifest_target == legacy_target and selected_module_set_matches and registry_order_matches

    if output_path is None:
        output_path = root / "out" / "module-selection-parity.generated.json"
    else:
        output_path = output_path.resolve()

    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "contractVersion": 1,
        "generatedBy": "tools/compare_module_selection.py",
        "target": target,
        "matches": matches,
        "manifestTarget": manifest_target,
        "legacyTarget": legacy_target,
        "selectedModuleSetMatches": selected_module_set_matches,
        "registryOrderMatches": registry_order_matches,
        "manifestModules": manifest_names,
        "legacyModules": legacy_names,
        "manifestRegistryModules": manifest_registry_names,
        "legacyRegistryModules": legacy_registry_names,
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    return output_path, matches


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parents[1],
        help="Repository root. Defaults to parent of tools/.",
    )
    parser.add_argument("--target", type=str, required=True, help="Build target name to compare.")
    parser.add_argument(
        "--selection-manifest",
        type=Path,
        required=True,
        help="CMake-generated selected-module manifest.",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=None,
        help="Optional report output path.",
    )
    return parser.parse_args()


def main() -> int:
    args = _parse_args()
    root = args.root.resolve()

    try:
        output_path, matches = compare_module_selection(
            root,
            args.target,
            args.selection_manifest,
            args.output,
        )
        print(f"[compare-module-selection] Wrote {output_path.relative_to(root)}")
        if not matches:
            print(
                "[compare-module-selection] Error: CMake-selected modules do not match legacy modules.json selection.",
                file=sys.stderr,
            )
            return 1

        return 0
    except ValueError as error:
        print(f"[compare-module-selection] Error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
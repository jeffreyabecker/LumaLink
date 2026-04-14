from __future__ import annotations

import argparse
import json
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class ModuleAuditResult:
    name: str
    path: str
    has_firmware: bool
    has_test_roots: bool


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Report selected modules with firmware code but no declared native test roots."
    )
    parser.add_argument("--root", required=True, help="Repository root path.")
    parser.add_argument("--selection-manifest", required=True, help="Path to module-selection.generated.json.")
    parser.add_argument(
        "--fail-on-missing",
        action="store_true",
        help="Exit non-zero when any selected firmware module lacks TEST_SOURCE_ROOTS.",
    )
    return parser.parse_args()


def load_json(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def module_has_declared_test_roots(module_cmake_path: Path) -> bool:
    content = module_cmake_path.read_text(encoding="utf-8")
    return "TEST_SOURCE_ROOTS" in content or "TEST_SOURCES" in content


def audit_selected_modules(root: Path, selection_manifest_path: Path) -> list[ModuleAuditResult]:
    selection_manifest = load_json(selection_manifest_path)
    results: list[ModuleAuditResult] = []

    for module_entry in selection_manifest.get("selectedModules", []):
        module_path = root / module_entry["path"]
        firmware_path = module_path / "firmware"
        module_cmake_path = module_path / "Module.cmake"

        has_firmware = firmware_path.is_dir()
        has_test_roots = module_cmake_path.is_file() and module_has_declared_test_roots(module_cmake_path)

        if has_firmware:
            results.append(
                ModuleAuditResult(
                    name=module_entry["name"],
                    path=module_entry["path"],
                    has_firmware=has_firmware,
                    has_test_roots=has_test_roots,
                )
            )

    return results


def main() -> int:
    args = parse_args()
    root = Path(args.root).resolve()
    selection_manifest_path = Path(args.selection_manifest).resolve()

    results = audit_selected_modules(root, selection_manifest_path)
    missing = [result for result in results if not result.has_test_roots]

    print("[native-test-audit] Selected firmware modules")
    for result in results:
        status = "ok" if result.has_test_roots else "missing-test-roots"
        print(f"- {result.name}: {status} ({result.path})")

    if missing:
        print("\n[native-test-audit] Selected firmware modules missing TEST_SOURCE_ROOTS:")
        for result in missing:
            print(f"- {result.name} ({result.path})")
    else:
        print("\n[native-test-audit] All selected firmware modules declare native test roots.")

    if args.fail_on_missing and missing:
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
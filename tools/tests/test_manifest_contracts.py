from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path

import sys

TOOLS_ROOT = Path(__file__).resolve().parents[1]
if str(TOOLS_ROOT) not in sys.path:
    sys.path.insert(0, str(TOOLS_ROOT))

from module_config import parse_selected_module_manifest, load_selected_modules


def write_json(path: Path, payload: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def make_manifest(target: str, modules: list[dict], *, sources: list[str] | None = None, include_dirs: list[str] | None = None) -> dict:
    return {
        "contractVersion": 1,
        "generatedBy": "cmake/ModuleMetadata.cmake",
        "target": target,
        "selectedModules": modules,
        "selectedSources": sources or [],
        "selectedIncludeDirs": include_dirs or [],
    }


def make_module_entry(name: str, path: str, *, dependencies: list[str] | None = None, web_directory: str | None = None) -> dict:
    return {
        "name": name,
        "path": path,
        "dependencies": dependencies or [],
        "webDirectory": web_directory,
    }


class ParseSelectedModuleManifestTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp_dir = tempfile.TemporaryDirectory()
        self.root = Path(self.temp_dir.name)

    def tearDown(self) -> None:
        self.temp_dir.cleanup()

    def write_manifest(self, payload: dict) -> Path:
        path = self.root / ".out" / "build" / "test" / "module-selection.generated.json"
        write_json(path, payload)
        return path

    # --- contractVersion / target parsing ---

    def test_parses_target_from_manifest(self) -> None:
        path = self.write_manifest(make_manifest("native_app", []))
        target, modules = parse_selected_module_manifest(path)
        self.assertEqual("native_app", target)

    def test_parses_native_tests_target(self) -> None:
        path = self.write_manifest(make_manifest("native_tests", []))
        target, _ = parse_selected_module_manifest(path)
        self.assertEqual("native_tests", target)

    def test_target_none_when_absent(self) -> None:
        payload = make_manifest("native_app", [])
        del payload["target"]
        path = self.write_manifest(payload)
        target, _ = parse_selected_module_manifest(path)
        self.assertIsNone(target)

    # --- selectedModules parsing ---

    def test_parses_empty_module_list(self) -> None:
        path = self.write_manifest(make_manifest("native_app", []))
        _, modules = parse_selected_module_manifest(path)
        self.assertEqual([], modules)

    def test_parses_single_module(self) -> None:
        entry = make_module_entry("http", "modules/http", dependencies=["network"])
        path = self.write_manifest(make_manifest("native_app", [entry]))
        _, modules = parse_selected_module_manifest(path)
        self.assertEqual(1, len(modules))
        self.assertEqual("http", modules[0].name)
        self.assertEqual("modules/http", modules[0].path)

    def test_parses_multiple_modules_preserves_order(self) -> None:
        entries = [
            make_module_entry("network", "modules/network"),
            make_module_entry("http", "modules/http", dependencies=["network"]),
            make_module_entry("effects_core", "modules/effects_core"),
        ]
        path = self.write_manifest(make_manifest("native_app", entries))
        _, modules = parse_selected_module_manifest(path)
        self.assertEqual(["network", "http", "effects_core"], [m.name for m in modules])

    def test_all_parsed_modules_are_enabled(self) -> None:
        entries = [make_module_entry("network", "modules/network")]
        path = self.write_manifest(make_manifest("native_app", entries))
        _, modules = parse_selected_module_manifest(path)
        self.assertTrue(all(m.enabled for m in modules))

    # --- Error cases ---

    def test_raises_on_invalid_selected_modules_type(self) -> None:
        payload = make_manifest("native_app", [])
        payload["selectedModules"] = "not-a-list"
        path = self.write_manifest(payload)
        with self.assertRaises(ValueError):
            parse_selected_module_manifest(path)

    def test_raises_on_duplicate_module_name(self) -> None:
        entries = [
            make_module_entry("http", "modules/http"),
            make_module_entry("http", "modules/http"),
        ]
        path = self.write_manifest(make_manifest("native_app", entries))
        with self.assertRaises(ValueError):
            parse_selected_module_manifest(path)

    def test_raises_on_missing_module_name(self) -> None:
        entry = {"path": "modules/http", "dependencies": [], "webDirectory": None}
        path = self.write_manifest(make_manifest("native_app", [entry]))
        with self.assertRaises(ValueError):
            parse_selected_module_manifest(path)

    def test_raises_on_missing_module_path(self) -> None:
        entry = {"name": "http", "dependencies": [], "webDirectory": None}
        path = self.write_manifest(make_manifest("native_app", [entry]))
        with self.assertRaises(ValueError):
            parse_selected_module_manifest(path)

    # --- load_selected_modules integration ---

    def test_load_selected_modules_requires_manifest(self) -> None:
        with self.assertRaises(ValueError):
            load_selected_modules(self.root, "native_app", selection_manifest_path=None)

    def test_load_selected_modules_returns_resolved_target(self) -> None:
        entries = [make_module_entry("network", "modules/network")]
        path = self.write_manifest(make_manifest("native_app", entries))
        target, modules = load_selected_modules(self.root, "native_app", selection_manifest_path=path)
        self.assertEqual("native_app", target)
        self.assertEqual(["network"], [m.name for m in modules])

    def test_load_selected_modules_raises_on_target_mismatch(self) -> None:
        path = self.write_manifest(make_manifest("native_tests", []))
        with self.assertRaises(ValueError):
            load_selected_modules(self.root, "native_app", selection_manifest_path=path)

    def test_load_selected_modules_uses_manifest_target_when_explicit_target_absent(self) -> None:
        entries = [make_module_entry("http", "modules/http")]
        path = self.write_manifest(make_manifest("native_tests", entries))
        target, _ = load_selected_modules(self.root, None, selection_manifest_path=path)
        self.assertEqual("native_tests", target)

    # --- Dependency ordering expectations ---

    def test_manifest_dependency_ordering_is_preserved(self) -> None:
        # The manifest must list modules in dependency-safe order (cmake produces this).
        # Verify the parser preserves that order without resorting.
        entries = [
            make_module_entry("network", "modules/network"),
            make_module_entry("http", "modules/http", dependencies=["network"]),
            make_module_entry("web_frontend", "modules/web_frontend", dependencies=["http"]),
        ]
        path = self.write_manifest(make_manifest("native_app", entries))
        _, modules = parse_selected_module_manifest(path)
        names = [m.name for m in modules]
        self.assertLess(names.index("network"), names.index("http"))
        self.assertLess(names.index("http"), names.index("web_frontend"))

    # --- Web directory field ---

    def test_module_with_null_web_directory(self) -> None:
        entry = make_module_entry("network", "modules/network", web_directory=None)
        path = self.write_manifest(make_manifest("native_app", [entry]))
        _, modules = parse_selected_module_manifest(path)
        self.assertEqual(1, len(modules))
        self.assertEqual("network", modules[0].name)

    def test_module_with_web_directory_string(self) -> None:
        entry = make_module_entry("web_frontend", "modules/web_frontend", web_directory="modules/web_frontend/web")
        path = self.write_manifest(make_manifest("native_app", [entry]))
        _, modules = parse_selected_module_manifest(path)
        self.assertEqual(1, len(modules))


if __name__ == "__main__":
    unittest.main()

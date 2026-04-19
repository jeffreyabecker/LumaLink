from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path


TOOLS_ROOT = Path(__file__).resolve().parents[1]
if str(TOOLS_ROOT) not in sys.path:
    sys.path.insert(0, str(TOOLS_ROOT))

from gen_web_module_aliases import generate_alias_file
from module_config import load_selected_modules


def write_json(path: Path, payload: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def write_text(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


class WebBuildContractTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp_dir = tempfile.TemporaryDirectory()
        self.repo_root = Path(self.temp_dir.name)

    def tearDown(self) -> None:
        self.temp_dir.cleanup()

    def write_modules_json(self, modules: list[dict]) -> None:
        write_json(self.repo_root / "modules.json", {"modules": modules})

    def write_module_metadata(self, module_name: str, payload: dict) -> None:
        write_json(self.repo_root / "modules" / module_name / "module.json", payload)

    def write_selection_manifest(self, target: str, modules: list[dict]) -> Path:
        manifest_path = self.repo_root / ".out" / "build" / "test" / "module-selection.generated.json"
        write_json(
            manifest_path,
            {
                "contractVersion": 1,
                "generatedBy": "cmake/ModuleMetadata.cmake",
                "target": target,
                "selectedModules": modules,
                "selectedSources": [],
                "selectedIncludeDirs": [],
            },
        )
        return manifest_path

    def test_generate_alias_file_accepts_selection_manifest_without_web_block(self) -> None:
        self.write_module_metadata("frontend_core", {"name": "frontend_core", "dependencies": []})
        self.write_module_metadata("render_stream", {"name": "render_stream", "dependencies": []})
        write_text(self.repo_root / "modules" / "frontend_core" / "web" / ".gitkeep", "")
        write_text(self.repo_root / "modules" / "render_stream" / "web" / ".gitkeep", "")

        selection_manifest = self.write_selection_manifest(
            "native_tests",
            [
                {
                    "name": "frontend_core",
                    "path": "modules/frontend_core",
                    "dependencies": [],
                    "webDirectory": None,
                },
                {
                    "name": "render_stream",
                    "path": "modules/render_stream",
                    "dependencies": [],
                    "webDirectory": None,
                },
            ],
        )

        output_path, frontend_core_selected = generate_alias_file(
            self.repo_root,
            "native_tests",
            selection_manifest_path=selection_manifest,
        )

        self.assertTrue(frontend_core_selected)
        payload = json.loads(output_path.read_text(encoding="utf-8"))
        self.assertEqual(
            payload["aliases"],
            {
                "frontend_core": "modules/frontend_core/web",
                "render_stream": "modules/render_stream/web",
            },
        )

    def test_generate_alias_file_accepts_cmake_selection_manifest(self) -> None:
        self.write_module_metadata("frontend_core", {"name": "frontend_core", "dependencies": []})
        self.write_module_metadata("render_stream", {"name": "render_stream", "dependencies": []})
        write_text(self.repo_root / "modules" / "frontend_core" / "web" / ".gitkeep", "")
        write_text(self.repo_root / "modules" / "render_stream" / "web" / ".gitkeep", "")

        selection_manifest = self.write_selection_manifest(
            "native_app",
            [
                {
                    "name": "frontend_core",
                    "path": "modules/frontend_core",
                    "dependencies": [],
                    "webDirectory": "modules/frontend_core/web",
                },
                {
                    "name": "render_stream",
                    "path": "modules/render_stream",
                    "dependencies": ["http"],
                    "webDirectory": "modules/render_stream/web",
                },
            ],
        )

        output_path, frontend_core_selected = generate_alias_file(
            self.repo_root,
            "native_app",
            selection_manifest_path=selection_manifest,
        )

        self.assertTrue(frontend_core_selected)
        payload = json.loads(output_path.read_text(encoding="utf-8"))
        self.assertEqual(
            payload["aliases"],
            {
                "frontend_core": "modules/frontend_core/web",
                "render_stream": "modules/render_stream/web",
            },
        )

        resolved_target, selected_modules = load_selected_modules(
            self.repo_root,
            "native_app",
            selection_manifest_path=selection_manifest,
        )
        self.assertEqual("native_app", resolved_target)
        self.assertEqual(["frontend_core", "render_stream"], [module.name for module in selected_modules])


if __name__ == "__main__":
    unittest.main()

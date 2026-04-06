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

    def test_generate_alias_file_accepts_module_manifest_without_web_block(self) -> None:
        self.write_modules_json(
            [
                {
                    "name": "web_frontend",
                    "path": "modules/web_frontend",
                    "enabled": True,
                },
                {
                    "name": "render_stream",
                    "path": "modules/render_stream",
                    "enabled": True,
                },
            ]
        )
        self.write_module_metadata("web_frontend", {"name": "web_frontend", "rank": 10, "dependencies": []})
        self.write_module_metadata("render_stream", {"name": "render_stream", "rank": 20, "dependencies": []})
        write_text(self.repo_root / "modules" / "web_frontend" / "web" / ".gitkeep", "")
        write_text(self.repo_root / "modules" / "render_stream" / "web" / ".gitkeep", "")

        output_path, web_frontend_selected = generate_alias_file(self.repo_root, "pico2w")

        self.assertTrue(web_frontend_selected)
        payload = json.loads(output_path.read_text(encoding="utf-8"))
        self.assertEqual(
            payload["aliases"],
            {
                "web_frontend": "modules/web_frontend/web",
                "render_stream": "modules/render_stream/web",
            },
        )


if __name__ == "__main__":
    unittest.main()

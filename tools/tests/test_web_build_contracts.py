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
from gen_web_navigation import generate_navigation_file
from gen_web_page_inputs import generate_page_inputs_file
from web_build_diagnostics import WebBuildDiagnosticError


def write_json(path: Path, payload: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def write_text(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


def create_page_html(*, nav_root: str, current_page: str, nav_label: str | None, nav_order: int | None) -> str:
    lines = [
        "<!doctype html>",
        '<html lang="en">',
        "<head>",
        '  <meta name="picoled:shell-template" content="app-shell" />',
        f'  <meta name="picoled:nav-root" content="{nav_root}" />',
        f'  <meta name="picoled:current-page" content="{current_page}" />',
    ]
    if nav_label is not None:
        lines.append(f'  <meta name="picoled:nav-label" content="{nav_label}" />')
    if nav_order is not None:
        lines.append(f'  <meta name="picoled:nav-order" content="{nav_order}" />')
    lines.extend(
        [
            "  <title>Test Page</title>",
            "</head>",
            "<body>",
            '  <div id="app"></div>',
            '  <script type="module" src="./entry.ts"></script>',
            "</body>",
            "</html>",
            "",
        ]
    )
    return "\n".join(lines)


def create_page_html_with_navigation_details(
    *,
    nav_root: str,
    current_page: str,
    nav_label: str,
    nav_order: int,
    nav_icon_path: str,
    nav_description: str,
) -> str:
    lines = [
        "<!doctype html>",
        '<html lang="en">',
        "<head>",
        '  <meta name="picoled:shell-template" content="app-shell" />',
        f'  <meta name="picoled:nav-root" content="{nav_root}" />',
        f'  <meta name="picoled:current-page" content="{current_page}" />',
        f'  <meta name="picoled:nav-label" content="{nav_label}" />',
        f'  <meta name="picoled:nav-order" content="{nav_order}" />',
        f'  <meta name="picoled:nav-icon-path" content="{nav_icon_path}" />',
        f'  <meta name="picoled:nav-description" content="{nav_description}" />',
        "  <title>Test Page</title>",
        "</head>",
        "<body>",
        '  <div id="app"></div>',
        '  <script type="module" src="./entry.ts"></script>',
        "</body>",
        "</html>",
        "",
    ]
    return "\n".join(lines)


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
        write_text(
            self.repo_root / "modules" / "web_frontend" / "web" / "index.html",
            create_page_html(nav_root="root.home", current_page="home.overview", nav_label="Overview", nav_order=10),
        )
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

    def test_generate_page_inputs_accepts_manifest_without_web_block(self) -> None:
        self.write_modules_json(
            [
                {
                    "name": "web_frontend",
                    "path": "modules/web_frontend",
                    "enabled": True,
                }
            ]
        )
        self.write_module_metadata("web_frontend", {"name": "web_frontend", "rank": 10, "dependencies": []})
        write_text(
            self.repo_root / "modules" / "web_frontend" / "web" / "index.html",
            create_page_html(nav_root="root.home", current_page="home.overview", nav_label="Overview", nav_order=10),
        )
        write_text(self.repo_root / "modules" / "web_frontend" / "web" / "entry.ts", "export {}\n")

        output_path, web_frontend_selected = generate_page_inputs_file(self.repo_root, "pico2w")

        self.assertTrue(web_frontend_selected)
        payload = json.loads(output_path.read_text(encoding="utf-8"))
        self.assertEqual(payload["pages"][0]["navLabel"], "Overview")
        self.assertEqual(payload["pages"][0]["navOrder"], 10)

    def test_generate_navigation_rejects_missing_nav_label(self) -> None:
        self.write_modules_json(
            [
                {
                    "name": "web_frontend",
                    "path": "modules/web_frontend",
                    "enabled": True,
                }
            ]
        )
        write_json(
            self.repo_root / "web" / "build-generated" / "page-inputs.generated.json",
            {
                "contractVersion": 1,
                "generatedBy": "test",
                "target": "pico2w",
                "pages": [
                    {
                        "sourceModule": "web_frontend",
                        "sourcePath": "modules/web_frontend/web/index.html",
                        "outputPath": "index.html",
                        "shellTemplate": "app-shell",
                        "navRoot": "root.home",
                        "currentPage": "home.overview",
                        "navOrder": 10,
                    }
                ],
            },
        )

        with self.assertRaises(WebBuildDiagnosticError) as context:
            generate_navigation_file(self.repo_root, "pico2w")

        self.assertEqual(context.exception.code, "missing-navigation-label")

    def test_navigation_contract_preserves_optional_icon_and_description(self) -> None:
        self.write_modules_json(
            [
                {
                    "name": "web_frontend",
                    "path": "modules/web_frontend",
                    "enabled": True,
                }
            ]
        )
        self.write_module_metadata("web_frontend", {"name": "web_frontend", "rank": 10, "dependencies": []})
        write_text(
            self.repo_root / "modules" / "web_frontend" / "web" / "index.html",
            create_page_html_with_navigation_details(
                nav_root="root.settings",
                current_page="settings.outputs",
                nav_label="Outputs",
                nav_order=20,
                nav_icon_path="/assets/settings-outputs.svg",
                nav_description="Configure output transports.",
            ),
        )
        write_text(self.repo_root / "modules" / "web_frontend" / "web" / "entry.ts", "export {}\n")

        page_inputs_path, _ = generate_page_inputs_file(self.repo_root, "pico2w")
        page_inputs = json.loads(page_inputs_path.read_text(encoding="utf-8"))
        self.assertEqual(page_inputs["pages"][0]["navIconPath"], "/assets/settings-outputs.svg")
        self.assertEqual(page_inputs["pages"][0]["navDescription"], "Configure output transports.")

        navigation_path, _ = generate_navigation_file(self.repo_root, "pico2w")
        navigation = json.loads(navigation_path.read_text(encoding="utf-8"))
        self.assertEqual(navigation["entries"][0]["iconPath"], "/assets/settings-outputs.svg")
        self.assertEqual(navigation["entries"][0]["description"], "Configure output transports.")

    def test_generate_navigation_rejects_conflicting_order_slots(self) -> None:
        self.write_modules_json(
            [
                {
                    "name": "web_frontend",
                    "path": "modules/web_frontend",
                    "enabled": True,
                }
            ]
        )
        write_json(
            self.repo_root / "web" / "build-generated" / "page-inputs.generated.json",
            {
                "contractVersion": 1,
                "generatedBy": "test",
                "target": "pico2w",
                "pages": [
                    {
                        "sourceModule": "web_frontend",
                        "sourcePath": "modules/web_frontend/web/index.html",
                        "outputPath": "index.html",
                        "shellTemplate": "app-shell",
                        "navRoot": "root.settings",
                        "currentPage": "settings.outputs",
                        "navLabel": "Outputs",
                        "navOrder": 20,
                    },
                    {
                        "sourceModule": "web_frontend",
                        "sourcePath": "modules/web_frontend/web/settings/segments/index.html",
                        "outputPath": "settings/segments/index.html",
                        "shellTemplate": "app-shell",
                        "navRoot": "root.settings",
                        "currentPage": "settings.segments",
                        "navLabel": "Segments",
                        "navOrder": 20,
                    },
                ],
            },
        )

        with self.assertRaises(WebBuildDiagnosticError) as context:
            generate_navigation_file(self.repo_root, "pico2w")

        self.assertEqual(context.exception.code, "navigation-order-conflict")


if __name__ == "__main__":
    unittest.main()
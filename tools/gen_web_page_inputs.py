#!/usr/bin/env python3
"""Generate module-owned web page input metadata for Vite."""

from __future__ import annotations

import argparse
import json
import re
import shutil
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
    page_path: Path | None = None,
) -> None:
    raise WebBuildDiagnosticError(
        code,
        message,
        source_module=source_module,
        metadata_path=metadata_path,
        field=field,
        page_path=page_path,
    )


_META_TAG_PATTERN = re.compile(r"<meta\s+[^>]*name=(['\"])(?P<name>[^'\"]+)\1[^>]*content=(['\"])(?P<content>[^'\"]*)\3[^>]*>", re.IGNORECASE)


def _create_shell_settings_page_html() -> str:
    return """<!doctype html>
<html lang=\"en\">
<head>
  <meta name=\"picoled:shell-template\" content=\"app-shell\" />
  <meta name=\"picoled:shell-title\" content=\"Settings\" />
  <meta name=\"picoled:nav-root\" content=\"root.settings\" />
  <meta name=\"picoled:current-page\" content=\"settings.overview\" />
    <meta name=\"picoled:nav-label\" content=\"Settings\" />
    <meta name=\"picoled:nav-order\" content=\"10\" />
  <title>PicoLED Settings</title>
</head>
<body>
  <main id=\"app\" data-shell-slot=\"page\"></main>
</body>
</html>
"""


def _append_shell_page_entries(repo_root: Path, entries: list[dict], output_paths: dict[str, dict]) -> None:
    settings_output_path = "settings/index.html"
    existing = output_paths.get(settings_output_path)
    if existing is not None:
        _fail(
            "duplicate-page-output",
            "Duplicate emitted page path "
            f"'{settings_output_path}' declared by modules '{existing['sourceModule']}' and the shell",
            source_module=existing["sourceModule"],
            page_path=repo_root / existing["sourcePath"],
        )

    shell_source_root = repo_root / "web" / "generated" / "shell-pages"
    shell_source_path = shell_source_root / "settings" / "index.html"
    shell_source_path.parent.mkdir(parents=True, exist_ok=True)
    shell_source_path.write_text(_create_shell_settings_page_html(), encoding="utf-8")

    entry = {
        "sourceModule": "shell",
        "sourcePath": shell_source_path.relative_to(repo_root).as_posix(),
        "outputPath": settings_output_path,
        "shellTemplate": "app-shell",
        "navRoot": "root.settings",
        "currentPage": "settings.overview",
        "navLabel": "Settings",
        "navOrder": 10,
    }
    entries.append(entry)
    output_paths[settings_output_path] = entry


def _parse_nav_order(content: str, page_path: Path) -> int:
    raw_value = content.strip()
    if not raw_value:
        _fail(
            "invalid-nav-order",
            f"Page {page_path} has an empty picoled:nav-order value",
            page_path=page_path,
            field="meta[name='picoled:nav-order']",
        )

    try:
        return int(raw_value, 10)
    except ValueError as error:
        _fail(
            "invalid-nav-order",
            f"Page {page_path} has invalid picoled:nav-order value '{raw_value}'",
            page_path=page_path,
            field="meta[name='picoled:nav-order']",
        )
        raise error


def _parse_page_metadata(page_path: Path) -> dict[str, str | int | None]:
    html = page_path.read_text(encoding="utf-8")
    metadata: dict[str, str | int | None] = {
        "shellTemplate": None,
        "navRoot": None,
        "currentPage": None,
        "navLabel": None,
        "navOrder": None,
    }

    for match in _META_TAG_PATTERN.finditer(html):
        name = match.group("name")
        content = match.group("content")
        if name == "picoled:shell-template":
            metadata["shellTemplate"] = content
        elif name == "picoled:nav-root":
            metadata["navRoot"] = content
        elif name == "picoled:current-page":
            metadata["currentPage"] = content
        elif name == "picoled:nav-label":
            metadata["navLabel"] = content.strip()
        elif name == "picoled:nav-order":
            metadata["navOrder"] = _parse_nav_order(content, page_path)

    return metadata


def _collect_page_entries(repo_root: Path, target: str | None) -> list[dict]:
    _, selected_modules = load_selected_modules(repo_root, target)
    entries: list[dict] = []
    output_paths: dict[str, dict] = {}

    for spec in selected_modules:
        metadata_path = repo_root / spec.path / "module.json"
        if not metadata_path.exists():
            _fail(
                "missing-module-metadata",
                f"Missing module metadata for '{spec.name}': expected {metadata_path}",
                source_module=spec.name,
                metadata_path=metadata_path,
            )

        web_root = repo_root / spec.path / "web"
        if not web_root.exists():
            continue
        if not web_root.is_dir():
            _fail(
                "invalid-web-root",
                f"Module '{spec.name}' has a non-directory web path at {web_root}",
                source_module=spec.name,
                metadata_path=metadata_path,
                field="web",
            )

        for page_path in sorted(web_root.rglob("*.html")):
            relative_page_path = page_path.relative_to(web_root).as_posix()
            output_path = relative_page_path
            page_metadata = _parse_page_metadata(page_path)

            existing = output_paths.get(output_path)
            if existing is not None:
                _fail(
                    "duplicate-page-output",
                    "Duplicate emitted page path "
                    f"'{output_path}' declared by modules '{existing['sourceModule']}' and '{spec.name}'",
                    source_module=spec.name,
                    metadata_path=metadata_path,
                    page_path=page_path,
                )

            entry = {
                "sourceModule": spec.name,
                "sourcePath": page_path.relative_to(repo_root).as_posix(),
                "outputPath": output_path,
                "shellTemplate": page_metadata["shellTemplate"],
                "navRoot": page_metadata["navRoot"],
                "currentPage": page_metadata["currentPage"],
                "navLabel": page_metadata["navLabel"],
                "navOrder": page_metadata["navOrder"],
            }
            entries.append(entry)
            output_paths[output_path] = entry

    _append_shell_page_entries(repo_root, entries, output_paths)

    landing_page = output_paths.get("index.html")
    if landing_page is None:
        _fail(
            "missing-landing-page",
            "Expected a landing page at modules/web_frontend/web/index.html but no emitted index.html page was discovered",
            source_module="web_frontend",
            page_path=repo_root / "modules" / "web_frontend" / "web" / "index.html",
        )

    if landing_page["sourceModule"] != "web_frontend":
        _fail(
            "invalid-landing-page-owner",
            "The emitted landing page 'index.html' must come from the web_frontend module",
            source_module=landing_page["sourceModule"],
            page_path=repo_root / landing_page["sourcePath"],
        )

    return sorted(entries, key=lambda entry: (entry["outputPath"], entry["sourceModule"]))


def _write_generated_page_inputs(repo_root: Path, pages: list[dict]) -> None:
    generated_pages_root = repo_root / "web" / "generated" / "pages"
    if generated_pages_root.exists():
        shutil.rmtree(generated_pages_root)
    generated_pages_root.mkdir(parents=True, exist_ok=True)

    for page in pages:
        source_path = repo_root / page["sourcePath"]
        generated_input_path = generated_pages_root / Path(page["outputPath"])
        generated_input_path.parent.mkdir(parents=True, exist_ok=True)
        generated_input_path.write_text(source_path.read_text(encoding="utf-8"), encoding="utf-8")
        page["inputPath"] = generated_input_path.relative_to(repo_root).as_posix()


def generate_page_inputs_file(repo_root: Path, target: str | None = None) -> tuple[Path, bool]:
    resolved_target, web_frontend_selected = has_selected_module(repo_root, "web_frontend", target)
    pages: list[dict] = []
    try:
        if web_frontend_selected:
            pages = _collect_page_entries(repo_root, resolved_target)
            _write_generated_page_inputs(repo_root, pages)
        else:
            generated_pages_root = repo_root / "web" / "generated" / "pages"
            generated_shell_pages_root = repo_root / "web" / "generated" / "shell-pages"
            if generated_pages_root.exists():
                shutil.rmtree(generated_pages_root)
            if generated_shell_pages_root.exists():
                shutil.rmtree(generated_shell_pages_root)
    except WebBuildDiagnosticError as error:
        write_diagnostics_file(repo_root, resolved_target, [error.to_record(repo_root)], "tools/gen_web_page_inputs.py")
        raise

    output_path = repo_root / "web" / "generated" / "page-inputs.generated.json"
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "contractVersion": 1,
        "generatedBy": "tools/gen_web_page_inputs.py",
        "target": resolved_target,
        "pages": pages,
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    write_diagnostics_file(repo_root, resolved_target, [], "tools/gen_web_page_inputs.py")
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
        output, web_frontend_selected = generate_page_inputs_file(repo_root, args.target)
        if web_frontend_selected:
            print(f"[gen-web-page-inputs] Wrote {output.relative_to(repo_root)}")
        else:
            print(
                "[gen-web-page-inputs] web_frontend is not selected; "
                f"wrote empty page inputs to {output.relative_to(repo_root)}"
            )
        return 0
    except WebBuildDiagnosticError as error:
        print(f"[gen-web-page-inputs] Error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
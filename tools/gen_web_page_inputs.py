#!/usr/bin/env python3
"""Generate module-owned web page input metadata for Vite."""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

from module_config import has_selected_module, load_selected_modules
from web_build_diagnostics import WebBuildDiagnosticError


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
_MODULE_SCRIPT_PATTERN = re.compile(r"<script\s+[^>]*type=(['\"])module\1[^>]*src=(['\"])(?P<src>[^'\"]+)\2[^>]*>\s*</script>", re.IGNORECASE)
_APP_MOUNT_PATTERN = re.compile(r"<div\s+[^>]*id=(['\"])app\1[^>]*>\s*</div>", re.IGNORECASE)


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
        "navIconPath": None,
        "navDescription": None,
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
        elif name == "picoled:nav-icon-path":
            metadata["navIconPath"] = content.strip() or None
        elif name == "picoled:nav-description":
            metadata["navDescription"] = content.strip() or None

    return metadata


def _extract_entry_script_path(page_path: Path) -> Path:
    html = page_path.read_text(encoding="utf-8")
    if not _APP_MOUNT_PATTERN.search(html):
        _fail(
            "missing-app-mount",
            f"Page {page_path} must contain a <div id=\"app\"></div> mount point",
            page_path=page_path,
        )

    script_match = _MODULE_SCRIPT_PATTERN.search(html)
    if script_match is None:
        _fail(
            "missing-entry-script",
            f"Page {page_path} must declare a module entry script",
            page_path=page_path,
            field="script[type='module']",
        )

    raw_src = script_match.group("src").strip()
    if raw_src.startswith("/") or "://" in raw_src:
        _fail(
            "invalid-entry-script",
            f"Page {page_path} must use a relative module entry path, got '{raw_src}'",
            page_path=page_path,
            field="script[type='module']",
        )

    entry_path = (page_path.parent / raw_src).resolve()
    if not entry_path.exists():
        _fail(
            "missing-entry-file",
            f"Page {page_path} references missing module entry '{entry_path}'",
            page_path=page_path,
            field="script[type='module']",
        )

    return entry_path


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
            entry_path = _extract_entry_script_path(page_path)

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
                "inputPath": page_path.relative_to(repo_root).as_posix(),
                "entryPath": entry_path.relative_to(repo_root).as_posix(),
                "shellTemplate": page_metadata["shellTemplate"],
                "navRoot": page_metadata["navRoot"],
                "currentPage": page_metadata["currentPage"],
                "navLabel": page_metadata["navLabel"],
                "navOrder": page_metadata["navOrder"],
                "navIconPath": page_metadata["navIconPath"],
                "navDescription": page_metadata["navDescription"],
            }
            entries.append(entry)
            output_paths[output_path] = entry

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


def generate_page_inputs_file(repo_root: Path, target: str | None = None) -> tuple[Path, bool]:
    resolved_target, web_frontend_selected = has_selected_module(repo_root, "web_frontend", target)
    pages: list[dict] = []
    if web_frontend_selected:
        pages = _collect_page_entries(repo_root, resolved_target)
    else:
        generated_pages_root = repo_root / "web" / "build-generated" / "pages"
        generated_shell_pages_root = repo_root / "web" / "build-generated" / "shell-pages"
        if generated_pages_root.exists():
            shutil.rmtree(generated_pages_root)
        if generated_shell_pages_root.exists():
            shutil.rmtree(generated_shell_pages_root)

    output_path = repo_root / "web" / "build-generated" / "page-inputs.generated.json"
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "contractVersion": 1,
        "generatedBy": "tools/gen_web_page_inputs.py",
        "target": resolved_target,
        "pages": pages,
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
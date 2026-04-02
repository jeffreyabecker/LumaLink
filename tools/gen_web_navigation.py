#!/usr/bin/env python3
"""Generate validated web navigation metadata from discovered page inputs."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from module_config import has_selected_module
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


def _load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


SHELL_ROOTS = [
    {
        "id": "root.home",
        "destinationId": "home",
        "label": "Home",
        "order": 10,
        "shellArea": "primary",
        "phoneNav": "bottom",
    },
    {
        "id": "root.effects",
        "destinationId": "effects",
        "label": "Effects",
        "order": 20,
        "shellArea": "primary",
        "phoneNav": "bottom",
    },
    {
        "id": "root.library",
        "destinationId": "library",
        "label": "Library",
        "order": 50,
        "shellArea": "primary",
        "phoneNav": "bottom",
    },
    {
        "id": "root.settings",
        "destinationId": "settings",
        "label": "Settings",
        "order": 60,
        "shellArea": "settings",
        "phoneNav": "more",
    },
    {
        "id": "root.tools",
        "destinationId": "tools",
        "label": "Tools",
        "order": 70,
        "shellArea": "primary",
        "phoneNav": "more",
    },
]
SHELL_ROOT_IDS = frozenset(root["id"] for root in SHELL_ROOTS)


def _is_shell_root_navigation_id(value: str) -> bool:
    return value in SHELL_ROOT_IDS


def _load_generated_page_inputs(repo_root: Path) -> list[dict]:
    page_inputs_path = repo_root / "web" / "generated" / "page-inputs.generated.json"
    if not page_inputs_path.exists():
        _fail(
            "missing-page-inputs",
            f"Missing generated page inputs at {page_inputs_path}",
            metadata_path=page_inputs_path,
        )

    document = _load_json(page_inputs_path)
    pages = document.get("pages")
    if not isinstance(pages, list):
        _fail(
            "invalid-page-inputs",
            f"Generated page inputs at {page_inputs_path} must contain a 'pages' array",
            metadata_path=page_inputs_path,
            field="pages",
        )

    return pages


def _collect_navigation_entries(repo_root: Path, target: str | None) -> list[dict]:
    entries: list[dict] = []
    entry_by_id: dict[str, dict] = {}
    order_slots: dict[tuple[str, int], dict] = {}

    for index, page in enumerate(_load_generated_page_inputs(repo_root)):
        if not isinstance(page, dict):
            _fail(
                "invalid-page-input",
                f"Generated page input {index} must be an object",
                metadata_path=repo_root / "web" / "generated" / "page-inputs.generated.json",
                field=f"pages[{index}]",
            )

        source_module = page.get("sourceModule")
        source_path_value = page.get("sourcePath")
        page_path = repo_root / source_path_value if isinstance(source_path_value, str) and source_path_value else None

        current_page = page.get("currentPage")
        nav_root = page.get("navRoot")
        nav_label = page.get("navLabel")
        nav_order = page.get("navOrder")

        has_navigation_metadata = any(value is not None for value in (current_page, nav_root, nav_label, nav_order))
        if not has_navigation_metadata:
            continue

        if not isinstance(source_module, str) or not source_module:
            _fail(
                "invalid-page-input",
                f"Generated page input {index} is missing a valid sourceModule",
                metadata_path=repo_root / "web" / "generated" / "page-inputs.generated.json",
                field=f"pages[{index}].sourceModule",
                page_path=page_path,
            )

        if not isinstance(current_page, str) or not current_page:
            _fail(
                "missing-current-page",
                f"Page {page_path} must declare picoled:current-page to participate in shell navigation",
                source_module=source_module,
                field="meta[name='picoled:current-page']",
                page_path=page_path,
            )

        if not isinstance(nav_root, str) or not nav_root:
            _fail(
                "missing-nav-root",
                f"Page {page_path} must declare picoled:nav-root to participate in shell navigation",
                source_module=source_module,
                field="meta[name='picoled:nav-root']",
                page_path=page_path,
            )

        if not _is_shell_root_navigation_id(nav_root):
            _fail(
                "invalid-navigation-parent",
                f"Page {page_path} references unknown shell root '{nav_root}'",
                source_module=source_module,
                field="meta[name='picoled:nav-root']",
                page_path=page_path,
            )

        if not isinstance(nav_label, str) or not nav_label:
            _fail(
                "missing-navigation-label",
                f"Page {page_path} must declare picoled:nav-label to participate in shell navigation",
                source_module=source_module,
                field="meta[name='picoled:nav-label']",
                page_path=page_path,
            )

        if not isinstance(nav_order, int):
            _fail(
                "invalid-navigation-order",
                f"Page {page_path} must declare an integer picoled:nav-order to participate in shell navigation",
                source_module=source_module,
                field="meta[name='picoled:nav-order']",
                page_path=page_path,
            )

        existing_entry = entry_by_id.get(current_page)
        if existing_entry is not None:
            _fail(
                "duplicate-navigation-id",
                "Duplicate navigation id "
                f"'{current_page}' declared by pages '{existing_entry['sourcePath']}' and '{source_path_value}'",
                source_module=source_module,
                field="meta[name='picoled:current-page']",
                page_path=page_path,
            )

        order_slot = (nav_root, nav_order)
        existing_order = order_slots.get(order_slot)
        if existing_order is not None:
            _fail(
                "navigation-order-conflict",
                "Navigation ordering conflict under parent "
                f"'{nav_root}' at order {nav_order}: pages '{existing_order['sourcePath']}' "
                f"and '{source_path_value}' both declare that slot",
                source_module=source_module,
                field="meta[name='picoled:nav-order']",
                page_path=page_path,
            )

        entry_record = {
            "id": current_page,
            "label": nav_label,
            "parentId": nav_root,
            "order": nav_order,
            "sourceModule": source_module,
            "sourcePath": source_path_value,
        }
        entries.append(entry_record)
        entry_by_id[current_page] = entry_record
        order_slots[order_slot] = entry_record

    return sorted(entries, key=lambda entry: (entry["parentId"], entry["order"], entry["id"]))


def generate_navigation_file(repo_root: Path, target: str | None = None) -> tuple[Path, bool]:
    resolved_target, web_frontend_selected = has_selected_module(repo_root, "web_frontend", target)
    entries: list[dict] = []
    try:
        if web_frontend_selected:
            entries = _collect_navigation_entries(repo_root, resolved_target)
    except WebBuildDiagnosticError as error:
        write_diagnostics_file(repo_root, resolved_target, [error.to_record(repo_root)], "tools/gen_web_navigation.py")
        raise

    output_path = repo_root / "web" / "generated" / "navigation.generated.json"
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = {
        "contractVersion": 1,
        "generatedBy": "tools/gen_web_navigation.py",
        "target": resolved_target,
        "roots": SHELL_ROOTS,
        "entries": entries,
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    write_diagnostics_file(repo_root, resolved_target, [], "tools/gen_web_navigation.py")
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
    except WebBuildDiagnosticError as error:
        print(f"[gen-web-navigation] Error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
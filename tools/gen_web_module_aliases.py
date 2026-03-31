#!/usr/bin/env python3
"""Generate web module alias metadata from modules.json and per-module module.json."""

from __future__ import annotations

import argparse
import json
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
) -> None:
    raise WebBuildDiagnosticError(
        code,
        message,
        source_module=source_module,
        metadata_path=metadata_path,
        field=field,
    )


def _load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _collect_aliases(repo_root: Path, target: str | None) -> dict[str, str]:
    _, items = load_selected_modules(repo_root, target)
    aliases: dict[str, str] = {}
    for spec in items:
        name = spec.name
        module_path = spec.path

        metadata_path = repo_root / module_path / "module.json"
        if not metadata_path.exists():
            _fail(
                "missing-module-metadata",
                f"Missing module metadata for '{name}': expected {metadata_path}",
                source_module=name,
                metadata_path=metadata_path,
            )
        metadata = _load_json(metadata_path)

        web = metadata.get("web")
        if not isinstance(web, dict):
            continue

        entry = web.get("entry")
        if entry is None:
            continue
        if not isinstance(entry, str) or not entry:
            _fail(
                "invalid-web-entry",
                f"Module '{name}' has invalid web.entry in {metadata_path}",
                source_module=name,
                metadata_path=metadata_path,
                field="web.entry",
            )

        entry_path = repo_root / module_path / "web" / entry
        if not entry_path.exists() or not entry_path.is_file():
            _fail(
                "missing-web-entry-file",
                f"Module '{name}' declares web.entry '{entry}' but {entry_path} does not exist",
                source_module=name,
                metadata_path=metadata_path,
                field="web.entry",
            )

        aliases[name] = f"{module_path}/web"

    return aliases


def generate_alias_file(repo_root: Path, target: str | None = None) -> tuple[Path, bool]:
    resolved_target, web_frontend_selected = has_selected_module(repo_root, "web_frontend", target)
    alias_map: dict[str, str] = {}
    try:
        if web_frontend_selected:
            alias_map = _collect_aliases(repo_root, resolved_target)
    except WebBuildDiagnosticError as error:
        write_diagnostics_file(repo_root, resolved_target, [error.to_record(repo_root)], "tools/gen_web_module_aliases.py")
        raise

    output_path = repo_root / "web" / "src" / "modules" / "module-aliases.generated.json"
    output_path.parent.mkdir(parents=True, exist_ok=True)

    payload = {
        "contractVersion": 1,
        "$schema": "../../../docs/schemas/modules.schema.json",
        "generatedBy": "tools/gen_web_module_aliases.py",
        "target": resolved_target,
        "aliases": alias_map,
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    write_diagnostics_file(repo_root, resolved_target, [], "tools/gen_web_module_aliases.py")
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
        output, web_frontend_selected = generate_alias_file(repo_root, args.target)
        if web_frontend_selected:
            print(f"[gen-web-module-aliases] Wrote {output.relative_to(repo_root)}")
        else:
            print(
                "[gen-web-module-aliases] web_frontend is not selected; "
                f"wrote empty aliases to {output.relative_to(repo_root)}"
            )
        return 0
    except WebBuildDiagnosticError as error:
        print(f"[gen-web-module-aliases] Error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

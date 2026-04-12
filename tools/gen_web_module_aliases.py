#!/usr/bin/env python3
"""Generate web module alias metadata from modules.json and per-module module.json."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from module_config import has_selected_module, load_selected_modules


class WebBuildDiagnosticError(ValueError):
    def __init__(
        self,
        code: str,
        message: str,
        *,
        source_module: str | None = None,
        metadata_path: Path | None = None,
        field: str | None = None,
    ) -> None:
        super().__init__(message)
        self.code = code
        self.source_module = source_module
        self.metadata_path = metadata_path
        self.field = field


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


def _collect_aliases(
    repo_root: Path,
    target: str | None,
    selection_manifest_path: Path | None = None,
) -> dict[str, str]:
    _, items = load_selected_modules(repo_root, target, selection_manifest_path)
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

        web_root = repo_root / module_path / "web"
        if not web_root.exists():
            continue
        if not web_root.is_dir():
            _fail(
                "invalid-web-root",
                f"Module '{name}' has a non-directory web path at {web_root}",
                source_module=name,
                metadata_path=metadata_path,
                field="web",
            )

        web = metadata.get("web")
        if web is not None and not isinstance(web, dict):
            continue

        aliases[name] = f"{module_path}/web"

    return aliases


def generate_alias_file(
    repo_root: Path,
    target: str | None = None,
    output_path: Path | None = None,
    selection_manifest_path: Path | None = None,
) -> tuple[Path, bool]:
    resolved_target, web_frontend_selected = has_selected_module(
        repo_root,
        "web_frontend",
        target,
        selection_manifest_path,
    )
    alias_map: dict[str, str] = {}
    if web_frontend_selected:
        alias_map = _collect_aliases(repo_root, resolved_target, selection_manifest_path)

    if output_path is None:
        output_path = repo_root / "web" / "build-generated" / "module-aliases.generated.json"
    else:
        output_path = output_path.resolve()

    output_path.parent.mkdir(parents=True, exist_ok=True)

    payload = {
        "contractVersion": 1,
        "$schema": "../../../docs/schemas/modules.schema.json",
        "generatedBy": "tools/gen_web_module_aliases.py",
        "target": resolved_target,
        "aliases": alias_map,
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
        help="Active build target name. Defaults to LUMALINK_BUILD_TARGET or PIOENV when set.",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=None,
        help="Optional output path. Defaults to web/build-generated/module-aliases.generated.json.",
    )
    parser.add_argument(
        "--selection-manifest",
        type=Path,
        default=None,
        help="Optional CMake-generated selected-module manifest to use instead of modules.json target selection.",
    )
    return parser.parse_args()


def main() -> int:
    args = _parse_args()
    repo_root = args.root.resolve()
    try:
        if args.selection_manifest is None:
            print(
                "[gen-web-module-aliases] Warning: using modules.json target selection fallback; this path is deprecated.",
                file=sys.stderr,
            )

        output, web_frontend_selected = generate_alias_file(
            repo_root,
            args.target,
            args.output,
            args.selection_manifest,
        )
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

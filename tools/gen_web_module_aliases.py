#!/usr/bin/env python3
"""Generate web module alias metadata from modules.json and per-module module.json."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


def _load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _fail(message: str) -> None:
    raise ValueError(message)


def _collect_aliases(repo_root: Path) -> dict[str, str]:
    modules_path = repo_root / "modules.json"
    modules_doc = _load_json(modules_path)
    items = modules_doc.get("modules")
    if not isinstance(items, list):
        _fail(f"Expected an array at 'modules' in {modules_path}.")

    aliases: dict[str, str] = {}
    for index, item in enumerate(items):
        if not isinstance(item, dict):
            _fail(f"modules[{index}] must be an object.")

        name = item.get("name")
        enabled = item.get("enabled")
        if not isinstance(name, str) or not name:
            _fail(f"modules[{index}].name must be a non-empty string.")
        if not isinstance(enabled, bool):
            _fail(f"Module '{name}' requires boolean 'enabled'.")
        if not enabled:
            continue

        module_path_value = item.get("path")
        git_value = item.get("git")
        if bool(module_path_value) == bool(git_value):
            _fail(f"Module '{name}' must define exactly one of 'path' or 'git'.")

        if isinstance(module_path_value, str) and module_path_value:
            module_path = module_path_value
        elif isinstance(git_value, str) and git_value:
            module_path = f".modules/{name}"
        else:
            _fail(f"Module '{name}' has invalid 'path'/'git' values.")

        metadata_path = repo_root / module_path / "module.json"
        if not metadata_path.exists():
            _fail(f"Missing module metadata for '{name}': expected {metadata_path}")
        metadata = _load_json(metadata_path)

        web = metadata.get("web")
        if not isinstance(web, dict):
            continue

        entry = web.get("entry")
        if entry is None:
            continue
        if not isinstance(entry, str) or not entry:
            _fail(f"Module '{name}' has invalid web.entry in {metadata_path}")

        aliases[name] = f"{module_path}/web"

    return aliases


def generate_alias_file(repo_root: Path) -> Path:
    aliases = _collect_aliases(repo_root)
    output_path = repo_root / "web" / "src" / "modules" / "module-aliases.generated.json"
    output_path.parent.mkdir(parents=True, exist_ok=True)

    payload = {
        "$schema": "../../../docs/schemas/modules.schema.json",
        "generatedBy": "tools/gen_web_module_aliases.py",
        "aliases": aliases,
    }
    output_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
    return output_path


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parents[1],
        help="Repository root. Defaults to parent of tools/.",
    )
    return parser.parse_args()


def main() -> int:
    args = _parse_args()
    repo_root = args.root.resolve()
    try:
        output = generate_alias_file(repo_root)
        print(f"[gen-web-module-aliases] Wrote {output.relative_to(repo_root)}")
        return 0
    except ValueError as error:
        print(f"[gen-web-module-aliases] Error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

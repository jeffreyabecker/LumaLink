#!/usr/bin/env python3
"""Selected-module manifest parsing helpers for build tooling."""

from __future__ import annotations

import json
from dataclasses import dataclass
from pathlib import Path


def _load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _fail(message: str) -> None:
    raise ValueError(message)


@dataclass(frozen=True)
class TargetSelector:
    include: tuple[str, ...]
    exclude: tuple[str, ...]


@dataclass(frozen=True)
class ModuleSpec:
    name: str
    path: str
    enabled: bool
    targets: TargetSelector | None
    git_url: str | None
    git_ref: str | None


def parse_selected_module_manifest(selection_manifest_path: Path) -> tuple[str | None, list[ModuleSpec]]:
    document = _load_json(selection_manifest_path)

    raw_target = document.get("target")
    if raw_target is not None and (not isinstance(raw_target, str) or not raw_target):
        _fail(f"Selection manifest '{selection_manifest_path}' has invalid 'target'.")

    raw_modules = document.get("selectedModules")
    if not isinstance(raw_modules, list):
        _fail(f"Selection manifest '{selection_manifest_path}' has invalid 'selectedModules'.")

    parsed: list[ModuleSpec] = []
    seen_names: set[str] = set()
    for index, item in enumerate(raw_modules):
        if not isinstance(item, dict):
            _fail(f"Selection manifest '{selection_manifest_path}' has non-object selectedModules[{index}].")

        name = item.get("name")
        module_path = item.get("path")
        if not isinstance(name, str) or not name:
            _fail(f"Selection manifest '{selection_manifest_path}' has invalid selectedModules[{index}].name.")
        if name in seen_names:
            _fail(f"Selection manifest '{selection_manifest_path}' contains duplicate module '{name}'.")
        if not isinstance(module_path, str) or not module_path:
            _fail(f"Selection manifest '{selection_manifest_path}' has invalid path for module '{name}'.")

        seen_names.add(name)
        parsed.append(
            ModuleSpec(
                name=name,
                path=module_path,
                enabled=True,
                targets=None,
                git_url=None,
                git_ref=None,
            )
        )

    return raw_target, parsed


def load_selected_modules(
    root: Path,
    explicit_target: str | None = None,
    selection_manifest_path: Path | None = None,
) -> tuple[str | None, list[ModuleSpec]]:
    del root

    if selection_manifest_path is None:
        _fail("A selected-module manifest is required; legacy modules.json target selection is no longer supported.")

    manifest_target, selected_specs = parse_selected_module_manifest(selection_manifest_path)
    if explicit_target and manifest_target and explicit_target != manifest_target:
        _fail(
            f"Selection manifest target mismatch: expected '{explicit_target}', found '{manifest_target}'."
        )

    resolved_target = explicit_target or manifest_target
    return resolved_target, selected_specs


def has_selected_module(
    root: Path,
    module_name: str,
    explicit_target: str | None = None,
    selection_manifest_path: Path | None = None,
) -> tuple[str | None, bool]:
    target, selected_specs = load_selected_modules(root, explicit_target, selection_manifest_path)
    return target, any(spec.name == module_name for spec in selected_specs)

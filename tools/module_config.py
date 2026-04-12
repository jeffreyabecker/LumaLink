#!/usr/bin/env python3
"""Shared modules.json parsing and build-target selection helpers."""

from __future__ import annotations

import json
import os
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


def resolve_active_target(explicit_target: str | None = None) -> str | None:
    if explicit_target:
        return explicit_target

    env_target = os.environ.get("LUMALINK_BUILD_TARGET")
    if env_target:
        return env_target

    pio_target = os.environ.get("PIOENV")
    if pio_target:
        return pio_target

    return None


def parse_modules(modules_path: Path) -> list[ModuleSpec]:
    document = _load_json(modules_path)
    items = document.get("modules")
    if not isinstance(items, list):
        _fail(f"Expected an array at 'modules' in {modules_path}.")

    parsed: list[ModuleSpec] = []
    seen_names: set[str] = set()
    for index, item in enumerate(items):
        if not isinstance(item, dict):
            _fail(f"modules[{index}] must be an object.")

        name = item.get("name")
        if not isinstance(name, str) or not name:
            _fail(f"modules[{index}].name must be a non-empty string.")
        if name in seen_names:
            _fail(f"Duplicate module name '{name}' in {modules_path}.")
        seen_names.add(name)

        path = item.get("path")
        git = item.get("git")
        if bool(path) == bool(git):
            _fail(f"Module '{name}' must define exactly one of 'path' or 'git'.")

        git_url: str | None = None
        git_ref: str | None = None
        if isinstance(path, str) and path:
            module_path = path
        elif isinstance(git, str) and git:
            git_url = git
            raw_ref = item.get("ref", "main")
            if not isinstance(raw_ref, str) or not raw_ref:
                _fail(f"Module '{name}' has invalid 'ref'.")
            git_ref = raw_ref
            module_path = f".modules/{name}"
        else:
            _fail(f"Module '{name}' has invalid 'path'/'git' values.")

        enabled = item.get("enabled")
        if not isinstance(enabled, bool):
            _fail(f"Module '{name}' requires boolean 'enabled'.")

        raw_targets = item.get("targets")
        targets: TargetSelector | None = None
        if raw_targets is not None:
            if not isinstance(raw_targets, dict):
                _fail(f"Module '{name}' has invalid 'targets' value.")

            raw_include = raw_targets.get("include", [])
            raw_exclude = raw_targets.get("exclude", [])
            if not isinstance(raw_include, list) or not all(
                isinstance(value, str) and value for value in raw_include
            ):
                _fail(f"Module '{name}' has invalid 'targets.include' value.")
            if not isinstance(raw_exclude, list) or not all(
                isinstance(value, str) and value for value in raw_exclude
            ):
                _fail(f"Module '{name}' has invalid 'targets.exclude' value.")

            include = tuple(sorted(set(raw_include)))
            exclude = tuple(sorted(set(raw_exclude)))
            if not include and not exclude:
                _fail(
                    f"Module '{name}' must define at least one of 'targets.include' or 'targets.exclude'."
                )

            targets = TargetSelector(include=include, exclude=exclude)

        parsed.append(
            ModuleSpec(
                name=name,
                path=module_path,
                enabled=enabled,
                targets=targets,
                git_url=git_url,
                git_ref=git_ref,
            )
        )

    return parsed


def is_module_selected(spec: ModuleSpec, target: str | None) -> bool:
    if not spec.enabled:
        return False

    if spec.targets is None:
        return True

    if target is None:
        _fail(
            f"Module '{spec.name}' declares target filters, but no active build target was provided."
        )

    if spec.targets.include and target not in spec.targets.include:
        return False

    if target in spec.targets.exclude:
        return False

    return True


def load_selected_modules(
    root: Path,
    explicit_target: str | None = None,
    selection_manifest_path: Path | None = None,
) -> tuple[str | None, list[ModuleSpec]]:
    if selection_manifest_path is not None:
        manifest_target, selected_specs = parse_selected_module_manifest(selection_manifest_path)
        if explicit_target and manifest_target and explicit_target != manifest_target:
            _fail(
                f"Selection manifest target mismatch: expected '{explicit_target}', found '{manifest_target}'."
            )

        resolved_target = explicit_target or manifest_target or resolve_active_target()
        return resolved_target, selected_specs

    target = resolve_active_target(explicit_target)
    module_specs = parse_modules(root / "modules.json")
    selected_specs = [spec for spec in module_specs if is_module_selected(spec, target)]
    return target, selected_specs


def has_selected_module(
    root: Path,
    module_name: str,
    explicit_target: str | None = None,
    selection_manifest_path: Path | None = None,
) -> tuple[str | None, bool]:
    target, selected_specs = load_selected_modules(root, explicit_target, selection_manifest_path)
    return target, any(spec.name == module_name for spec in selected_specs)

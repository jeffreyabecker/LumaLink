#!/usr/bin/env python3
"""Generate src/module/ModuleRegistry.h from modules.json + per-module metadata."""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class ModuleSpec:
    name: str
    path: str
    enabled: bool
    platforms: tuple[str, ...]
    git_url: str | None
    git_ref: str | None


@dataclass(frozen=True)
class FirmwareSpec:
    header: str
    class_name: str
    namespace: str


@dataclass(frozen=True)
class ModuleMetadata:
    name: str
    rank: int
    dependencies: tuple[str, ...]
    firmware: FirmwareSpec | None


@dataclass(frozen=True)
class RegistryModule:
    spec: ModuleSpec
    metadata: ModuleMetadata
    include_path: str


def _load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _fail(message: str) -> None:
    raise ValueError(message)


def _parse_modules(modules_path: Path) -> list[ModuleSpec]:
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

        raw_platforms = item.get("platforms", [])
        if raw_platforms is None:
            raw_platforms = []
        if not isinstance(raw_platforms, list) or not all(
            isinstance(value, str) for value in raw_platforms
        ):
            _fail(f"Module '{name}' has invalid 'platforms' value.")

        normalized_platforms = tuple(sorted(set(raw_platforms)))
        unknown = [value for value in normalized_platforms if value not in {"arduino", "native"}]
        if unknown:
            _fail(f"Module '{name}' has unsupported platforms: {', '.join(unknown)}")

        parsed.append(
            ModuleSpec(
                name=name,
                path=module_path,
                enabled=enabled,
                platforms=normalized_platforms,
                git_url=git_url,
                git_ref=git_ref,
            )
        )

    return parsed


def _parse_module_metadata(path: Path, expected_name: str) -> ModuleMetadata:
    document = _load_json(path)
    name = document.get("name")
    if not isinstance(name, str) or not name:
        _fail(f"Missing/invalid 'name' in {path}.")
    if name != expected_name:
        _fail(f"Module metadata name mismatch in {path}: expected '{expected_name}', found '{name}'.")

    rank = document.get("rank")
    if not isinstance(rank, int):
        _fail(f"Missing/invalid 'rank' in {path}.")

    raw_dependencies = document.get("dependencies", [])
    if not isinstance(raw_dependencies, list) or not all(
        isinstance(dep, str) and dep for dep in raw_dependencies
    ):
        _fail(f"Missing/invalid 'dependencies' in {path}.")

    firmware = document.get("firmware", None)
    parsed_firmware: FirmwareSpec | None = None
    if firmware is not None:
        if not isinstance(firmware, dict):
            _fail(f"Invalid 'firmware' value in {path}.")
        header = firmware.get("header")
        class_name = firmware.get("className")
        namespace = firmware.get("namespace")
        if not isinstance(header, str) or not header:
            _fail(f"Missing/invalid firmware.header in {path}.")
        if not isinstance(class_name, str) or not class_name:
            _fail(f"Missing/invalid firmware.className in {path}.")
        if not isinstance(namespace, str) or not namespace:
            _fail(f"Missing/invalid firmware.namespace in {path}.")

        parsed_firmware = FirmwareSpec(
            header=header,
            class_name=class_name,
            namespace=namespace,
        )

    return ModuleMetadata(
        name=name,
        rank=rank,
        dependencies=tuple(raw_dependencies),
        firmware=parsed_firmware,
    )


def _resolve_include_path(root: Path, spec: ModuleSpec, firmware: FirmwareSpec) -> str:
    module_root = root / spec.path
    migrated_header = module_root / "firmware" / firmware.header
    if migrated_header.exists():
        return f"{spec.path}/firmware/{firmware.header}"

    legacy_header = root / "src" / "modules" / spec.name / firmware.header
    if legacy_header.exists():
        return f"modules/{spec.name}/{firmware.header}"

    if spec.name in {"platform_arduino", "platform_native"}:
        legacy_platform_header = root / "src" / "modules" / "platform" / firmware.header
        if legacy_platform_header.exists():
            return f"modules/platform/{firmware.header}"

    return f"{spec.path}/firmware/{firmware.header}"


def _run_git(args: list[str], cwd: Path | None = None) -> None:
    result = subprocess.run(
        args,
        cwd=str(cwd) if cwd is not None else None,
        capture_output=True,
        text=True,
        check=False,
    )
    if result.returncode != 0:
        details = result.stderr.strip() or result.stdout.strip() or "unknown git error"
        _fail(f"Git command failed: {' '.join(args)}\n{details}")


def _ensure_git_module(root: Path, spec: ModuleSpec) -> None:
    if spec.git_url is None:
        return

    if spec.git_ref is None:
        _fail(f"Missing git ref for module '{spec.name}'.")

    target_dir = root / spec.path
    target_dir.parent.mkdir(parents=True, exist_ok=True)

    if not target_dir.exists():
        _run_git(["git", "clone", spec.git_url, str(target_dir)])
    elif not (target_dir / ".git").exists():
        _fail(f"External module path exists but is not a git repository: {target_dir}")

    _run_git(["git", "fetch", "--all", "--tags", "--prune"], cwd=target_dir)
    checkout_attempts = [
        ["git", "checkout", "--force", spec.git_ref],
        ["git", "checkout", "--force", f"origin/{spec.git_ref}"],
    ]
    for command in checkout_attempts:
        result = subprocess.run(
            command,
            cwd=str(target_dir),
            capture_output=True,
            text=True,
            check=False,
        )
        if result.returncode == 0:
            return

    _fail(
        f"Unable to checkout ref '{spec.git_ref}' for module '{spec.name}' in {target_dir}."
    )


def _platform_macro(platforms: tuple[str, ...]) -> str | None:
    if not platforms:
        return None
    if platforms == ("arduino",):
        return "PICOLED_PLATFORM_ARDUINO"
    if platforms == ("native",):
        return "PICOLED_PLATFORM_NATIVE"
    return None


def _topological_order(modules: list[RegistryModule]) -> list[RegistryModule]:
    by_name = {module.spec.name: module for module in modules}

    for module in modules:
        for dep in module.metadata.dependencies:
            if dep not in by_name:
                _fail(
                    f"Module '{module.spec.name}' depends on '{dep}', but that dependency is missing or disabled."
                )

    incoming_count = {name: 0 for name in by_name}
    outgoing: dict[str, set[str]] = {name: set() for name in by_name}
    for module in modules:
        for dep in module.metadata.dependencies:
            if module.spec.name not in outgoing[dep]:
                outgoing[dep].add(module.spec.name)
                incoming_count[module.spec.name] += 1

    sorted_names: list[str] = []
    ready = sorted(
        (module for module in modules if incoming_count[module.spec.name] == 0),
        key=lambda module: (module.metadata.rank, module.spec.name),
    )

    while ready:
        current = ready.pop(0)
        sorted_names.append(current.spec.name)
        for dependent in sorted(outgoing[current.spec.name]):
            incoming_count[dependent] -= 1
            if incoming_count[dependent] == 0:
                ready.append(by_name[dependent])
        ready.sort(key=lambda module: (module.metadata.rank, module.spec.name))

    if len(sorted_names) != len(modules):
        unresolved = sorted(name for name, count in incoming_count.items() if count > 0)
        _fail(f"Dependency cycle detected among modules: {', '.join(unresolved)}")

    return [by_name[name] for name in sorted_names]


def _qualified_class(metadata: ModuleMetadata) -> str:
    if metadata.firmware is None:
        _fail(f"Module '{metadata.name}' has no firmware metadata.")
    namespace = metadata.firmware.namespace
    class_name = metadata.firmware.class_name
    if namespace in {"", "::"}:
        return class_name
    return f"{namespace}::{class_name}"


def _wrap_platform_guard(lines: list[str], platforms: tuple[str, ...]) -> list[str]:
    macro = _platform_macro(platforms)
    if macro is None:
        return lines

    wrapped = [f"#if {macro}"]
    wrapped.extend(lines)
    wrapped.append("#endif")
    return wrapped


def _render_registry(modules: list[RegistryModule]) -> str:
    include_lines = ["#include \"module/BootModule.h\""]
    add_lines = [
        "    if (!moduleManager.add(ModuleRegistration::create<BootModule>()))",
        "    {",
        "        return false;",
        "    }",
        "",
    ]

    for module in modules:
        include_block = _wrap_platform_guard([f"#include \"{module.include_path}\""], module.spec.platforms)
        include_lines.extend(include_block)

        qualified_class = _qualified_class(module.metadata)
        add_block = [
            f"    if (!moduleManager.add(ModuleRegistration::create<{qualified_class}>()))",
            "    {",
            "        return false;",
            "    }",
            "",
        ]
        add_lines.extend(_wrap_platform_guard(add_block, module.spec.platforms))

    rendered = [
        "#pragma once",
        "",
        "// This file is auto-generated by tools/gen_module_list.py. Do not edit manually.",
        "",
        "#include \"module/ModuleManager.h\"",
        "#include \"module/ModuleRegistration.h\"",
        "",
    ]
    rendered.extend(include_lines)
    rendered.extend(
        [
            "",
            "namespace PicoLED",
            "{",
            "",
            "[[nodiscard]] inline bool initializeModules(ModuleManager& moduleManager)",
            "{",
        ]
    )
    rendered.extend(add_lines)
    rendered.extend(
        [
            "    return true;",
            "}",
            "",
            "} // namespace PicoLED",
            "",
        ]
    )
    return "\n".join(rendered)


def _load_enabled_firmware_modules(root: Path) -> list[RegistryModule]:
    modules_path = root / "modules.json"
    module_specs = _parse_modules(modules_path)
    enabled_specs = [spec for spec in module_specs if spec.enabled]

    registry_modules: list[RegistryModule] = []
    for spec in enabled_specs:
        _ensure_git_module(root, spec)

        metadata_path = root / spec.path / "module.json"
        if not metadata_path.exists():
            _fail(f"Missing module metadata for '{spec.name}': expected {metadata_path}")

        metadata = _parse_module_metadata(metadata_path, spec.name)
        if metadata.firmware is None:
            continue

        include_path = _resolve_include_path(root, spec, metadata.firmware)
        registry_modules.append(
            RegistryModule(spec=spec, metadata=metadata, include_path=include_path)
        )

    return _topological_order(registry_modules)


def generate_module_registry(root: Path) -> Path:
    ordered_modules = _load_enabled_firmware_modules(root)
    output_path = root / "src" / "module" / "ModuleRegistry.h"
    output_path.write_text(_render_registry(ordered_modules), encoding="utf-8")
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
    root = args.root.resolve()

    try:
        output = generate_module_registry(root)
        print(f"[gen-module-list] Wrote {output.relative_to(root)}")
        return 0
    except ValueError as error:
        print(f"[gen-module-list] Error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

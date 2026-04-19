#!/usr/bin/env python3
"""Run cmake alias-generation and then vite for the specified target.

This script replaces the platform-specific cmake invocations that were previously
inlined in web/package.json.  It detects the active cmake preset from the
LUMALINK_CMAKE_PRESET environment variable, falling back to a platform default if
not set.

Usage:
    python tools/run_web_vite.py dev   --target native_app --api-base http://localhost:6402
    python tools/run_web_vite.py build --target native_app
    python tools/run_web_vite.py dev   --target native_app --api-base http://localhost:6402
    python tools/run_web_vite.py dev   --target native_app --api-base http://localhost:6402 --skip-cmake
"""

from __future__ import annotations

import argparse
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from module_config import has_selected_module


def _default_cmake_preset() -> str:
    env_preset = os.environ.get("LUMALINK_CMAKE_PRESET")
    if env_preset:
        return env_preset
    return "windows-msvc-debug" if platform.system() == "Windows" else "linux-gcc-debug"


def _run(args: list[str], *, cwd: Path) -> None:
    result = subprocess.run(args, cwd=cwd)
    if result.returncode != 0:
        sys.exit(result.returncode)


def _run_cmake_configure(repo_root: Path, preset: str) -> None:
    print(f"[run-web-vite] cmake configure --preset {preset}", flush=True)
    _run(["cmake", "--preset", preset], cwd=repo_root)


def _run_cmake_build_alias_target(repo_root: Path, preset: str, target_name: str) -> None:
    alias_target = f"web_module_aliases_{target_name}"
    print(f"[run-web-vite] cmake build --preset {preset} --target {alias_target}", flush=True)
    _run(["cmake", "--build", "--preset", preset, "--target", alias_target], cwd=repo_root)


def _selection_manifest_path(repo_root: Path, preset: str, target_name: str) -> Path:
    return repo_root / ".out" / "build" / preset / "generated" / target_name / "module" / "module-selection.generated.json"


def _resolve_npx_command() -> list[str]:
    candidates = ["npx"]
    if platform.system() == "Windows":
        candidates = ["npx.cmd", "npx.exe", "npx"]

    for candidate in candidates:
        resolved = shutil.which(candidate)
        if resolved:
            return [resolved]

    raise FileNotFoundError("Unable to locate an npx executable on PATH.")


def _run_vite(web_root: Path, vite_command: str, *, api_base: str | None = None, web_out_dir: str | None = None) -> None:
    env = os.environ.copy()
    if api_base:
        env["LUMALINK_API_BASE"] = api_base
    if web_out_dir:
        env["LUMALINK_WEB_OUT_DIR"] = web_out_dir
    print(f"[run-web-vite] vite {vite_command}", flush=True)
    result = subprocess.run([*_resolve_npx_command(), "vite", vite_command], cwd=web_root, env=env)
    sys.exit(result.returncode)


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=["dev", "build"], help="Vite command to run.")
    parser.add_argument(
        "--target",
        required=True,
        help="Active build target name (native_app or native_tests).",
    )
    parser.add_argument(
        "--cmake-preset",
        default=None,
        help=(
            "CMake preset to use for configure/build. "
            "Defaults to the LUMALINK_CMAKE_PRESET environment variable, "
            "then 'windows-msvc-debug' on Windows or 'linux-gcc-debug' on Linux/macOS."
        ),
    )
    parser.add_argument(
        "--api-base",
        default=None,
        help="Override LUMALINK_API_BASE for the vite dev server proxy (e.g. http://localhost:6402).",
    )
    parser.add_argument(
        "--web-out-dir",
        default=None,
        help=(
            "Override the Vite build output directory (sets LUMALINK_WEB_OUT_DIR). "
            "Relative paths are resolved from the repository root. "
            "If not set, vite.config.ts defaults to data/www."
        ),
    )
    parser.add_argument(
        "--skip-cmake",
        action="store_true",
        default=False,
        help="Skip cmake configure and alias-generation build steps (use when cmake was already invoked externally).",
    )
    return parser.parse_args()


def main() -> None:
    args = _parse_args()
    repo_root = Path(__file__).resolve().parents[1]
    web_root = repo_root / "modules" / "frontend_core" / "web"

    preset = args.cmake_preset or _default_cmake_preset()
    selection_manifest_path = _selection_manifest_path(repo_root, preset, args.target)

    if not args.skip_cmake:
        _run_cmake_configure(repo_root, preset)
        _run_cmake_build_alias_target(repo_root, preset, args.target)

    _, has_frontend_core = has_selected_module(
        repo_root,
        "frontend_core",
        explicit_target=args.target,
        selection_manifest_path=selection_manifest_path,
    )
    if not has_frontend_core:
        print(
            f"[run-web-vite] error: target '{args.target}' does not include the "
            "'frontend_core' module. Vite build is not available for this profile.",
            flush=True,
        )
        sys.exit(1)

    web_out_dir: str | None = None
    if args.web_out_dir:
        p = Path(args.web_out_dir)
        web_out_dir = str(p if p.is_absolute() else repo_root / p)

    _run_vite(web_root, args.command, api_base=args.api_base, web_out_dir=web_out_dir)


if __name__ == "__main__":
    main()

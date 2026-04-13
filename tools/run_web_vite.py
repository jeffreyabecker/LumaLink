#!/usr/bin/env python3
"""Run cmake alias-generation and then vite for the specified target.

This script replaces the platform-specific cmake invocations that were previously
inlined in web/package.json.  It detects the active cmake preset from the
LUMALINK_CMAKE_PRESET environment variable, falling back to a platform default if
not set.

Usage:
    python tools/run_web_vite.py dev   --target pico2w
    python tools/run_web_vite.py build --target pico2w
    python tools/run_web_vite.py dev   --target native_app --api-base http://localhost:6402
    python tools/run_web_vite.py dev   --target pico2w --skip-cmake
"""

from __future__ import annotations

import argparse
import os
import platform
import subprocess
import sys
from pathlib import Path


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


def _run_vite(web_root: Path, vite_command: str, *, api_base: str | None = None) -> None:
    env = os.environ.copy()
    if api_base:
        env["LUMALINK_API_BASE"] = api_base
    print(f"[run-web-vite] vite {vite_command}", flush=True)
    result = subprocess.run(["npx", "vite", vite_command], cwd=web_root, env=env)
    sys.exit(result.returncode)


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=["dev", "build"], help="Vite command to run.")
    parser.add_argument(
        "--target",
        required=True,
        help="Active build target name (native_app, native_tests, pico2w).",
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
        "--skip-cmake",
        action="store_true",
        default=False,
        help="Skip cmake configure and alias-generation build steps (use when cmake was already invoked externally).",
    )
    return parser.parse_args()


def main() -> None:
    args = _parse_args()
    repo_root = Path(__file__).resolve().parents[1]
    web_root = repo_root / "web"

    if not args.skip_cmake:
        preset = args.cmake_preset or _default_cmake_preset()
        _run_cmake_configure(repo_root, preset)
        _run_cmake_build_alias_target(repo_root, preset, args.target)

    _run_vite(web_root, args.command, api_base=args.api_base)


if __name__ == "__main__":
    main()

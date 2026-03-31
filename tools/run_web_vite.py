#!/usr/bin/env python3
"""Run Vite browser frontend commands only when web_frontend is selected."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

from module_config import has_selected_module


def _parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("build", "dev"))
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
    args, vite_args = parser.parse_known_args()
    args.vite_args = vite_args
    return args


def main() -> int:
    args = _parse_args()
    repo_root = args.root.resolve()
    resolved_target, web_frontend_selected = has_selected_module(repo_root, "web_frontend", args.target)

    if not web_frontend_selected:
        target_label = resolved_target or "<unspecified>"
        print(
            f"[run-web-vite] web_frontend is not selected for target '{target_label}', skipping {args.command}"
        )
        return 0

    npm_executable = shutil.which("npm.cmd") or shutil.which("npm")
    if npm_executable is None:
        print("[run-web-vite] npm is not available", file=sys.stderr)
        return 1

    script_name = f"{args.command}:raw"
    command = [npm_executable, "run", script_name]
    passthrough_args = list(args.vite_args)
    if passthrough_args and passthrough_args[0] == "--":
        passthrough_args = passthrough_args[1:]
    if passthrough_args:
        command.extend(["--", *passthrough_args])

    build_env = dict(os.environ)
    if resolved_target is not None:
        build_env["PICOLED_BUILD_TARGET"] = resolved_target

    completed = subprocess.run(command, cwd=str(repo_root / "web"), env=build_env)
    return completed.returncode


if __name__ == "__main__":
    sys.exit(main())

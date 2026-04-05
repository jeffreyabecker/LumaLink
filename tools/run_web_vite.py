#!/usr/bin/env python3
"""Run Vite browser frontend commands only when web_frontend is selected."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

from module_config import has_selected_module


SEGMENTS_COMPATIBILITY_ALIASES = (
    "index-Bi7T9rEd.js",
)


def resolve_output_root(repo_root: Path, build_env: dict[str, str]) -> Path:
    configured_out_dir = build_env.get("PICOLED_WEB_OUT_DIR")
    if configured_out_dir:
        return Path(configured_out_dir)

    return repo_root / "data" / "www"


def write_compatibility_asset_aliases(output_root: Path) -> None:
    segments_assets_root = output_root / "assets" / "settings" / "segments"
    if not segments_assets_root.exists() or not segments_assets_root.is_dir():
        return

    segment_bundles = sorted(segments_assets_root.glob("index-*.js"))
    if not segment_bundles:
        return

    active_bundle = segment_bundles[0]
    for alias_name in SEGMENTS_COMPATIBILITY_ALIASES:
        alias_path = segments_assets_root / alias_name
        if alias_path == active_bundle:
            continue

        shutil.copyfile(active_bundle, alias_path)
        print(f"[run-web-vite] wrote compatibility asset alias: {alias_path.name} -> {active_bundle.name}")


def normalize_vite_html_outputs(output_root: Path) -> None:
    source_root = output_root
    staged_html_root = source_root / "build-generated" / "vite-pages"
    if not staged_html_root.exists() or not staged_html_root.is_dir():
        return

    for html_path in staged_html_root.rglob("*.html"):
        relative_html_path = html_path.relative_to(staged_html_root)
        destination_path = source_root / relative_html_path
        destination_path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(html_path, destination_path)
        print(f"[run-web-vite] normalized html output: {relative_html_path.as_posix()}")

    shutil.rmtree(staged_html_root)

    build_generated_root = source_root / "build-generated"
    if build_generated_root.exists() and not any(build_generated_root.iterdir()):
        build_generated_root.rmdir()


def cleanup_vite_build_inputs(repo_root: Path) -> None:
    build_input_root = repo_root / "web" / "build-generated" / "vite-pages"
    if build_input_root.exists() and build_input_root.is_dir():
        shutil.rmtree(build_input_root)


def sync_runtime_web_assets(source_root: Path, repo_root: Path) -> None:
    runtime_root = repo_root / ".app_runtime_data"
    destination_root = runtime_root / "www"

    if not source_root.exists() or not source_root.is_dir():
        print(f"[run-web-vite] built web assets missing at {source_root}", file=sys.stderr)
        raise SystemExit(1)

    runtime_root.mkdir(parents=True, exist_ok=True)
    if destination_root.exists():
        shutil.rmtree(destination_root)

    shutil.copytree(source_root, destination_root)
    print(f"[run-web-vite] synced web assets to {destination_root}")


def run_watch_build(command: list[str], cwd: Path, build_env: dict[str, str], output_root: Path) -> int:
    watched_root = output_root.resolve()
    last_snapshot: dict[str, tuple[int, int]] | None = None

    process = subprocess.Popen(command, cwd=str(cwd), env=build_env)

    try:
        while True:
            if watched_root.exists():
                current_snapshot: dict[str, tuple[int, int]] = {}
                for path in watched_root.rglob("*"):
                    if not path.is_file():
                        continue

                    stat = path.stat()
                    relative_path = path.relative_to(watched_root).as_posix()
                    current_snapshot[relative_path] = (stat.st_mtime_ns, stat.st_size)

                if current_snapshot != last_snapshot:
                    normalize_vite_html_outputs(watched_root)
                    write_compatibility_asset_aliases(watched_root)
                    last_snapshot = current_snapshot

            poll_result = process.poll()
            if poll_result is not None:
                return poll_result

            time.sleep(0.5)
    except KeyboardInterrupt:
        process.terminate()
        try:
            return process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            return process.wait(timeout=5)


def run_generation_steps(repo_root: Path, target: str | None) -> None:
    commands = [
        [sys.executable, str(repo_root / "tools" / "fetch_runtime_openapi.py"), "--root", str(repo_root)],
        [sys.executable, str(repo_root / "tools" / "gen_web_module_aliases.py")],
        [sys.executable, str(repo_root / "tools" / "gen_web_page_inputs.py")],
        [sys.executable, str(repo_root / "tools" / "gen_web_navigation.py")],
    ]

    if target is not None:
        for command in commands[1:]:
            command.extend(["--target", target])

    for command in commands:
        completed = subprocess.run(command, cwd=str(repo_root))
        if completed.returncode != 0:
            raise SystemExit(completed.returncode)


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

    is_native_runtime_debug = args.command == "dev" and resolved_target == "native_app"

    script_name = "build:raw" if is_native_runtime_debug else f"{args.command}:raw"
    command = [npm_executable, "run", script_name]
    passthrough_args = list(args.vite_args)
    if passthrough_args and passthrough_args[0] == "--":
        passthrough_args = passthrough_args[1:]

    if is_native_runtime_debug:
        passthrough_args = ["--watch", *passthrough_args]

    if passthrough_args:
        command.extend(["--", *passthrough_args])

    build_env = dict(os.environ)
    if resolved_target is not None:
        build_env["PICOLED_BUILD_TARGET"] = resolved_target
    if is_native_runtime_debug:
        build_env["PICOLED_WEB_OUT_DIR"] = str((repo_root / ".app_runtime_data" / "www").resolve())

    run_generation_steps(repo_root, resolved_target)

    output_root = resolve_output_root(repo_root, build_env)

    if is_native_runtime_debug:
        print(f"[run-web-vite] native_app debug mode: watch-building static assets into {output_root}")
        return run_watch_build(command, repo_root / "web", build_env, output_root)

    completed = subprocess.run(command, cwd=str(repo_root / "web"), env=build_env)
    if completed.returncode == 0 and args.command == "build":
        normalize_vite_html_outputs(output_root)
        cleanup_vite_build_inputs(repo_root)
        write_compatibility_asset_aliases(output_root)
        sync_runtime_web_assets(output_root, repo_root)

    return completed.returncode


if __name__ == "__main__":
    sys.exit(main())

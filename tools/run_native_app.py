#!/usr/bin/env python3
from __future__ import annotations

from pathlib import Path
import os
import shutil
import stat
import subprocess
import sys


project_dir = Path(__file__).resolve().parents[1]
src_data = project_dir / "data"
dest_data = project_dir / ".app_runtime_data"
default_http_port = "6402"
required_runtime_dirs = ("config", "logs", "cache", "runtime", "www")
obsolete_runtime_files = ("catalog.json",)


def prepare_runtime_data(src: Path = src_data, dest: Path = dest_data) -> Path:
    if not src.exists() or not src.is_dir():
        print(f"[run-native] source data missing: {src}")
        raise SystemExit(1)

    dest.mkdir(parents=True, exist_ok=True)

    action = "syncing" if any(dest.iterdir()) else "creating"
    print(f"[run-native] {action} runtime data dir: {dest}")

    copied_any = False
    for item in src.iterdir():
        if item.name == dest.name:
            continue

        target = dest / item.name
        if item.is_dir():
            shutil.copytree(item, target, dirs_exist_ok=True)
        else:
            shutil.copy2(item, target)
        copied_any = True

    for directory_name in required_runtime_dirs:
        (dest / directory_name).mkdir(parents=True, exist_ok=True)

    for file_name in obsolete_runtime_files:
        obsolete_path = dest / file_name
        if obsolete_path.exists():
            obsolete_path.unlink()
            print(f"[run-native] removed obsolete runtime artifact: {obsolete_path}")

    if copied_any:
        print(f"[run-native] synced data to {dest}")
    return dest


def find_executable(build_dir: Path) -> Path | None:
    if not build_dir.exists():
        return None

    # Windows: prefer .exe next to build dir
    if os.name == "nt":
        for p in build_dir.iterdir():
            if p.is_file() and p.suffix.lower() == ".exe":
                return p
        for p in build_dir.rglob("*.exe"):
            return p
        return None

    # Unix/macOS: look for any file with executable bit set
    for p in build_dir.iterdir():
        if p.is_file():
            try:
                mode = p.stat().st_mode
                if mode & (stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH):
                    return p
            except Exception:
                continue

    for p in build_dir.rglob("*"):
        if p.is_file():
            try:
                mode = p.stat().st_mode
                if mode & (stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH):
                    return p
            except Exception:
                continue

    return None


def ensure_built(build_dir: Path) -> None:
    exe = find_executable(build_dir)
    if exe is not None:
        print(f"[run-native] found executable: {exe}")
        return

    print("[run-native] build artifact missing; invoking 'pio run -e native_app'")
    result = subprocess.run(["pio", "run", "-e", "native_app"], cwd=str(project_dir))
    if result.returncode != 0:
        print("[run-native] build failed")
        raise SystemExit(result.returncode)


def main(argv: list[str]) -> int:
    prepare_runtime_data()

    build_dir = project_dir / ".pio" / "build" / "native_app"
    ensure_built(build_dir)

    exe = find_executable(build_dir)
    if exe is None:
        print("[run-native] could not locate native executable after build")
        return 2

    cmd = [str(exe), "--data-root", str(dest_data), "--http-port", default_http_port]
    # forward extra args
    if len(argv) > 1:
        cmd += argv[1:]

    print(f"[run-native] running: {' '.join(cmd)}")
    # Run in the project root so relative paths behave as expected.
    return subprocess.call(cmd, cwd=str(project_dir))


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))

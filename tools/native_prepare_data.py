from __future__ import annotations

from pathlib import Path
import shutil
import os
import sys

Import("env")

project_dir = Path(env.subst("$PROJECT_DIR"))
src = project_dir / "data"
dest = project_dir / ".app_runtime_data"
required_runtime_dirs = ("config", "logs", "cache", "runtime", "www")


def sync_runtime_data(source: Path, destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)

    for item in source.iterdir():
        if item.name == destination.name:
            continue

        target = destination / item.name
        if item.is_dir():
            shutil.copytree(item, target, dirs_exist_ok=True)
            continue

        shutil.copy2(item, target)

    for directory_name in required_runtime_dirs:
        (destination / directory_name).mkdir(parents=True, exist_ok=True)

print(f"[native-prepare] project dir: {project_dir}")
if not src.exists() or not src.is_dir():
    raise RuntimeError(f"[native-prepare] source data folder missing: {src}")

if dest.exists():
    print(f"[native-prepare] syncing runtime data dir: {dest}")
else:
    print(f"[native-prepare] creating runtime data dir: {dest}")

sync_runtime_data(src, dest)
print(f"[native-prepare] synced data to {dest}")

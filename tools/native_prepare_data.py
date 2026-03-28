from __future__ import annotations

from pathlib import Path
import shutil
import os
import sys

Import("env")

project_dir = Path(env.subst("$PROJECT_DIR"))
src = project_dir / "data"
dest = src / "native_runtime"

print(f"[native-prepare] project dir: {project_dir}")
if not src.exists() or not src.is_dir():
    raise RuntimeError(f"[native-prepare] source data folder missing: {src}")

if dest.exists():
    print(f"[native-prepare] runtime data dir already exists: {dest}")
else:
    print(f"[native-prepare] creating runtime data dir: {dest}")
    dest.mkdir(parents=True, exist_ok=True)
    for item in src.iterdir():
        # skip the destination if it exists inside the source tree
        if item.name == dest.name:
            continue
        target = dest / item.name
        if item.is_dir():
            shutil.copytree(item, target)
        else:
            shutil.copy2(item, target)
    print(f"[native-prepare] copied data to {dest}")

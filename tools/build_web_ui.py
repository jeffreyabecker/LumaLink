#!/usr/bin/env python3
"""Pre-build hook for web UI assets.

For scaffold projects, this script is intentionally non-fatal:
- If Node/npm is unavailable, firmware builds continue.
- If web/package.json is missing, it skips.
"""

from pathlib import Path
import os
import shutil
import subprocess

from module_config import load_selected_modules

Import("env")


root = Path(env.subst("$PROJECT_DIR"))
target = env.subst("$PIOENV")
web_dir = root / "web"
pkg = web_dir / "package.json"


def _is_web_frontend_selected() -> bool:
    _, selected_modules = load_selected_modules(root, target)
    return any(module.name == "web_frontend" for module in selected_modules)

if not pkg.exists():
    print("[web-ui] No web/package.json found, skipping web build")
elif not _is_web_frontend_selected():
    print(f"[web-ui] web_frontend is not selected for target '{target}', skipping web build")
elif shutil.which("npm") is None:
    print("[web-ui] npm not available, skipping web build")
else:
    print("[web-ui] Building web UI...")
    build_env = dict(os.environ, PICOLED_BUILD_TARGET=target)
    if subprocess.run("npm install", cwd=str(web_dir), shell=True, env=build_env).returncode != 0:
        print("[web-ui] npm install failed, continuing without blocking firmware build")
    elif subprocess.run("npm run build", cwd=str(web_dir), shell=True, env=build_env).returncode != 0:
        print("[web-ui] npm run build failed, continuing without blocking firmware build")
    else:
        print("[web-ui] Build complete")

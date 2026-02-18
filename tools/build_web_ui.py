#!/usr/bin/env python3
"""Pre-build hook for web UI assets.

For scaffold projects, this script is intentionally non-fatal:
- If Node/npm is unavailable, firmware builds continue.
- If web/package.json is missing, it skips.
"""

from pathlib import Path
import shutil
import subprocess

Import("env")


def _run(cmd, cwd):
    result = subprocess.run(cmd, cwd=str(cwd), shell=True)
    return result.returncode == 0


root = Path(env.subst("$PROJECT_DIR"))
web_dir = root / "web"
pkg = web_dir / "package.json"

if not pkg.exists():
    print("[web-ui] No web/package.json found, skipping web build")
elif shutil.which("npm") is None:
    print("[web-ui] npm not available, skipping web build")
else:
    print("[web-ui] Building web UI...")
    if not _run("npm install", web_dir):
        print("[web-ui] npm install failed, continuing without blocking firmware build")
    elif not _run("npm run build", web_dir):
        print("[web-ui] npm run build failed, continuing without blocking firmware build")
    else:
        print("[web-ui] Build complete")

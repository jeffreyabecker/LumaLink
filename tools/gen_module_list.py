#!/usr/bin/env python3
"""Placeholder for module-registry generation.

Future implementation can scan src/modules/* and emit src/module/ModuleRegistry.h.
"""

from pathlib import Path

if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    modules_dir = root / "src" / "modules"
    print(f"[gen-module-list] Modules root: {modules_dir}")

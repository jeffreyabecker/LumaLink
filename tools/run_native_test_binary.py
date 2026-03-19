from __future__ import annotations

import subprocess
import sys
from pathlib import Path


def find_test_binary(build_dir: Path) -> Path:
    candidates = sorted(
        build_dir.glob("program-test_*.exe"),
        key=lambda path: path.stat().st_mtime,
        reverse=True,
    )

    if candidates:
        return candidates[0]

    fallback = build_dir / "program.exe"
    if fallback.exists():
        return fallback

    raise FileNotFoundError(f"No native test executable was found under {build_dir}")


def main() -> int:
    if len(sys.argv) < 2:
        print("Usage: run_native_test_binary.py <build-dir> [program-args...]", file=sys.stderr)
        return 2

    build_dir = Path(sys.argv[1]).resolve()
    if not build_dir.exists():
        print(f"Native build directory does not exist: {build_dir}", file=sys.stderr)
        return 2

    program_path = find_test_binary(build_dir)
    result = subprocess.run([str(program_path), *sys.argv[2:]], check=False)
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())
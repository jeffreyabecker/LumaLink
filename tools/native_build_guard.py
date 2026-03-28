from __future__ import annotations

import atexit
import os
import re
import shutil
import subprocess
import time
from pathlib import Path

Import("env")


_lock_file_handle = None


def apply_native_windows_link_flags() -> None:
    if os.name != "nt":
        return

    env.AppendUnique(LIBS=["ws2_32"])


def sanitize_test_name(test_name: str) -> str:
    sanitized = test_name.replace("\\", "__").replace("/", "__")
    sanitized = re.sub(r"[^A-Za-z0-9._-]+", "_", sanitized)
    sanitized = sanitized.strip("._-")
    return sanitized or "test"


def apply_test_specific_program_name() -> None:
    test_name = env.get("PIOTEST_RUNNING_NAME")
    if not test_name:
        return

    program_name = f"program-{sanitize_test_name(test_name)}"
    env.Replace(PROGNAME=program_name)
    env.Replace(PROGPATH=os.path.join("$BUILD_DIR", "$PROGNAME$PROGSUFFIX"))
    env.Replace(PROG_PATH="$PROGPATH")

    print(f"[native-guard] using isolated test executable {program_name}{env.subst('$PROGSUFFIX')}")


def release_build_mutex() -> None:
    global _lock_file_handle

    if _lock_file_handle is None:
        return

    try:
        _lock_file_handle.seek(0)
        if os.name == "nt":
            import msvcrt

            msvcrt.locking(_lock_file_handle.fileno(), msvcrt.LK_UNLCK, 1)
        else:
            import fcntl

            fcntl.flock(_lock_file_handle.fileno(), fcntl.LOCK_UN)
    finally:
        _lock_file_handle.close()
        _lock_file_handle = None


def acquire_build_mutex(timeout_seconds: int = 180) -> None:
    global _lock_file_handle

    if _lock_file_handle is not None:
        return

    project_build_dir = Path(env.subst("$PROJECT_BUILD_DIR"))
    project_build_dir.mkdir(parents=True, exist_ok=True)
    lock_path = project_build_dir / ".native-build.lock"

    lock_file = open(lock_path, "a+b")
    if lock_file.tell() == 0:
        lock_file.write(b"0")
        lock_file.flush()

    deadline = time.time() + timeout_seconds
    announced_wait = False

    while True:
        try:
            lock_file.seek(0)
            if os.name == "nt":
                import msvcrt

                msvcrt.locking(lock_file.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl

                fcntl.flock(lock_file.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)

            _lock_file_handle = lock_file
            atexit.register(release_build_mutex)
            if announced_wait:
                print("[native-guard] acquired native build mutex")
            return
        except OSError:
            if time.time() >= deadline:
                lock_file.close()
                raise RuntimeError(
                    f"Timed out waiting for exclusive access to {lock_path}. Another native build or test run is still active."
                )

            if not announced_wait:
                print("[native-guard] waiting for another native build/test command to finish")
                announced_wait = True

            time.sleep(0.5)


def stop_build_lockers_before_tests() -> None:
    if os.name != "nt" or not env.get("PIOTEST_RUNNING_NAME"):
        return

    powershell = shutil.which("pwsh") or shutil.which("powershell")
    if not powershell:
        raise RuntimeError("PowerShell was not found on PATH; cannot clear native build locks before tests.")

    project_dir = Path(env.subst("$PROJECT_DIR"))
    resolver_script = project_dir / "tools" / "ResolveNativeBuildLocks.ps1"
    if not resolver_script.exists():
        raise RuntimeError(f"Native build lock resolver script is missing: {resolver_script}")

    build_dir = env.subst("$BUILD_DIR")
    command = [
        powershell,
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        str(resolver_script),
        "-Path",
        build_dir,
        "-Kill",
    ]

    result = subprocess.run(
        command,
        cwd=project_dir,
        capture_output=True,
        text=True,
        check=False,
    )

    if result.stdout.strip():
        print(result.stdout.strip())

    if result.stderr.strip():
        print(result.stderr.strip())

    if result.returncode != 0:
        output_parts = []
        if result.stdout.strip():
            output_parts.append(result.stdout.strip())
        if result.stderr.strip():
            output_parts.append(result.stderr.strip())

        output_suffix = f" Output: {' | '.join(output_parts)}" if output_parts else ""
        raise RuntimeError(
            f"Failed to clear native build locks for {build_dir} before running tests. Exit code: {result.returncode}.{output_suffix}"
        )


if env.get("PIOPLATFORM") == "native":
    apply_native_windows_link_flags()
    apply_test_specific_program_name()
    acquire_build_mutex()
    stop_build_lockers_before_tests()
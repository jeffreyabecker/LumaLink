from pathlib import Path
import shutil

Import("env")


def copy_runtime_dlls(target, source, env):
    if env.get("PIOPLATFORM") != "native":
        return

    compiler = shutil.which(env.subst("$CXX"))
    if compiler is None:
        print("[native-runtime] compiler path not found; skipping runtime DLL copy")
        return

    compiler_dir = Path(compiler).resolve().parent
    output_dir = Path(env.subst("$BUILD_DIR"))

    dll_names = (
        "libstdc++-6.dll",
        "libgcc_s_seh-1.dll",
        "libwinpthread-1.dll",
    )

    copied_any = False
    for dll_name in dll_names:
        source_path = compiler_dir / dll_name
        if not source_path.exists():
            continue

        shutil.copy2(source_path, output_dir / dll_name)
        copied_any = True

    if copied_any:
        print(f"[native-runtime] copied runtime DLLs from {compiler_dir}")
    else:
        print(f"[native-runtime] no runtime DLLs found next to {compiler_dir}")


env.AddPostAction("$PROGPATH", copy_runtime_dlls)
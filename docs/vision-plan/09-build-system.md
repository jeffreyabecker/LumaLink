# LumaLink — Build System

## Overview

LumaLink is a CMake-first project for native validation, local development, and CI. The embedded firmware lane (Raspberry Pi Pico 2 W) is currently outside the root CMake build graph. Web UI is built with Vite. A checked-in devcontainer may wrap the native Linux workflow for day-to-day C++ development, but it should stay aligned with the existing `linux-gcc-debug` path rather than replacing the root build model.

## Build Phases

```
CMake Configure
  CMakePresets.json ──cmake --preset──> .out/build/<preset>/
  ├── Declares all modules via modules/*/Module.cmake
  ├── Runs validate_module_metadata.py (parity check at configure time)
  ├── Writes declared-module manifest:
  │     .out/build/<preset>/generated/module/
  │     module-declarations.generated.json
  └── Writes per-target selected-module manifests:
        .out/build/<preset>/generated/<target>/module/
        module-selection.generated.json

CMake Build (native targets)
  cmake --build --preset <preset> --target lumalink_native_app
  ├── gen_module_list.py --selection-manifest -> ModuleRegistry.h
  ├── gen_native_test_registry.py --source ... -> NativeTestRegistry.h
  └── Compiles src/** + modules/** -> host executables

CMake Build (web alias target, per profile)
  cmake --build --preset <preset> --target web_module_aliases_<target>
  └── gen_web_module_aliases.py --selection-manifest
        -> web/build-generated/module-aliases.generated.json

Web Build (when web_frontend is enabled for the chosen target)
  npm run dev / npm run build  (invokes tools/run_web_vite.py)
  └── vite build -> data/www/

Test / Runtime Verification
  ctest --preset <preset>  /  native app smoke
```

## Module Selection Flow

1. Root `CMakeLists.txt` owns the enabled-module lists (`LUMALINK_ENABLED_MODULES_NATIVE_APP`, `_NATIVE_TESTS`). These lists are the sole authority for which modules are active per build profile.
2. Every module provides `modules/<name>/Module.cmake` with a `lumalink_declare_module(...)` call.  `cmake/ModuleMetadata.cmake` aggregates these declarations.
3. At configure time, CMake writes a **selected-module manifest** for each profile.  The manifest is a dependency-ordered JSON record of the selected module set, including production source and include-dir paths.
4. `tools/gen_module_list.py` reads the manifest and writes `ModuleRegistry.h` as a CMake custom command.
5. For `native_tests`, CMake also gathers selected module-owned native test roots declared through `TEST_SOURCE_ROOTS` in `Module.cmake`, combines them with root-owned suites under `test/test_native/`, and generates `NativeTestRegistry.h` for the consolidated runner.
6. `tools/gen_web_module_aliases.py` reads the manifest and writes `web/build-generated/module-aliases.generated.json` via the `web_module_aliases_<target>` CMake custom target.

`modules.json` is the module catalog and compatibility metadata.  It is validated at configure time for parity with `Module.cmake` declarations.  It is **not** the active build-selection authority.

See `docs/usage/selected-module-manifest-contract.md` for the manifest schema and contract.

## Build Profiles and Targets

| Profile | CMake profile list | Executable build | Notes |
|---|---|---|---|
| `native_app` | `LUMALINK_ENABLED_MODULES_NATIVE_APP` | Yes — compiled by CMake | Full app with web_frontend, palette, scene |
| `native_tests` | `LUMALINK_ENABLED_MODULES_NATIVE_TESTS` | Yes — compiled by CMake | Subset without web_frontend |

## Generator Handoff Points

| Generator | Input | Output |
|---|---|---|
| `tools/gen_module_list.py` | CMake selected-module manifest | `ModuleRegistry.h` in `.out/build/<preset>/generated/<target>/module/` |
| `tools/gen_native_test_registry.py` | Root-owned native test sources + selected module-owned native test sources | `NativeTestRegistry.h` in `.out/build/<preset>/generated/native_tests/test/` |
| `tools/gen_web_module_aliases.py` | CMake selected-module manifest | `web/build-generated/module-aliases.generated.json` |
| `tools/gen_web_http_api.py` | Live or on-disk OpenAPI JSON | `web/src/api/generated-client.ts` |
| `tools/validate_module_metadata.py` | Declared-module manifest + `modules.json` | Configure-time fatal error on parity drift |

No generator reads `modules.json` for active module selection.

## CMake Presets

| Preset | Platform | Toolchain |
|---|---|---|
| `windows-msvc-debug` | Windows | MSVC, Debug |
| `linux-gcc-debug` | Linux / macOS | GCC, Debug |

The active preset is:
1. Set by the `LUMALINK_CMAKE_PRESET` environment variable if provided.
2. Otherwise defaults to `windows-msvc-debug` on Windows or `linux-gcc-debug` on Linux/macOS.

`tools/run_web_vite.py` applies the same logic automatically.

## Devcontainer Workflow

The repo's first-pass devcontainer should be treated as a native Linux development wrapper, not as a separate build lane.

Recommended container behavior:

- default to `linux-gcc-debug` for configure, build, and test commands,
- keep both `lumalink_native_app` and `lumalink_native_tests` available inside the container,
- expose the backend HTTP service through the existing `--http-port` runtime option so the host browser can reach it,
- expose the Vite dev server on the container-facing web port used by the current workflow tasks,
- launch the browser-facing workflow through a checked-in VS Code task so the native app and Vite stay in sync,
- enable ptrace-friendly debugger settings for `gdb`-based source-level debugging.

Future embedded toolchains and cross-debuggers should be introduced in a separate lane when the firmware/toolchain story needs them. They should not force a second root build workflow into the first-pass devcontainer.

## Primary Files

```
CMakeLists.txt                  # Root build definition; owns enabled-module lists
CMakePresets.json               # Named configure, build, and test presets
cmake/ModuleMetadata.cmake      # Module declaration and manifest generation functions
modules/*/Module.cmake          # Per-module build declaration
modules.json                    # Module catalog and compatibility metadata (not selection authority)
tools/gen_module_list.py        # Manifest -> ModuleRegistry.h
tools/gen_native_test_registry.py # Native suite list -> NativeTestRegistry.h
tools/gen_web_module_aliases.py # Manifest -> web alias map
tools/gen_web_http_api.py       # OpenAPI -> TypeScript client
tools/run_web_vite.py           # Cross-platform cmake + vite runner for web dev/build
web/build-generated/            # Generated web metadata (alias map); stays in source tree for Vite
data/www/                       # Emitted web assets and runtime web root
```

## Native Test Ownership Model

- Module-owned native host suites live under `modules/<name>/tests/native/` and are declared with `TEST_SOURCE_ROOTS` in `modules/<name>/Module.cmake`.
- Root-owned native host suites remain under `test/test_native/` and are split into:
  - `test/test_native/app/` for app-owned and kernel-owned tests
  - `test/test_native/integration/` for cross-module integration coverage and temporary holdouts
- `test/test_native/test_main.cpp` remains the consolidated runner entrypoint but now consumes generated suite registration instead of a hand-maintained extern list.
- The selected-module manifest stays production-focused; CMake keeps native test collection as an internal build detail until a downstream consumer needs test metadata.

## Native Runtime Special Case

`modules/native_runtime/` does not have a `Module.cmake` and is not part of the enabled-module selection system.  Its sources are always compiled into every native build target.  This is a deliberate documented exception.  If it ever needs per-target gating, add a `Module.cmake` and enroll it in the normal module declaration flow at that time.

## Canonical Build Defines

Use target compile definitions to choose one canonical platform define and one canonical entry define per target:

| Category | Define | Meaning |
|---|---|---|
| Platform | `LUMALINK_PLATFORM_ARDUINO=1` | Embedded Arduino-core firmware build |
| Platform | `LUMALINK_PLATFORM_NATIVE=1` | Host-native build |
| Entry | `LUMALINK_ENTRY_ARDUINO=1` | Arduino `setup()`/`loop()` entrypoint |
| Entry | `LUMALINK_ENTRY_NATIVE_APP=1` | Native process entrypoint |
| Entry | `LUMALINK_ENTRY_NATIVE_TESTS=1` | Native test harness entrypoint |

Additional selectors provided by `src/LumaLinkBuild.h`:

| Category | Define | Meaning |
|---|---|---|
| Modules | `LUMALINK_ENABLE_MODULE_*` | Per-module compile-time include or exclude switch for built-in registry entries |
| HTTP | `LUMALINK_ENABLE_HTTP_OPENAPI` | Enable or disable backend OpenAPI route registration, document composition, and in-firmware schema contributions |

Guidance:

- New code should include `LumaLinkBuild.h` and use `LUMALINK_PLATFORM_*`, `LUMALINK_ENTRY_*`, and `LUMALINK_ENABLE_MODULE_*` rather than raw environment-specific macros.
- Treat toolchain or environment macros as build-system-owned inputs only; do not extend new code with compatibility-style macro bridges.
- Exactly one platform define and one entry define should be enabled per compiled target.
- `LUMALINK_PLATFORM_ARDUINO` implies the firmware runtime bindings, including the task runtime and render command queue.
- `LUMALINK_PLATFORM_NATIVE` implies the host-native runtime bindings.
- Built-in modules may be removed from the compiled registry with target-owned compile definitions such as `LUMALINK_ENABLE_MODULE_HTTP=0`.

## Include Path Policy

- Firmware-owned headers (`.h` / `.hpp`) may live under `src/**`.
- The `include/` directory is reserved for imported or external headers and C++23 backport headers.
- CMake target include paths should make both `src/` and `include/` available where needed.
- Third-party HTTP and platform imports must use `LumaLinkHttp.h` and `LumaLinkPlatform.h`; do not include dependency-internal headers.

## Common Workflows

### Native configure, build, and test

```bash
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug --target lumalink_native_app
cmake --build --preset windows-msvc-debug --target lumalink_native_tests
ctest --preset windows-msvc-debug
```

On Linux/macOS substitute `linux-gcc-debug`, or set `LUMALINK_CMAKE_PRESET`.

### Clean generated artifacts

```bash
cmake --build --preset windows-msvc-debug --target clean
cmake --build --preset windows-msvc-debug --target lumalink_clean
```

`clean` removes generator-owned build outputs for the active preset. `lumalink_clean` removes LumaLink-owned generated manifests, staged runtime data under `.out/`, and `modules/frontend_core/web/build-generated/module-aliases.generated.json`.

### Web frontend dev (native_app default)

```bash
cd web && npm run dev
```

Calls `tools/run_web_vite.py dev --target native_app --api-base http://localhost:6402`, which configures CMake, builds `web_module_aliases_native_app`, then starts the Vite dev server against the native app backend.

### Web frontend dev (native_app target)

```bash
cd web && npm run dev:native
```

Calls `tools/run_web_vite.py dev --target native_app --api-base http://localhost:6402`.

### Web frontend build

```bash
cd web && npm run build
```

Produces static assets in `data/www/` for the `native_app` target.

### Skip cmake when already configured

```bash
python tools/run_web_vite.py dev --target native_app --skip-cmake
```

## CI Guidance

CI should use the same CMake-first contract as local development:

- Set `LUMALINK_CMAKE_PRESET` to the appropriate platform preset.
- Configure with a named preset.
- Build the required native targets.
- Run `ctest` for native verification.
- Build the web UI separately when frontend changes require it.

## Design Intent

The build system should stay:

- explicit rather than toolchain-magical
- target-oriented rather than environment-file-driven
- reproducible in CI and locally
- consistent with the repo's checked-in CMake tasks and presets

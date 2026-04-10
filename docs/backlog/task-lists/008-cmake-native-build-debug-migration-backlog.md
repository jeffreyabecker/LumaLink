# Native CMake Backend Build Migration Backlog

Purpose: define and sequence the work required to make the host-native backend compile through CMake, using MSVC for Windows native builds and GCC for Linux native builds, while explicitly leaving embedded firmware targets and surrounding developer tooling out of scope for this backlog.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: Phase 0 documented. The native CMake backend compile path is working on the current Windows Ninja plus GCC host path: the native app builds and starts against the prepared runtime data layout, and the native tests build and pass. Canonical Windows MSVC validation is still pending, and tooling migration remains out of scope.

The repo still treats PlatformIO as the active build entrypoint for both firmware and host-native workflows. The native app and native test environments are defined in `pio/env_native_app.ini` and `pio/env_native_tests.ini`, and developer-facing tasks still route through `pio run` and `pio test`. This backlog does not change that tooling contract; it only establishes a backend-native CMake build graph that can compile successfully.

The migration starting point is stronger than before because the external dependencies that matter most to the host-native build now support CMake directly:

- LumaWave
- `lumalink::http`
- `lumalink::platform`
- `lumalink::json`

That means this backlog can focus on establishing a working native backend CMake build instead of first having to add CMake support to upstream dependencies.

## Phase 0 Decisions

The first pass through this backlog established the baseline inventory and the initial target model that later implementation phases must follow.

### CMAKE-00 - Current Native Inventory

The current PlatformIO-native workflow is split across `platformio.ini`, `pio/common.ini`, `pio/env_native_app.ini`, `pio/env_native_tests.ini`, `.vscode/tasks.json`, `.vscode/launch.json`, and the Python helper scripts referenced by those environments.

Shared native compile policy currently supplied by PlatformIO:

- Language mode: `-std=gnu++23`
- Shared warnings: `-Wall`, `-Wextra`, `-Wno-unused-parameter`
- Exception policy: `-fno-exceptions`
- Shared project include root: `-I.`
- Shared native-relevant compile definitions:
	- `LUMALINK_HTTP_ENABLE_ARDUINO_JSON=1`
	- `LUMALINK_HTTP_MAX_CONCURRENT_CONNECTIONS=5`
	- `LW_COLOR_MINIMUM_COMPONENT_COUNT=5`
	- `LW_COLOR_MINIMUM_COMPONENT_SIZE=16`
	- `LW_DISABLE_TEMPLATE_COMBINATORIAL_TYPES=1`
	- `LW_PALETTE_DOMAIN_MAX_INDEX=1023u`
- Shared native dependency roots currently arrive through PlatformIO-managed or symlinked libraries:
	- `ArduinoJson`
	- `lumalink-platform`
	- `lumawave`
	- `lumalink-http`
	- `lumalink-json`

Native-app-specific behavior currently supplied by PlatformIO:

- Compile definitions:
	- `NATIVE_BUILD`
	- `NATIVE_APP`
	- `LUMALINK_PLATFORM_NATIVE=1`
	- `LUMALINK_ENTRY_NATIVE_APP=1`
- Include roots:
	- `test/native/include`
	- `test/support/include`
- Source selection:
	- includes all project `src/**`
	- includes `modules/*/firmware/*.cpp`
	- excludes `src/main_arduino.cpp`
	- excludes `src/test/**`
	- excludes `src/platform/arduino/**`
- Pre-build and post-build behavior:
	- `tools/gen_module_list.py` regenerates `src/module/ModuleRegistry.h`
	- `tools/native_build_guard.py` serializes native builds, adds `ws2_32` on Windows, and applies test-specific executable names when PlatformIO is in test mode
	- `tools/native_prepare_data.py` syncs `data/` into `.app_runtime_data/` and ensures `config`, `logs`, `cache`, `runtime`, and `www` directories exist
	- `tools/build_web_ui.py` conditionally runs the web build when the `web_frontend` module is selected for `native_app`
	- `tools/native_runtime.py` copies MinGW runtime DLLs into the PlatformIO output folder on Windows
- Runtime launch contract today:
	- `tools/run_native_app.py` ensures `.app_runtime_data/` is prepared
	- it auto-builds through `pio run -e native_app` when no native executable is present
	- it launches the produced binary from the repo root with `--data-root .app_runtime_data --http-port 6402`

Native-test-specific behavior currently supplied by PlatformIO:

- Compile definitions:
	- `UNIT_TEST`
	- `NATIVE_BUILD`
	- `NATIVE_TESTS`
	- `LUMALINK_EXCLUDE_NATIVE_SERIAL_STREAM_FRAMER_TEST=1`
	- `LUMALINK_PLATFORM_NATIVE=1`
	- `LUMALINK_ENTRY_NATIVE_TESTS=1`
- Include roots:
	- `test/native/include`
	- `test/support/include`
- Source selection:
	- includes all project `src/**`
	- includes `modules/*/firmware/*.cpp`
	- includes `test/**`
	- excludes `src/main_arduino.cpp`
	- excludes `src/main_native.cpp`
	- excludes `src/platform/arduino/**`
- Test execution behavior:
	- PlatformIO invokes `python tools/run_native_test_binary.py .pio/build/native_tests`
	- the helper selects the most recent `program-test_*.exe` test binary or falls back to `program.exe`
	- `tools/native_build_guard.py` gives each test run an isolated executable name and clears stale native build lockers on Windows before tests run
- Variant behavior:
	- `native_tests_no_openapi` extends the base native test environment and adds `LUMALINK_ENABLE_HTTP_OPENAPI=0`

Editor and debug behavior currently tied to PlatformIO:

- `.vscode/tasks.json` still exposes `PIO Test native_tests` and uses `tools/run_native_app.py` for app startup
- `.vscode/launch.json` is still PlatformIO-generated and launches `.pio/build/native_app/program.exe`
- `.vscode/c_cpp_properties.json` is still PlatformIO-generated and resolves includes and defines from the `native_app` environment

Backlog implication: this inventory exists to separate compile-critical behavior from surrounding tooling. For this backlog, the required outcome is that the native backend compiles under CMake. Runtime-data staging, app launch behavior, test-driver parity, editor tasks, and debugger entrypoints remain outside the implementation scope unless they are strictly necessary to make compilation succeed.

### CMAKE-01 - Canonical Native CMake Target Set

The canonical native CMake target model for this backlog should use one shared target graph with small entrypoint-specific leaves:

- `lumalink_native_common`: shared native compile definitions, warning policy, include roots, and dependency links used by all native targets
- `lumalink_native_runtime_support`: optional support layer for generated compile-time inputs that are required to build host-native targets
- `lumalink_native_app`: host-native executable built from the shared native source set plus `src/main_native.cpp`
- `lumalink_native_tests`: host-native test executable built from the shared native source set plus the native test harness and test sources, without `src/main_native.cpp`
- `lumalink_native_tests_no_openapi`: optional follow-on variant target that reuses the same test source set with `LUMALINK_ENABLE_HTTP_OPENAPI=0` when compile validation requires it

Target-shape rules established by this backlog:

- One shared source-selection model should drive both app and test targets.
- Platform-specific compiler and linker differences belong in the shared native CMake layer, not duplicated per executable.
- Generated files required for compilation must be modeled as explicit target dependencies rather than as undocumented manual steps.
- Embedded-only concerns such as LittleFS image generation, firmware upload, and Arduino-core bootstrapping stay outside the native CMake graph.
- Runtime staging, launch commands, and editor/debug convenience layers are not required backlog outcomes.

### CMAKE-02 - Canonical Generator And Workflow Choice

Canonical supported generator workflows for backend compilation:

- Windows: `Ninja` generator with the MSVC toolchain selected through a Developer PowerShell, VS environment activation, or CMake preset/toolchain discovery
- Linux: `Ninja` generator with GCC

Decision rationale:

- one generator family keeps configure and build wiring aligned across both supported host platforms
- Ninja maps cleanly to CMake presets and future validation without introducing generator-specific command differences
- MSVC remains the required Windows compiler even though the generator is not the Visual Studio solution generator
- Visual Studio generators may remain possible for individual developers, but they are non-canonical until the repo explicitly validates them

Resulting workflow rule:

- later backlog phases should preserve one primary configure and build path around `cmake -S . -B <build-dir> -G Ninja` and `cmake --build` rather than maintaining split native guidance for Visual Studio solutions versus Ninja builds

## Prototype Progress

The repo now contains an initial root native CMake scaffold and presets that prove the backend compilation work is viable without PlatformIO for host-native compilation.

Implemented in the current pass:

- root `CMakeLists.txt` for host-native targets only
- `CMakePresets.json` with canonical Ninja-based debug presets for Windows and Linux
- target-specific native support libraries so `native_app` and `native_tests` get their own generated module registry and compile definitions
- direct CMake integration for LumaWave, `lumalink::platform`, `lumalink::json`, and a local `lumalink_http` target wired from source
- local Unity integration for the consolidated native test executable
- minimal Windows GCC runtime DLL staging required so the compiled native executables can link and run during backend validation
- native app startup validated from the CMake output when launched with `--data-root .app_runtime_data --http-port 6402` against the existing prepared runtime data layout

Validated in the current environment:

- `cmake --preset windows-msvc-debug` configures successfully
- `cmake --build --preset windows-msvc-debug --target lumalink_native_app` builds successfully
- `cmake --build --preset windows-msvc-debug --target lumalink_native_tests` builds successfully
- `ctest --preset windows-msvc-debug --output-on-failure` passes successfully in the current prototype, but test execution is validation detail rather than the primary backlog outcome
- `out/build/windows-msvc-debug/lumalink_native_app.exe --data-root .app_runtime_data --http-port 6402` reaches the native runtime `running` state after the existing runtime data preparation step has populated `.app_runtime_data`

Important limitation of the current validation pass:

- the preset name remains `windows-msvc-debug` because that is the canonical target direction for this backlog, but the current workstation configure actually resolved to the MSYS2 GCC toolchain rather than MSVC
- that means the new CMake graph is proven on Windows-native CMake plus Ninja, but the canonical MSVC toolchain validation required by this backlog is still outstanding
- runtime-data staging, native app run-task parity, debugger launch configuration, and VS Code task migration are intentionally out of scope for this backlog

## Design Intent

This backlog defines a native-only backend build migration with these target outcomes:

- Windows native builds compile through CMake with the MSVC toolchain
- Linux native builds compile through CMake with GCC
- the project keeps one clear set of native compile definitions, include paths, and dependency wiring across both host platforms
- embedded firmware builds remain on PlatformIO until a later, separate migration backlog exists

This migration is intentionally limited to producing native binaries and validating that the backend build graph is coherent:

- configure and build entrypoints
- generated inputs required for compilation
- enough target wiring to prove native app and native test code can compile under CMake

This backlog does not attempt to replace the surrounding developer workflow that PlatformIO currently provides for host-native work:

- app run commands
- test-driver tooling parity
- debugger launch configuration
- editor tasks and launch settings
- documentation cutover that would make CMake the canonical day-to-day workflow

## Scope

- Native app builds on Windows and Linux
- Native test builds on Windows and Linux
- CMake dependency integration for in-repo code and CMake-capable external dependencies
- Generated compile-time inputs required for successful native compilation
- Backlog and build-system documentation updates needed to keep the compile-only scope explicit

## Non-Goals

- Do not migrate Pico 2 W or any embedded firmware target to CMake in this backlog
- Do not replace PlatformIO for upload, LittleFS image generation, or embedded debug workflows
- Do not replace PlatformIO-native run, test, task, or debug tooling in this backlog
- Do not redesign runtime architecture, module ownership, or application state boundaries as part of the build migration
- Do not introduce a second native toolchain per host platform unless a later need is proven
- Do not block ongoing embedded work on the outcome of this migration
- Do not treat tooling parity as a prerequisite for marking backend compile work complete

## Architectural Rules

- Treat CMake as the canonical build graph for host-native targets only.
- Preserve the existing platform and entry macro model from `src/LumaLinkBuild.h`; the migration should move those definitions, not reinterpret them.
- Keep native dependency imports aligned with the canonical packages: `lumalink::http`, `lumalink::platform`, `lumalink::json`, and LumaWave.
- Do not add compatibility alias packages or duplicate dependency surfaces just to ease the migration.
- Keep PlatformIO available for embedded builds during and after this backlog unless a later decision explicitly removes it.
- Prefer one shared native CMake structure that parameterizes platform differences rather than separate build systems per OS.
- Do not expand this backlog into editor, debugger, or task migration unless a compile blocker forces a minimal supporting change.

## Work Phases

## Phase 0 - Native Build Inventory And Target Definition

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-00 | done | Inventory everything the current PlatformIO native environments provide: compile definitions, include paths, source selection, test wiring, and any pre-build or runtime-prep scripts | none | A written migration inventory exists and captures the complete behavior currently supplied by `env_native_app` and `env_native_tests` |
| CMAKE-01 | done | Define the canonical native CMake target set: app target, test target, shared native support targets, and any generated-input targets | CMAKE-00 | The backlog and follow-on implementation have one stable native target model instead of ad-hoc per-platform target definitions |
| CMAKE-02 | done | Decide the minimum supported generators and workflows per OS, including whether Windows uses Visual Studio generator, Ninja with MSVC, or both | CMAKE-01 | The native developer workflow documents one supported path on Windows and one supported path on Linux, with any optional alternatives explicitly marked non-canonical |

## Phase 1 - Dependency And Toolchain Wiring

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-10 | todo | Define how the root CMake project discovers and links LumaWave, `lumalink::http`, `lumalink::platform`, and `lumalink::json` across Windows and Linux | CMAKE-01 | The dependency strategy is documented and implementation-ready without relying on PlatformIO `lib_deps` |
| CMAKE-11 | todo | Define canonical compiler features, warning levels, exception/RTTI policy, include roots, and shared compile definitions for native CMake builds | CMAKE-00, CMAKE-01 | Native CMake builds reproduce the intended C++23 and compile-flag policy on both host platforms |
| CMAKE-12 | todo | Map the current PlatformIO-native macros to CMake target compile definitions without introducing compatibility-only macro layers | CMAKE-11 | Native app and native test targets emit the same `LUMALINK_PLATFORM_*`, `LUMALINK_ENTRY_*`, and related native compile flags expected by the codebase |
| CMAKE-13 | todo | Decide how third-party and local dependency locations are provided to CMake in developer environments and CI without hard-coded machine-specific paths | CMAKE-10 | The dependency discovery model is reproducible across clean Windows and Linux setups |

## Phase 2 - Native App Compile Path

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-20 | done | Add the root native CMake configure/build entrypoint and create the host-native app target that replaces the current PlatformIO `native_app` build | CMAKE-10, CMAKE-11, CMAKE-12, CMAKE-13 | A clean CMake configure and build produces the native app binary on supported Windows and Linux hosts |
| CMAKE-21 | done | Model generated compile-time inputs in CMake when the native app build cannot succeed without them | CMAKE-20 | The native app target builds without depending on hidden PlatformIO-only generation steps |
| CMAKE-22 | deferred | Define the canonical native app run command and working-directory contract for CLI or editor use | CMAKE-20, CMAKE-21 | This work is intentionally outside the compile-only backlog scope |
| CMAKE-23 | todo | Verify that the native app build remains independent from embedded-only packaging concerns such as LittleFS images and firmware upload | CMAKE-20 | The CMake native app path contains no accidental firmware-target coupling |

## Phase 3 - Native Test Compile Path

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-30 | done | Add the native test target set in CMake and replace PlatformIO-native test compilation with CMake-managed test binaries | CMAKE-10, CMAKE-11, CMAKE-12, CMAKE-13 | Native tests compile through CMake on Windows and Linux |
| CMAKE-31 | done | Define the minimal CMake-side test target wiring needed so the native test code compiles and can be optionally executed for validation | CMAKE-30 | The native test target graph is coherent and CMake can build it without `pio test` owning compilation |
| CMAKE-32 | todo | Preserve any current native-test generated inputs or compile-time assumptions that are required for reliable host-native test compilation | CMAKE-30 | The current native test suite builds from the CMake workflow without hidden PlatformIO compile dependencies |
| CMAKE-33 | deferred | Decide how granular test selection maps from the current PlatformIO workflow to CMake-native execution for local developer iteration | CMAKE-31 | This work is intentionally outside the compile-only backlog scope |

## Phase 4 - Tooling Follow-On Work (Compile-adjacent)

This phase tightens the backlog scope to three practical, compile-adjacent tasks that clean up the external tooling while keeping the primary outcome focused on a working backend build.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-40 | done | Regenerate module includes: `tools/gen_module_list.py` is invoked as a build-time `add_custom_command` in CMake, tracking `modules.json` and all `module.json` files; generated headers land under `${CMAKE_BINARY_DIR}/generated/<target>/module/ModuleRegistry.h` and are wired into each target via `target_include_directories` automatically | CMAKE-20 | Done: incremental build-time generation is in place; configure-time (`execute_process`) was explicitly chosen against because it loses incremental tracking |
| CMAKE-41 | done | Export the generated HTTP/OpenAPI document from a running native app instance and persist it to `web/build-generated/http-openapi.json` for downstream frontend codegen | CMAKE-20, CMAKE-30 | Done: `tools/export_runtime_openapi.py` fetches `/api/openapi.json` from a running native app (default `http://localhost:6402`) and writes it to `web/build-generated/http-openapi.json`; consumable by `gen_web_http_api.py --input` |
| CMAKE-42 | done | Frontend dev: run Vite in watch mode and point it at a configurable API host; add lightweight frontend updates so `npm run dev:native` can target the running native app or a proxy | CMAKE-41 | Done: `vite.config.ts` reads `LUMALINK_API_BASE` to configure proxy targets; `run_web_vite.py` accepts `--api-base` and runs a true Vite dev server when provided (rather than the watch-build path); `package.json` exposes `dev:native` / `predev:native` scripts targeting `localhost:6402` |

Notes:
- These tasks intentionally avoid wholesale editor/launch rewrites; they focus on making developer workflows reproducible and fast without replacing PlatformIO for embedded work.
- Each task should include a one-command developer convenience script that is safe to run on a clean checkout (documented under `tools/`).

## Phase 5 - CI, Documentation, And Transition Rules

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-50 | todo | Update the build-system documentation so it clearly distinguishes the compile-only CMake backend path from the still-active PlatformIO-native tooling workflow | CMAKE-20, CMAKE-30 | `docs/vision-plan/09-build-system.md` and any related usage docs describe the limited compile-only scope accurately |
| CMAKE-51 | deferred | Define the transition rule for existing scripts and tasks that still shell out to PlatformIO-native commands | CMAKE-22, CMAKE-31, CMAKE-40 | This work is intentionally outside the compile-only backlog scope |
| CMAKE-52 | todo | Add or update CI coverage for native configure and build on Windows and Linux using the supported CMake workflows | CMAKE-20, CMAKE-30 | CI validates the new native backend build graph on both host platforms |
| CMAKE-53 | deferred | Decide when PlatformIO-native host environments can be marked deprecated after the CMake workflow is proven stable | CMAKE-50, CMAKE-52 | This work is intentionally outside the compile-only backlog scope |

## Phase 6 - Validation And Exit Criteria

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-60 | todo | Validate a clean Windows native setup using MSVC from clone to configure and build | CMAKE-20, CMAKE-50 | The Windows-native backend compile path is reproducible without undocumented manual fixes |
| CMAKE-61 | todo | Validate a clean Linux native setup using GCC from clone to configure and build | CMAKE-30, CMAKE-50 | The Linux-native backend compile path is reproducible without undocumented manual fixes |
| CMAKE-62 | todo | Audit the repo for stale PlatformIO-native assumptions that still block backend compilation in docs or build inputs | CMAKE-50 | Remaining PlatformIO references are either compile-relevant or intentionally left alone as tooling follow-on work |
| CMAKE-63 | todo | Define the criteria for considering the backend-native CMake compile migration complete while tooling remains on PlatformIO | CMAKE-60, CMAKE-61, CMAKE-62 | The backlog states the exact configure, build, validation, and documentation conditions that close this compile-only migration |

## Sequencing Notes

- Start by inventorying the real native behavior currently hidden inside PlatformIO before writing `CMakeLists.txt` files.
- Keep the migration native-only; any task that drifts into Pico, upload, or filesystem-image work should move to a separate backlog.
- Favor one shared target structure with host-specific compiler conditionals instead of separate Windows and Linux native build graphs.
- Treat compile correctness as the primary backlog outcome.
- Do not expand this backlog into tasks, run tooling, or debug tooling unless the build cannot be made to compile without a narrowly scoped supporting change.
- Do not remove PlatformIO-native host workflows as part of this backlog.

## Source References

- `pio/env_native_app.ini`
- `pio/env_native_tests.ini`
- `platformio.ini`
- `docs/vision-plan/09-build-system.md`
- `docs/vision-plan/01-project-structure.md`
- `src/LumaLinkBuild.h`
- `tools/run_native_app.py`
- `tools/run_native_test_binary.py`
- `tools/native_prepare_data.py`
- `tools/native_build_guard.py`
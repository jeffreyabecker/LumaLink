# Native CMake Build And Debug Migration Backlog

Purpose: define and sequence the work required to move the host-native build and debug workflow from PlatformIO to CMake, using MSVC for Windows native builds and GCC for Linux native builds, while explicitly leaving embedded firmware targets out of scope for this migration.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: not started.

The repo still treats PlatformIO as the active build entrypoint for both firmware and host-native workflows. The native app and native test environments are defined in `pio/env_native_app.ini` and `pio/env_native_tests.ini`, and developer-facing tasks still route through `pio run` and `pio test`.

The migration starting point is stronger than before because the external dependencies that matter most to the host-native build now support CMake directly:

- LumaWave
- `lumalink::http`
- `lumalink::platform`
- `lumalink::json`

That means this backlog can focus on adopting CMake as the first-class native build system instead of first having to add CMake support to upstream dependencies.

## Design Intent

This backlog defines a native-only build-system migration with these target outcomes:

- Windows native builds compile through CMake with the MSVC toolchain
- Linux native builds compile through CMake with GCC
- native app execution, native tests, and native debugging no longer depend on PlatformIO
- the project keeps one clear set of native compile definitions, include paths, and dependency wiring across both host platforms
- embedded firmware builds remain on PlatformIO until a later, separate migration backlog exists

The migration is not just about producing binaries. It also needs to replace the surrounding developer workflow that PlatformIO currently provides for host-native work:

- configure and build entrypoints
- test execution
- debugger launch configuration
- generated inputs and pre-build steps required by the native app
- editor tasks and documentation

## Scope

- Native app builds on Windows and Linux
- Native test builds on Windows and Linux
- CMake dependency integration for in-repo code and CMake-capable external dependencies
- VS Code build, run, and debug workflow for native development
- Documentation updates needed to make CMake the canonical native path

## Non-Goals

- Do not migrate Pico 2 W or any embedded firmware target to CMake in this backlog
- Do not replace PlatformIO for upload, LittleFS image generation, or embedded debug workflows
- Do not redesign runtime architecture, module ownership, or application state boundaries as part of the build migration
- Do not introduce a second native toolchain per host platform unless a later need is proven
- Do not block ongoing embedded work on the outcome of this migration

## Architectural Rules

- Treat CMake as the canonical build graph for host-native targets only.
- Preserve the existing platform and entry macro model from `src/LumaLinkBuild.h`; the migration should move those definitions, not reinterpret them.
- Keep native dependency imports aligned with the canonical packages: `lumalink::http`, `lumalink::platform`, `lumalink::json`, and LumaWave.
- Do not add compatibility alias packages or duplicate dependency surfaces just to ease the migration.
- Keep PlatformIO available for embedded builds during and after this backlog unless a later decision explicitly removes it.
- Prefer one shared native CMake structure that parameterizes platform differences rather than separate build systems per OS.

## Work Phases

## Phase 0 - Native Build Inventory And Target Definition

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-00 | todo | Inventory everything the current PlatformIO native environments provide: compile definitions, include paths, source selection, test wiring, and any pre-build or runtime-prep scripts | none | A written migration inventory exists and captures the complete behavior currently supplied by `env_native_app` and `env_native_tests` |
| CMAKE-01 | todo | Define the canonical native CMake target set: app target, test target, shared native support targets, and any generated-input targets | CMAKE-00 | The backlog and follow-on implementation have one stable native target model instead of ad-hoc per-platform target definitions |
| CMAKE-02 | todo | Decide the minimum supported generators and workflows per OS, including whether Windows uses Visual Studio generator, Ninja with MSVC, or both | CMAKE-01 | The native developer workflow documents one supported path on Windows and one supported path on Linux, with any optional alternatives explicitly marked non-canonical |

## Phase 1 - Dependency And Toolchain Wiring

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-10 | todo | Define how the root CMake project discovers and links LumaWave, `lumalink::http`, `lumalink::platform`, and `lumalink::json` across Windows and Linux | CMAKE-01 | The dependency strategy is documented and implementation-ready without relying on PlatformIO `lib_deps` |
| CMAKE-11 | todo | Define canonical compiler features, warning levels, exception/RTTI policy, include roots, and shared compile definitions for native CMake builds | CMAKE-00, CMAKE-01 | Native CMake builds reproduce the intended C++23 and compile-flag policy on both host platforms |
| CMAKE-12 | todo | Map the current PlatformIO-native macros to CMake target compile definitions without introducing compatibility-only macro layers | CMAKE-11 | Native app and native test targets emit the same `LUMALINK_PLATFORM_*`, `LUMALINK_ENTRY_*`, and related native compile flags expected by the codebase |
| CMAKE-13 | todo | Decide how third-party and local dependency locations are provided to CMake in developer environments and CI without hard-coded machine-specific paths | CMAKE-10 | The dependency discovery model is reproducible across clean Windows and Linux setups |

## Phase 2 - Native App Build And Run Workflow

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-20 | todo | Add the root native CMake configure/build entrypoint and create the host-native app target that replaces the current PlatformIO `native_app` build | CMAKE-10, CMAKE-11, CMAKE-12, CMAKE-13 | A clean CMake configure and build produces the native app binary on supported Windows and Linux hosts |
| CMAKE-21 | todo | Model required generated or prepared runtime inputs in CMake, including any data staging or script-driven prep currently assumed by the native app workflow | CMAKE-20 | Running the native app from the CMake build tree works without requiring PlatformIO-only preparation steps |
| CMAKE-22 | todo | Define the canonical native app run command and working-directory contract for both direct CLI use and VS Code tasks | CMAKE-20, CMAKE-21 | Developers can start the native app consistently from documented CMake outputs on both platforms |
| CMAKE-23 | todo | Verify that the native app build remains independent from embedded-only packaging concerns such as LittleFS images and firmware upload | CMAKE-20 | The CMake native app path contains no accidental firmware-target coupling |

## Phase 3 - Native Test Build And Test Execution

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-30 | todo | Add the native test target set in CMake and replace PlatformIO-native test compilation with CMake-managed test binaries | CMAKE-10, CMAKE-11, CMAKE-12, CMAKE-13 | Native tests compile through CMake on Windows and Linux |
| CMAKE-31 | todo | Define how test discovery and execution work under CMake, including whether tests run through CTest, a custom driver, or both | CMAKE-30 | There is one documented and automated way to run the native test suite without `pio test` |
| CMAKE-32 | todo | Preserve any current native-test fixtures, data prep, or environment assumptions that are required for reliable host-native test runs | CMAKE-30 | The current native test suite can run from the CMake workflow without hidden PlatformIO dependencies |
| CMAKE-33 | todo | Decide how granular test selection maps from the current PlatformIO workflow to CMake-native execution for local developer iteration | CMAKE-31 | Developers can target specific native tests or test groups with a documented CMake-native workflow |

## Phase 4 - Debugger And Editor Workflow

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-40 | todo | Define the canonical VS Code task set for configure, build, run, and test using CMake instead of PlatformIO for host-native work | CMAKE-22, CMAKE-31 | VS Code tasks support the primary native workflow without requiring PlatformIO commands |
| CMAKE-41 | todo | Add Windows native debugging with the MSVC debugger and validated launch configuration against the CMake-built app and tests | CMAKE-20, CMAKE-30, CMAKE-40 | A documented VS Code debug configuration can launch and debug the native app and at least one native test target on Windows |
| CMAKE-42 | todo | Add Linux native debugging with GDB and validated launch configuration against the CMake-built app and tests | CMAKE-20, CMAKE-30, CMAKE-40 | A documented VS Code debug configuration can launch and debug the native app and at least one native test target on Linux |
| CMAKE-43 | todo | Decide whether to adopt CMake Tools as the canonical editor integration or to use plain tasks plus launch configurations | CMAKE-40 | The repo documents one primary VS Code integration model and avoids split-brain editor guidance |

## Phase 5 - CI, Documentation, And Transition Rules

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-50 | todo | Update the build-system documentation so CMake is the source of truth for native workflows and PlatformIO is clearly documented as embedded-only for now | CMAKE-20, CMAKE-30, CMAKE-40 | `docs/vision-plan/09-build-system.md` and any related usage docs describe the native workflow through CMake |
| CMAKE-51 | todo | Define the transition rule for existing scripts and tasks that still shell out to PlatformIO-native commands | CMAKE-22, CMAKE-31, CMAKE-40 | The repo documents which PlatformIO-native entrypoints are removed, wrapped, or kept temporarily during the migration |
| CMAKE-52 | todo | Add or update CI coverage for native configure, build, and test on Windows and Linux using the supported CMake workflows | CMAKE-20, CMAKE-30, CMAKE-31 | CI validates the new native build graph on both host platforms |
| CMAKE-53 | todo | Decide when PlatformIO-native host environments can be marked deprecated after the CMake workflow is proven stable | CMAKE-50, CMAKE-52 | A documented deprecation checkpoint exists, with explicit exit criteria rather than an implicit cutover |

## Phase 6 - Validation And Exit Criteria

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CMAKE-60 | todo | Validate a clean Windows native setup using MSVC from clone to configure, build, run, test, and debug | CMAKE-41, CMAKE-50 | The Windows-native workflow is reproducible without undocumented manual fixes |
| CMAKE-61 | todo | Validate a clean Linux native setup using GCC from clone to configure, build, run, test, and debug | CMAKE-42, CMAKE-50 | The Linux-native workflow is reproducible without undocumented manual fixes |
| CMAKE-62 | todo | Audit the repo for stale PlatformIO-native assumptions in docs, tasks, helper scripts, and contributor guidance | CMAKE-50, CMAKE-53 | The remaining PlatformIO references are intentionally embedded-only or explicitly transitional |
| CMAKE-63 | todo | Define the criteria for considering the native CMake migration complete while embedded builds remain on PlatformIO | CMAKE-60, CMAKE-61, CMAKE-62 | The backlog states the exact build, test, debug, documentation, and CI conditions that close this migration |

## Sequencing Notes

- Start by inventorying the real native behavior currently hidden inside PlatformIO before writing `CMakeLists.txt` files.
- Keep the migration native-only; any task that drifts into Pico, upload, or filesystem-image work should move to a separate backlog.
- Favor one shared target structure with host-specific compiler conditionals instead of separate Windows and Linux native build graphs.
- Treat debug support as a first-class migration requirement, not a follow-up convenience task.
- Do not remove PlatformIO-native host workflows until CMake-native run, test, and debug paths are validated on both supported operating systems.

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
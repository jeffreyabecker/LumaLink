# Module Consolidation Backlog

Purpose: reorganize the codebase to push scene management, rendering service, effect-catalog routes, effect/palette registries, and preset concerns out of `src/kernel/` and the http module into proper module boundaries under `effects_core` and a new `presets` module, leaving the http module as HTTP infrastructure only and `App` knowing only about interfaces.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Background

## Implementation Notes

- 2026-04-11: MCR-01 include inventory captured. Current repo callsites referencing the Phase 6 move targets are:
	- `src/App.h`
	- `src/kernel/PresetValueStore.cpp`
	- `src/kernel/SceneApplicationService.cpp`
	- `src/kernel/SceneExpressionParser.cpp`
	- `src/kernel/SceneExpressionEvaluator.cpp`
	- `src/kernel/SceneExpressionEvaluator.h`
	- `src/kernel/SceneApplicationService.h`
	- `src/kernel/SceneJsonSpecs.h`
	- `src/kernel/SceneManager.cpp`
	- `modules/http/firmware/Module.cpp`
	- `modules/http/firmware/CatalogController.cpp`
	- `modules/http/firmware/PresetController.h`
	- `modules/http/firmware/PresetController.cpp`
	- `modules/http/firmware/RenderingController.h`
	- `modules/http/firmware/RenderingController.cpp`
	- `modules/http/firmware/SceneController.h`
	- `modules/http/firmware/SceneController.cpp`
	- `modules/http/firmware/RenderingService.cpp`
	- `test/test_native/test_a2_preset_value_store.cpp`
	- `test/test_native/test_a3_phase1_json_specs.cpp`
	- `test/test_native/test_a3_phase3_json_specs.cpp`
	- `test/test_native/test_a3_phase4_scene_json_specs.cpp`
	- `test/test_native/test_a5_scene_expression.cpp`
	- `test/test_native/test_a5_scene_manager.cpp`
- 2026-04-11: Baseline native verification passed after forcing a fresh native test build. Verified commands: `cmake --build --preset windows-msvc-debug --target lumalink_native_tests` and `ctest --preset windows-msvc-debug`.

The http module currently owns substantial domain logic that has nothing to do with HTTP infrastructure:
- Scene CRUD controllers plus scene-domain types that bridge rendering and expression evaluation
- Rendering and catalog HTTP controllers plus a `RenderingService` application-layer shim
- Preset store and its HTTP controller

Meanwhile, domain services live in `src/kernel/`, which is the shared firmware core meant for cross-cutting infrastructure:
- `SceneManager`, `SceneExpressionParser`, `SceneExpressionEvaluator`, `SceneApplicationService`, `SceneJsonSpecs`
- `PresetValueStore`
- `EffectManager` and `PaletteCatalogStore`

The effect and palette registries are effects-level concerns. `EffectManager` already implements `IFindEffectRegistrations` and `PaletteCatalogStore` already implements `ICreatePalettes`. These interfaces exist in `src/kernel/` and `RenderPipeline` already consumes them — but `App` currently passes concrete `EffectManager` and `PaletteCatalogStore` instances at construction time, before any module has run. The goal is that `App` holds only lightweight default stub implementations (`DefaultEffectRegistrationProvider`, `DefaultPaletteCreator`) and the `effects_core` module replaces them with the real implementations in the `ServiceRegistry` during `configure()`. `RenderPipeline` construction is then deferred until just before the render task starts so it resolves the active implementations from the registry.

### Target file layout

#### `modules/http/firmware/` — HTTP infrastructure only
```
Common.cpp / Common.h
Module.cpp / Module.h
OpenApiBuilder.h
SystemController.cpp / SystemController.h
```

#### `modules/effects_core/firmware/` — Effect and palette registry ownership
```
EffectManager.cpp / EffectManager.h         (from src/kernel/)
PaletteCatalogStore.cpp / PaletteCatalogStore.h (from src/kernel/)
```

#### `modules/effects_core/firmware/scenes/` — Scene domain
```
SceneApplicationService.cpp / SceneApplicationService.h   (from src/kernel/)
SceneExpressionEvaluator.cpp / SceneExpressionEvaluator.h (from src/kernel/)
SceneExpressionParser.cpp / SceneExpressionParser.h       (from src/kernel/)
SceneJsonSpecs.h                                          (from src/kernel/)
SceneManager.cpp / SceneManager.h                         (from src/kernel/)
```

#### `modules/effects_core/firmware/api/` — HTTP route handlers for rendering/effects/scene domain
```
CatalogController.cpp / CatalogController.h   (from modules/http/firmware/)
RenderingController.cpp / RenderingController.h (from modules/http/firmware/)
RenderingService.cpp / RenderingService.h     (from modules/http/firmware/)
SceneController.cpp / SceneController.h       (from modules/http/firmware/)
```

#### `modules/presets/firmware/` — New module
```
PresetValueStore.cpp / PresetValueStore.h     (from src/kernel/)
PresetController.cpp / PresetController.h     (from modules/http/firmware/)
PresetsModule.cpp / PresetsModule.h           (new entry point)
```

### Key technical constraints

- The current CMake glob `modules/*/firmware/*.cpp` only captures one level deep. Adding files in `firmware/api/` or `firmware/scenes/` requires updating the glob and include-dir logic or the new sources will be silently excluded from the build.
- `effects_core` will need to register HTTP routes, so its `module.json` must declare a dependency on `http` to guarantee initialization order.
- `RenderingManager::bindEffectManager` currently takes `const EffectManager&` — it must be widened to `const IFindEffectRegistrations&` so the interface can be bound without a concrete `EffectManager` in scope.
- `RenderPipeline` already accepts `IFindEffectRegistrations*` and `ICreatePalettes*`, but it is currently constructed in `App`'s member initializer list before any module runs. It must be changed to a `std::optional<RenderPipeline>` (or equivalent) initialized in `App::start()` just before `tasks_.startAll()`, resolving the interface pointers from `ServiceRegistry` at that point.
- `App` retains `DefaultEffectRegistrationProvider` and `DefaultPaletteCreator` as member stubs (defined in `kernel/IFindEffectRegistrations.h` and `kernel/ICreatePalettes.h`). These are published to `ServiceRegistry` during `App::setUp()` as a safe baseline. `effects_core` overrides them with the real `EffectManager` and `PaletteCatalogStore` implementations during its `configure()` step.
- `ServiceRegistry` needs interface-typed tags (`IFindEffectRegistrationsServiceTag`, `ICreatePalettesServiceTag`) so modules can look up and override these without depending on the concrete types.

## Goals

- Remove domain-specific services from `src/kernel/`
- Slim the http module to HTTP infrastructure only
- Make `effects_core` the owner of `EffectManager`, `PaletteCatalogStore`, scene management, expression evaluation, and rendering HTTP routes
- `App` depends only on `IFindEffectRegistrations` and `ICreatePalettes` interfaces, not on concrete effect/palette types
- Introduce a standalone `presets` module
- Keep the native build compiling and all existing tests passing throughout each phase

## Non-Goals

- Changing runtime behavior, HTTP route paths, or any public API contracts
- Introducing new features or new HTTP endpoints
- Renaming types, member names, or namespaces

---

## Phase 0 — Baseline Audit

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-00 | done | Verify the current build is clean and all native tests pass before any moves begin | none | `cmake --build --preset windows-msvc-debug --target lumalink_native_tests` exits 0; `ctest --preset windows-msvc-debug` exits 0 with all tests passing |
| MCR-01 | done | Enumerate all translation units that `#include` any of: `kernel/Scene*.h`, `kernel/PresetValueStore.h`, `modules/http/firmware/CatalogController.h`, `modules/http/firmware/RenderingController.h`, `modules/http/firmware/RenderingService.h`, `modules/http/firmware/SceneController.h`, `modules/http/firmware/PresetController.h` | MCR-00 | A complete callsite list is captured and drives the include-path change manifest for Phase 6 |

---

## Phase 1 — CMake Build System

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-10 | done | Expand `PICOLED_MODULE_SOURCES` in `CMakeLists.txt` to also capture `.cpp` files one level below each module's `firmware/` directory (i.e. `modules/*/firmware/**/*.cpp` or two-level globs covering `firmware/api/` and `firmware/scenes/`) | MCR-00 | The build picks up `.cpp` files from `firmware/` subdirectories; verified by the native test target rebuilding cleanly with recursive module discovery enabled |
| MCR-11 | done | Update `PICOLED_MODULE_INCLUDE_DIRS` to add immediate subdirectories of each module `firmware/` directory (e.g. `modules/effects_core/firmware/api`, `modules/effects_core/firmware/scenes`) as include paths, or make them reachable via the parent `firmware/` dir with a relative subdirectory prefix | MCR-10 | Files in `firmware/api/` and `firmware/scenes/` can be included as `api/CatalogController.h` and `scenes/SceneManager.h` respectively; no additional manual include-dir additions are needed for the presets module |

---

## Phase 2 — Presets Module

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-20 | done | Create `modules/presets/` directory and `module.json` declaring the new module with `http` as a dependency; add the module entry to `modules.json` | MCR-11 | `module.json` validates against `docs/schemas/module.schema.json`; `modules.json` includes the new entry |
| MCR-21 | done | Move `src/kernel/PresetValueStore.h` and `src/kernel/PresetValueStore.cpp` to `modules/presets/firmware/`; update internal `#include` paths | MCR-20 | Files are present at the new path, originals removed, namespace and type names unchanged, files compile in isolation |
| MCR-22 | done | Move `modules/http/firmware/PresetController.h` and `modules/http/firmware/PresetController.cpp` to `modules/presets/firmware/`; update `#include` paths (including references to `modules/http/firmware/Common.h` and `modules/http/firmware/OpenApiBuilder.h`) | MCR-21 | Files are present at the new path; originals removed from `modules/http/firmware/`; header references remain valid |
| MCR-23 | done | Author `modules/presets/firmware/PresetsModule.h` and `PresetsModule.cpp` as the module entry point; wire `PresetController` route registration in the `configure` lifecycle step using the HTTP service from `ServiceRegistry`; declare the module class in `module.json` | MCR-22 | Module compiles; route registration matches the behavior previously performed in `modules/http/firmware/Module.cpp` |

---

## Phase 3 — Kernel Interface Narrowing

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-30 | done | Narrow `SceneApplicationService` constructor to accept `const IFindEffectRegistrations&` instead of `const EffectManager&`; update `SceneApplicationService.h` include from `kernel/EffectManager.h` to `kernel/IFindEffectRegistrations.h`; update the member type and all internal callsites in `.cpp` accordingly | MCR-00 | `SceneApplicationService` no longer references `EffectManager` directly; `EffectManager` (which implements `IFindEffectRegistrations`) still satisfies the constructor at the call site in `App.cpp` without any change there |
| MCR-31 | done | Widen `RenderingManager::bindEffectManager` to accept `const IFindEffectRegistrations&` instead of `const EffectManager&`; update the stored member type and all internal usages in `RenderingManager.cpp` | MCR-00 | `RenderingManager` no longer includes or references `EffectManager` directly; `App.cpp`'s `renderingManager_.bindEffectManager(effectManager_)` call still compiles unchanged because `EffectManager` implements the interface |

---

## Phase 3b — effects_core: Effect and Palette Service Ownership

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-33 | done | Add `IFindEffectRegistrationsServiceTag` and `ICreatePalettesServiceTag` constants to `ServiceRegistry`; these are the canonical tags modules and `App` use to publish and look up these interfaces | MCR-00 | Two new tag constants exist in `ServiceRegistry.h`; forward declarations for `IFindEffectRegistrations` and `ICreatePalettes` are present in `ServiceRegistry.h` |
| MCR-34 | done | Move `src/kernel/EffectManager.h/.cpp` and `src/kernel/PaletteCatalogStore.h/.cpp` to `modules/effects_core/firmware/`; update all internal includes within those files | MCR-11, MCR-31 | Files present at new path; originals removed from `src/kernel/`; files compile in isolation |
| MCR-35 | done | In `EffectsCoreModule::configure()`, construct and own `EffectManager` and `PaletteCatalogStore` as module members; call `begin()` on each; bind `EffectManager` to `RenderingManager` via `bindEffectManager()`; publish both to `ServiceRegistry` under `IFindEffectRegistrationsServiceTag` and `ICreatePalettesServiceTag` | MCR-34, MCR-33 | `effects_core` publishes real implementations, overriding the defaults `App` registered earlier; `EffectsCoreModule` is the sole owner of these objects |
| MCR-36 | done | In `App`, replace `EffectManager effectManager_` with `DefaultEffectRegistrationProvider effectRegistrations_` and `PaletteCatalogStore paletteManager_` with `DefaultPaletteCreator paletteCreator_`; remove the `begin()` calls for these in `App::setUp()`; update `App::refreshServices()` to publish the defaults under `IFindEffectRegistrationsServiceTag` and `ICreatePalettesServiceTag`; remove the old `EffectManagerServiceTag` and `PaletteCatalogStoreServiceTag` publications | MCR-33 | `App` no longer includes `kernel/EffectManager.h` or `kernel/PaletteCatalogStore.h`; the build still passes |
| MCR-37 | done | Defer `RenderPipeline` construction: change `renderPipeline_` in `App` from a direct member to `std::optional<RenderPipeline>`; in `App::start()`, just before `tasks_.startAll()`, resolve `IFindEffectRegistrations*` and `ICreatePalettes*` from `ServiceRegistry` and emplace `renderPipeline_` with those resolved pointers | MCR-35, MCR-36 | `RenderPipeline` is constructed after all modules have run `configure()` and published their real implementations; the render task loop accesses `renderPipeline_` through the optional |

---

## Phase 3c — Hardware Inventory Registration Contributions

**Goal:** keep `HardwareManager` app-owned as the aggregate runtime hardware inventory service, but stop treating it as the owner of every hardware-specific declaration. Instead, hardware-capable modules should register the resource pools, fixed reservations, and other hardware inventory they make available into the existing `HardwareManager`. `SystemControlService` continues to read the shared aggregate service; no ownership transfer out of `App` is required for this phase.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-38 | todo | Add explicit contribution APIs to `HardwareManager` for module-provided hardware inventory, such as registering resource pools and fixed reservations after `begin()`; keep `allocate()` / `release()` as the dynamic claim path over that aggregate inventory | MCR-00 | `HardwareManager` remains app-owned, but no longer requires all hardware inventory to be hardcoded in `begin()` or `reservePlatformResources()` |
| MCR-39 | todo | Refactor hardcoded platform reservation logic out of `HardwareManager` where practical so hardware-capable modules or platform seams register their own fixed reservations through the new contribution API | MCR-38 | Platform or module-owned reservations are contributed through `HardwareManager` registration methods instead of being embedded directly in `HardwareManager.cpp` |
| MCR-3A | todo | Update `OutputsModule` and any other hardware-capable module seams to register the hardware resources or reservations they make available with the app-owned `HardwareManager` during module lifecycle setup | MCR-39 | Module lifecycle code contributes hardware inventory into `HardwareManager` without taking ownership of the service itself |
| MCR-3B | todo | Keep `App` as the owner and publisher of `HardwareManager`, but update startup wiring and service documentation so diagnostics and system-control consumers clearly depend on module-contributed inventory in that shared aggregate | MCR-3A | `App` still owns `HardwareManager`; `SystemControlService` constructor stays direct unless later work proves a decoupling need; the resulting design is documented in backlog wording and validated by hardware diagnostics behavior |

---

## Phase 4 — effects_core: Scene Domain

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-44 | done | Create `modules/effects_core/firmware/scenes/` and move `SceneManager.h/.cpp`, `SceneExpressionParser.h/.cpp`, `SceneExpressionEvaluator.h/.cpp`, `SceneApplicationService.h/.cpp`, and `SceneJsonSpecs.h` from `src/kernel/` to that directory | MCR-11, MCR-30 | All files are present at the new path; originals are removed from `src/kernel/`; type names and namespaces are unchanged |
| MCR-45 | done | Update internal `#include` paths within the moved scene files (e.g. `SceneApplicationService.h` includes `SceneExpressionEvaluator.h`; `SceneJsonSpecs.h` includes `SceneApplicationService.h` and `SceneManager.h`) to resolve correctly from their new location | MCR-44 | The moved scene files compile against each other with no path errors |

---

## Phase 5 — effects_core: API Route Handlers

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-40 | done | Create `modules/effects_core/firmware/api/` and move `CatalogController.h/.cpp`, `RenderingController.h/.cpp`, `RenderingService.h/.cpp`, and `SceneController.h/.cpp` from `modules/http/firmware/` to that directory | MCR-44 | All four file pairs are present at the new path; originals removed from `modules/http/firmware/` |
| MCR-41 | done | Update `#include` paths within the moved API files: references to `modules/http/firmware/Common.h` and `modules/http/firmware/OpenApiBuilder.h` remain valid from the new location; references to `kernel/Scene*.h` and `kernel/RenderingManager.h` update to the new scene/kernel paths | MCR-40 | Moved API files compile against their dependencies with no path errors |
| MCR-42 | done | Integrate moved API route handlers into `EffectsCoreModule`'s `configure` lifecycle step: instantiate `CatalogController`, `RenderingController`, and `SceneController` and register their routes with the HTTP service obtained from `ServiceRegistry` | MCR-41 | Route registration matches the behavior previously performed in `modules/http/firmware/Module.cpp`; no route paths change |

---

## Phase 6 — HTTP Module Trimming

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-50 | done | Remove all references to moved controllers (`CatalogController`, `RenderingController`, `RenderingService`, `SceneController`, `PresetController`) from `modules/http/firmware/Module.cpp` and `Module.h` | MCR-42, MCR-23 | `Module.cpp` and `Module.h` only reference `Common`, `OpenApiBuilder`, and `SystemController`; no moved controller headers remain in `modules/http/firmware/` |
| MCR-51 | done | Remove kernel includes that were only needed to support moved types from `modules/http/firmware/Module.cpp` (e.g. `kernel/SceneManager.h`, `kernel/SceneApplicationService.h`, `kernel/PresetValueStore.h`, `kernel/RenderingManager.h`, `kernel/EffectManager.h`) leaving only those still required for `SystemController` and HTTP infrastructure | MCR-50 | `Module.cpp` kernel includes are limited to infrastructure-level concerns |
| MCR-52 | done | Move the `LUMALINK_ENABLE_HTTP_OPENAPI` macro and `HttpOpenApiEnabled` constexpr out of `src/LumaLinkBuild.h` and into a new header `modules/http/firmware/HttpBuild.h`; remove them from `LumaLinkBuild.h`; update all `#include "LumaLinkBuild.h"` callsites that reference either symbol to include `modules/http/firmware/HttpBuild.h` instead (or in addition) | MCR-00 | `LumaLinkBuild.h` no longer defines `LUMALINK_ENABLE_HTTP_OPENAPI` or `HttpOpenApiEnabled`; the http module owns both; the build flag remains overrideable via `-DLUMALINK_ENABLE_HTTP_OPENAPI=0` |
| MCR-53 | done | Replace the `#if LUMALINK_ENABLE_HTTP_OPENAPI` preprocessor block in `Module.cpp` with `if constexpr (HttpOpenApiEnabled)`: builder instantiation, `/api/openapi.json` endpoint registration, and the assignment to the local `openApiBuilder` pointer are all inside the constexpr branch; the `openApiBuilder` local is declared as `openapi::OpenApiBuilder* openApiBuilder = nullptr` unconditionally; in each controller's `setup()` method, wrap any calls to `accessor->addPath(...)`, `accessor->addComponent(...)`, or equivalent OpenAPI registration calls in `if constexpr (HttpOpenApiEnabled)` so the code is eliminated at compile time when the flag is off | MCR-52 | When `LUMALINK_ENABLE_HTTP_OPENAPI=0`, the OpenAPI builder is never instantiated, the `/api/openapi.json` route is never registered, and no OpenAPI path or component registration calls appear in the compiled output; when `LUMALINK_ENABLE_HTTP_OPENAPI=1` (default), behavior is unchanged |

---

## Phase 7 — Project-Wide Include Path Updates

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-60 | done | Update all callers identified in MCR-01 that reference `kernel/SceneManager.h`, `kernel/SceneExpressionParser.h`, `kernel/SceneExpressionEvaluator.h`, `kernel/SceneApplicationService.h`, or `kernel/SceneJsonSpecs.h` to use the new `scenes/` paths | MCR-44 | No file in the repo outside `modules/effects_core/firmware/scenes/` references the old `kernel/Scene*.h` include paths |
| MCR-61 | done | Update all callers of `kernel/EffectManager.h` and `kernel/PaletteCatalogStore.h` to use the new paths under `modules/effects_core/firmware/` | MCR-34 | No file in the repo references the old `src/kernel/` paths for these types |
| MCR-62 | done | Update all callers of `kernel/PresetValueStore.h` to use the new path under `modules/presets/firmware/` | MCR-21 | No file in the repo references `kernel/PresetValueStore.h` |
| MCR-63 | done | Update `App.h` and `App.cpp` include paths for any remaining moved types; confirm `App` no longer includes any removed `src/kernel/` domain headers | MCR-60, MCR-61, MCR-62 | `App.cpp` compiles with no references to the removed `src/kernel/` domain headers |

---

## Phase 8 — Module Dependency and Initialization Wiring

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-70 | done | Update `modules/effects_core/module.json` to declare a dependency on `http` so that `effects_core` initializes after the HTTP server is available for route registration | MCR-42 | `module.json` validates; the module manager initializes `effects_core` after `http` |
| MCR-71 | done | Review `modules/http/module.json` and remove any dependency entries that only existed to support now-moved controllers | MCR-50 | `http` module.json lists only true infrastructure-level dependencies |
| MCR-72 | todo | Confirm `modules.json` initialization order satisfies the dependency graph: `http` before `effects_core`; `http` before `presets` | MCR-70, MCR-23 | `modules.json` ordering is correct; all three modules start cleanly in the native app |

---

## Phase 9 — Domain Move Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-80 | todo | Native build compiles clean with no warnings or errors after all moves and include-path updates | MCR-63, MCR-71, MCR-72 | `cmake --build --preset windows-msvc-debug --target lumalink_native_tests` exits 0 |
| MCR-81 | todo | All native tests pass without regression | MCR-80 | `ctest --preset windows-msvc-debug` exits 0 with the same pass count as the MCR-00 baseline |
| MCR-82 | todo | Delete any orphaned stub files remaining in `src/kernel/` or `modules/http/firmware/` after the moves | MCR-80 | No scene, effect-registry, palette-registry, or preset domain source files remain in `src/kernel/`; no moved HTTP controllers remain in `modules/http/firmware/` |

---

## Phase 10 — Native Runtime Module

**Goal:** move the native platform entry point and its `ITaskRuntime` / `IRuntimeControlSurface` implementations out of `src/` into a `modules/native_runtime/` directory. This is not a lifecycle-registered module and will have no `module.json`; it is a code-organization unit only. The interfaces (`IRuntimeControlSurface.h`, `RuntimeBootstrap.h`) and the App-internal render queue types (`LockedRenderCommandQueue`) stay in `src/platform/native/` because `App` depends on them at construction time via its member declarations.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-90 | todo | Create `modules/native_runtime/firmware/` directory; update the CMake native build target to add `modules/native_runtime/firmware/` as a source directory and include path so files placed there are compiled into `lumalink_native_app` and `lumalink_native_tests` | MCR-80 | An empty `.cpp` placed in `modules/native_runtime/firmware/` is picked up by the native build without manual per-file edits to CMakeLists.txt |
| MCR-91 | todo | Move `src/platform/native/NativeTaskRuntime.h` and `NativeTaskRuntime.cpp` to `modules/native_runtime/firmware/`; update any `#include "platform/native/NativeTaskRuntime.h"` references to the new path | MCR-90 | `NativeTaskRuntime` compiles from its new location; no references to the old path remain |
| MCR-92 | todo | Move `src/platform/native/NativeRuntimeHost.h` and `NativeRuntimeHost.cpp` to `modules/native_runtime/firmware/`; update the include in `main_native.cpp` | MCR-91 | `NativeRuntimeHost` compiles from its new location; `main_native.cpp` resolves it via the new path |
| MCR-93 | todo | Move `src/platform/native/NativeRuntimeBootstrap.cpp` to `modules/native_runtime/firmware/`; the existing `#include "platform/RuntimeBootstrap.h"` path remains valid because `src/platform/RuntimeBootstrap.h` stays in place | MCR-90 | File compiles at new path with no include errors; `src/platform/native/` no longer contains `NativeRuntimeBootstrap.cpp` |
| MCR-94 | todo | Move `src/main_native.cpp` to `modules/native_runtime/main_native.cpp`; update CMakeLists.txt to reference the new path for the native entry point source | MCR-92, MCR-93 | Native app and test builds link successfully with the entry point at its new location; `src/main_native.cpp` is removed |

---

## Phase 11 — Arduino Runtime Module

**Goal:** move the Arduino/FreeRTOS entry point and its `ITaskRuntime` implementation out of `src/` into a `modules/arduino_runtime/` directory, also a code-organization unit only. The `FreeRTOSRenderCommandQueue.h` stays in `src/platform/arduino/` because it is included directly in `App.h` for the `renderCommandQueue_` member.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MCR-95 | todo | Create `modules/arduino_runtime/firmware/`; update the PlatformIO build (`platformio.ini` `build_src_filter` or `build_flags`) to include `modules/arduino_runtime/firmware/` as a source directory so files placed there are compiled into Arduino firmware builds | MCR-80 | A trivial `.cpp` placed in `modules/arduino_runtime/firmware/` is compiled by `pio run` without manual per-file edits |
| MCR-96 | todo | Move `src/platform/arduino/FreeRTOSTaskRuntime.h` and `FreeRTOSTaskRuntime.cpp` to `modules/arduino_runtime/firmware/`; update any include references to the new path | MCR-95 | `FreeRTOSTaskRuntime` compiles from its new location; no references to the old path remain in `src/` |
| MCR-97 | todo | Move `src/platform/arduino/ArduinoBoardIndicator.h` and `ArduinoBoardIndicator.cpp` to `modules/arduino_runtime/firmware/`; update include references | MCR-95 | Files compile at new path; `src/platform/arduino/` no longer contains these files |
| MCR-98 | todo | Move `src/platform/arduino/ArduinoRuntimeBootstrap.cpp` to `modules/arduino_runtime/firmware/`; the existing `#include "platform/RuntimeBootstrap.h"` reference remains valid | MCR-95 | File compiles at new path; `src/platform/arduino/` no longer contains `ArduinoRuntimeBootstrap.cpp` |
| MCR-99 | todo | Move `src/main_arduino.cpp` to `modules/arduino_runtime/main_arduino.cpp`; update `platformio.ini` so the Arduino entry point (`setup()` / `loop()`) is compiled from its new location | MCR-96, MCR-97, MCR-98 | Arduino firmware builds cleanly with the entry point at its new location; `src/main_arduino.cpp` is removed |

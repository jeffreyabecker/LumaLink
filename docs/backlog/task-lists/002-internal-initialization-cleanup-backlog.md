# LumaLink Internal Initialization Cleanup Backlog

Purpose: remove the legacy public `begin()/ready()` lifecycle pattern from app-owned managers and stores, replace it with owner-internal `ensureInitialized()` only where a class has real one-time initialization behavior, and eliminate no-op readiness gates that force callers and tests to coordinate state the owner should manage itself.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/02-coding-guidelines.md`
- `docs/usage/app-state-ownership.md`
- `src/App.cpp`
- `src/HardwareManager.h`
- `src/RenderingManager.h`
- `modules/effects_core/firmware/PaletteCatalogStore.h`
- `modules/effects_core/firmware/scenes/SceneManager.h`
- `modules/presets/firmware/PresetValueStore.h`

## Problem Statement

The current runtime still exposes a legacy public `begin()/ready()` pattern on several app-owned service and store types.

That pattern creates three kinds of problems:

- callers such as `App::setUp()` and `EffectsCoreModule::configure()` have to coordinate owner readiness manually instead of asking the owner to do its work when needed
- tests are forced to perform boilerplate lifecycle steps that are unrelated to the behavior they are actually validating
- several classes expose lifecycle state even when `begin()` does little or nothing beyond flipping `initialized_`

The current owners are not all the same:

- `HardwareManager` has real one-time initialization behavior: it resets allocation state, reserves platform resources, and recomputes availability
- `RenderingManager` has real one-time initialization behavior: it loads persisted output, segment, and render-state documents, normalizes configured segments, and may publish the full render snapshot once dependencies are bound
- `SceneManager` does not currently perform meaningful one-time setup; `begin()` only flips `initialized_`
- `PaletteCatalogStore` does not currently perform meaningful one-time setup; `begin()` only flips `initialized_`
- `PresetValueStore` does not currently perform meaningful one-time setup beyond a null check on `ConfigurationManager`

This means one blanket replacement is not the right answer. The repo needs a deliberate split:

- when a class has real one-time initialization behavior, keep that behavior owner-local behind an idempotent internal `ensureInitialized()`
- when a class does not have real one-time initialization behavior, remove the legacy lifecycle gate entirely instead of renaming it

## Audit Summary

### Public owners that currently expose `begin()/ready()`

- `src/HardwareManager.h`
- `src/RenderingManager.h`
- `modules/effects_core/firmware/scenes/SceneManager.h`
- `modules/effects_core/firmware/PaletteCatalogStore.h`
- `modules/presets/firmware/PresetValueStore.h`

### Known caller-side coordination that should disappear

- `App::setUp()` explicitly calls `hardwareManager_.begin()`, `sceneManager_.begin()`, `presetValueStore_.begin()`, and `renderingManager_.begin()`
- `EffectsCoreModule::configure()` probes `paletteCatalogStore_->ready()` and then calls `begin()` before registering built-in palettes
- native tests for scenes, palettes, and presets explicitly call `begin()` before exercising normal query or mutation behavior

### Current classification of owners

#### Convert to internal `ensureInitialized()`

- `HardwareManager`
- `RenderingManager`

#### Remove lifecycle gating entirely unless new evidence appears during the audit

- `SceneManager`
- `PaletteCatalogStore`
- `PresetValueStore`

## Goals

- Remove public `ready()` checks from app-owned service and store APIs.
- Stop requiring app bootstrap and tests to manually preflight owner readiness.
- Keep real one-time initialization behavior inside the owning class behind an idempotent internal `ensureInitialized()` seam.
- Remove no-op `begin()` implementations rather than preserving them under a new name.
- Update repo guidance so `begin()` is no longer treated as the default convention for every `*Manager` type.

## Non-Goals

- Do not rewrite unrelated module lifecycle concepts such as module `initialize()`, `configure()`, `start()`, or `shutdown()`.
- Do not change external platform or library startup APIs such as serial, filesystem, LED bus, or HTTP-server `begin()` calls that are not part of this app-owned manager pattern.
- Do not use this cleanup as cover for unrelated rendering, scene, preset, or hardware feature changes.
- Do not introduce hidden background initialization threads or cross-core mutation as part of the migration.

## Target Rules

- Public callers should not coordinate owner readiness through `ready()` probes.
- Owners with real one-time setup may keep private initialization state, but initialization must be triggered by normal owner operations through `ensureInitialized()`.
- `ensureInitialized()` must be idempotent and safe to call repeatedly from the owner's public API surface.
- Initialization failure must surface through the operation that needed initialization rather than through a separate readiness handshake.
- Owners that do not cache data, normalize startup state, reserve resources, or publish one-time runtime state should not keep an `initialized_` gate at all.
- Repo guidance should explicitly distinguish true owner initialization from empty lifecycle ceremony.

## Phase 0 - Policy And Audit Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| INIT-00 | todo | Audit every app-owned public `begin()/ready()` pair and confirm whether it represents real initialization or empty lifecycle ceremony | none | The backlog or supporting notes classify each owner as `convert`, `remove`, or `keep explicit for a documented reason` |
| INIT-01 | todo | Define the canonical internal `ensureInitialized()` contract | INIT-00 | The repo has one clear rule for idempotence, failure propagation, dependency preconditions, and retry behavior |
| INIT-02 | todo | Update coding guidance to retire the blanket `*Manager::begin()` convention | INIT-01 | `docs/vision-plan/02-coding-guidelines.md` no longer tells contributors that every manager should expose public `begin()` and `ready()` |

## Phase 1 - Remove No-Op Lifecycle Gates

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| INIT-10 | todo | Remove `begin()/ready()` from `SceneManager` if the audit confirms it has no meaningful one-time setup | INIT-00, INIT-01 | `SceneManager` operations work without caller preflight and no private initialization shim exists unless new real setup work is identified |
| INIT-11 | todo | Remove `begin()/ready()` from `PaletteCatalogStore` if the audit confirms it has no meaningful one-time setup | INIT-00, INIT-01 | Palette registration, lookup, creation, and curation APIs no longer depend on caller-managed readiness |
| INIT-12 | todo | Remove `begin()/ready()` from `PresetValueStore` if the audit confirms it has no meaningful one-time setup | INIT-00, INIT-01 | Preset reads, writes, and listings validate dependencies directly and no longer require a separate lifecycle step |
| INIT-13 | todo | Eliminate leftover `initialized_` flags that only guarded no-op lifecycle methods | INIT-10, INIT-11, INIT-12 | Removed owners no longer retain dead readiness state or readiness-only branches |

## Phase 2 - Convert Real Initialization Owners

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| INIT-20 | todo | Move `HardwareManager` startup behavior behind private `ensureInitialized()` | INIT-01 | Pool registration, allocation, release, and availability queries trigger the required one-time reservation and availability refresh without public `begin()/ready()` |
| INIT-21 | todo | Define `HardwareManager` semantics for pre-initialization pool registration versus first-use initialization | INIT-20 | The class documents and tests whether pools may be registered before first use and how first-use initialization preserves that behavior |
| INIT-22 | todo | Move `RenderingManager` persisted-state load and normalization behind private `ensureInitialized()` | INIT-01 | Render-state queries and mutations can safely trigger initial load and normalization without external `begin()` |
| INIT-23 | todo | Reconcile `RenderingManager` late-bound dependencies with internal initialization | INIT-22 | Binding the effect manager, output factory, and render-command queue remains coherent when initialization occurs before or after those dependencies are attached |
| INIT-24 | todo | Remove public `begin()/ready()` from converted owners after their internal initialization path is complete | INIT-20, INIT-22 | `HardwareManager` and `RenderingManager` expose only behavior-oriented APIs and keep initialization fully internal |

## Phase 3 - Caller And Bootstrap Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| INIT-30 | todo | Remove explicit manager and store `begin()` calls from `App::setUp()` | INIT-10, INIT-12, INIT-24 | `App::setUp()` wires owners and modules without performing lifecycle ceremony for manager readiness |
| INIT-31 | todo | Remove `ready()` probing and `begin()` fallback from `EffectsCoreModule::configure()` | INIT-11 | Built-in palette registration relies on the store's normal API semantics rather than module-managed readiness checks |
| INIT-32 | todo | Audit remaining caller-side readiness checks or begin-style preflight in runtime code and remove them | INIT-30, INIT-31 | The remaining app-owned owner APIs no longer require caller-managed readiness coordination |

## Phase 4 - Test And Contract Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| INIT-40 | todo | Update scene, palette, preset, hardware, and rendering tests to stop calling removed `begin()` methods | INIT-13, INIT-24 | Tests exercise behavior directly and no longer assert lifecycle boilerplate |
| INIT-41 | todo | Add idempotence and first-use initialization coverage for converted owners | INIT-24 | Targeted native tests prove repeated operations do not double-initialize or regress state |
| INIT-42 | todo | Add failure-path coverage for initialization-dependent owners | INIT-24 | Tests cover missing dependency, persistence failure, or late-binding cases that should return stable errors without leaving broken partial state |

## Phase 5 - Documentation And Exit Criteria

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| INIT-50 | todo | Update architectural and ownership notes where they mention manager bootstrap or caller-owned readiness | INIT-30, INIT-31 | Relevant docs describe owner-local initialization instead of external `begin()` choreography |
| INIT-51 | todo | Capture contributor guidance for when a new class should use internal `ensureInitialized()` versus no initialization seam at all | INIT-02, INIT-24 | Future contributors can classify a new owner without reintroducing the old pattern |
| INIT-52 | todo | Define completion criteria for the legacy `begin()/ready()` cleanup | INIT-40, INIT-41, INIT-42, INIT-50, INIT-51 | The backlog states the code, tests, and docs conditions required to consider the pattern removed |

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| DEC-INIT-1 | todo | Should `ensureInitialized()` retry on every call after failure, or should it latch a failure state until a dependency changes? | `RenderingManager` is the most likely place where this matters |
| DEC-INIT-2 | todo | Which query methods, if any, are allowed to trigger initialization side effects? | Avoid forcing `const` queries to mutate state unless the owner truly needs that pattern |
| DEC-INIT-3 | todo | Does `RenderingManager` still need any explicit publish-on-bind behavior once initialization becomes internal? | Queue binding and full-state publication need one coherent rule |

## Sequencing Notes

- Start by removing fake lifecycle gates before converting the owners with real initialization behavior.
- Do not add `ensureInitialized()` to `SceneManager`, `PaletteCatalogStore`, or `PresetValueStore` unless the audit discovers real one-time setup that does not exist today.
- Treat `RenderingManager` as the highest-risk migration because it mixes persisted-state loading, normalization, and runtime publication.
- Keep the caller cleanup and test cleanup in the same phase as the owner migration that makes them possible; do not leave half-migrated `ready()` probes behind.

## Source References

- `src/App.cpp`
- `src/HardwareManager.cpp`
- `src/RenderingManager.cpp`
- `modules/effects_core/firmware/EffectsCoreModule.cpp`
- `modules/effects_core/firmware/PaletteCatalogStore.cpp`
- `modules/effects_core/firmware/scenes/SceneManager.cpp`
- `modules/presets/firmware/PresetValueStore.cpp`
# Backend Test Restoration Backlog

Purpose: catalog and sequence the work required to restore native C++ HTTP controller test coverage that was disabled during the API layer refactor. The commented-out test bodies have been removed; this backlog captures the coverage intent so each test can be re-implemented against the current controller signatures.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Background

Two test files carried disabled (`#if 0`) test suites:

- `test/test_native/test_a9_http_non_rendering.cpp` — 6 tests covering system status, catalog reads, palette and scene CRUD, validation, homepage curation, and persist-reload round-trips.
- `test/test_native/test_a9_http_rendering.cpp` — 7 tests covering segment render-state draft semantics, segment enable, segment state delete, draft apply/discard, and topology-mutation draft invalidation.

All controller methods now accept `HttpRequestContext&` and `RouteParameters&&`; the old direct-call signatures no longer exist. The test fixtures must be rewritten to construct or stub these context objects.

The former split between `RenderingReadController` and `RenderingMutationController` no longer exists; `RenderingController` is a single class backed by `RenderingService`.

Several formerly tested rendering mutation routes (`updateSegmentRenderMode`, `updateSegmentEnabled`, `deleteSegmentState`, `upsertSegmentState`, `applyDraft`, `discardDraft`) have been removed from the controller surface entirely. Tests that cover those workflows need to be either dropped or rewritten against `RenderingService` or `RenderingManager` directly, depending on which layer still owns the behavior.

## Phase 0 - Test Infrastructure

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BTEST-00 | todo | Create a shared test helper that constructs a minimal `HttpRequestContext` and `RouteParameters` suitable for unit-testing controllers without a live HTTP server | none | Non-rendering and rendering test fixtures can invoke controller handler methods through the helper without duplicating boilerplate |

## Phase 1 - Non-Rendering Controller Tests

These map onto `SystemController`, `CatalogController`, and `SceneController`, all of which still expose the operations the old tests validated. The work is purely mechanical: adapt call sites to the new handler signatures.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BTEST-10 | todo | Restore system-status read and brightness-mutation test: `getSystemStatus` returns committed snapshot, `setSystemState` with brightness action round-trips | BTEST-00 | Test passes, exercises `SystemController::getSystemStatus` and `SystemController::setSystemState` through the context-based signatures |
| BTEST-11 | todo | Restore catalog and scene shape tests: effect catalog, palette catalog, stopped-palette CRUD, scene CRUD, built-in lookups, and homepage curation for both palettes and scenes | BTEST-00 | Test passes, covers `CatalogController` and `SceneController` list, get, upsert, remove, and homepage-curation handlers |
| BTEST-12 | todo | Restore palette validation tests: missing palette ID, missing required fields on upsert, non-string homepage IDs, and 404 on missing delete | BTEST-00 | Test passes, covers `CatalogController` error paths |
| BTEST-13 | todo | Restore scene validation tests: missing scene ID, invalid scene body, non-string homepage IDs, missing delete 404, and invalid apply-scene body | BTEST-00 | Test passes, covers `SceneController` error paths |
| BTEST-14 | todo | Restore palette persist-reload test: upsert a stopped palette and homepage order, tear down and reconstruct `App`, verify palette and homepage state survive | BTEST-00 | Test passes, confirms palette persistence round-trip across App restart |
| BTEST-15 | todo | Restore scene persist-reload test: upsert a scene and homepage order, tear down and reconstruct `App`, verify scene and homepage state survive | BTEST-00 | Test passes, confirms scene persistence round-trip across App restart |

## Phase 2 - Rendering Controller Tests (Current Surface)

These cover operations that still exist on `RenderingController` / `RenderingService`.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BTEST-20 | todo | Restore segment-definition mutation + draft-invalidation test: stage a render-mode change, upsert a segment definition, verify the stale draft is discarded and the definition is persisted | BTEST-00 | Test passes, exercises `RenderingController::upsertSegmentDefinition` and verifies draft invalidation through `RenderingManager` |
| BTEST-21 | todo | Restore output-topology mutation + draft-invalidation test: stage a render-mode change, upsert then delete an output, verify draft is discarded and output state is correct | BTEST-00 | Test passes, exercises `RenderingController::upsertOutput` and `RenderingController::deleteOutput` |
| BTEST-22 | todo | Restore segment-definition topology mutation + draft-invalidation test: upsert, update, and delete segment definitions while staged render changes exist, verify draft invalidation at each step | BTEST-00 | Test passes, exercises `RenderingController::upsertSegmentDefinition` and `RenderingController::deleteSegmentDefinition` |

## Phase A - Service Interface Extraction

Controllers currently take concrete service and store references, making it impossible to mock dependencies in controller-level tests. Each service or store that a controller depends on needs an abstract interface (`I*`) so controllers can be tested with lightweight mocks. Only types owned by this codebase are in scope; LumaWave types (`RenderingManager`, `OutputFactory`) are addressed indirectly through the service layer.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BTEST-A0 | todo | Extract `ISystemControlService` abstract interface from `SystemControlService` and update `SystemController` to depend on the interface reference | none | `SystemController` compiles and all existing tests pass; `ISystemControlService` declares the same read and mutation methods as virtual |
| BTEST-A1 | todo | Extract `IRenderingService` abstract interface from `RenderingService` and update `RenderingController` to depend on it | none | `RenderingController` compiles against the interface; existing tests pass |
| BTEST-A2 | todo | Extract `IEffectManager` and `IPaletteCatalogStore` abstract interfaces and update `CatalogController` to depend on them | none | `CatalogController` compiles against the interfaces; existing tests pass |
| BTEST-A3 | todo | Extract `ISceneManager` and `ISceneApplicationService` abstract interfaces and update `SceneController` to depend on them | none | `SceneController` compiles against the interfaces; existing tests pass |
| BTEST-A4 | todo | Extract `IPresetValueStore` abstract interface and update `PresetController` to depend on it | none | `PresetController` compiles against the interface; existing tests pass |

## Phase B - Registration Split

Each controller's `setup()` currently combines route-binding lambdas and OpenAPI documentation in one function. Route binding captures `this`; OpenAPI documentation does not—it can be a static function. Splitting them makes OpenAPI coverage testable without a live server and clarifies the two registration concerns.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BTEST-B0 | todo | Split `SystemController::setup()` into `registerRoutes(WebServerConfig&)` and `static registerOpenApi(OpenApiBuilder&)`; keep a `setup()` convenience overload that calls both | none | Routes and OpenAPI are registered through separate entry points; `registerOpenApi` carries no `this` dependencies and compiles as a static member |
| BTEST-B1 | todo | Same split for `CatalogController` | none | Same criteria as BTEST-B0 |
| BTEST-B2 | todo | Same split for `SceneController` | none | Same criteria as BTEST-B0 |
| BTEST-B3 | todo | Same split for `RenderingController` | none | Same criteria as BTEST-B0 |
| BTEST-B4 | todo | Same split for `PresetController` | none | Same criteria as BTEST-B0 |

## Phase C - Controller Unit Tests with Mocked Services

With abstract interfaces in place and OpenAPI registration separated, controllers can be tested by constructing lightweight mocks and invoking handler methods directly on the controller. Tests focus on handler logic, HTTP status codes, and response shapes using known mock return values—not on JSON parsing edge cases (those are covered at a lower layer).

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BTEST-C0 | todo | Create a shared test helper in `test/support/` that constructs a minimal `HttpRequestContext` and `RouteParameters` from in-process values so handler methods can be invoked without a live HTTP server | BTEST-00 | All controller tests in this phase can call handler methods and inspect the returned `HandlerResult` |
| BTEST-C1 | todo | Create mock implementations in `test/support/` for `ISystemControlService`; write controller unit tests for `SystemController` covering status read, brightness mutation outcome mapping, and hardware read; include a test that invokes `registerOpenApi` and asserts expected operation IDs and schema component names are registered | BTEST-A0, BTEST-B0, BTEST-C0 | Tests pass; each handler outcome (updated, noChange, error) is exercised through the mock; OpenAPI test asserts `getSystemStatus`, `setSystemState`, and `getHardware` operations are registered |
| BTEST-C2 | todo | Create mocks for `IEffectManager` and `IPaletteCatalogStore`; write controller unit tests for `CatalogController` covering effect list, palette catalog list, stopped-palette CRUD happy paths, and homepage curation; include OpenAPI registration test | BTEST-A2, BTEST-B1, BTEST-C0 | Tests pass; mock controls what the store returns; OpenAPI test asserts all palette and catalog operations are registered |
| BTEST-C3 | todo | Create mocks for `ISceneManager` and `ISceneApplicationService`; write controller unit tests for `SceneController` covering scene CRUD happy paths, built-in lookups, scene apply, and homepage curation; include OpenAPI registration test | BTEST-A3, BTEST-B2, BTEST-C0 | Tests pass; OpenAPI test asserts scene and apply operations are registered |
| BTEST-C4 | todo | Create a mock for `IRenderingService`; write controller unit tests for `RenderingController` covering output list, output CRUD, segment definition CRUD, and segments overview; include OpenAPI registration test | BTEST-A1, BTEST-B3, BTEST-C0 | Tests pass; OpenAPI test asserts output and segment-definition operations are registered |
| BTEST-C5 | todo | Create a mock for `IPresetValueStore`; write controller unit tests for `PresetController` covering list, get, set, and remove; include OpenAPI registration test | BTEST-A4, BTEST-B4, BTEST-C0 | Tests pass; OpenAPI test asserts preset operations are registered |

## Phase D - Service Unit Tests

Service tests validate business logic and mutation result semantics against the real backing manager, using the existing `App` + `HostFsFixture` integration approach where needed, or directly constructing the service with a test-managed `RenderingManager` where that is lighter.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BTEST-D0 | todo | Write `RenderingService` unit tests covering: output list and lookup, segment definition list and lookup, mutation result codes for upsert and delete, and version increment on mutation | none | Tests pass; mutation result enum values (`created`, `updated`, `deleted`, `noChange`, `conflict`) are each exercised at least once |
| BTEST-D1 | todo | Write `SystemControlService` unit tests covering: snapshot read reflects committed state, brightness mutation returns expected outcome code | none | Tests pass for the snapshot read and mutation paths that the controller exposes |

## Phase 3 - Rendering Coverage for Removed Routes (Rewrite or Drop)

These tests validated routes that no longer exist on the HTTP controller surface. Each item requires a decision: rewrite the test against the service or manager layer that still owns the behavior, or drop if the behavior was intentionally removed.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BTEST-30 | todo | Decide disposition of staged-projection and discard semantics test: the old test exercised `updateSegmentRenderMode`, `discardDraft`, and idempotent discard through HTTP. Determine whether equivalent coverage belongs at the `RenderingManager` or `RenderingService` level | none | Explicit decision documented: rewrite at service/manager level, or drop with rationale |
| BTEST-31 | todo | Decide disposition of segment-enabled-creates-state test: the old test exercised `updateSegmentEnabled` through HTTP to create render state for a curated definition. Determine whether equivalent coverage exists or is needed at the manager level | none | Explicit decision documented |
| BTEST-32 | todo | Decide disposition of segment-state delete idempotency test: the old test exercised `deleteSegmentState` through HTTP with known-key and unknown-key paths. Determine whether manager-level coverage is needed | none | Explicit decision documented |
| BTEST-33 | todo | Decide disposition of apply-delete-render-mode preserves committed state test: the old test exercised `applyDraft` and `discardDraft` round-trips with delete and render-mode changes. Determine whether this is manager-level coverage or fully dropped | none | Explicit decision documented |
| BTEST-34 | todo | Implement any Phase 3 tests that were decided as rewrite-at-manager | BTEST-30, BTEST-31, BTEST-32, BTEST-33 | All decided-rewrite tests pass at the chosen layer |

## Sequencing Notes

- Phase 0 (test infrastructure) unblocks the original non-rendering and rendering test restoration.
- Phases 1 and 2 are mechanical and can proceed as soon as Phase 0 lands.
- Phase 3 is decision-first; implementation follows only for items that survive the disposition review.
- Phase A (interface extraction) has no dependencies and can run in parallel with Phases 0–2; it unblocks Phases B and C.
- Phase B (registration split) depends on Phase A and is a prerequisite for Phase C controller tests.
- Phase C (controller tests) depends on both Phase A and Phase B; items within Phase C are independent per controller.
- Phase D (service tests) is standalone and can proceed at any time without blocking other phases.
- Negative JSON-parsing tests are intentionally excluded from Phases C and D; that coverage lives at the HTTP parsing layer.

## Source References

- `test/test_native/test_a9_http_non_rendering.cpp`
- `test/test_native/test_a9_http_rendering.cpp`
- `modules/http/firmware/SystemController.h` / `.cpp`
- `modules/http/firmware/CatalogController.h` / `.cpp`
- `modules/http/firmware/SceneController.h` / `.cpp`
- `modules/http/firmware/RenderingController.h` / `.cpp`
- `modules/http/firmware/PresetController.h` / `.cpp`
- `modules/http/firmware/RenderingService.h` / `.cpp`
- `src/kernel/SystemControlService.h`
- `src/kernel/SceneApplicationService.h`
- `test/support/` — shared test helpers and mock implementations

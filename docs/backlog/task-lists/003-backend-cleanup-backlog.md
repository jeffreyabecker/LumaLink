# PicoLED Backend Cleanup Backlog

Purpose: remove HTTP-module wrapper layers that add little value, preserve adapter boundaries where they still pay for themselves, and extract the current `HttpSystemService` behavior into a transport-neutral system control seam that other transports can reuse.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/09-build-system.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/cqrs-contract-boundaries.md`
- `docs/backlog/plan/architecture/A4-scene-definition.md`

## Problem Statement

The current `http` module uses a controller and service split consistently, but not all of those service seams are pulling their weight.

- `HttpCatalogService` is effectively a thin forwarding wrapper over `EffectManager` and `PaletteCatalogStore`.
- `HttpPresetService` adds some validation and outcome shaping, but still remains close to a transport-local facade over `PresetValueStore`.
- `HttpSystemService` aggregates reusable control-side behavior that is likely to matter to future transports, but it currently exists as an HTTP-named wrapper with HTTP-local DTO naming.
- The rendering services currently provide more value because they normalize control outcomes, track state versions, and keep mutation semantics out of the controller layer.

The architecture direction should be:

- collapse service layers that only move direct calls one hop away,
- keep transport adapters thin and explicit,
- hoist genuinely reusable control behavior into transport-neutral seams rather than promoting HTTP-specific wrappers into the kernel unchanged,
- promote palette and scene library ownership into real control-side manager seams backed by filesystem persistence and explicit HTTP adapters.

## Design Direction

- Keep controllers in the `http` module as the HTTP adapter boundary responsible for route registration, request parsing, response shaping, and OpenAPI registration.
- Collapse service classes that do not add meaningful transport-neutral policy, validation, or mutation-result normalization.
- Extract the current system query and control aggregation behavior behind a transport-neutral kernel service such as `SystemControlService`, `SystemQueryService`, or a similarly named seam.
- Keep authoritative ownership where it already belongs today: `RenderingManager` for global light intent, `HardwareManager` for hardware diagnostics, and `IRuntimeControlSurface` for host lifecycle control.
- Publish the new kernel-level system control seam through `ServiceRegistry` once the neutral contract shape is settled.

## Phase A - Audit And Collapse Thin HTTP Wrappers

Phase A outcome:

- `catalog`: collapsed into direct controller dependencies on `EffectManager` and `PaletteCatalogStore`.
- `preset`: collapsed into direct controller dependency on `PresetValueStore` plus controller-local mutation helper logic.
- `system`: kept for now and deferred to the transport-neutral extraction work in Phase B.
- `rendering`: intentionally kept because the read and mutation services still normalize lookup and mutation outcomes in a way that reduces controller churn.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-01 | done | Audit each HTTP controller or service pair and classify the service as keep, collapse, or extract | none | The repo has one agreed classification for `catalog`, `preset`, `system`, and `rendering` service seams with rationale tied to transport-neutral value |
| HTTP-SVC-02 | done | Collapse `HttpCatalogService` into `HttpCatalogController` or another direct dependency shape | HTTP-SVC-01 | `HttpCatalogController` no longer depends on `HttpCatalogService`, module wiring is simplified, and behavior plus OpenAPI output remain unchanged |
| HTTP-SVC-03 | done | Re-evaluate `HttpPresetService` after the catalog collapse and either remove it or narrow it to validation or mutation-result helpers only | HTTP-SVC-01, HTTP-SVC-02 | The preset path no longer carries a wrapper layer that only forwards store calls, and any remaining preset seam has a clear non-HTTP reason to exist |
| HTTP-SVC-04 | done | Leave rendering service seams in place unless the audit proves they no longer provide mutation and lookup normalization value | HTTP-SVC-01 | Rendering read and mutation paths remain intentionally preserved or are changed only with explicit rationale and regression coverage |

## Phase B - Extract A Transport-Neutral System Control Seam

Phase B placement decision:

- the new transport-neutral system control service belongs in the kernel,
- HTTP remains only an adapter over that kernel service,
- and the extraction work should replace `HttpSystemService` rather than preserve an HTTP-local reusable wrapper.

Phase B outcome:

- the transport-neutral system control seam now lives in the kernel as `SystemControlService`,
- `App` publishes that kernel service through `ServiceRegistry`,
- `HttpSystemController` now adapts the kernel seam directly,
- and `HttpSystemService` has been removed.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-05 | done | Define a transport-neutral contract for runtime status, global light state, hardware diagnostics, and system control mutations | HTTP-SVC-01 | Neutral DTOs and mutation outcomes no longer use `Http*` naming and are suitable for reuse by non-HTTP adapters |
| HTTP-SVC-06 | done | Introduce a kernel-level system control or query service that aggregates `RenderingManager`, `HardwareManager`, and `IRuntimeControlSurface` without taking ownership away from them | HTTP-SVC-05 | The new service exists in the kernel, depends only on authoritative owners, and exposes system queries or mutations through neutral contracts |
| HTTP-SVC-07 | done | Rebind `HttpSystemController` to the new neutral system control seam and remove `HttpSystemService` | HTTP-SVC-06 | HTTP remains a thin adapter over the shared system control seam, and the old HTTP-specific wrapper class is gone |
| HTTP-SVC-08 | done | Document the kernel placement decision for the new system control seam in code-facing docs and ownership notes | HTTP-SVC-06 | The docs explicitly state that the transport-neutral system control seam lives in the kernel and explain how that coexists with the authoritative owners it aggregates |

## Phase C - Service Registry, Documentation, And Follow-On Reuse

Phase C outcome:

- `App` publishes `SystemControlService` through `ServiceRegistry` and the `http` module consumes it as a concrete adapter dependency,
- the ownership documentation now describes `SystemControlService` as a kernel aggregation seam rather than a new source of truth,
- the web and control-interface docs now reflect the thinner HTTP adapter structure,
- and the existing non-rendering HTTP native tests cover the catalog, preset, and system controller surfaces after the wrapper collapse and system-service extraction.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-09 | done | Publish the neutral system control seam through `ServiceRegistry` if another adapter or module actually needs it | HTTP-SVC-07 | Shared publication exists only when there is a concrete consumer and does not introduce speculative service-registry clutter |
| HTTP-SVC-10 | done | Update `app-state-ownership.md` to reflect the final boundary between authoritative system owners, the shared system control seam, and HTTP adapters | HTTP-SVC-07, HTTP-SVC-08 | The ownership doc clearly states which components own state, which aggregate cross-owner queries or commands, and which remain transport adapters only |
| HTTP-SVC-11 | done | Update `07-web-and-http.md` and `08-control-interfaces.md` if needed so the documented adapter model matches the implemented controller and service structure | HTTP-SVC-02, HTTP-SVC-07 | The docs no longer imply HTTP-local service seams where the implementation has intentionally collapsed or extracted them |
| HTTP-SVC-12 | done | Add or update tests around catalog, preset, and system controller behavior so boundary simplification does not change outward API semantics | HTTP-SVC-02, HTTP-SVC-03, HTTP-SVC-07 | Controller-level behavior and system control semantics are covered well enough to refactor internals without transport-visible regressions |

## Phase D - Gate OpenAPI Backend Work Behind A Compiler Flag

Phase D outcome:

- production-oriented builds can exclude OpenAPI document generation and serving code with `PICOLED_ENABLE_HTTP_OPENAPI`,
- OpenAPI registration and transport wiring now compile out cleanly when disabled,
- and builds that keep the flag enabled preserve the current developer-facing behavior.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-13 | done | Define the compiler-flag contract for including or excluding backend OpenAPI work and document the intended default behavior by build context | HTTP-SVC-11 | `PICOLED_ENABLE_HTTP_OPENAPI` is the agreed backend OpenAPI compiler constant, development-oriented builds keep it enabled by default, and production-oriented firmware builds may disable backend OpenAPI explicitly |
| HTTP-SVC-14 | done | Refactor OpenAPI backend registration and serving paths so they can be compiled out cleanly when the flag is disabled | HTTP-SVC-13 | `HttpModule` now skips backend OpenAPI route registration and fragment wiring entirely when the flag is off, and the shared OpenAPI helper layer compiles down to no-op schema registration in that mode |
| HTTP-SVC-15 | done | Update build configuration and startup wiring so production-oriented firmware environments can disable OpenAPI work without ad hoc source edits | HTTP-SVC-13, HTTP-SVC-14 | The repo now includes a production-oriented `pico2w_prod` environment and a native verification environment that both disable backend OpenAPI through the shared compiler flag |
| HTTP-SVC-16 | done | Add or update tests and docs to prove the backend still behaves correctly with OpenAPI both enabled and disabled | HTTP-SVC-14, HTTP-SVC-15 | Native HTTP tests still validate the enabled OpenAPI surface in the default test environment, while the no-OpenAPI native test environment proves the ordinary HTTP adapters continue to build and pass when backend OpenAPI is compiled out |

## Phase E - Make PaletteCatalogStore A Real Filesystem-Backed Manager

Phase E progress:

- `HTTP-SVC-17` is now defined around a manager-owned stopped-palette record under `preset-store/palettes/stops/<palette-id>` and a separate homepage-curation document under `preset-store/palettes/curation/homepage`.
- `PaletteCatalogStore` is the agreed owner for loading, validation, migration, cached state, and persisted writes for that library data.
- `HTTP-SVC-18` now lands that ownership in code: `PaletteCatalogStore` loads persisted stopped-palette records and homepage curation during `begin()`, tracks library state separately from catalog state, and persists stopped-palette writes back through the filesystem-backed preset-store path.
- `HTTP-SVC-19` is intentionally deferred as redundant because `PaletteCatalogStore` already exposes a transport-neutral manager API and the HTTP adapter now calls it directly.
- `HTTP-SVC-20` now adds direct HTTP palette-library CRUD and homepage-curation routes over `PaletteCatalogStore` without introducing another backend wrapper seam.
- `HTTP-SVC-21` now covers manager persistence reload, homepage-curation reload, and HTTP-visible invalid-request plus restart-reload behavior for the palette-library routes.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-17 | done | Define the persisted document model and ownership rules for stopped-palette library records and homepage curation state | HTTP-SVC-10 | The repo has one agreed persisted shape for stopped-palette records, one clear rule for how homepage-visible palette curation is stored, and one owner responsible for loading, validation, migration, and writes |
| HTTP-SVC-18 | done | Refactor `PaletteCatalogStore` into a real manager-style class backed by filesystem persistence rather than a startup-only catalog surface | HTTP-SVC-17 | `PaletteCatalogStore` or its renamed successor owns begin-time loading, cached mutable library state, persisted writes, state versioning, and manager-local validation for the stopped-palette library |
| HTTP-SVC-19 | deferred | Expose palette library CRUD operations and homepage curation queries or mutations through a transport-neutral manager or control seam | HTTP-SVC-18 | Deferred because `PaletteCatalogStore` itself now provides the transport-neutral manager API and a separate seam would only duplicate that surface |
| HTTP-SVC-20 | done | Add HTTP APIs and adapter wiring for palette library CRUD and homepage curation | HTTP-SVC-18 | The `http` module exposes explicit palette-management routes for library CRUD and homepage-visibility curation while remaining a thin adapter over `PaletteCatalogStore` |
| HTTP-SVC-21 | done | Add persistence, manager, and HTTP tests for stopped-palette CRUD, curation, and restart reload behavior | HTTP-SVC-18, HTTP-SVC-20 | Native and adapter-level tests prove palette records persist correctly, homepage curation survives restart, and outward API behavior remains stable |

## Phase F - Add SceneManager And Scene Application Flow

Phase F progress:

- `HTTP-SVC-22` now defines `SceneManager` as the intended control-side owner for stored Scene-definition records and homepage Scene curation.
- The persisted Scene library shape is now documented as one Scene-definition JSON document per Scene under `preset-store/scenes/library/<scene-id>` plus a separate homepage-curation document under `preset-store/scenes/curation/homepage`.
- The Scene-definition spec and ownership notes now align on a manager-backed Scene library rather than opaque preset-store values.
- `HTTP-SVC-23` now lands that ownership in code: `SceneManager` loads, validates, stores, updates, deletes, and curates Scene-definition records as a filesystem-backed control-side manager owned by `App`.
- `HTTP-SVC-24` is intentionally deferred as redundant because `SceneManager` itself already provides the transport-neutral scene-library and homepage-curation API.
- `HTTP-SVC-25` now adds direct HTTP scene-library CRUD, built-in lookup enumeration, and homepage-curation routes over `SceneManager` without introducing another backend wrapper seam.
- `HTTP-SVC-26` now lands as a transport-neutral kernel `SceneApplicationService` published by `App`, with abstract-parameter defaulting, built-in lookup resolution, `expr` evaluation including `ms_per_tick`, and staged render-state application through `RenderingManager` while preserving palette selection.
- `HTTP-SVC-27` now adds an explicit HTTP Scene-apply route over `SceneApplicationService` so the transport adapter forwards abstract parameter payloads without duplicating resolution rules.
- `HTTP-SVC-28` is now satisfied by combined manager, backend-native, and HTTP adapter coverage for Scene CRUD, homepage curation, Scene-apply request validation, abstract-parameter resolution, and render-state mutation results.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-22 | done | Define a `SceneManager` ownership model and persisted library shape aligned with `A4-scene-definition.md` | HTTP-SVC-10 | The repo has one agreed owner for Scene definitions, one persisted document model for Scene-spec records and homepage curation state, and one rule set for validation, migration, and state versioning |
| HTTP-SVC-23 | done | Implement `SceneManager` as the control-side owner for Scene-definition library CRUD and homepage visibility curation | HTTP-SVC-22 | The backend exposes a real manager seam that loads, validates, stores, updates, deletes, and curates Scene-definition records independent of HTTP transport code |
| HTTP-SVC-24 | deferred | Expose transport-neutral scene library queries, scene library mutations, and homepage curation operations | HTTP-SVC-23 | Deferred because `SceneManager` itself now provides the transport-neutral manager API and a separate seam would only duplicate that surface |
| HTTP-SVC-25 | done | Add HTTP APIs for scene library management and homepage curation | HTTP-SVC-23 | The `http` module exposes explicit routes for listing, fetching, creating, updating, deleting, enumerating built-in lookup choices for, and curating Scene definitions while remaining a thin adapter over `SceneManager` |
| HTTP-SVC-26 | done | Add an apply-scene-to-render-segment backend flow that accepts abstract Scene parameters, resolves the Scene-definition template into concrete render mutations, calculates the required changes, and applies them through the rendering system | HTTP-SVC-23 | The backend now exposes `SceneApplicationService`, accepts a Scene id plus abstract parameter values, resolves ordered `effectStages[]` updates from the Scene definition, and applies the resulting rendering changes without pushing Scene-spec semantics into the render pipeline or coupling Scene application to palette selection |
| HTTP-SVC-27 | done | Add HTTP API coverage for applying a Scene to one or more render segments using abstract Scene parameters | HTTP-SVC-25, HTTP-SVC-26 | HTTP now exposes an explicit Scene-apply route that accepts abstract parameter payloads and forwards them through `SceneApplicationService` without duplicating resolution rules in the controller layer |
| HTTP-SVC-28 | done | Add tests for Scene-definition CRUD, homepage curation, Scene apply resolution, and render-state mutation results | HTTP-SVC-23, HTTP-SVC-26, HTTP-SVC-27 | Manager tests, backend-native tests, and HTTP adapter tests now cover persisted Scene-spec storage, homepage curation persistence, abstract-parameter resolution against the A4 Scene-definition rules, and correct rendering mutation behavior after Scene apply |

## Verification Gates

- `HttpCatalogService` is removed or replaced by a materially smaller dependency shape.
- Any remaining preset-layer seam has a clear transport-neutral responsibility rather than acting as a thin store wrapper.
- `HttpSystemService` no longer exists as an HTTP-shaped reusable abstraction.
- Shared system control behavior is expressed through neutral contracts that another transport could consume without HTTP naming or status-code assumptions.
- `RenderingManager`, `HardwareManager`, and `IRuntimeControlSurface` remain the authoritative owners of their existing state.
- HTTP controllers remain explicit adapter code and do not absorb unrelated domain ownership while wrappers are removed.
- Production-oriented builds can compile out backend OpenAPI generation and serving work through one explicit compiler flag without breaking non-OpenAPI HTTP behavior.
- Palette library records, homepage palette curation, Scene-definition records, and homepage Scene curation each have one explicit control-side owner with filesystem-backed persistence.
- Scene application remains a control-side translation flow that resolves abstract Scene parameters into ordinary render-state mutations rather than extending the render pipeline with Scene-spec execution semantics.

## Exit Criteria

This backlog is complete when:

- thin HTTP-local wrapper layers have been removed where they do not buy reuse or policy isolation,
- the reusable system query and mutation aggregation seam is transport-neutral and no longer HTTP-named,
- HTTP controllers adapt shared system behavior rather than owning it,
- production-oriented builds can exclude backend OpenAPI work through a documented compiler flag rather than carrying that memory cost unconditionally,
- palette management is owned by a real filesystem-backed manager seam with CRUD and homepage-curation support,
- Scene-definition management is owned by a real manager seam with CRUD, homepage-curation support, and an apply-to-rendering path,
- and the ownership and control-interface docs match the implemented boundary.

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
- Extract the current system query and control aggregation behavior behind a transport-neutral service such as `SystemControlService`, `SystemQueryService`, or a similarly named seam.
- Keep authoritative ownership where it already belongs today: `RenderingManager` for global light intent, `HardwareManager` for hardware diagnostics, and `IRuntimeControlSurface` for host lifecycle control.
- Publish any new transport-neutral system control seam through `ServiceRegistry` only after the neutral contract shape is settled.

## Phase A - Audit And Collapse Thin HTTP Wrappers

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-01 | todo | Audit each HTTP controller or service pair and classify the service as keep, collapse, or extract | none | The repo has one agreed classification for `catalog`, `preset`, `system`, and `rendering` service seams with rationale tied to transport-neutral value |
| HTTP-SVC-02 | todo | Collapse `HttpCatalogService` into `HttpCatalogController` or another direct dependency shape | HTTP-SVC-01 | `HttpCatalogController` no longer depends on `HttpCatalogService`, module wiring is simplified, and behavior plus OpenAPI output remain unchanged |
| HTTP-SVC-03 | todo | Re-evaluate `HttpPresetService` after the catalog collapse and either remove it or narrow it to validation or mutation-result helpers only | HTTP-SVC-01, HTTP-SVC-02 | The preset path no longer carries a wrapper layer that only forwards store calls, and any remaining preset seam has a clear non-HTTP reason to exist |
| HTTP-SVC-04 | todo | Leave rendering service seams in place unless the audit proves they no longer provide mutation and lookup normalization value | HTTP-SVC-01 | Rendering read and mutation paths remain intentionally preserved or are changed only with explicit rationale and regression coverage |

## Phase B - Extract A Transport-Neutral System Control Seam

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-05 | todo | Define a transport-neutral contract for runtime status, global light state, hardware diagnostics, and system control mutations | HTTP-SVC-01 | Neutral DTOs and mutation outcomes no longer use `Http*` naming and are suitable for reuse by non-HTTP adapters |
| HTTP-SVC-06 | todo | Introduce a shared system control or query service that aggregates `RenderingManager`, `HardwareManager`, and `IRuntimeControlSurface` without taking ownership away from them | HTTP-SVC-05 | The new service exists outside the HTTP module, depends only on authoritative owners, and exposes system queries or mutations through neutral contracts |
| HTTP-SVC-07 | todo | Rebind `HttpSystemController` to the new neutral system control seam and remove `HttpSystemService` | HTTP-SVC-06 | HTTP remains a thin adapter over the shared system control seam, and the old HTTP-specific wrapper class is gone |
| HTTP-SVC-08 | todo | Decide whether the new system control seam belongs in `kernel` or a separate control or application layer and document the reasoning in code-facing docs | HTTP-SVC-06 | Placement is explicit, consistent with ownership rules, and not left as an implicit convenience move |

## Phase C - Service Registry, Documentation, And Follow-On Reuse

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-09 | todo | Publish the neutral system control seam through `ServiceRegistry` if another adapter or module actually needs it | HTTP-SVC-07 | Shared publication exists only when there is a concrete consumer and does not introduce speculative service-registry clutter |
| HTTP-SVC-10 | todo | Update `app-state-ownership.md` to reflect the final boundary between authoritative system owners, the shared system control seam, and HTTP adapters | HTTP-SVC-07, HTTP-SVC-08 | The ownership doc clearly states which components own state, which aggregate cross-owner queries or commands, and which remain transport adapters only |
| HTTP-SVC-11 | todo | Update `07-web-and-http.md` and `08-control-interfaces.md` if needed so the documented adapter model matches the implemented controller and service structure | HTTP-SVC-02, HTTP-SVC-07 | The docs no longer imply HTTP-local service seams where the implementation has intentionally collapsed or extracted them |
| HTTP-SVC-12 | todo | Add or update tests around catalog, preset, and system controller behavior so boundary simplification does not change outward API semantics | HTTP-SVC-02, HTTP-SVC-03, HTTP-SVC-07 | Controller-level behavior and system control semantics are covered well enough to refactor internals without transport-visible regressions |

## Phase D - Make PaletteCatalogStore A Real Filesystem-Backed Manager

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-13 | todo | Define the persisted document model and ownership rules for stopped-palette library records and homepage curation state | HTTP-SVC-10 | The repo has one agreed persisted shape for stopped-palette records, one clear rule for how homepage-visible palette curation is stored, and one owner responsible for loading, validation, migration, and writes |
| HTTP-SVC-14 | todo | Refactor `PaletteCatalogStore` into a real manager-style class backed by filesystem persistence rather than a startup-only catalog surface | HTTP-SVC-13 | `PaletteCatalogStore` or its renamed successor owns begin-time loading, cached mutable library state, persisted writes, state versioning, and manager-local validation for the stopped-palette library |
| HTTP-SVC-15 | todo | Expose palette library CRUD operations and homepage curation queries or mutations through a transport-neutral manager or control seam | HTTP-SVC-14 | The backend can create, read, update, delete, and curate stopped-palette records without routing those semantics through HTTP-local wrappers |
| HTTP-SVC-16 | todo | Add HTTP APIs and adapter wiring for palette library CRUD and homepage curation | HTTP-SVC-15 | The `http` module exposes explicit palette-management routes for library CRUD and homepage-visibility curation while remaining a thin adapter over the shared manager seam |
| HTTP-SVC-17 | todo | Add persistence, manager, and HTTP tests for stopped-palette CRUD, curation, and restart reload behavior | HTTP-SVC-14, HTTP-SVC-16 | Native and adapter-level tests prove palette records persist correctly, homepage curation survives restart, and outward API behavior remains stable |

## Phase E - Add SceneManager And Scene Application Flow

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HTTP-SVC-18 | todo | Define a `SceneManager` ownership model and persisted library shape aligned with `A4-scene-definition.md` | HTTP-SVC-10 | The repo has one agreed owner for Scene definitions, one persisted document model for Scene-spec records and homepage curation state, and one rule set for validation, migration, and state versioning |
| HTTP-SVC-19 | todo | Implement `SceneManager` as the control-side owner for Scene-definition library CRUD and homepage visibility curation | HTTP-SVC-18 | The backend exposes a real manager seam that loads, validates, stores, updates, deletes, and curates Scene-definition records independent of HTTP transport code |
| HTTP-SVC-20 | todo | Expose transport-neutral scene library queries, scene library mutations, and homepage curation operations | HTTP-SVC-19 | Scene CRUD and homepage-visibility control are available through neutral contracts that do not encode HTTP-specific naming or status behavior |
| HTTP-SVC-21 | todo | Add HTTP APIs for scene library management and homepage curation | HTTP-SVC-20 | The `http` module exposes explicit routes for listing, fetching, creating, updating, deleting, and curating Scene definitions while remaining a thin adapter over `SceneManager` |
| HTTP-SVC-22 | todo | Add an apply-scene-to-render-segment backend flow that accepts abstract Scene parameters, resolves the Scene-definition template into concrete render mutations, calculates the required changes, and applies them through the rendering system | HTTP-SVC-19 | The backend accepts a Scene id plus abstract parameter values, resolves palette source, palette parameters, and ordered `effectStages[]` updates from the Scene definition, and applies the resulting rendering changes without pushing Scene-spec semantics into the render pipeline |
| HTTP-SVC-23 | todo | Add HTTP API coverage for applying a Scene to one or more render segments using abstract Scene parameters | HTTP-SVC-21, HTTP-SVC-22 | HTTP exposes explicit scene-apply routes that accept abstract parameter payloads and forward them through the shared Scene application seam without duplicating resolution rules in the controller layer |
| HTTP-SVC-24 | todo | Add tests for Scene-definition CRUD, homepage curation, Scene apply resolution, and render-state mutation results | HTTP-SVC-19, HTTP-SVC-22, HTTP-SVC-23 | Tests cover persisted Scene-spec storage, homepage curation persistence, abstract-parameter resolution against the A4 Scene-definition rules, and correct rendering mutation behavior after Scene apply |

## Verification Gates

- `HttpCatalogService` is removed or replaced by a materially smaller dependency shape.
- Any remaining preset-layer seam has a clear transport-neutral responsibility rather than acting as a thin store wrapper.
- `HttpSystemService` no longer exists as an HTTP-shaped reusable abstraction.
- Shared system control behavior is expressed through neutral contracts that another transport could consume without HTTP naming or status-code assumptions.
- `RenderingManager`, `HardwareManager`, and `IRuntimeControlSurface` remain the authoritative owners of their existing state.
- HTTP controllers remain explicit adapter code and do not absorb unrelated domain ownership while wrappers are removed.
- Palette library records, homepage palette curation, Scene-definition records, and homepage Scene curation each have one explicit control-side owner with filesystem-backed persistence.
- Scene application remains a control-side translation flow that resolves abstract Scene parameters into ordinary render-state mutations rather than extending the render pipeline with Scene-spec execution semantics.

## Exit Criteria

This backlog is complete when:

- thin HTTP-local wrapper layers have been removed where they do not buy reuse or policy isolation,
- the reusable system query and mutation aggregation seam is transport-neutral and no longer HTTP-named,
- HTTP controllers adapt shared system behavior rather than owning it,
- palette management is owned by a real filesystem-backed manager seam with CRUD and homepage-curation support,
- Scene-definition management is owned by a real manager seam with CRUD, homepage-curation support, and an apply-to-rendering path,
- and the ownership and control-interface docs match the implemented boundary.

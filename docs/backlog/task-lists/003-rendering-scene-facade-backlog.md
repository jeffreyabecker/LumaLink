# Rendering Scene Facade Backlog

Purpose: sequence the browser-side realignment work required after the backend HTTP API was heavily simplified and regenerated. This backlog treats `web/build-generated/http-openapi.json` and `web/src/api/generated-client.ts` as the current source of truth for shell and frontend work.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: not started.

## Scope

This backlog covers:
- rebasing the shell onto the currently emitted `/api/system/` contract
- removing browser dependencies on deleted or renamed generated-client operations
- rebuilding the palettes and scenes tools around the currently emitted saved-record APIs
- containing or hiding settings pages that no longer have backend coverage
- updating verification and documentation so the frontend tracks the emitted API instead of historical assumptions

## Non-Goals

- changing the generated backend API as part of this backlog
- reintroducing deleted browser abstractions just to preserve legacy names
- adding new UI features beyond what the emitted API can currently support
- restoring Outputs or Segments editing UX without a supported generated contract

## Current Generated API Inventory

The current emitted OpenAPI surface exposes 20 operations across these areas:

- `GET /api/openapi.json`
- `GET /api/system/`
- `POST /api/system/`
- `GET /api/system/hardware`
- saved palettes: list, get, upsert, delete, homepage curation
- presets: list keys, get value, set value, delete value
- saved scenes: list, get, upsert, delete, homepage curation

The current emitted surface does **not** expose the browser contracts that the current shell and settings pages still assume, including:

- `/api/system/runtime`
- `/api/system/global-light`
- `/api/rendering/outputs`
- `/api/rendering/output-capabilities`
- `/api/rendering/segments-overview`
- segment activation or render-state mutation routes
- palette catalog, effect catalog, or scene built-in lookup endpoints

## Frontend Drift Summary

The current browser code still depends on legacy generated-client symbols and shapes that are no longer emitted.

- Shell code still assumes separate runtime and global-light reads plus dedicated power and brightness mutation endpoints.
- Outputs and Segments pages still assume `rendering/*` settings contracts that are absent from the emitted API.
- Palettes still assume a built-in palette catalog alongside saved stopped palettes.
- Scenes still assume effect catalog, palette catalog, and built-in lookup reads in addition to Scene CRUD.
- Shell-owned overview pages still expose destinations whose backing contracts are now missing.

## Phase 0 - Baseline and Contract Snapshot

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-01 | todo | Snapshot the currently emitted OpenAPI operation list and response shapes in a frontend-facing reference note so shell and page work stop depending on stale route names | none | A concise checked-in note identifies the emitted operations, the missing legacy operations, and the browser areas impacted |
| FACADE-02 | todo | Diff current shell and page composables against the emitted client and classify each dependency as `supported`, `needs remap`, or `unsupported` | FACADE-01 | Every current frontend API dependency is accounted for and grouped by page or shell area |
| FACADE-03 | todo | Decide the short-term policy for unsupported surfaces: hide route, show unavailable placeholder, or leave route out of navigation entirely | FACADE-02 | There is one explicit policy for Outputs, Segments, and any tool pages that no longer have backend coverage |

## Phase 1 - Shell Contract Reset

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-10 | todo | Replace the shell's legacy runtime plus global-light split with one system-status read model derived from `GET /api/system/` | FACADE-02 | Shell hydration uses emitted `getSystemStatus` data only and no longer references deleted runtime or global-light client methods |
| FACADE-11 | todo | Rework shell power and brightness mutations around `POST /api/system/` and its `action` plus `outcome` envelope instead of dedicated power or brightness endpoints | FACADE-10 | Power and brightness controls call the emitted system mutation route and handle `updated`, `accepted`, `invalid_request`, and `conflict` outcomes coherently |
| FACADE-12 | todo | Update shell freshness, status-pill, and degraded-state composition to use the emitted `ready`, `degraded`, `lifecycleState`, `millisecondsPerTick`, and `degradedReasons` fields | FACADE-10 | Shell summary text, attention states, and notifications are computed from the emitted system payload rather than old field names |
| FACADE-13 | todo | Decide whether `/api/system/hardware` belongs in always-on shell hydration or only in settings and diagnostics flows | FACADE-10 | Hardware snapshot usage is intentionally scoped instead of being opportunistically fetched everywhere |
| FACADE-14 | todo | Rewrite shell unit tests around the emitted client operations and current response shapes | FACADE-10, FACADE-11, FACADE-12 | Shell tests no longer mock deleted client methods or deleted types |

## Phase 2 - Shared Browser API Layer Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-20 | todo | Remove direct browser dependencies on deleted generated-client symbols by introducing a thin frontend-owned normalization layer for emitted system, scene, and palette records | FACADE-02 | Browser code imports local normalized view-model helpers where needed and does not alias missing generated symbols back into existence |
| FACADE-21 | todo | Normalize saved-scene stage parameters and saved-palette stop data at one boundary so page components consume stable browser view models instead of raw emitted arrays or encoded stop strings | FACADE-20 | Scenes and palettes pages each have one explicit translation seam from emitted DTOs into browser editing models |
| FACADE-22 | todo | Add an API drift check for the frontend that fails fast when `http-openapi.json` changes in a way that invalidates browser assumptions | FACADE-20 | The frontend has a repeatable check or test that highlights generated API drift before manual smoke testing |

## Phase 3 - Pages Backed by the Current API

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-30 | todo | Rebuild the Palettes tool around saved stopped palettes plus homepage curation only, without assuming a separate emitted built-in palette catalog | FACADE-20, FACADE-21 | The page loads, edits, deletes, duplicates, and curates saved palettes using only emitted palette operations |
| FACADE-31 | todo | Decide the short-term UX for non-editable generated or built-in palettes while the emitted API lacks a palette-catalog read: remove that tab, replace it with explanatory copy, or move it behind a later backend dependency | FACADE-30 | The Palettes page no longer implies support for animated or built-in palette data that the emitted API does not provide |
| FACADE-32 | todo | Rebuild the Scenes tool around saved scene CRUD plus homepage curation only, without assuming emitted effect catalog, palette catalog, or built-in lookup support | FACADE-20, FACADE-21 | The page uses only emitted scene operations and its editor behavior matches what can be expressed through current Scene records |
| FACADE-33 | todo | Decide whether the Scenes editor should temporarily narrow to raw record management, limited structural editing, or read-only inspection until missing supporting catalogs are restored | FACADE-32 | The supported Scenes UX is explicitly chosen and documented instead of half-preserving broken editor affordances |
| FACADE-34 | todo | Evaluate whether presets should remain an internal persistence surface or become a first-class browser tool now that presets are part of the emitted API | FACADE-01 | There is an explicit decision to either add a Presets page in a later backlog or keep presets out of navigation for now |

## Phase 4 - Unsupported Surface Containment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-40 | todo | Remove or hide Outputs navigation and route promotion until the emitted API provides an output-management contract again | FACADE-03 | Users are not routed into an Outputs flow that depends on deleted `rendering/outputs` operations |
| FACADE-41 | todo | Remove or hide Segments navigation and route promotion until the emitted API provides a segment-management contract again | FACADE-03 | Users are not routed into a Segments flow that depends on deleted `rendering/*` operations |
| FACADE-42 | todo | Update shell-owned Settings and Tools overview pages so they advertise only destinations backed by the emitted API and chosen short-term policy | FACADE-03, FACADE-40, FACADE-41 | Navigation, overview cards, and page promotion match what the backend currently supports |
| FACADE-43 | todo | Update Home-page quick links and launch language so the landing experience reflects the currently supportable browser areas instead of historical feature inventory | FACADE-42 | Home no longer points users toward unsupported configuration flows |

## Phase 5 - Verification and Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-50 | todo | Add focused browser tests for the emitted system, scene, and palette contracts, including normalization helpers and degraded shell states | FACADE-14, FACADE-21, FACADE-30, FACADE-32 | Tests cover the emitted contract shapes that now define browser behavior |
| FACADE-51 | todo | Run manual smoke against the native app using the emitted API: shell hydration, system brightness changes, palette CRUD, scene CRUD, and homepage curation | FACADE-30, FACADE-32, FACADE-42, FACADE-43 | The supported browser areas are verified end-to-end against the current backend |
| FACADE-52 | todo | Update the broad Vue rewrite backlog to mark obsolete API assumptions as superseded by this backlog | FACADE-01 | `002-vue-frontend-rewrite-backlog.md` no longer reads as if deleted API routes are still the implementation target |
| FACADE-53 | todo | Update relevant usage docs so browser API references match the emitted route set and current page availability policy | FACADE-42, FACADE-43 | Docs no longer describe browser flows that require deleted frontend-facing routes |

## Sequencing Notes

- Finish the shell reset before rebuilding page-level browser flows so the shared chrome stops anchoring to deleted contracts.
- Do not preserve legacy generated-client names through compatibility wrappers unless they encode a deliberate browser normalization boundary.
- Treat Outputs and Segments as unsupported until the emitted API grows a real replacement contract; hiding those routes is better than preserving broken affordances.
- Rebuild Scenes and Palettes around the contracts that actually exist now, even if that means temporarily narrowing editor capabilities.
- Keep the emitted OpenAPI document as the source of truth for frontend planning until a newer backend contract lands.

## Source References

- `web/build-generated/http-openapi.json`
- `web/src/api/generated-client.ts`
- `web/src/shell/composables/useShellState.ts`
- `web/src/shell/composables/useGlobalLight.ts`
- `modules/web_frontend/web/composables/useOutputs.ts`
- `modules/web_frontend/web/composables/useSegments.ts`
- `modules/palette_management/web/composables/usePalettes.ts`
- `modules/scene_management/web/composables/useScenes.ts`
- `docs/usage/app-state-ownership.md`
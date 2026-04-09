# Api Reorganization Backlog

Purpose: sequence the browser-side realignment work required after the backend HTTP API was heavily simplified and regenerated. This backlog treats `web/build-generated/http-openapi.json` and `web/src/api/generated-client.ts` as the current source of truth for shell and frontend work.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: Phase 0 complete. Phase 1 shell reset complete. Page remap phases not started.

## Scope

This backlog covers:
- rebasing the shell onto the emitted `/api/system/` contract
- removing browser dependencies on deleted or renamed generated-client operations
- rebuilding Outputs and Segments around the emitted rendering topology APIs
- rebuilding the Palettes and Scenes tools around the emitted saved-record APIs
- containing unsupported rendering actions whose mutation contracts are still absent
- updating verification and documentation so the frontend tracks the emitted API instead of historical assumptions

## Non-Goals

- changing the generated backend API as part of this backlog
- reintroducing deleted browser abstractions just to preserve legacy names
- adding new UI features beyond what the emitted API can currently support
- inventing fake browser contracts instead of normalizing the emitted DTOs that actually exist

## Current Generated API Inventory

The current emitted OpenAPI surface exposes 29 operations across these areas:

- `GET /api/openapi.json`
- `GET /api/system/`
- `POST /api/system/`
- `GET /api/system/hardware`
- rendering topology: output capabilities, output list and item CRUD, segment-definition item CRUD, segments overview
- saved palettes: list, get, upsert, delete, homepage curation
- presets: list keys, get value, set value, delete value
- saved scenes: list, get, upsert, delete, homepage curation

The current emitted surface still does **not** expose several browser-facing contracts, including:

- `/api/system/runtime`
- `/api/system/global-light`
- a system power mutation action
- a dedicated segment activation mutation route such as `setRenderingSegmentEnabled`
- palette catalog, effect catalog, or scene built-in lookup endpoints

The current emitted rendering output contract is now present, but it is a compact transport DTO using raw firmware keys such as `id`, `ttl`, `tp`, `drv`, `len`, `pin`, `pins`, `tim`, and `chan` instead of the older browser-normalized `{ outputKey, title, type, length, config }` shape.

## Frontend Drift Summary

The highest-risk browser drift is no longer missing routes. It is now contract-shape drift.

- Shell work is already rebased onto the emitted system endpoints, but power remains read-only because the emitted system mutation contract still has no power action.
- Outputs and Segments pages still assume normalized DTOs, list envelopes, and request-wrapper shapes that no longer match the generated client.
- Segments still assume normalized DTOs and a dedicated activation mutation that the emitted API does not currently expose.
- Segment homepage visibility itself is already present through `SegmentDefinition.curated`.
- Palettes still assume a built-in palette catalog alongside saved stopped palettes.
- Scenes still assume effect catalog, palette catalog, and built-in lookup reads in addition to Scene CRUD.
- Navigation and overview copy still need to reflect the fact that Outputs are supportable again after remap work and Segments are only partially supported.

## Phase 0 - Baseline and Contract Snapshot

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-01 | done | Snapshot the currently emitted OpenAPI operation list and response shapes in a frontend-facing reference note so shell and page work stop depending on stale route names | none | A concise checked-in note identifies the emitted operations, the missing legacy operations, and the browser areas impacted |
| FACADE-02 | done | Diff current shell and page composables against the emitted client and classify each dependency as `supported`, `needs remap`, or `partially supported` | FACADE-01 | Every current frontend API dependency is accounted for and grouped by page or shell area |
| FACADE-03 | done | Decide the short-term policy for unsupported or partial surfaces: remap, narrow UX, disable specific actions, or hide the route entirely | FACADE-02 | There is one explicit policy for Outputs, Segments, and any tool pages whose browser assumptions still exceed backend coverage |

## Phase 1 - Shell Contract Reset

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-10 | done | Replace the shell's legacy runtime plus global-light split with one system-status read model derived from `GET /api/system/` | FACADE-02 | Shell hydration uses emitted `getSystemStatus` data only and no longer references deleted runtime or global-light client methods |
| FACADE-11 | done | Rework shell control mutations around `POST /api/system/` and its `action` plus `outcome` envelope instead of dedicated global-light endpoints; keep power read-only until a power mutation route exists | FACADE-10 | Brightness writes call the emitted system mutation route, the shell no longer calls deleted power or brightness endpoints, and power-toggle UI is disabled until the backend exposes a supported power mutation |
| FACADE-12 | done | Update shell freshness, status-pill, and degraded-state composition to use the emitted `ready`, `degraded`, `lifecycleState`, `millisecondsPerTick`, and `degradedReasons` fields | FACADE-10 | Shell summary text, attention states, and notifications are computed from the emitted system payload rather than old field names |
| FACADE-13 | done | Decide whether `/api/system/hardware` belongs in always-on shell hydration or only in settings and diagnostics flows | FACADE-10 | Hardware snapshot usage is intentionally scoped instead of being opportunistically fetched everywhere |
| FACADE-14 | done | Rewrite shell unit tests around the emitted client operations and current response shapes | FACADE-10, FACADE-11, FACADE-12 | Shell tests no longer mock deleted client methods or deleted types |

## Phase 2 - Shared Browser API Layer Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-20 | todo | Introduce a thin frontend-owned normalization layer for emitted rendering, scene, and palette records instead of depending on deleted generated-client DTO names | FACADE-02 | Browser code imports local normalized helpers where needed and does not alias missing generated symbols back into existence |
| FACADE-21 | todo | Normalize compact rendering output DTOs into the browser editor model `{ outputKey, title, type, length, config }` and translate outgoing drafts back into compact emitted request DTOs | FACADE-20 | Outputs and Segments pages can consume stable browser models while the transport layer stays aligned with the emitted compact contract |
| FACADE-22 | todo | Normalize saved-scene stage parameters and saved-palette stop data at one boundary so page components consume stable browser view models instead of raw emitted arrays or encoded stop strings | FACADE-20 | Scenes and palettes pages each have one explicit translation seam from emitted DTOs into browser editing models |
| FACADE-23 | todo | Add an API drift check for the frontend that fails fast when `http-openapi.json` changes in a way that invalidates browser assumptions | FACADE-20 | The frontend has a repeatable check or test that highlights generated API drift before manual smoke testing |

## Phase 3 - Pages Backed by the Current API

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-30 | todo | Rebuild the Outputs tool around emitted output CRUD, output capabilities, and hardware snapshot using the new rendering normalization seam | FACADE-20, FACADE-21 | The page loads, edits, deletes, and creates outputs through the emitted rendering contract without assuming legacy wrapper DTOs |
| FACADE-31 | todo | Rebuild the Segments tool around emitted segments overview and segment-definition CRUD while using normalized output records for run editing | FACADE-20, FACADE-21 | The page supports segment definition reads and CRUD through the emitted routes and no longer depends on deleted wrapper DTOs |
| FACADE-32 | todo | Decide the short-term UX for the separate segment activation toggle while keeping show-on-home behavior on `SegmentDefinition.curated` | FACADE-31 | The Segments page preserves definition-owned homepage curation and either disables, removes, or clearly fences off only the unsupported activation behavior |
| FACADE-33 | todo | Rebuild the Palettes tool around saved stopped palettes plus homepage curation only, without assuming a separate emitted built-in palette catalog | FACADE-20, FACADE-22 | The page loads, edits, deletes, duplicates, and curates saved palettes using only emitted palette operations |
| FACADE-34 | todo | Decide the short-term UX for non-editable generated or built-in palettes while the emitted API lacks a palette-catalog read | FACADE-33 | The Palettes page no longer implies support for animated or built-in palette data that the emitted API does not provide |
| FACADE-35 | todo | Rebuild the Scenes tool around saved scene CRUD plus homepage curation only, without assuming emitted effect catalog, palette catalog, or built-in lookup support | FACADE-20, FACADE-22 | The page uses only emitted scene operations and its editor behavior matches what can be expressed through current Scene records |
| FACADE-36 | todo | Decide whether the Scenes editor should temporarily narrow to raw record management, limited structural editing, or read-only inspection until missing supporting catalogs are restored | FACADE-35 | The supported Scenes UX is explicitly chosen and documented instead of half-preserving broken editor affordances |
| FACADE-37 | todo | Evaluate whether presets should remain an internal persistence surface or become a first-class browser tool now that presets are part of the emitted API | FACADE-01 | There is an explicit decision to either add a Presets page in a later backlog or keep presets out of navigation for now |

## Phase 4 - Navigation and Unsupported Behavior Containment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-40 | todo | Update shell-owned Settings and Tools overview pages so they advertise Outputs as supported-after-remap and Segments as supporting curation but limited by the missing activation mutation | FACADE-03, FACADE-30, FACADE-32 | Navigation, overview cards, and page promotion match the real emitted support level |
| FACADE-41 | todo | Remove or disable only the unsupported rendering actions inside Outputs or Segments flows rather than hiding the entire route when the underlying read and CRUD APIs exist | FACADE-30, FACADE-31, FACADE-32 | Unsupported behavior is explicit and localized instead of forcing full-route suppression |
| FACADE-42 | todo | Update Home-page quick links and launch language so the landing experience reflects supported rendering tools and known unsupported actions instead of historical feature inventory | FACADE-40 | Home no longer points users toward workflows the current API cannot complete |

## Phase 5 - Verification and Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-50 | todo | Add focused browser tests for the emitted system, rendering, scene, and palette contracts, including normalization helpers and degraded shell states | FACADE-14, FACADE-21, FACADE-22, FACADE-30, FACADE-31, FACADE-33, FACADE-35 | Tests cover the emitted contract shapes that now define browser behavior |
| FACADE-51 | todo | Run manual smoke against the native app using the emitted API: shell hydration, system brightness changes, output CRUD, segment-definition CRUD, palette CRUD, scene CRUD, and homepage curation | FACADE-30, FACADE-31, FACADE-33, FACADE-35, FACADE-40, FACADE-42 | The supported browser areas are verified end-to-end against the current backend |
| FACADE-52 | todo | Update the broad Vue rewrite backlog to mark obsolete API assumptions as superseded by this backlog | FACADE-01 | `002-vue-frontend-rewrite-backlog.md` no longer reads as if deleted API routes are still the implementation target |
| FACADE-53 | todo | Update relevant usage docs so browser API references match the emitted route set, compact rendering DTOs, and current page availability policy | FACADE-40, FACADE-42 | Docs no longer describe browser flows that require deleted routes or obsolete normalized DTOs as if they were still emitted |

## Sequencing Notes

- Finish the shell reset before rebuilding page-level browser flows so the shared chrome stops anchoring to deleted contracts.
- Treat the generated client as the source of truth even when the browser needs a local normalization seam on top of it.
- Outputs are no longer unsupported; the main work is remapping compact DTOs into the browser editor model.
- Segments are partially supported; keep definition CRUD, overview reads, and `segment.curated` homepage curation work moving while fencing off only the separate activation flow until the backend exposes a mutation route.
- Rebuild Scenes and Palettes around the contracts that actually exist now, even if that means temporarily narrowing editor capabilities.

## Source References

- `web/build-generated/http-openapi.json`
- `web/src/api/generated-client.ts`
- `web/src/shell/composables/useShellState.ts`
- `web/src/shell/composables/useGlobalLight.ts`
- `modules/web_frontend/web/composables/useOutputs.ts`
- `modules/web_frontend/web/composables/useSegments.ts`
- `modules/palette_management/web/composables/usePalettes.ts`
- `modules/scene_management/web/composables/useScenes.ts`
- `docs/usage/frontend-http-api-baseline.md`
- `docs/usage/app-state-ownership.md`
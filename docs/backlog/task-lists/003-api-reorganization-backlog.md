# Api Reorganization Backlog

Purpose: sequence the browser-side realignment work required after the backend HTTP API was heavily simplified and regenerated. This backlog treats `web/build-generated/http-openapi.json` and `web/src/api/generated-client.ts` as the current source of truth for shell and frontend work.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: Phase 0 complete. Phase 1 shell reset complete with brightness-only system mutation support; shell power remains intentionally unsupported while no dedicated power action exists. Backend OpenAPI emission now uses reusable component-backed request and response schemas for major HTTP controllers. Page remap phases are still not started.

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
- recreating legacy browser semantics on top of the emitted API when the emitted contract now defines different behavior, state shape, or mutation meaning
- adding new UI features beyond what the emitted API can currently support
- inventing fake browser contracts instead of normalizing the emitted DTOs that actually exist

## Current Generated API Inventory

The current emitted OpenAPI surface exposes 31 operations across these areas:

- `GET /api/openapi.json`
- `GET /api/system/`
- `POST /api/system/`
- `GET /api/system/hardware`
- rendering topology: output capabilities, output list and item CRUD, segment-definition item CRUD, segments overview
- runtime catalogs: effect catalog and palette catalog reads
- saved palettes: list, get, upsert, delete, homepage curation
- presets: list keys, get value, set value, delete value
- saved scenes: list, get, upsert, delete, homepage curation

The current emitted surface still does **not** expose several browser-facing contracts, including:

- the legacy route names `/api/system/runtime` and `/api/system/global-light` as separate endpoints; their data is now folded into `/api/system/`
- a dedicated system power mutation action separate from brightness control
- the legacy dedicated segment activation route such as `setRenderingSegmentEnabled`, which the frontend should stop expecting
- emitted generated-client operations for scene built-in lookup reads

The current emitted rendering output contract is now present, but it is a compact transport DTO using raw firmware keys such as `id`, `ttl`, `tp`, `drv`, `len`, `pin`, `pins`, `tim`, and `chan` instead of the older browser-normalized `{ outputKey, title, type, length, config }` shape.

The current emitted segment-definition contract now also uses the core persisted keys `ttl`, `id`, `cur`, and `runs[].out/ps/pl` instead of the former HTTP-local names `title`, `segmentKey`, `curated`, and `runs[].outputKey/pixelStart/pixelLength`.

The emitted OpenAPI document now also centralizes many request and response bodies under `components.schemas` and references them from operations with `$ref`. The generated client emits shared reusable TypeScript types for those schemas, but its `operationCatalog.bodyFields` metadata currently collapses to empty arrays for `$ref`-backed request bodies.

## Frontend Drift Summary

The highest-risk browser drift is no longer missing routes. It is now contract-shape drift.

- Shell work is already rebased onto the emitted system endpoints, but the current shell only writes brightness through `POST /api/system/`; power remains read-only shell state because there is still no dedicated power action and the shell does not collapse power writes into brightness writes.
- Generated request-body metadata is now partially drifting from the emitted spec because `operationCatalog.bodyFields` does not currently expand `$ref`-backed request bodies.
- Outputs and Segments pages still assume normalized DTOs, list envelopes, and request-wrapper shapes that no longer match the generated client.
- Segments still assume normalized DTOs and a dedicated activation mutation that the emitted API does not currently expose.
- Segment homepage visibility itself is already present through `SegmentDefinition.cur`.
- Palettes now have an emitted generated-client palette catalog operation, but the page still needs remap work to consume it alongside saved stopped palettes.
- Scenes now have emitted generated-client effect and palette catalog operations, but still assume built-in lookup reads in addition to Scene CRUD.
- Navigation and overview copy still need to reflect the fact that Outputs and Segments are both supportable after remap work.

## Phase 0 - Baseline and Contract Snapshot

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BAPI-01 | done | Snapshot the currently emitted OpenAPI operation list and response shapes in a frontend-facing reference note so shell and page work stop depending on stale route names | none | A concise checked-in note identifies the emitted operations, the missing legacy operations, and the browser areas impacted |
| BAPI-02 | done | Diff current shell and page composables against the emitted client and classify each dependency as `supported`, `needs remap`, or `partially supported` | BAPI-01 | Every current frontend API dependency is accounted for and grouped by page or shell area |
| BAPI-03 | done | Decide the short-term policy for unsupported or partial surfaces: remap, narrow UX, disable specific actions, or hide the route entirely | BAPI-02 | There is one explicit policy for Outputs, Segments, and any tool pages whose browser assumptions still exceed backend coverage |

## Phase 1 - Shell Contract Reset

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BAPI-10 | done | Replace the shell's legacy runtime plus global-light split with one system-status read model derived from `GET /api/system/` | BAPI-02 | Shell hydration uses emitted `getSystemStatus` data only and no longer references deleted runtime or global-light client methods |
| BAPI-11 | done | Rework shell control mutations around `POST /api/system/` and its `action` plus `outcome` envelope instead of dedicated global-light endpoints; keep brightness writable and explicitly narrow shell power control while no dedicated power action exists | BAPI-10 | Brightness writes call the emitted system mutation route, the shell no longer calls deleted power or brightness endpoints, and shell power behavior is intentionally exposed as unsupported or disabled rather than routed through deleted APIs |
| BAPI-12 | done | Update shell freshness, status-pill, and degraded-state composition to use the emitted `ready`, `degraded`, `lifecycleState`, and `degradedReasons` fields while keeping freshness based on shell-local refresh recency | BAPI-10 | Shell summary text, attention states, and notifications are computed from the emitted system payload rather than old field names, and freshness no longer depends on deleted runtime metadata |
| BAPI-13 | done | Decide whether `/api/system/hardware` belongs in always-on shell hydration or only in settings and diagnostics flows | BAPI-10 | Hardware snapshot usage is intentionally scoped instead of being opportunistically fetched everywhere |
| BAPI-14 | done | Rewrite shell unit tests around the emitted client operations and current response shapes | BAPI-10, BAPI-11, BAPI-12 | Shell tests no longer mock deleted client methods or deleted types |

## Phase 2 - Shared Browser API Layer Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BAPI-20 | todo | Introduce a thin frontend-owned normalization layer for emitted rendering, scene, and palette records instead of depending on deleted generated-client DTO names | BAPI-02 | Browser code imports local normalized helpers where needed and does not alias missing generated symbols back into existence |
| BAPI-21 | todo | Normalize compact rendering output DTOs into the browser editor model `{ outputKey, title, type, length, config }` and translate outgoing drafts back into compact emitted request DTOs | BAPI-20 | Outputs and Segments pages can consume stable browser models while the transport layer stays aligned with the emitted compact contract |
| BAPI-22 | todo | Normalize saved-scene stage parameters and saved-palette stop data at one boundary so page components consume stable browser view models instead of raw emitted arrays or encoded stop strings | BAPI-20 | Scenes and palettes pages each have one explicit translation seam from emitted DTOs into browser editing models |
| BAPI-23 | todo | Add an API drift check for the frontend that fails fast when `http-openapi.json` changes in a way that invalidates browser assumptions | BAPI-20 | The frontend has a repeatable check or test that highlights generated API drift before manual smoke testing |
| BAPI-24 | todo | Fix or work around generated-client request-body metadata so `$ref`-backed request schemas do not emit empty `operationCatalog.bodyFields` arrays | BAPI-20 | Frontend code that inspects generated operation metadata can recover request-body field inventories for component-backed request bodies, or a replacement metadata path is documented and adopted |

## Phase 3 - Pages Backed by the Current API

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BAPI-30 | todo | Rebuild the Outputs tool around emitted output CRUD, output capabilities, and hardware snapshot using the new rendering normalization seam | BAPI-20, BAPI-21 | The page loads, edits, deletes, and creates outputs through the emitted rendering contract without assuming legacy wrapper DTOs |
| BAPI-31 | todo | Rebuild the Segments tool around emitted segments overview and segment-definition CRUD while using normalized output records for run editing | BAPI-20, BAPI-21 | The page supports segment definition reads and CRUD through the emitted routes and no longer depends on deleted wrapper DTOs |
| BAPI-32 | todo | Remove the stale dedicated segment-activation call path from the frontend while keeping show-on-home behavior on `SegmentDefinition.cur` | BAPI-31 | The Segments page preserves definition-owned homepage curation and no longer treats the deleted dedicated activation route as a required backend contract |
| BAPI-33 | todo | Rebuild the Palettes tool around the emitted palette catalog, saved stopped palettes, and homepage curation surface | BAPI-20, BAPI-22 | The page consumes the generated-client palette catalog and saved-palette operations without falling back to deleted client names or ad-hoc transport assumptions |
| BAPI-34 | todo | Decide the short-term UX for non-editable generated or built-in palettes while the emitted API still lacks richer palette metadata beyond the catalog read | BAPI-33 | The Palettes page no longer implies palette-editing capabilities beyond what the emitted catalog and saved-palette contracts actually provide |
| BAPI-35 | todo | Rebuild the Scenes tool around saved scene CRUD, homepage curation, and the emitted effect and palette catalog reads while narrowing behavior that still depends on built-in lookup support | BAPI-20, BAPI-22 | The page uses the generated-client catalog reads that now exist and narrows only the workflows that still depend on missing lookup data |
| BAPI-36 | todo | Decide whether the Scenes editor should temporarily narrow to raw record management, limited structural editing, or read-only inspection until missing supporting catalogs are restored | BAPI-35 | The supported Scenes UX is explicitly chosen and documented instead of half-preserving broken editor affordances |
| BAPI-37 | todo | Evaluate whether presets should remain an internal persistence surface or become a first-class browser tool now that presets are part of the emitted API | BAPI-01 | There is an explicit decision to either add a Presets page in a later backlog or keep presets out of navigation for now |

## Phase 4 - Navigation and Unsupported Behavior Containment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BAPI-40 | todo | Update shell-owned Settings and Tools overview pages so they advertise Outputs and Segments as supported-after-remap without implying the deleted dedicated activation route still exists | BAPI-03, BAPI-30, BAPI-32 | Navigation, overview cards, and page promotion match the real emitted support level |
| BAPI-41 | todo | Remove stale rendering actions inside Outputs or Segments flows rather than hiding the entire route when the underlying read and CRUD APIs exist | BAPI-30, BAPI-31, BAPI-32 | Obsolete frontend-only actions are removed and the remaining route behavior matches the emitted API |
| BAPI-42 | todo | Update Home-page quick links and launch language so the landing experience reflects supported rendering tools and known unsupported actions instead of historical feature inventory | BAPI-40 | Home no longer points users toward workflows the current API cannot complete |

## Phase 5 - Verification and Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| BAPI-50 | todo | Add focused browser tests for the emitted system, rendering, scene, and palette contracts, including normalization helpers and degraded shell states | BAPI-14, BAPI-21, BAPI-22, BAPI-30, BAPI-31, BAPI-33, BAPI-35 | Tests cover the emitted contract shapes that now define browser behavior |
| BAPI-51 | todo | Run manual smoke against the native app using the emitted API: shell hydration, system brightness changes, output CRUD, segment-definition CRUD, palette CRUD, scene CRUD, and homepage curation | BAPI-30, BAPI-31, BAPI-33, BAPI-35, BAPI-40, BAPI-42 | The supported browser areas are verified end-to-end against the current backend |
| BAPI-52 | todo | Update the broad Vue rewrite backlog to mark obsolete API assumptions as superseded by this backlog | BAPI-01 | `002-vue-frontend-rewrite-backlog.md` no longer reads as if deleted API routes are still the implementation target |
| BAPI-53 | todo | Update relevant usage docs so browser API references match the emitted route set, compact rendering DTOs, and current page availability policy | BAPI-40, BAPI-42 | Docs no longer describe browser flows that require deleted routes or obsolete normalized DTOs as if they were still emitted |

## Sequencing Notes

- Finish the shell reset before rebuilding page-level browser flows so the shared chrome stops anchoring to deleted contracts.
- Treat the generated client as the source of truth even when the browser needs a local normalization seam on top of it.
- Treat normalization as a transport-to-view-model translation layer, not as a compatibility shim that revives legacy route semantics, legacy action meanings, or legacy page behavior on top of the new API.
- When a UI workflow conflicts with the emitted API's current semantics, update the UI workflow to match the emitted contract instead of rebuilding the old browser behavior through local interpretation glue.
- Treat shared generated schema types as authoritative for request and response payloads, but do not rely on `operationCatalog.bodyFields` for ref-backed request bodies until BAPI-24 is resolved.
- Outputs are no longer unsupported; the main work is remapping compact DTOs into the browser editor model.
- Segments are supportable after remap; keep definition CRUD, overview reads, and `segment.cur` homepage curation work moving while removing the stale dedicated activation expectation from the frontend.
- Rebuild Scenes and Palettes around the contracts that actually exist now, using the newly emitted catalog reads while still narrowing editor capabilities that depend on missing built-in lookup data.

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
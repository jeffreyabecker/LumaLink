# Rendering Scene Facade Backlog

Purpose: sequence the low-risk facade refactor that makes Scenes the primary frontend-facing render-intent contract while keeping the current backend render-state and staging internals largely intact.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: Phases 1, 2, and 4 complete. Phase 3 is complete for current shipped settings surfaces, with future Scene-assignment UX deferred to a dedicated creative-control surface.

## Scope

This backlog covers:
- establishing Scene apply as the primary creative-control workflow for future browser clients
- reducing the frontend-facing segment render-state API surface
- adding a definition-owned `curated` flag on segment definitions so home-screen segment availability is topology-owned rather than render-state-owned
- moving granular segment render-state mutation endpoints behind an internal-only contract boundary
- keeping browser segment-management state definition-first so it does not grow palette/effect/render-mode editing responsibilities
- ensuring output and segment-definition topology edits are treated as direct descriptor mutations rather than render-draft operations once browser cleanup lands
- ensuring segment definition add, remove, and curation changes update runtime segment registration so the rendering pipeline reflects committed topology correctly
- preserving current `RenderingManager`, `ConfiguredRenderStateStore`, and `render-state.msgpack` internals

## Non-Goals

- redesigning persisted render-state shape
- removing `ConfiguredRenderSegmentState`
- removing `SegmentRenderMode`
- replacing the current render command vocabulary
- changing render-loop behavior or render-pipeline ownership
- introducing shipped default Scenes or presets

## Architectural Rules

- Keep `SceneManager` as the persisted owner of Scene definitions and homepage Scene curation.
- Keep `RenderingManager` as the owner of committed configured render state during this phase.
- Treat granular segment render-state mutation APIs as firmware-internal after the facade lands.
- Frontend settings pages should operate on intent-level concepts first: topology, activation, and Scene assignment.
- Treat segment home-screen availability as segment-definition metadata via a persisted `curated` flag rather than as a side effect of render-state-record existence.
- Ensure runtime segment registration follows committed segment definitions and committed render-state ownership deterministically so add, remove, and curation changes do not leave stale pipeline membership behind.
- Do not assume an existing browser render-intent editor must be preserved or migrated; this backlog defines the contract for future browser flows.
- Do not widen browser-side draft state when Scene apply can express the mutation more directly.
- Do not treat output or segment-definition edits as buffered render-draft operations.
- Once browser topology flows are definition-only, topology writes must not return `409` solely because a render-intent draft exists; the backend should bypass, invalidate, or deterministically rebase draft state instead of blocking descriptor CRUD.

## Work Phases

## Phase 1 - Contract and Ownership Alignment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-01 | done | Confirm the facade target contract against `docs/backlog/plan/pipeline-simplification-options.md` and `docs/usage/app-state-ownership.md` | none | The backlog and ownership notes agree that Scene apply is the primary frontend creative-control contract while configured render state remains manager-owned backend truth |
| FACADE-02 | done | Define the frontend-supported render API surface as `segments/overview`, `segment-state enabled`, `Scene apply`, and read-only segment-state queries | FACADE-01 | A stable list of public endpoints is documented and all displaced granular endpoints are identified as internal-only |
| FACADE-03 | done | Define the internal-only status of granular segment-state mutation endpoints for palette, effect stages, render mode, and display | FACADE-02 | Firmware-only endpoints have a documented routing or visibility rule and no frontend page depends on them |

### Phase 1 Outcome

Agreed public browser-facing contract for this phase:

- `getRenderingOutputs` and `getRenderingOutput` remain public for topology reads.
- `getRenderingOutputCapabilities` remains public for output-definition authoring.
- `addRenderingOutput` and `removeRenderingOutput` remain public as topology CRUD endpoints.
- `getRenderingSegmentDefinition`, `addRenderingSegmentDefinition`, and `removeRenderingSegmentDefinition` remain public as topology CRUD endpoints, and segment definitions gain a persisted `curated` flag.
- `getRenderingSegmentsOverview` remains the primary browser segment overview read and should project home-screen segment availability from the definition-owned `curated` flag.
- `getRenderingSegmentStates` and `getRenderingSegmentState` remain public as read-only diagnostics or advanced inspection surfaces and do not determine home-screen visibility.
- `setRenderingSegmentEnabled` remains public as the lightweight activation toggle.
- `applySceneDefinition` remains the primary public creative-control mutation path.

Agreed ownership and behavior decisions captured in Phase 1:

- Segment home-screen visibility is definition-owned metadata via `segment.curated`; it is not inferred from configured render-state-record existence.
- Segment-definition persistence must round-trip `curated` as part of normal topology CRUD rather than through a separate homepage-curation side channel.
- Overview and home-facing projections should treat `curated` as the source of segment availability and should not reinterpret render-state diagnostics as homepage eligibility.
- Runtime segment registration must track committed segment-definition add, remove, and `curated` transitions so the rendering pipeline does not retain stale membership or miss newly eligible segments.

Agreed methods removed from the browser-facing contract and retained only as firmware-internal endpoints:

- `setRenderingSegmentRenderMode`
- `setRenderingSegmentPalette`
- `replaceRenderingSegmentEffectStages`
- `setRenderingSegmentEffectStage`
- `removeRenderingSegmentEffectStage`
- `setRenderingSegmentDisplay`
- `applyRenderingDraft`
- `discardRenderingDraft`

Internal-only routing expectation for displaced granular mutation handlers:

- keep these handlers available only for firmware-owned diagnostics or tightly controlled internal flows under an internal prefix such as `/api/internal/rendering/...`
- do not preserve or add browser-facing compatibility paths for deleted legacy modules or pages
- remove the displaced granular mutation operations from the normal generated browser client surface
- keep topology CRUD public and treat it as descriptor mutation rather than render-draft authoring

## Phase 2 - Firmware HTTP Facade

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-04 | done | Add or finalize the primary Scene-apply HTTP endpoint for multi-segment apply with abstract parameter inputs | FACADE-03 | Browser clients can apply one Scene to one or more target segments without calling per-property render-state endpoints |
| FACADE-05 | done | Gate granular render-state mutation handlers behind an internal-only route prefix or equivalent non-public contract boundary | FACADE-03 | Existing advanced handlers remain available only for firmware-owned diagnostics or controlled internal flows and are no longer part of the supported browser contract |
| FACADE-05A | done | Extend segment-definition contracts and persistence so each segment definition carries a persisted `curated` flag and the overview projection reports definition-owned home-screen availability from that flag | FACADE-03 | Segment definition CRUD round-trips `curated`, the persisted definition store keeps it, and overview/home projections no longer infer segment visibility from render-state-record existence |
| FACADE-06 | done | Preserve read-only configured render-state queries for diagnostics and advanced inspection | FACADE-05 | Current state remains observable without implying that the frontend should mutate it directly |
| FACADE-06A | done | Publish deterministic runtime registration changes when segment definitions are added, removed, or have their `curated` flag changed so the rendering pipeline reflects committed segment topology correctly | FACADE-05A | Runtime segment membership updates correctly for add/remove/curation transitions, removed definitions are pruned from the pipeline, and newly eligible definitions are registered without requiring ad hoc render-state repair |
| FACADE-07 | done | Add controller and contract tests proving Scene apply is sufficient for browser-side creative assignment workflows | FACADE-04, FACADE-06 | Tests cover successful Scene apply, validation failures, and read-after-write visibility |

## Phase 3 - Frontend Simplification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-08 | deferred | Introduce browser render-intent flows, if and when they are added, on top of Scene apply instead of granular palette/effect/render-mode mutation calls | FACADE-04 | Any future dedicated creative-assignment browser workflow calls the Scene-apply contract only and does not expand the Segments settings page beyond topology, curation, and activation |
| FACADE-09 | done | Keep the segment-management composable and page state focused on topology, the definition-owned `curated` flag, and activation, and add Scene-assignment state only when a concrete browser workflow needs it | FACADE-05A | The browser does not hold local state for palette source, effect stages, or render mode on settings pages; the home-screen toggle edits `segment.curated`; and the Segments settings page remains topology-and-curation only |
| FACADE-10 | done | Remove or isolate generated-client operations that remain firmware-internal after the facade change | FACADE-05 | The browser-facing API client surface reflects the supported contract and internal-only operations are no longer part of normal page workflows |
| FACADE-11 | done | Add browser tests covering the `curated` home-screen toggle, activation toggles, segment overview refresh flows, and any newly introduced Scene-apply UX | FACADE-09, FACADE-10 | Frontend tests prove the supported intent-driven workflows, the home-screen toggle is definition-owned, activation remains a lightweight toggle, and no page requires granular mutation endpoints |

## Phase 4 - Documentation and Validation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FACADE-12A | done | Decouple topology mutation endpoints from render-draft conflict handling after frontend cleanup makes Outputs and Segments definition-only | FACADE-09, FACADE-10 | `POST`, `PUT`, or `DELETE` topology mutations for outputs and segment definitions, including `curated` updates, no longer fail only because a staged render-intent draft exists; any draft invalidation or rebase behavior is explicit, deterministic, and covered by tests |
| FACADE-12 | done | Update `docs/usage/app-state-ownership.md` to describe the facade boundary clearly: frontend uses Scene apply, backend still owns granular configured render state | FACADE-09 | Ownership notes accurately describe the supported frontend contract and retained backend internals |
| FACADE-13 | done | Update relevant web or contract guidance docs to remove any expectation of browser-driven per-property render-state editing and to describe segment home-screen visibility as definition-owned `curated` metadata | FACADE-09 | Documentation matches the simplified frontend responsibilities and the home-screen contract no longer points at render-state-record existence |
| FACADE-14 | done | Run native and frontend validation covering Scene apply, `curated` home-screen toggles, activation toggles, topology CRUD without draft-driven `409` conflicts, correct rendering-pipeline add/remove behavior, and regression-free existing render-state persistence | FACADE-07, FACADE-11, FACADE-12A, FACADE-12 | Tests and smoke flows confirm the facade change did not alter persisted configured render behavior, topology edits are no longer blocked by unrelated render drafts, home-screen visibility follows `segment.curated`, and the rendering pipeline tracks segment add/remove transitions correctly |

## Sequencing Notes

- Land the contract boundary before simplifying browser state so frontend work has a stable target.
- Keep backward-compatible firmware internals until any future browser workflow is built on the Scene-first contract instead of the granular mutation surface.
- Land the segment-definition `curated` flag and its overview projection before introducing any new home-screen segment UX so homepage visibility is definition-owned from the start.
- Keep the Segments settings page topology-and-curation only; do not place Scene assignment or other creative-intent editing on that screen.
- Land the browser cleanup that makes Outputs and Segments definition-only before removing topology or render-draft coupling, so the backend no longer needs to preserve accidental draft-era behavior for topology edits.
- Treat rendering-pipeline membership updates for segment add/remove/curation transitions as part of the same topology contract rather than as a follow-up cleanup.
- Prefer route or handler gating over deleting advanced endpoints immediately.
- Treat this backlog as the prerequisite baseline for the deeper persistence rewrite in `004-scene-assignment-render-state-refactor-backlog.md`.

## Source References

- [../plan/pipeline-simplification-options.md](../plan/pipeline-simplification-options.md)
- [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md)
- [../../usage/render-runtime-rewrite-boundary.md](../../usage/render-runtime-rewrite-boundary.md)
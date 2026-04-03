# PicoLED Web Frontend Core App Backlog

Purpose: implement the core `web_frontend` pages and shared browser-side behaviors required by the proposed UX, with the Home screen as the main runtime usage surface for applying Scenes and palettes to segments, alongside Settings-owned Scene, palette, and segment management screens.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/web-landing-page-ux-recommendations.md`
- `docs/usage/web-ui-module-integration-architecture.md`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`

## Current Audit Summary

The browser-side shell and build pipeline exist, and much of the earlier shell-oriented groundwork is already landed, but the core app experience still needs substantial page work.

- The shell groundwork that used to dominate early backlog phases is now largely complete, so the remaining work should concentrate on runtime usage screens.
- The existing `web_frontend` landing page is still lightweight and does not yet implement the Home screen as the main runtime apply surface for Scenes, palettes, and segment targeting.
- The current app now exposes a Settings-owned palette management destination with presets-backed stopped-palette editing, built-in animated catalog browsing, and curated palette selection, while live preview or apply behavior remains future work.
- The current app does not yet have a `web_frontend`-owned Settings Scene manager or builder that subsumes the separate Scene editor workflow.
- The current app now ships a Settings-owned presets-backed palette management screen with durable browser-side cache hydration; output-targeted live preview or apply flows remain future work.
- The current app does not yet implement the intended apply-to-all-by-default targeting model with explicit per-segment override from Home.
- The mobile Home experience does not yet bias hard enough toward the most collapsed possible segment-targeting view.
- Output capability and hardware-availability groundwork for output-management screens now exists, but the corresponding browser UX still needs to be planned and implemented as a later phase of this backlog.
- The current outputs and Segments pages still lean too directly on low-level generated rendering operations; they need browser-side service seams above the stable `web/src/api/` surface that preserve the documented distinction between descriptor catalog state, committed render-state, and page-local draft state.

## Scope

This backlog owns:

- page implementations under `modules/web_frontend/web/` for the core destination set,
- shared browser-side hydration and interaction logic needed by those pages,
- page-local styling and component-level utilities that stay inside `web_frontend`,
- output-management screens that consume the existing output capability and hardware-availability reads,
- page-entry and interaction patterns that stay inside `web_frontend`.

This backlog does not own:

- shell-owned navigation or chrome behavior,
- backend contract or msgbus implementation,
- output capability discovery or hardware-availability queries themselves,
- non-core module tools such as Render Stream.

## Implementation Rules

- Keep page implementations framework-free and aligned with the existing Vite plus vanilla JavaScript architecture.
- Keep Home as the primary runtime usage screen for applying saved Scenes, curated palettes, and the dynamic single-color path to segments.
- Keep apply scope biased toward speed: apply-to-all is the default, with explicit opt-in selection for individual segments.
- Keep breakpoint behavior intentional: mobile should default to the most collapsed practical segment-list view even if that makes repeated per-segment interactions tedious.
- Desktop can expose richer active-state summaries and segment targeting context, but should still preserve the same default apply-to-all model.
- Treat the Scene manager as a Settings-owned Scene authoring, curation, and runtime-preview surface rather than preserving a separate editor module.
- Treat palette management as a Settings-owned curation and editing destination backed by durable presets-store reads plus browser-side cache hydration.
- Keep browser-side state as a projection over backend-owned contracts; do not create new browser-side sources of truth for runtime control state.
- Treat output-management UI as a distinct dedicated page set inside this backlog that consumes the existing capability catalog and live hardware-availability queries without redefining those backend contracts.

## Phase A - Home Screen Runtime Usage

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-01 | todo | Define the Home screen as the main runtime usage model for Scenes, palettes, and segment targeting | WFC-10, WFC-11, WFC-09 | The backlog documents one coherent Home interaction model centered on applying saved Scenes, curated palettes, and the dynamic single-color path to runtime segments after the underlying Scene, palette, and segment destinations define the records and targeting surfaces Home depends on |
| WFC-02 | todo | Define the Home-screen projection and apply helpers for runtime launch, scope selection, and segment targeting | WFC-01, WFC-10, WFC-11, WFC-09 | `web_frontend` has one consistent browser-side adaptation seam for Home status, curated launch items, selected apply scope, and segment-targeting projection without inventing new browser-owned render truth |
| WFC-14 | todo | Create a Scene-spec runtime component that renders Scene UI and generates the settings payload to apply | WFC-02, WFC-07, WFC-11 | `web_frontend` has one reusable runtime component that can take a saved Scene spec, render the required user-facing controls from that spec, and produce the concrete settings payload Home apply flows send to the backend |
| WFC-03 | todo | Implement Home apply flows for curated Scenes, curated palettes, and the dynamic single-color palette path | WFC-02, WFC-10, WFC-11, WFC-09, WFC-13, WFC-14 | From Home, users can apply curated Scenes, curated palettes, and an on-the-fly single-color palette path to the current apply scope without detouring into management screens |
| WFC-04 | todo | Implement the apply-to-all-by-default targeting model with explicit individual-segment override | WFC-02, WFC-03, WFC-10 | Home defaults to applying changes to all active segments, while still allowing the user to switch into an explicit per-segment targeting mode when needed |
| WFC-05 | todo | Implement the mobile-first collapsed segment list and drill-in targeting behavior | WFC-03, WFC-04, WFC-10 | On phones, the segment list stays as collapsed as possible by default and requires explicit drill-in to target individual segments, even when that makes repetitive per-segment actions more tedious |
| WFC-06 | todo | Implement Home runtime controls, status summary, and fast navigation handoff without recreating shell chrome | WFC-03, WFC-04, WFC-05 | Home exposes power, brightness, active-runtime summary, and handoff into the Settings-hosted Scene management, palette management, and Segments screens while staying focused on runtime application rather than shell duplication |

### Phase A Home Screen Design

Core concept:

- Home is the main runtime usage screen in the app.
- The primary job of Home is to let the user apply Scenes and palettes to segments quickly.
- Home should support both curated saved items and the dynamic single-color palette path as first-class launch surfaces.
- Home should reuse a Scene-spec runtime component that takes a saved Scene spec, renders the runtime UI required by that spec, and produces the settings payload sent during apply flows.
- Home depends on the Settings-hosted Scene manager, palette management screen, and Segments screen to define the saved-item sets, curation surfaces, and segment-targeting model that it reuses as a runtime apply surface.

Apply-scope model:

- Home should be apply-to-all by default.
- Users should only move into individual-segment targeting when they explicitly opt out of the default global apply scope.
- The UI should make the current apply scope obvious before the user commits a Scene or palette change.

Segment targeting model:

- The Home screen should still allow individual segment selection when the user needs it.
- Segment targeting should feel secondary to the default apply-to-all path rather than appearing as the primary mode of the screen.
- The segment list on Home is for target selection and scope adjustment, not for deep per-segment authoring.

Mobile behavior:

- Mobile should default to the most collapsed possible view of the segments list.
- That collapsed default is preferred even if it causes more repetitive taps when the user wants to apply settings to individual segments.
- Mobile Home should therefore optimize for the fast common path of apply-to-all rather than for low-friction per-segment batch editing.

## Phase B - Scene Manager And Builder

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-07 | done | Define a reusable presets-backed Scene service with durable browser-side caching | none | `web_frontend` now has one browser-side Scene-management service seam for listing, loading, saving, deleting, and curating Scene specs from the presets store, reading legacy `composite_effects/` keys for migration compatibility, and durably caching saved Scene records plus curation metadata for warm-start hydration |
| WFC-11 | done | Implement the Scene manager or builder screen that subsumes the old standalone authoring workflow | WFC-01, WFC-07 | `web_frontend` now ships a Settings-owned Scenes screen where users can browse saved Scene records, create or edit or duplicate or delete Scenes, curate which ones appear on Home, define ordered stage pipelines plus abstract control descriptors through one builder workflow, and inspect the generated Scene spec plus resolved runtime payload without depending on the old standalone composite page |
| WFC-12 | todo | Implement live preview and apply flows for Scene editing with output and palette targeting | WFC-02, WFC-07, WFC-11 | While editing a Scene, users can select an output and a palette, live-apply the current Scene build to that target, and iterate without leaving the editor workflow |

### Phase B Scene Manager Design

Core concept:

- The Scene destination should live under Settings rather than as a top-level runtime destination. It becomes the primary Scene manager and builder inside `web_frontend`.
- This work subsumes the old separate Scene editor workflow rather than preserving it as the advanced authoring path.
- The primary records on the page are saved Scenes backed by the presets store.

Service and persistence rules:

- One reusable browser-side Scene service should own presets-store reads, writes, deletes, list projection, and curation metadata for Scene records.
- That service should durably cache the Scene list and record payloads in browser storage so page loads can hydrate from the last known good snapshot before the live presets-store refresh completes.
- The durable browser cache is a performance layer only. The presets store remains the authoritative source of truth for saved Scenes.
- Cache invalidation should be version-aware or timestamp-aware so stale browser cache entries do not silently overwrite fresher presets-store records.

Scene management requirements:

- Users should be able to browse a list of saved Scenes.
- Users should be able to add a new Scene, remove an existing Scene, and edit an existing Scene.
- Users should be able to curate which Scenes are surfaced on the main screen.
- The list view should make curation state visible rather than hiding it behind a separate management mode.

Scene editing requirements:

- Editing must allow the user to define the effect pipeline stages that make up the Scene.
- Stage editing must cover stage ordering, stage creation and removal, and stage effect-id selection.
- Editing must also allow the user to define and revise the Scene spec associated with that Scene.
- The editor should treat pipeline-stage structure and Scene-spec authoring as one coherent workflow rather than as separate disconnected tools.

Live preview requirements:

- While editing, users must be able to choose an output target for preview.
- While editing, users must also be able to choose a palette target or palette input used by the Scene preview.
- The editor must support live-apply of the current in-progress Scene so users can iterate without leaving the Scene workflow.
- Live preview state is draft-only browser state layered over authoritative backend-owned runtime state. It must not silently become the persisted Scene record until the user explicitly saves.

## Phase C - Palette Management And Curation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-08 | done | Define a reusable presets-backed palette management service with durable browser-side caching | none | `web_frontend` now has one browser-side palette-management service seam for listing, loading, saving, deleting, and curating stopped palettes from the presets store, merging in built-in animated palette inventory, and durably caching saved palette records plus curation metadata for warm-start hydration |
| WFC-09 | done | Implement the palette management or curation screen for stopped and baked animated palettes | WFC-01, WFC-08 | `web_frontend` now ships a Settings-owned Palettes screen where users can create, edit, duplicate, and delete saved stopped palettes, browse read-only built-in animated palettes, curate entries from both sources through one destination, and rely on landed model, service, and cache tests for the first-pass browser-side palette workflow |
| WFC-13 | todo | Implement live preview and apply flows for palette editing with output-targeted static-effect preview | WFC-02, WFC-08, WFC-09 | While editing a palette, users can select an output and have the frontend automatically configure a static effect plus live-apply the palette to preview edits without leaving the palette workflow |

### Phase C Palette Management Design

Core concept:

- The palette destination should live under Settings as a management and curation screen, not just a picker.
- The page should unify user-managed stopped palettes and baked-in animated palettes in one destination while keeping their ownership differences explicit.
- The primary saved records are presets-store-backed stopped palettes, with baked animated palettes projected alongside them as read-only built-ins.

Service and persistence rules:

- One reusable browser-side palette management service should own presets-store reads, writes, deletes, list projection, and curation metadata for stopped palettes.
- That service should also merge baked animated palette inventory into the page view model without trying to persist those built-ins back into the presets store.
- The service should durably cache stopped palette records and curation metadata in browser storage so page loads can hydrate from the last known snapshot before live refresh completes.
- The durable browser cache is only a read-acceleration layer. The presets store remains authoritative for saved stopped palettes and curated selections that belong to that store-backed domain.

Palette management requirements:

- Users should be able to browse and manage a list of saved stopped palettes.
- Users should be able to add, remove, and edit stopped palettes.
- Users should be able to browse the list of baked-in animated palettes even though those are not editable presets-store records.
- Users should be able to curate which palettes from both the stopped and animated sets are surfaced on the main screen.

Palette editing requirements:

- Palette editing should focus on stopped-palette authoring and revision.
- While editing, the user must be able to choose an output target for preview.
- The preview flow should automatically configure a static effect on that target and live-apply the palette under edit so the editing experience does not require separate effect setup work.
- Live preview state is draft-only browser state layered over authoritative backend-owned runtime state. It must not silently become the persisted palette record until the user explicitly saves.

## Phase D - Output Management Screens

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-19 | done | Define the output-management page inventory, route ownership, and view-model seams for configured outputs, capability hints, and live availability state | WFC-01 | `web_frontend` has one clear output-management page shape and client adaptation seam that consumes the existing output capability and availability reads without inventing new browser-owned source data |
| WFC-20 | done | Implement output list and inspect flows that distinguish configured outputs, supported output types, and temporarily unavailable hardware-backed options | WFC-19 | Users can browse existing outputs, inspect type-specific configuration shape and description data, and see the difference between static support and live availability without reverse-engineering backend payloads |
| WFC-21 | done | Implement output create or edit entry flows that render per-type field shapes from descriptor-backed metadata and respect availability constraints | WFC-19, WFC-20 | Output-management screens can drive create or edit flows from the backend-provided per-type metadata, while clearly blocking or explaining unavailable hardware-backed options |
| WFC-22 | done | Add browser-side tests and documentation for output-management browsing, type-specific form projection, and availability-aware UX behavior | WFC-20, WFC-21 | Tests cover capability-versus-availability presentation and per-type field projection, and the docs describe the output-management page ownership and dependency on backend-provided output metadata |
| WFC-23 | todo | Define a browser-side output management service that treats the generated `web/src/api/` client as infrastructure rather than the page-facing API layer | WFC-19, WFC-20, WFC-21 | `web_frontend` has one reusable output-management service seam above the stable generated API surface exposed through `web/src/api/index.js` and `web/src/api/spec.js` that composes output descriptors, capability metadata, hardware availability, and the documented output-to-segment bridge semantics without teaching pages to reason directly about low-level generated operations |
| WFC-24 | todo | Refactor the output-management page to consume an explicit descriptor-versus-derived projection from the new output service | WFC-23 | The output page no longer calls low-level generated API operations directly for its page semantics, and its view model keeps output descriptor state separate from derived companion segment or render-state implications so editing an output does not blur descriptor ownership with rendering-side side effects |

## Phase E - Segments

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-10 | done | Implement the Segments page as the segment library and active render-set curation surface | WFC-01, WFC-02, WFC-04 | `web_frontend` now ships a Settings-owned Segments page that hydrates from `rendering.segments.overview.get`, saves catalog-backed definition edits through `rendering.segment-definition.add/remove`, and stages active-set membership through `rendering.segment-state.upsert/remove` plus explicit apply or discard controls |
| WFC-25 | todo | Define a browser-side Segments service that preserves the distinction between segment definitions and committed render-state | WFC-10 | `web_frontend` has one reusable Segments service seam above the stable generated API surface that composes segment catalog entries, committed active render-state snapshots, and page-ready overview data while keeping definition ownership and render-state ownership explicit in the returned model |
| WFC-26 | todo | Refactor the Segments page to consume the new Segments service rather than treating generated rendering operations as its semantic API layer | WFC-25 | The Segments page loads, mutates, and reprojects through a dedicated browser-side Segments service, and its page model keeps definition edits, active-set membership, committed render-state summaries, and page-local draft state as separate concerns rather than flattening them into one ambiguous segment record |

### Phase E Segments Screen Design

Core concept:

- The Segments page lives under Settings and serves as the segment library and curation page rather than a narrow active-now inspector.
- The primary records on the page are segment definitions from the catalog, not only currently active render-state entries.
- The page has two coupled jobs on one screen: curate segment definitions and curate membership in the active render state.
- Active render-state membership should be controlled by one simple checkbox on each segment definition so activation does not feel like a separate mode or secondary workflow.

Ownership alignment:

- Segment definitions remain catalog data backed by `segments.msgpack`.
- Active render-state membership remains committed render intent backed by the sparse `render-state.msgpack` active set.
- The browser should project those two backend-owned sources together into one list model and must not invent its own third state tier for "selected", "armed", or "present in library but locally active".
- A checked active-state box means the segment currently has a committed render-state entry. An unchecked box means the definition exists in the catalog but is not currently part of the active render state.

Primary page structure:

- Header summary: total segment definitions, active count, inactive count, and a concise scope explanation that this page manages both library entries and active render membership.
- Library list: one list row or card per segment definition with the active checkbox, title, key, output mapping summary, pixel-range summary, and compact active-pipeline summary when active.
- Definition inspector: create or edit form for the selected segment definition with topology and scope fields only.
- Quick curation rail or panel: lightweight actions such as add segment, duplicate definition, remove definition, activate, deactivate, and jump to Effects or Palettes for the selected active segment.

List item requirements:

- Each segment definition row should show a stable title, the segment key, the mapped output or outputs, and the resolved coverage summary such as start, length, or addressing mode.
- The row should include one checkbox labeled for active render-set membership rather than a separate add button and remove button pair.
- When active, the row should also show a compact rendering summary: enabled state, render mode, primary effect label, and palette label when available.
- When inactive, the row should clearly show that the definition exists but no active render-state entry is currently committed.
- The row should expose direct edit and delete actions for the definition itself, with delete copy making the active-state cascade explicit.

Definition editing scope:

- Segment create or edit flows should own definition concerns such as key, title, output binding, addressing or range, and any future definition metadata.
- The Segments page should not become a deep effect-stage editor. Rendering-pipeline authoring stays on the Scene manager, palette management screens, or later dedicated editors.
- If a segment is active, the page may show its current pipeline summary and provide handoff actions, but detailed pipeline editing should remain progressive disclosure into the owning pages.

Active checkbox behavior:

- Checking the box should add the segment definition to the active render state by issuing the catalog-backed activation mutation.
- Unchecking the box should remove the committed active-state entry while preserving the segment definition in the library.
- The checkbox should be optimistic only within the normal buffered render-edit model. If apply is required by the landed backend behavior, the page should reflect draft-versus-committed state clearly without inventing a browser-owned source of truth.
- If the active-state mutation is rejected, the checkbox should revert and surface the backend reason inline.

Default pipeline behavior on activation:

- The first activation path from this page should seed a predictable default rendering pipeline rather than leaving the user with an apparently broken or undefined active segment.
- Phase E should treat that default as the backend-owned default configured segment state: `enabled = true`, `renderMode = effect`, no user-curated stage stack yet, and default palette or fallback effect resolution supplied by the existing rendering runtime until the user picks a specific look.
- The page should describe that state as a default pipeline or default look in UI copy so users understand that activation immediately makes the segment renderable even before they curate effect or palette choices.
- Once activated, quick actions should make it easy to hand off directly into Effects or Palettes for the newly active segment.

Delete semantics:

- Removing a segment definition from this page should delete the catalog entry and also remove any committed active render-state entry for the same segment key.
- The confirmation language should make that cascade explicit so deleting a definition never looks like a reversible active-state toggle.

Breakpoint behavior:

- Desktop should keep the library list and definition inspector visible together so curation feels fast and library-oriented.
- Phone and tablet should keep the list as the primary surface and open the definition inspector as a full-height panel or routed detail view.
- Compact layouts should keep the active checkbox and active or inactive summary visible without requiring the inspector to understand current state.

Dependencies and backend assumptions:

- This page depends on the existing catalog-versus-active-set ownership split and should consume a unified overview projection such as `rendering.segments.overview.get` for list hydration.
- Activation and deactivation should continue to map to the existing segment-state upsert and remove semantics rather than introducing a Segments-page-specific command surface.
- If the backend keeps the current minimal default configured segment seed, the frontend copy should still present that activation result as the default pipeline baseline rather than implying a fully curated effect stack already exists.
- If backend work later promotes that baseline into a more explicit default effect-stage or palette seed, the page model should absorb that without changing the checkbox-centric interaction model.
- The stable generated API surface under `web/src/api/` should be treated as infrastructure only; browser page semantics should move into a dedicated Segments service that preserves the documented boundary between `segments.msgpack` definitions and sparse `render-state.msgpack` membership.

## Phase F - Shared UX Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WFC-17 | todo | Add tests for Home, Scene management, palette management, output management, and Segments flows | WFC-03, WFC-04, WFC-05, WFC-06, WFC-07, WFC-08, WFC-09, WFC-10, WFC-11, WFC-12, WFC-13, WFC-19, WFC-20, WFC-21, WFC-23, WFC-24, WFC-25, WFC-26 | Browser-side tests cover the core page view models, breakpoint behavior, default apply-to-all behavior, collapsed mobile targeting, durable cache hydration, curation flows, live-apply editing behavior, and the output-versus-segment plus definition-versus-render-state ownership boundaries enforced by the new browser-side services |
| WFC-18 | todo | Update frontend docs and page-entry conventions after the core app rollout lands | WFC-17 | The docs describe the implemented Scene manager, palette management destination, output management destination, Segments page, and shared frontend services rather than only the proposed UX |

## Suggested Execution Order

1. Land the Settings-owned Scene manager, palette management screen, and Segments screen first so the saved-item sets, curation surfaces, preview behavior, and segment-targeting model are all defined before Home tries to unify them.
2. Once those destination models exist, land the Home-screen runtime usage model as the integration surface that applies curated Scenes, curated palettes, and the dynamic single-color path to the chosen segment scope.
3. Lock the apply-to-all default, explicit per-segment override, and mobile-collapsed targeting behavior as part of the Home integration pass.
4. Refactor output-management and Segments flows to sit on browser-side domain services above the stable generated `web/src/api/` surface so page semantics align with `RenderingManager` ownership and do not flatten descriptor catalog data together with render-state projection.
5. Finish with shared test coverage and documentation once the main page set and service seams are in place.

## Backlog Cross-References

- Backend work: `docs/backlog/task-lists/004-backend-ux-support-backlog.md`
- Shell work: `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- Frontend API surface generation and runtime OpenAPI work: the stable client entrypoints now live under `web/src/api/`.
- Output capability and hardware discovery groundwork: `docs/backlog/task-lists/996-hardware-manager-integration-backlog.md`

# PicoLED Outputs Frontend Rewrite Backlog

Purpose: replace the current output-management frontend with a from-scratch implementation following the settings-page architecture defined in `docs/usage/settings-page-architecture.md`.
This is the first page to use the new architecture and will validate the pattern before it is applied to segments, palettes, and scenes.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/settings-page-architecture.md` — the governing architecture for this rewrite
- `docs/usage/web-ui-authoring-guidance.md` — component model, labels, action layout, primary/detail UX rules
- `docs/usage/app-state-ownership.md` — state shape and ownership boundaries
- `docs/vision-plan/07-web-and-http.md` — HTTP and web transport layer

## Current State Summary

The current Outputs page is functional but uses far more conceptual layers than the feature warrants:

- 13 files with deep abstraction: generic `WorkflowStore` with 6 type parameters and 14 config hooks, snapshot orchestrators, view-model materializers, command adapters, barrel re-exports, and split page/pageView layers.
- Data flows through a long pipeline: Generated API Client → FrontendDataApi → Snapshot composition → ViewModel builder → WorkflowStore → PageView state projection → Component render. Most of these intermediate shapes exist only to satisfy the generic workflow engine.
- Components do their own state derivation (calling capability-analysis and schema-projection functions during render) instead of receiving pre-computed props.
- The codebase contains trivial helpers that rename standard operations and runtime type-shape validators that check types the code path already guarantees.

This backlog starts from the assumption that the old hand-authored frontend JavaScript has already been deleted.
`docs/backlog/task-lists/010-web-shell-simplification-backlog.md` owns deleting the legacy `web/src/` shell/runtime code, leaving only the generated API layer as stable shared frontend infrastructure.
All old outputs frontend code is deleted before this backlog begins.
The rewrite builds from an empty `modules/web_frontend/web/settings/outputs/` directory using the flat-store, plain-function, colocated architecture from `settings-page-architecture.md`.
No old code is migrated, adapted, or preserved.

## Precondition

Phase 1 of `docs/backlog/task-lists/010-web-shell-simplification-backlog.md` is complete.
All legacy hand-authored `web/src/` JavaScript is gone except `web/src/api/` and any newly rebuilt primitives created after that delete.
All existing files in `modules/web_frontend/web/settings/outputs/` have been deleted before any task in this backlog starts.
This includes `workflow.ts`, `snapshot.ts`, `commands.ts`, `viewModel.ts`, `drafts.ts`, `pageView.ts`, `model.ts`, `capabilities.ts`, `components.ts`, `types.ts`, `page.ts`, `page.css`, `index.ts`, and `index.html`.
The directory is empty.
The shared `WorkflowStore` and any outputs-specific imports from it are no longer referenced.

## Scope

This backlog owns:

- From-scratch creation of all files in `modules/web_frontend/web/settings/outputs/`.
- Introduction of the shared `web/src/store.ts` reactive-store primitive.
- Outputs-local `schema-fields.ts` if schema-driven field projection exceeds ~30 lines.
- Tests needed to validate the new page.

This backlog does not own:

- Backend output contracts, hardware availability, or output capability discovery APIs.
- Shell navigation or shared shell chrome behavior.
- Deletion of the old code — that is a precondition, not a task in this backlog.
- Removal of the legacy shared shell/runtime abstractions in `web/src/` — that is owned by backlog `010` and is assumed complete before this rewrite starts.
- Extraction of shared cross-page primitives beyond the store — those happen when a second page consumer is ready.
- Other settings pages (segments, palettes, scenes) — those get their own backlogs after outputs validates the pattern.

## Implementation Rules

These rules apply to every task in this backlog.

- Follow `docs/usage/settings-page-architecture.md` as the governing document for file structure, state shape, data loading, mutations, rendering, and event wiring.
- Follow `docs/usage/web-ui-authoring-guidance.md` for component model, primary/detail UX, labels, and action layout.
- **Do not introduce trivial helpers.** Do not extract one-line or two-line operations into named functions unless they encode genuine domain logic that would otherwise be duplicated. Wrappers that only rename a standard operation, forward a single API call, or restate what the call site already says clearly are not permitted. If the helper body is shorter than its signature + call site, it should be inline.
- **Do not introduce runtime type-shape validators on trusted internal state.** Guard at system boundaries (API responses, user input) where data is genuinely untrusted. Do not scatter defensive `typeof x === 'object'`, `Array.isArray()`, or nullish-coalescing chains on values that the code path already guarantees to be the correct type. Runtime shape validation on internal state is noise. If a value could genuinely be absent, handle that with a clear early return, not a deep chain of fallback expressions.
- Do not reintroduce any pattern from the anti-patterns list in `settings-page-architecture.md`: generic workflow state machines, deep snapshot pipelines, action dispatch ceremony, speculative shared abstractions, or view-model materialization layers.
- Treat the device-side rendering outputs API as the authoritative source of truth; browser state is projection, draft state, and cache acceleration only.
- Prefer template cloning and light-DOM custom elements over imperative `createElement()` trees.
- Keep the rewrite minimal. Do not add features, refactor backend APIs, or restyle the page beyond what is needed to implement the new architecture.
- Do not reference, import, adapt, or copy-paste from the deleted old outputs code. Write every file from scratch using the architecture doc as the guide.

## Phase A — Shared Primitive and Page Skeleton

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFS-01 | todo | Create `web/src/store.ts` reactive store primitive | none | A single exported `createStore<T>(initial)` function exists with `get`, `set`, `update`, `subscribe` methods. No action types, no status tracking, no generics beyond the state shape. Covered by a unit test. |
| OFS-02 | todo | Define the flat `OutputsPageState` interface and `createStore()` call | OFS-01 | `page.ts` has a `PageState` with flat fields for API data (`items`, `capabilities`, `hardware`), UI state (`status`, `selectedKey`, `draft`, `draftMode`, `error`), and a `createStore(initialState)` call. No nested snapshot or view-model wrapper objects. |
| OFS-03 | todo | Write `load()`, `saveOutput()`, and `deleteOutput()` as plain async functions | OFS-02 | Data loading fetches outputs, capabilities, and hardware in parallel and writes results directly into the store. Save and delete call the API, then `await load()` to refresh. No action dispatch, no command wrappers, no snapshot assembly layer. |

## Phase B — Page Shell and Render Wiring

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFS-04 | todo | Create the page HTML shell with primary/detail regions and template tags | OFS-02 | `index.html` has a primary region with list element and create button, a detail region with editor element, hero counters, notice/error banners, and `<template>` tags for repeated structures (output cards, field rows). No live data or scripts beyond the module entry import. |
| OFS-05 | todo | Create the page entry point and styles | OFS-04 | `index.ts` imports the page module for bundling. `page.css` provides the outputs page layout and styling. Both files are new and minimal. |
| OFS-06 | todo | Write the single `store.subscribe()` render callback | OFS-03, OFS-04 | One subscription callback in `page.ts` reads the store state, computes derived values (selected capability, availability, visible fields) via inline plain functions, and pushes pre-computed props to list and editor elements via `setState()`. Components receive everything they need to render without calling any analysis or projection functions themselves. |
| OFS-07 | todo | Wire UI events to store updates and mutation functions | OFS-06 | Event listeners on list and editor elements call `store.update()` for selection/draft changes and call mutation functions for save/delete. Event handlers are short and direct with no intermediate event-to-action mapping layer. |

## Phase C — Components

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFS-08 | todo | Create the output list component as a dumb render target | OFS-04 | `<picoled-output-list>` receives items and selected key via `setState()`, renders output cards using template cloning, and emits `item-select`. It performs no state derivation, no capability analysis, and no availability classification internally. |
| OFS-09 | todo | Create the output editor component as a dumb render target | OFS-04 | `<picoled-output-editor>` receives draft, mode, capability info, pre-computed fields, and availability via `setState()`, renders the type selector, field inputs, and action buttons using template cloning, and emits `draft-patch`, `save`, `delete`, `reset`, `type-change`. It performs no state derivation internally. |
| OFS-10 | todo | Implement schema-driven field input rendering | OFS-09 | Field input creation (select for enums, checkbox for booleans, number input for integers, textarea for objects/arrays) lives in a `schema-fields.ts` file or inline in the editor component. The function receives a pre-projected field descriptor, not raw JSON Schema. No trivial wrappers around standard DOM operations. |

## Phase D — Validation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFS-11 | todo | Verify no trivial helpers or shape validators exist in the new code | OFS-07, OFS-08, OFS-09, OFS-10 | A review pass confirms: no function exists whose body is shorter than its signature + call site, no barrel re-export file exists, no runtime `typeof`/`Array.isArray()` checks exist on values produced by the page's own code paths, and no defensive fallback chains exist on store state that the page itself wrote. |
| OFS-12 | todo | Smoke test the new page end-to-end | OFS-11 | The outputs page loads, displays configured outputs, allows creating a new output with schema-driven fields, saves, selects, edits, resets, and deletes — all working against the existing backend API without regressions. |

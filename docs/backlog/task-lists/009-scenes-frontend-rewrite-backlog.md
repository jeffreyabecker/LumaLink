# PicoLED Scenes Frontend Rewrite Backlog

Purpose: build the Scenes settings page from scratch following the settings-page architecture defined in `docs/usage/settings-page-architecture.md`.
This page manages scene definitions — named presets that bind effect configurations, palette selections, and parameter overrides to segments.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/settings-page-architecture.md` — the governing architecture for this page
- `docs/usage/web-ui-authoring-guidance.md` — component model, labels, action layout, primary/detail UX rules
- `docs/usage/app-state-ownership.md` — state shape and ownership boundaries
- `docs/vision-plan/07-web-and-http.md` — HTTP and web transport layer

## Current State Summary

The current Scenes settings folder contains three stub files (`index.html`, `index.ts`, `workflow.ts`).
The `workflow.ts` stub wires into the generic `createManagementWorkflowController` with imports to `scenes/model`, `scenes/service`, and `scenes/cache` modules that do not yet exist.
The stub also contains local normalization functions for effects and curation state that are examples of the over-abstraction and runtime shape validation this rewrite eliminates.
This backlog starts from the assumption that the old hand-authored frontend JavaScript has already been deleted.
`docs/backlog/task-lists/010-web-shell-simplification-backlog.md` owns deleting the legacy `web/src/` shell/runtime code, leaving only the generated API layer and newly rebuilt shared primitives.
This is effectively greenfield work — the old stubs will be deleted and everything will be written from scratch.

## Precondition

- Phase 1 of `docs/backlog/task-lists/010-web-shell-simplification-backlog.md` is complete.
- All legacy hand-authored `web/src/` JavaScript is gone except `web/src/api/` and any newly rebuilt primitives created after that delete.
- All existing files in `modules/web_frontend/web/settings/scenes/` have been deleted before any task in this backlog starts.
- The shared `web/src/store.ts` reactive-store primitive exists (created by the Outputs rewrite backlog, OFS-01).

## Scope

This backlog owns:

- From-scratch creation of all files in `modules/web_frontend/web/settings/scenes/`.
- Tests needed to validate the new page.

This backlog does not own:

- Backend scene APIs, effect catalog, or palette catalog.
- Shell navigation or shared shell chrome behavior.
- Deletion of the old stubs — that is a precondition, not a task in this backlog.
- Deletion of the legacy shared shell/runtime abstractions in `web/src/` — that is owned by backlog `010` and is assumed complete before this rewrite starts.
- The shared `web/src/store.ts` primitive — that is owned by the Outputs rewrite backlog.
- Shared cross-page component extraction — only extract when a second consumer is ready.

## Implementation Rules

These rules apply to every task in this backlog.

- Follow `docs/usage/settings-page-architecture.md` as the governing document for file structure, state shape, data loading, mutations, rendering, and event wiring.
- Follow `docs/usage/web-ui-authoring-guidance.md` for component model, primary/detail UX, labels, and action layout.
- **Do not introduce trivial helpers.** Do not extract one-line or two-line operations into named functions unless they encode genuine domain logic that would otherwise be duplicated. Wrappers that only rename a standard operation, forward a single API call, or restate what the call site already says clearly are not permitted. If the helper body is shorter than its signature + call site, it should be inline.
- **Do not introduce runtime type-shape validators on trusted internal state.** Guard at system boundaries (API responses, user input) where data is genuinely untrusted. Do not scatter defensive `typeof`/`Array.isArray()` or nullish-coalescing chains on values that the code path already guarantees to be the correct type.
- Do not reintroduce any anti-pattern from `settings-page-architecture.md`: generic workflow state machines, deep snapshot pipelines, action dispatch ceremony, speculative shared abstractions, or view-model materialization layers.
- Do not reference, import, adapt, or copy-paste from the deleted old stubs or from any `scenes/model`, `scenes/service`, or `scenes/cache` modules. Write every file from scratch.
- Keep the implementation minimal. Do not add features beyond what the backend scene APIs support.

## Phase A — Page Skeleton

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SCN-01 | todo | Define the flat `ScenesPageState` interface and `createStore()` call | OFS-01 (store primitive) | `page.ts` has a `PageState` with flat fields for API data (`scenes`, `effects`, `palettes`, `curation`), UI state (`status`, `selectedKey`, `draft`, `draftMode`, `error`), and a `createStore(initialState)` call. No nested snapshot or view-model wrappers. |
| SCN-02 | todo | Write `load()`, `saveScene()`, `deleteScene()`, and `saveCuration()` as plain async functions | SCN-01 | Data loading fetches scenes, effects catalog, palette catalog, and curation state in parallel and writes results directly into the store. Mutations call the API, then `await load()` to refresh. No action dispatch, no command wrappers. |

## Phase B — Page Shell and Render Wiring

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SCN-03 | todo | Create the page HTML shell with primary/detail regions and template tags | SCN-01 | `index.html` has a primary region with scene list and create button, a detail region with scene editor, summary counters, and `<template>` tags for repeated structures. |
| SCN-04 | todo | Create the page entry point and styles | SCN-03 | `index.ts` imports the page module. `page.css` provides scene page layout and styling. Both files are new and minimal. |
| SCN-05 | todo | Write the single `store.subscribe()` render callback | SCN-02, SCN-03 | One subscription callback reads store state, computes derived values (curated/uncurated counts, effect/palette lookups for scene stages) inline, and pushes pre-computed props to list and editor elements via `setState()`. |
| SCN-06 | todo | Wire UI events to store updates and mutation functions | SCN-05 | Event listeners call `store.update()` for selection/draft changes and mutation functions for save/delete. Event handlers are short and direct. |

## Phase C — Components

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SCN-07 | todo | Create the scene list component as a dumb render target | SCN-03 | `<picoled-scene-list>` receives scenes and selected key via `setState()`, renders scene cards using template cloning (showing name, stage count, curated state), and emits `item-select`. No internal state derivation. |
| SCN-08 | todo | Create the scene editor component as a dumb render target | SCN-03 | `<picoled-scene-editor>` receives draft, mode, available effects, available palettes, and curation state via `setState()`, renders stage editing (effect selector, palette selector, parameter fields), and emits `draft-patch`, `save`, `delete`, `reset`. No internal state derivation. |

## Phase D — Validation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SCN-09 | todo | Verify no trivial helpers or shape validators exist in the new code | SCN-05, SCN-06, SCN-07, SCN-08 | A review pass confirms: no function whose body is shorter than its signature + call site, no barrel re-export files, no runtime shape checks on values produced by the page's own code paths. |
| SCN-10 | todo | Smoke test the new page end-to-end | SCN-09 | The scenes page loads, displays saved scenes, allows creating and editing scene definitions with effect/palette/parameter bindings, saves, deletes, and manages curation — all working against the existing backend API without regressions. |

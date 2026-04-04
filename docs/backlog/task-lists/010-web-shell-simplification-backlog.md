# PicoLED Web Shell Rewrite Backlog

Purpose: delete the existing `web/src/` shell code (except the generated API layer) and rebuild from scratch with a minimal, flat architecture proportional to what the shell actually does — status display, navigation, and global power/brightness controls.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/web-ui-authoring-guidance.md`
- `docs/usage/web-ui-module-integration-architecture.md`
- `docs/vision-plan/07-web-and-http.md`

## Motivation

The existing `web/src/` shell uses ~15 source files across 4 directories to manage ~20 flat scalar state properties for a status bar, navigation frame, and global power/brightness controls. The dispatch chain for a single user action traverses 12+ function hops through cloned state, custom Event subclasses, DeepReadonly proxies, intermediate snapshot objects, projection view-models, and generic scheduler interfaces — none of which are justified by the shell's actual complexity.

The shared abstractions that the old shell also exported — `StateManager`, `StorageCache`, `management/invalidation`, `management/workflowController` — had external consumers in the `web_frontend` module pages (workflow.ts, frontend-api.ts, segments/scenes/palettes workflow files). Those consumers are all being rewritten under parallel backlogs (`002`, `005`, `008`, `009`), so none of those shared classes need to survive. A clean delete-and-rebuild is the simplest path.
This backlog is therefore the delete-first prerequisite for the rest of the frontend rewrite work: the repo should assume the old hand-authored frontend JavaScript is gone before page rewrites proceed.

Key problems in the old code:

- `stateManager.ts` (~200 lines): generic redux-style framework with deep cloning, `DeepReadonly` Proxy trees, dispatch-ID sequencing, and 3 custom Event subclasses for ~20 flat scalar fields that never nest.
- `management/invalidation.ts` (~120 lines): fully implemented invalidation event bus with zero callers in the shell itself; only consumer was `web_frontend/web/workflow.ts` which is being rewritten.
- `management/cache.ts`: factory wrapper that instantiates a new `StorageCache` on every read/write call.
- `management/workflowController.ts`: single re-export of `createWorkflowStore`; callers are being rewritten.
- `storageCache.ts`: `BasicStorageApi` / `EnumerableStorageApi` interfaces with runtime duck-type checks; only consumer was `web_frontend/web/frontend-api.ts` which is being rewritten.
- `pollingManager.ts`: generic `PollingScheduler<TTimerId>` interface only ever passed `globalThis`.
- `chromeSnapshot.ts`: builds an 8-field diagnostics object; only 3 fields (`active`, `tone`, `summary`) survive to the DOM.
- `selectors.ts` `createShellProjection()`: ~30-field intermediate view-model the view reads field-by-field to set DOM attributes — adds a data-reshaping hop without simplifying anything.
- `storeModel.ts` `renderActionKeys`: allowlist of every action name — no action is excluded, so the filter is a no-op.

## Scope

This backlog owns:

- deletion of all hand-authored `web/src/` code outside `web/src/api/`,
- deletion of rewrite-owned legacy TypeScript in `modules/web_frontend/web/` that depended on those old shell/runtime abstractions,
- deletion of legacy browser tests that only target the code being removed in this rewrite step,
- from-scratch rebuild of the shell state, actions, chrome service, view, and components,
- the resulting file layout under `web/src/shell/`.

This backlog does not own:

- changes to `web/src/api/generated-client.ts` or `web/src/api/index.ts` (auto-generated, out of scope),
- changes to `modules/web_frontend/web/` page code (owned by backlogs `002`, `005`, `008`, `009`),
- backend contract or msgbus changes,
- shell HTML template changes in `web/include/`.

## Parallel Backlogs

The following backlogs are rewriting the `web_frontend` module pages that previously consumed the shared abstractions being deleted here. Those rewrites should not depend on any `web/src/` export other than the generated API client.

- `002` — Outputs frontend rewrite
- `005` — Palettes frontend rewrite
- `008` — Segments frontend rewrite
- `009` — Scenes frontend rewrite

Each of those backlogs should be read as starting after Phase 1 here is complete.

## Phases

### Phase 1 — Delete Old Shell Code

| ID     | Task | Status |
|--------|------|--------|
| 010-01 | Delete all hand-authored files under `web/src/` except `web/src/api/` and `web/src/styles.css`. This removes: `stateManager.ts`, `storageCache.ts`, `pollingManager.ts`, `management/` (entire directory), and `shell/` (entire directory including `app.ts`, `store.ts`, `storeModel.ts`, `storeActions.ts`, `chromeService.ts`, `chromeCache.ts`, `chromeSnapshot.ts`, `selectors.ts`, `view.ts`, `index.ts`, and `components/`). | `done` |
| 010-02 | Delete the rewrite-owned legacy TypeScript under `modules/web_frontend/web/` that depended on the removed shell/runtime abstractions. This includes the old shared `workflow.ts`, `frontend-api.ts`, `settings/frontendUtils.ts`, the old Outputs page stack under `settings/outputs/`, and the `workflow.ts`/`index.ts` stubs under `settings/palettes/`, `settings/segments/`, and `settings/scenes/`. | `done` |
| 010-03 | Remove stale module script imports and test coverage that directly reference the deleted code. Update `web/include/app-shell.html` and the affected settings page HTML files so they stop importing deleted modules, and delete legacy `web/test` files that only exercise the removed code paths. | `done` |
| 010-04 | Verify the repo no longer contains live source references to the deleted modules outside generated artifacts and future-rewrite placeholders. A successful full web build is not required at this checkpoint because the replacement shell/page code has not been written yet. | `done` |

### Phase 2 — Rebuild State and Chrome Service

| ID     | Task | Status |
|--------|------|--------|
| 010-03 | Create `shell/state.ts`: plain module-level state object with ~20 flat scalar fields, `getState()` returning the object directly, `setState(patch)` that does `Object.assign` then calls a registered render callback. No deep cloning, no Proxy, no Event subclasses, no dispatch IDs. | `done` |
| 010-04 | Create `shell/chrome.ts`: three plain exported async functions — `fetchChromeState(api)`, `sendPowerToggle(api, nextPower)`, `sendBrightness(api, brightness)`. Each calls the generated API client directly, derives a flat state patch (connection label/tone, runtime label/tone, power, brightness, diagnostics active/tone/summary), and returns it. Inline sessionStorage cache as ~15 lines of `getItem`/`setItem` with a TTL check for the global-light fallback. | `done` |

### Phase 3 — Rebuild Actions

| ID     | Task | Status |
|--------|------|--------|
| 010-05 | Create `shell/actions.ts`: plain exported async functions — `hydrateChrome(app)`, `refreshChrome(app)`, `toggleGlobalPower(app)`, `commitBrightness(app, brightness, max)`. Each calls `chrome.ts`, then `setState()` with the result patch. Hydrate and refresh start/sync a polling interval held as a module-level `setInterval` ID. | `done` |
| 010-06 | Include simple notification helpers inline: `appendNotification(level, message)` pushes to `state.notifications` (capped at 4). No separate notification module. | `done` |

### Phase 4 — Rebuild View and Components

| ID     | Task | Status |
|--------|------|--------|
| 010-07 | Create `shell/view.ts`: `renderShellView(app, state)` that reads state fields directly and applies them to DOM elements. Inline the status-level derivation (~10 lines: check tones for critical/warning/loading/healthy). No intermediate projection object — set `textContent`, `setAttribute`, `hidden` directly from state. | `done` |
| 010-08 | Rebuild `shell/components/globalLightControls.ts`: query selectors for power toggle and brightness input, bind click/input/change handlers, export an `applyState(state)` function that sets disabled/value/text from state fields directly. Register as `picoled-global-light-controls` custom element. | `done` |
| 010-09 | Rebuild `shell/components/compactDock.ts`: mobile dock with status/brightness/nav toggles. Same pattern — `applyState(state, notifications)` reads state directly. Register as custom element. | `done` |
| 010-10 | Rebuild `shell/components/navigationController.ts`: nav link click handlers, frame toggle listeners (nav/brightness/status panels), resize listener for responsive breakpoint, Escape key handler. No custom element — plain event binding. | `done` |
| 010-11 | Rebuild `shell/components/notifications.ts`: render notification list from `state.notifications` array. Use `<template>` cloning per `web-ui-authoring-guidance.md`. | `done` |

### Phase 5 — Rebuild App Bootstrap

| ID     | Task | Status |
|--------|------|--------|
| 010-12 | Create `shell/app.ts`: `ShellApp` class with static `fromDocument()` factory that queries DOM refs (shell root, nav root, page root, current page, component hosts). `initialize()` wires state render callback, binds navigation, binds chrome enhancement handlers, calls `hydrateChrome()`, starts polling interval. All wiring is eager — no lazy `ensureStore()` or `getChromeService()`. | `done` |
| 010-13 | Create `shell/index.ts`: imports `styles.css`, exports `ShellApp` and `enhance()`, auto-calls `enhance(document)` on load. | `done` |
| 010-14 | Validate the rebuilt shell with a raw Vite build plus served HTML smoke of the generated pages. Full prebuild/OpenAPI fetch and full interactive pipeline validation are not required at this stage. | `done` |

## Target File Layout

```
web/src/
├── api/
│   ├── generated-client.ts       # Unchanged (auto-generated)
│   └── index.ts                  # Unchanged (re-exports)
├── shell/
│   ├── app.ts                    # Bootstrap, DOM refs, initialize()
│   ├── state.ts                  # Flat state object + getState/setState + render hook
│   ├── actions.ts                # Plain async action functions + inline polling
│   ├── chrome.ts                 # API calls + sessionStorage cache + status derivation
│   ├── view.ts                   # renderShellView reads state directly, no projection
│   ├── index.ts                  # Entry point + auto-enhance
│   └── components/
│       ├── globalLightControls.ts
│       ├── compactDock.ts
│       ├── navigationController.ts
│       └── notifications.ts
└── styles.css
```

## Notes

- Phase 1 is a hard delete. The old code is not migrated — it is replaced. This is safe because the parallel page-rewrite backlogs (`002`, `005`, `008`, `009`) are also replacing their consumers of the shared abstractions.
- The generated API client and its `index.ts` re-export barrel are the only survivors from the old `web/src/`.
- The same delete-first rule applies to the rewrite-owned `modules/web_frontend/web/` TypeScript that depended on the old shared shell/runtime layer. Those files are removed before their replacements are written.
- No `StateManager`, `StorageCache`, `PollingManager`, or `management/` abstractions exist in the new code. If a future page needs a workflow store, it should build one locally rather than pulling a shared generic framework from the shell.
- Component controller patterns are rebuilt fresh with a simpler interface: `applyState(state)` instead of `applyProjection(projection)`.
- Final validation for this backlog was kept intentionally narrow: `npm run build:raw` succeeded after regenerating page/navigation artifacts, and the native app served the generated home and outputs pages successfully. Full prebuild/OpenAPI fetch and full interactive browser smoke remain outside this checkpoint.

# PicoLED Web Shell Simplification Backlog

Purpose: simplify the `web/src/` shell architecture by removing unnecessary abstraction layers, collapsing indirection, and replacing the custom state-management framework with a minimal flat-state approach proportional to the shell's actual complexity — status display, navigation, and global power/brightness controls.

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

## Current Audit Summary

The existing `web/src/` shell uses ~15 source files across 4 directories to manage ~20 flat scalar state properties for a status bar, navigation frame, and global power/brightness controls. The dispatch chain for a single user action traverses 12+ function hops through cloned state, custom Event subclasses, DeepReadonly proxies, intermediate snapshot objects, projection view-models, and generic scheduler interfaces — none of which are justified by the shell's actual complexity.

Key findings:

- `stateManager.ts` (~200 lines) implements a generic redux-style state framework with deep cloning, `DeepReadonly` Proxy trees, dispatch-ID sequencing, and 3 custom Event subclasses for ~20 flat scalar fields that never nest.
- `management/invalidation.ts` (~120 lines) is a fully implemented invalidation event bus with zero callers anywhere in the codebase.
- `management/cache.ts` wraps `StorageCache` in a factory that instantiates a new cache instance on every read/write call.
- `management/workflowController.ts` re-exports a single function from `modules/web_frontend/`.
- `storageCache.ts` defines `BasicStorageApi` / `EnumerableStorageApi` interfaces with runtime duck-type checks; only one consumer exists (the shell's 30s global-light cache).
- `pollingManager.ts` provides a generic `PollingScheduler<TTimerId>` interface that is only ever passed `globalThis`.
- `chromeSnapshot.ts` builds an 8-field diagnostics object; only 3 fields (`active`, `tone`, `summary`) survive to the DOM.
- `selectors.ts` `createShellProjection()` builds a ~30-field intermediate view-model that the view reads field-by-field to set DOM attributes — the projection layer adds a data-reshaping hop without simplifying the render code.
- `storeModel.ts` `renderActionKeys` is an allowlist of every action name — no action is excluded, so the filter is a no-op.

## Scope

This backlog owns:

- simplification of `web/src/` shell state management, service layers, and render pipeline,
- deletion of unused or trivially-wrapping modules,
- consolidation of chrome service, snapshot, and cache into a single module,
- replacement of the generic state framework with a proportional flat-state approach.

This backlog does not own:

- changes to `web/src/api/generated-client.ts` (auto-generated, out of scope),
- changes to `modules/web_frontend/web/` page code,
- backend contract or msgbus changes,
- shell HTML template changes in `web/include/`.

## Phases

### Phase 1 — Delete Dead Code

| ID     | Task | Status |
|--------|------|--------|
| 010-01 | Delete `web/src/management/invalidation.ts` — zero callers in the entire codebase. | `todo` |
| 010-02 | Delete `web/src/management/workflowController.ts` — single re-export of `createWorkflowStore` from `modules/web_frontend/`. Update any import sites to import directly from the module. | `todo` |
| 010-03 | Delete `web/src/management/cache.ts` — factory wrapper that adds no value over direct `StorageCache` usage. Update the one consumer (`chromeCache.ts`) if it references this. | `todo` |
| 010-04 | Remove `web/src/management/` directory once empty. | `todo` |
| 010-05 | Verify Vite dev build succeeds with no import errors after deletions. | `todo` |

### Phase 2 — Collapse Chrome Layers

| ID     | Task | Status |
|--------|------|--------|
| 010-06 | Merge `chromeSnapshot.ts` diagnostics derivation into `chromeService.ts`, keeping only the 3 fields that reach the DOM (`active`, `tone`, `summary`). Remove `chromeSnapshot.ts`. | `todo` |
| 010-07 | Merge `chromeCache.ts` sessionStorage caching inline into the chrome service as a plain `sessionStorage.getItem/setItem` with TTL — ~15 lines. Remove `chromeCache.ts`. | `todo` |
| 010-08 | Rename `chromeService.ts` → `chrome.ts`. Convert the `ShellChromeService` class to plain module exports: `fetchChromeState(api, state)`, `sendPowerToggle(api, nextPower, state)`, `sendBrightness(api, brightness, state)`. Each returns a flat chrome-state patch object directly. | `todo` |
| 010-09 | Update `storeActions.ts` (or its successor) to call the new `chrome.ts` exports instead of `ShellChromeService` methods. | `todo` |
| 010-10 | Verify Vite dev build succeeds after chrome layer collapse. | `todo` |

### Phase 3 — Replace State Framework

| ID     | Task | Status |
|--------|------|--------|
| 010-11 | Create `shell/state.ts` with a plain state object, `getState()`, `setState(patch)`, and a post-set render hook. No deep cloning, no Proxy, no Event subclasses. `setState` does `Object.assign(state, patch)` then calls the registered render callback. | `todo` |
| 010-12 | Rewrite `storeActions.ts` → `shell/actions.ts` as plain async functions that import `getState`/`setState` from `state.ts` and call `chrome.ts` for API work. Each action reads current state, does its work, and calls `setState()` with the result patch. | `todo` |
| 010-13 | Remove `shell/store.ts` (store factory) and `shell/storeModel.ts` (move initial state defaults into `state.ts`). Remove the `renderActionKeys` allowlist — always render after `setState`. | `todo` |
| 010-14 | Delete `web/src/stateManager.ts` — the generic `StateManager` class is no longer used. | `todo` |
| 010-15 | Update `shell/app.ts` to wire the simplified pieces: create state eagerly, register render callback, call actions directly instead of `store.dispatch()`. Remove lazy `ensureStore()` / `getChromeService()` patterns. | `todo` |
| 010-16 | Verify Vite dev build succeeds after state framework replacement. | `todo` |

### Phase 4 — Flatten Render Pipeline

| ID     | Task | Status |
|--------|------|--------|
| 010-17 | Inline `selectors.ts` status-level and runtime-health derivations into `view.ts` or `state.ts` (as computed-on-setState helpers). Remove the intermediate `createShellProjection()` view-model — have render functions read state fields directly. | `todo` |
| 010-18 | Update `shell/components/` (`globalLightControls.ts`, `compactDock.ts`) to accept state directly in their `applyProjection` methods instead of a projection object, or rename the method to `applyState`. | `todo` |
| 010-19 | Delete `shell/selectors.ts` once all derivations are inlined. | `todo` |
| 010-20 | Verify Vite dev build succeeds after render pipeline flattening. | `todo` |

### Phase 5 — Replace Utility Abstractions

| ID     | Task | Status |
|--------|------|--------|
| 010-21 | Replace `pollingManager.ts` usage in `app.ts` with a bare `setInterval`/`clearInterval` pair held as module-level variables. ~10 lines. Delete `pollingManager.ts`. | `todo` |
| 010-22 | Delete `web/src/storageCache.ts` — the only consumer was `chromeCache.ts`, which was already collapsed into `chrome.ts` with inline sessionStorage calls. | `todo` |
| 010-23 | Final Vite dev build + manual smoke test of shell hydration, power toggle, brightness slider, and navigation. | `todo` |

## Post-Simplification File Layout

```
web/src/
├── api/
│   ├── generated-client.ts       # Unchanged (auto-generated)
│   └── index.ts
├── shell/
│   ├── app.ts                    # Bootstrap, DOM refs, initialize()
│   ├── state.ts                  # Flat state + setState + render hook
│   ├── actions.ts                # Plain async action functions
│   ├── chrome.ts                 # API fetch + sessionStorage cache + status derivation
│   ├── view.ts                   # renderShellView reads state directly
│   ├── index.ts                  # Entry point
│   └── components/
│       ├── globalLightControls.ts
│       ├── compactDock.ts
│       ├── navigationController.ts
│       └── notifications.ts
├── components/
│   └── .gitkeep
└── styles.css
```

## Notes

- Each phase ends with a build-verification step so the shell stays functional throughout the migration.
- The generated API client is untouched. All simplifications are in the hand-authored shell layer above it.
- Component controller patterns (`connectGlobalLightControlsHost`, etc.) are kept; only their data interface changes from projection objects to direct state.

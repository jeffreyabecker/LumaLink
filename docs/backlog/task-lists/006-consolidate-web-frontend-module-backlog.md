# Consolidate Web Frontend Module Backlog

Purpose: merge the repo-root `web/` Vite app shell into `modules/web_frontend/` so that the module owns the complete frontend — shell, pages, configuration, and build artefacts — as a single unified app. Once done, frontend builds can be gated on `web_frontend` being present in the enabled-module list.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Motivation

Currently the Vite shell app (`web/`) and the web_frontend module pages (`modules/web_frontend/web/`) are two separate directories that must be kept in sync. There is no build-system gate that skips frontend work when `web_frontend` is not in a profile's enabled-module list. Consolidating them:

- Makes the module self-contained: firmware, pages, and the shell app all live under `modules/web_frontend/`.
- Enables `CMakeLists.txt` to skip all `web_module_aliases_*` targets and Vite build steps for profiles that exclude `web_frontend`.
- Removes the split ownership of the app entry point and the module's own routes/composables.

## Proposed Layout After Consolidation

```
modules/web_frontend/
  firmware/            ← unchanged
  web/                 ← merged: Vite shell app + existing module pages/composables/routes
    build-generated/   ← from web/
    index.html         ← from web/ (Vite SPA entry); legacy module index.html deleted
    package.json       ← from web/
    tsconfig.json      ← from web/
    vite.config.ts     ← from web/
    scripts/           ← from web/scripts/
    src/               ← from web/src/ (shell, api, composables, entries, …)
    pages/             ← existing; unchanged
    composables/       ← existing; unchanged
    routes.ts          ← existing; unchanged
    settings/          ← existing; unchanged
    assets/            ← existing; unchanged
  Module.cmake         ← WEB_DIRECTORY already points at web/; no change needed
  module.json
```

The `@modules/web_frontend` alias (generated from `WEB_DIRECTORY`) continues to point at `modules/web_frontend/web/`, which is now also the Vite app root. Shell code that imports `@modules/web_frontend/pages/X.vue` still resolves correctly. The legacy `modules/web_frontend/web/index.html` (a multi-page-shell artefact pointing at a deleted entry) is deleted and replaced by the Vite SPA `index.html` from `web/`.

## Non-Goals

- Changing page content, routes, composables, or any Vue component logic
- Changing firmware source under `modules/web_frontend/firmware/`
- Changing backend REST API or msgbus contracts
- Rebuilding or altering the `data/www/` output format
- Merging other modules' `web/` directories into `app/src/`

---

## Phase 1 — Move and Rewire Paths

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-001 | done | Delete legacy `modules/web_frontend/web/index.html` (old multi-page-shell artefact, entry path no longer exists) | none | File deleted; no other file in `modules/web_frontend/web/` references it |
| CFW-002 | done | Move `web/` contents into `modules/web_frontend/web/` (merge alongside existing pages/composables/routes; `node_modules/` excluded — will be reinstalled) | CFW-001 | All files from `web/` present under `modules/web_frontend/web/`; old `web/` directory gone |
| CFW-003 | done | Update `vite.config.ts`: adjust `repoRoot` from `path.resolve(webRoot, '..')` to `path.resolve(webRoot, '../..')` (new depth: `web/` → `web_frontend/` → `modules/`) | CFW-002 | `repoRoot` resolves to repo root; `buildOutDir` points at `data/www/` correctly |
| CFW-004 | done | Update `package.json` script paths: `../tools/` → `../../tools/` | CFW-002 | All `generate:api`, `predev`, `prebuild`, etc. script paths resolve correctly |
| CFW-005 | done | Update `CMakeLists.txt` `web_module_aliases_*` target: replace `${CMAKE_CURRENT_SOURCE_DIR}/web/build-generated/` with `${CMAKE_CURRENT_SOURCE_DIR}/modules/web_frontend/web/build-generated/` | CFW-002 | CMake configure succeeds; alias JSON written to correct location |
| CFW-006 | done | Update `tools/run_web_vite.py`: replace `repo_root / "web"` with `repo_root / "modules/web_frontend/web"` | CFW-002 | `dev` and `build` invocations resolve to new directory |
| CFW-007 | done | Update `tools/gen_web_http_api.py`: replace `web/build-generated/` and `web/src/api/` path constants with paths under `modules/web_frontend/web/` | CFW-002 | API type files and stale-spec cache written to correct locations |
| CFW-008 | done | Update the `Dev: Native App + Vite Proxy` VS Code task in `.vscode/tasks.json`: `Push-Location web` → `Push-Location modules/web_frontend/web` | CFW-002 | Dev task starts Vite from new directory |
| CFW-009 | done | `modules/web_frontend/Module.cmake` `WEB_DIRECTORY` already points at `${CMAKE_CURRENT_LIST_DIR}/web` — verify no path change is needed after merge | CFW-002 | CMake configure does not error on missing web directory; alias resolves to merged dir |

## Phase 2 — Gate Builds on Module Enablement

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-010 | done | In `configure_lumalink_module_profile`, wrap `add_custom_target(web_module_aliases_*)` in `if("web_frontend" IN_LIST enabled_modules)` | CFW-005 | Profiles without `web_frontend` skip the alias target entirely; profiles with it still produce correct JSON |
| CFW-011 | done | In `tools/run_web_vite.py`, surface a clear error (not a vague file-not-found) when called for a profile whose selection manifest excludes `web_frontend` | CFW-006 | Invoking `run_web_vite.py` for a `web_frontend`-less profile prints a diagnostic and exits non-zero |

## Phase 3 — Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-020 | done | `cmake --preset windows-msvc-debug` configures cleanly; `web_module_aliases_native_app` target builds; alias JSON at new path | CFW-001–CFW-009 | No CMake errors or warnings about missing paths |
| CFW-021 | todo | `npm run dev:native` (from new `modules/web_frontend/web/` dir) starts Vite dev server against local native app | CFW-006, CFW-008 | Browser loads at `localhost:5174` without console errors |
| CFW-022 | todo | `npm run build` (from new `modules/web_frontend/web/` dir) produces `data/www/` output unchanged | CFW-001–CFW-009 | Build output is byte-for-byte equivalent or diff-clean relative to pre-consolidation output |
| CFW-023 | done | vitest (`npm run test`) passes from new directory | CFW-002 | No test path resolution failures |
| CFW-024 | todo | A profile with `web_frontend` removed from its enabled-module list configures without errors and does not define the `web_module_aliases_*` target | CFW-010 | CMake configure output confirms target absent |

---

## Phase 4 — Module Renames

Rename `render_stream` → `frontend_render_stream` and `web_frontend` → `frontend_core` to align module identifiers with the naming convention established by the new decomposition phases that follow.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-040 | todo | Rename `modules/render_stream/` to `modules/frontend_render_stream/`; update `Module.cmake` (NAME), `module.json` (name), `CMakeLists.txt` module lists, `modules.json` (name + path) | none | CMake configure resolves module; `@modules/frontend_render_stream` alias present in generated JSON |
| CFW-041 | todo | Rename `modules/web_frontend/` to `modules/frontend_core/`; update `Module.cmake` (NAME), `module.json` (name), `CMakeLists.txt` module lists + alias target path + gate condition, `modules.json` (name + path), `tools/run_web_vite.py`, `tools/gen_web_http_api.py`, `.vscode/tasks.json` Push-Location, `.gitignore` node_modules path | CFW-040 | All tooling resolves paths to new `modules/frontend_core/web/`; router `@modules/frontend_render_stream/routes` import resolves correctly |
| CFW-042 | todo | Update `modules/frontend_core/web/src/router/index.ts`: replace `@modules/render_stream/routes` with `@modules/frontend_render_stream/routes` | CFW-040, CFW-041 | No unresolved module alias at dev/build time |

## Phase 5 — Extract `frontend_outputs` Module

Move the Outputs and Segments pages, their composables (useOutputs, useSegments), routes, assets, and tests out of `frontend_core` into a dedicated `frontend_outputs` module. After this phase the `frontend_core` module no longer owns any page-level route contributions for settings.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-050 | todo | Create `modules/frontend_outputs/module.json` (web-only; no firmware) and `modules/frontend_outputs/Module.cmake` (WEB_DIRECTORY only; DEPENDS frontend_core) | CFW-041 | Module metadata valid against schema; CMake recognises new module |
| CFW-051 | todo | Move `frontend_core/web/pages/OutputsPage.vue` + `OutputsPage/`, `SegmentsPage.vue` + `SegmentsPage/` → `frontend_outputs/web/pages/`; move `frontend_core/web/composables/useOutputs.ts` + `useSegments.ts` (and their `.test.ts` siblings) → `frontend_outputs/web/composables/`; move `frontend_core/web/src/pages/OutputsPage.test.ts` + `SegmentsPage.test.ts` → `frontend_outputs/web/pages/`; move `frontend_core/web/routes.ts` → `frontend_outputs/web/routes.ts`; move `frontend_core/web/assets/settings-outputs.svg` + `settings-segments.svg` → `frontend_outputs/web/assets/` | CFW-050 | All files present at new paths; `frontend_core/web/pages/` and `frontend_core/web/composables/` directories removed |
| CFW-052 | todo | Fix import paths in moved files: `OutputsPage.test.ts` import `../../composables/useOutputs` → `../composables/useOutputs`; `SegmentsPage.test.ts` equivalent fix | CFW-051 | `npm run test` passes for all moved test files |
| CFW-053 | todo | Update `frontend_core/web/src/router/index.ts`: replace `import { routes as webFrontendRoutes } from '../../routes'` + `...webFrontendRoutes` spread with `import { routes as frontendOutputsRoutes } from '@modules/frontend_outputs/routes'` + `...frontendOutputsRoutes` spread | CFW-051 | Router resolves Outputs and Segments routes via module alias |
| CFW-054 | todo | Add `frontend_outputs` to CMakeLists.txt enabled-module lists (native_app, native_tests, pico2w) and `modules.json` | CFW-050 | CMake configure emits `@modules/frontend_outputs` alias entry in generated JSON |

## Phase 6 — Extract `frontend_palettes_manager` Module

Move the Palettes page, usePalettes composable, and related tests out of `frontend_core`'s inline shell pages into a dedicated `frontend_palettes_manager` module with its own `routes.ts` contribution.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-060 | todo | Create `modules/frontend_palettes_manager/module.json` (web-only; no firmware) and `Module.cmake` (WEB_DIRECTORY only; DEPENDS frontend_core) | CFW-041 | Module schema validates; CMake recognises new module |
| CFW-061 | todo | Move `frontend_core/web/src/pages/PalettesPage.vue` + `PalettesPage/` + `PalettesPage.test.ts` → `frontend_palettes_manager/web/pages/`; move `frontend_core/web/src/composables/usePalettes.ts` + `usePalettes.test.ts` → `frontend_palettes_manager/web/composables/` | CFW-060 | All files present at new paths |
| CFW-062 | todo | Create `modules/frontend_palettes_manager/web/routes.ts` with the palettes route extracted from the current inline router definition (path `/tools/palettes`, meta pageId `tools.palettes`, navRoot `root.tools`, navLabel `Palettes`, navOrder 30) | CFW-061 | Route contributed via `ModuleRouteContribution`; component lazy-loaded from `./pages/PalettesPage.vue` |
| CFW-063 | todo | Update `frontend_core/web/src/router/index.ts`: remove direct `PalettesPage` import + inline `/tools/palettes` route; add `import { routes as palettesRoutes } from '@modules/frontend_palettes_manager/routes'` and `...palettesRoutes` spread | CFW-062 | No direct page import for PalettesPage in router; palettes route resolves via module alias |
| CFW-064 | todo | Fix `PalettesPage.test.ts` vi.mock path: `@src/composables/usePalettes` → `@modules/frontend_palettes_manager/composables/usePalettes` | CFW-061 | All palettes tests pass |
| CFW-065 | todo | Add `frontend_palettes_manager` to CMakeLists.txt enabled-module lists and `modules.json` | CFW-060 | `@modules/frontend_palettes_manager` alias present in generated JSON |

## Phase 7 — Extract `frontend_scenes_manager` Module

Move the Scenes page, useScenes composable, and related tests out of `frontend_core`'s inline shell pages into a dedicated `frontend_scenes_manager` module with its own `routes.ts` contribution.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-070 | todo | Create `modules/frontend_scenes_manager/module.json` (web-only; no firmware) and `Module.cmake` (WEB_DIRECTORY only; DEPENDS frontend_core) | CFW-041 | Module schema validates; CMake recognises new module |
| CFW-071 | todo | Move `frontend_core/web/src/pages/ScenesPage.vue` + `ScenesPage/` + `ScenesPage.test.ts` → `frontend_scenes_manager/web/pages/`; move `frontend_core/web/src/composables/useScenes.ts` + `useScenes.test.ts` → `frontend_scenes_manager/web/composables/` | CFW-070 | All files present at new paths |
| CFW-072 | todo | Create `modules/frontend_scenes_manager/web/routes.ts` with the scenes route extracted from the current inline router definition (path `/tools/scenes`, meta pageId `tools.scenes`, navRoot `root.tools`, navLabel `Scenes`, navOrder 20) | CFW-071 | Route contributed via `ModuleRouteContribution`; component lazy-loaded from `./pages/ScenesPage.vue` |
| CFW-073 | todo | Update `frontend_core/web/src/router/index.ts`: remove direct `ScenesPage` import + inline `/tools/scenes` route; add `import { routes as scenesRoutes } from '@modules/frontend_scenes_manager/routes'` and `...scenesRoutes` spread | CFW-072 | No direct page import for ScenesPage in router; scenes route resolves via module alias |
| CFW-074 | todo | Fix `ScenesPage.test.ts` vi.mock path: `@src/composables/useScenes` → `@modules/frontend_scenes_manager/composables/useScenes` | CFW-071 | All scenes tests pass |
| CFW-075 | todo | Add `frontend_scenes_manager` to CMakeLists.txt enabled-module lists and `modules.json` | CFW-070 | `@modules/frontend_scenes_manager` alias present in generated JSON |

## Phase 8 — Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-080 | todo | `cmake --preset windows-msvc-debug` configures cleanly with all renamed and new modules | CFW-040–CFW-075 | No CMake errors; all five web alias entries present in generated JSON |
| CFW-081 | todo | vitest (`npm run test`) passes from `modules/frontend_core/web/` | CFW-040–CFW-075 | All tests pass; no unresolved alias warnings |
| CFW-082 | todo | `npm run dev:native` smoke test: browser loads at `localhost:5174`; Outputs, Segments, Palettes, Scenes, Render Stream pages all reachable | CFW-040–CFW-075 | No console errors; all nav entries render |
| CFW-083 | todo | `npm run build` produces `data/www/` output with all routes included | CFW-040–CFW-075 | Build succeeds; no missing chunk warnings for moved pages |

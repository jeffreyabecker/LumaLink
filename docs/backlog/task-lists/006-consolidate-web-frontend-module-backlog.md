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

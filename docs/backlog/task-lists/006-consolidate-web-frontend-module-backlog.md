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
  app/                 ← was web/ (Vite shell, package.json, vite.config.ts, etc.)
    build-generated/
    index.html
    package.json
    tsconfig.json
    vite.config.ts
    scripts/           ← was web/scripts/
    src/               ← was web/src/ (shell, api, composables, entries, …)
  web/                 ← module pages/composables/routes, unchanged
  Module.cmake
  module.json
```

`web/src/` and `modules/web_frontend/web/` are NOT merged at the file level; `app/src/` keeps the shell and the `@modules/web_frontend` alias continues to point at `web/` for page-level imports.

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
| CFW-001 | todo | Move `web/` → `modules/web_frontend/app/` (rename, no content changes) | none | Directory exists at new path; old `web/` is gone |
| CFW-002 | todo | Update `vite.config.ts`: adjust `repoRoot` derivation from `path.resolve(webRoot, '..')` to `path.resolve(webRoot, '../..')` | CFW-001 | `repoRoot` correctly resolves to repo root from new location |
| CFW-003 | todo | Update `package.json` script paths: `../tools/` → `../../tools/` | CFW-001 | All `generate:api`, `predev`, `prebuild`, etc. script paths correct |
| CFW-004 | todo | Update `CMakeLists.txt` `web_module_aliases_*` target: replace hardcoded `web/build-generated/` path with new `modules/web_frontend/app/build-generated/` path | CFW-001 | CMake configure succeeds; alias JSON written to correct location |
| CFW-005 | todo | Update `tools/run_web_vite.py`: replace hardcoded `web/` repo-relative path with `modules/web_frontend/app/` | CFW-001 | `dev` and `build` invocations resolve to new directory |
| CFW-006 | todo | Update `tools/gen_web_http_api.py` output path (if hardcoded to `web/`) | CFW-001 | API type files generated into correct location |
| CFW-007 | todo | Update the `Dev: Native App + Vite Proxy` VS Code task in `.vscode/tasks.json`: `Push-Location web` → `Push-Location modules/web_frontend/app` | CFW-001 | Dev task starts Vite from new directory |
| CFW-008 | todo | Update `modules/web_frontend/Module.cmake`: point `WEB_DIRECTORY` at `web/` (relative path stays the same; verify it still resolves correctly after move) | CFW-001 | CMake configure does not error on missing web directory |

## Phase 2 — Gate Builds on Module Enablement

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-010 | todo | In `configure_lumalink_module_profile`, wrap `add_custom_target(web_module_aliases_*)` in `if("web_frontend" IN_LIST enabled_modules)` | CFW-004 | Profiles without `web_frontend` skip the alias target entirely; profiles with it still produce correct JSON |
| CFW-011 | todo | In `tools/run_web_vite.py`, surface a clear error (not a vague file-not-found) when called for a profile whose selection manifest excludes `web_frontend` | CFW-005 | Invoking `run_web_vite.py` for a `web_frontend`-less profile prints a diagnostic and exits non-zero |

## Phase 3 — Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CFW-020 | todo | `cmake --preset windows-msvc-debug` configures cleanly; `web_module_aliases_native_app` target builds; alias JSON at new path | CFW-001–CFW-008 | No CMake errors or warnings about missing paths |
| CFW-021 | todo | `npm run dev:native` (from new app dir) starts Vite dev server against local native app | CFW-005, CFW-007 | Browser loads at `localhost:5174` without console errors |
| CFW-022 | todo | `npm run build` (from new app dir) produces `data/www/` output unchanged | CFW-001–CFW-008 | Build output is byte-for-byte equivalent or diff-clean relative to pre-consolidation output |
| CFW-023 | todo | vitest (`npm run test`) passes from new app directory | CFW-001 | No test path resolution failures |
| CFW-024 | todo | A profile with `web_frontend` removed from its enabled-module list configures without errors and does not define the `web_module_aliases_*` target | CFW-010 | CMake configure output confirms target absent |

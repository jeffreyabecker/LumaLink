# Control Catalog Removal Execution Plan

Purpose: define the concrete steps for deleting the built-in control-catalog surface and all semantic dependence on it.

This artifact supports `RESET-14` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Preconditions

- successor HTTP contracts exist for any browser flows that still need to survive,
- browser cutover plan has identified pages that can tolerate temporary feature loss,
- compatibility publication of the old catalog has been explicitly rejected.

## Removal Steps

1. Remove `/api/control/catalog` publication from the HTTP module.
2. Remove transport-binding augmentation for `control.catalog.get`.
3. Delete browser imports of `web/src/api/catalog.js` as successor contracts land.
4. Delete `web/src/api/catalog.js` once no browser flow depends on it.
5. Delete control-catalog DTOs and metadata helpers under `src/msgbus/control/` once no production path references them.

## Primary Code Targets

- `modules/http/firmware/HttpModule.cpp`
- `web/src/api/catalog.js`
- `modules/web_frontend/web/scenes/page.js`
- `modules/web_frontend/web/palettes/page.js`
- `src/msgbus/control/ControlCatalogMessages.h`

## Deletion Rules

- Do not keep a compatibility endpoint that republishes old catalog data.
- Do not replace the catalog with another dynamic manifest unless a later backlog explicitly chooses that design.
- Do not keep browser catalog helpers once their last caller is gone.

## Verification Focus

- `/api/control/catalog` is gone,
- browser code no longer depends on `createApi()` from `web/src/api/catalog.js`,
- no production code interprets msgbus transport bindings as semantic API behavior,
- old catalog tests such as `web/test/catalogApi.test.js` are deleted.
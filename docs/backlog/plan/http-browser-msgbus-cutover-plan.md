# HTTP And Browser Msgbus Cutover Plan

Purpose: define how HTTP and browser code cut over away from control-catalog and msgbus assumptions during control-plane removal.

This note satisfies `RESET-08` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Core Cutover Decision

HTTP is the only surviving live ingress that still depends on the old msgbus runtime.

Browser control-catalog dependence is downstream of HTTP and should be treated as part of the HTTP cutover, not as a separate transport-preservation obligation.

## HTTP Cutover Scope

Primary file:

- `modules/http/firmware/HttpModule.cpp`

Current old-runtime dependencies to remove:

- generated route registration from msgbus `transportBindings`,
- request forwarding through `MessageBus::dispatchToJsonDocument(...)`,
- control-catalog endpoint publication,
- transport-binding augmentation for `control.catalog.get`.

HTTP cutover plan:

1. Keep only the explicit handwritten HTTP surface that is already being rewritten.
2. Remove or comment out remaining msgbus-generated route projection when it blocks progress.
3. Remove `/api/control/catalog` rather than preserving it as a fallback endpoint.
4. Delete code paths that only exist to merge generic msgbus payload semantics into HTTP behavior.

Allowed temporary state during teardown:

- temporary feature loss on old catalog-backed routes is acceptable,
- msgbus-dependent HTTP code may be commented out if it blocks the rewrite,
- compatibility wrappers should not be introduced to smooth the transition.

## Browser Cutover Scope

Primary files:

- `web/src/api/catalog.js`
- `modules/web_frontend/web/scenes/page.js`
- `modules/web_frontend/web/palettes/page.js`

Current old-runtime dependencies to remove:

- dynamic browser API creation from `/api/control/catalog`,
- method dispatch based on msgbus `messageId` naming,
- direct interpretation of `transportBindings` as semantic browser API behavior.

Browser cutover plan:

1. Treat `web/src/api/catalog.js` as removal-target infrastructure.
2. Allow pages that still depend on it to lose functionality temporarily rather than preserving the catalog runtime.
3. Move surviving page flows to explicit HTTP contracts owned by the HTTP rewrite backlog.
4. Remove page imports that depend on catalog-backed `createApi()` once successor contracts exist.

Known downstream browser dependencies:

- scene management page imports `createApi()` from `@shell/api/catalog.js`,
- palette management page imports `createApi()` from `@shell/api/catalog.js`,
- tests such as `web/test/catalogApi.test.js` exist solely to protect the catalog-proxy behavior.

## Relationship To Existing HTTP Rewrite Work

Relevant backlog:

- `docs/backlog/task-lists/002-http-service-layer-replacement-backlog.md`

Phase C handoff rule:

- the control-plane removal backlog does not redesign the replacement HTTP architecture,
- it hands surviving HTTP responsibilities to the dedicated HTTP rewrite backlog,
- anything still depending on the old catalog or msgbus HTTP wrapper must be deleted, stubbed, or explicitly handed off rather than preserved in place.

## Cutover Done Condition

This cutover plan is satisfied when the repo can say all of the following:

- HTTP no longer depends on msgbus-generated routes or `dispatchToJsonDocument(...)`,
- browser code no longer depends on `/api/control/catalog` or `web/src/api/catalog.js`,
- any temporary feature loss is explicit and accepted rather than hidden behind compatibility layers.
# Control Plane Removal Handoff Checklist

Purpose: define the concrete handoff inputs that HTTP, browser, and domain owners must provide so the current control runtime can be removed cleanly without turning this backlog into a stealth replacement-design effort.

This note satisfies `RESET-05` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Handoff Principle

This backlog removes the old control runtime. It does not design the replacement architecture.

Each affected owner must therefore provide two things:

- what can be deleted now,
- what a later replacement backlog must still supply.

## HTTP Owner Handoff

Primary code seam:

- `modules/http/firmware/HttpModule.cpp`

HTTP owner must provide:

- a cutover plan that removes generated msgbus route projection,
- a list of surviving HTTP routes that will continue to exist during teardown,
- a list of msgbus-dependent code paths that can be commented out or deleted if they block the rewrite,
- a list of tests that validate preserved HTTP behavior versus tests that only protect the removed msgbus wrapper,
- confirmation that `/api/control/catalog` can be removed without leaving a fallback or compatibility route.

HTTP owner handoff to the future replacement backlog:

- which browser-facing REST contracts still need a supported home,
- which route families already have explicit replacement direction under `002-http-service-layer-replacement-backlog.md`,
- which route families are intentionally allowed to disappear temporarily during teardown.

## Browser Owner Handoff

Primary code seams:

- `web/src/api/catalog.js`
- `modules/web_frontend/web/scenes/page.js`
- `modules/web_frontend/web/palettes/page.js`

Browser owner must provide:

- a list of pages and services that still depend on `createApi()` from `web/src/api/catalog.js`,
- a list of capabilities currently derived from dynamic control-catalog metadata,
- a cutover plan for pages that can tolerate temporary feature loss during runtime teardown,
- a deletion plan for browser helpers that only exist to interpret removed control-catalog semantics.

Browser owner handoff to the future replacement backlog:

- which browser features need an explicit generated or handwritten API client later,
- which client-side validation helpers currently assume live effect or palette catalog shapes,
- which pages require stable replacement discovery artifacts versus static compile-time contracts.

## Domain Owner Handoff

Relevant domains:

- system
- rendering
- effects
- palettes
- presets

Domain owners must provide:

- the list of msgbus registration helpers that exist only as runtime glue,
- the business rules that were captured in `docs/backlog/plan/control-plane-validation-requirements-capture.md`,
- the read models or mutation contracts that still need a supported transport-facing home later,
- a deletion sequence for old msgbus-specific registration and serialization glue.

Domain owner handoff to the future replacement backlog:

- what durable behavior must survive,
- what current read models are still worth preserving,
- what parts of the old control surface can be dropped rather than recreated.

## Shared Cutover Rules

- Do not create compatibility shims just to keep the old runtime alive longer.
- If a msgbus-dependent HTTP path blocks progress, prefer deletion or temporary commenting-out over wrapper preservation.
- If a test only protects the removed runtime shape, delete it rather than carrying it forward.
- If a browser page currently depends on dynamic control-catalog semantics, either cut it over explicitly or accept temporary feature loss; do not preserve the old catalog as hidden infrastructure.

## Done Condition

This handoff is complete when the repo can point to:

- one HTTP cutover owner,
- one browser cutover owner,
- one domain-glue teardown owner per affected domain,
- one explicit list of deleted behavior versus deferred replacement behavior.
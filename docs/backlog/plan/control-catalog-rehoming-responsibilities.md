# Control Catalog Rehoming Responsibilities

Purpose: identify the responsibilities currently carried by the built-in control catalog so removal can proceed without accidentally losing capabilities that still need a future home.

This note satisfies `RESET-06` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Core Finding

The control catalog is doing more than one job today.

It currently acts as:

- a transport-binding manifest,
- a runtime discovery surface,
- a semantic browser API manifest,
- an implicit source of request and response schema references.

This backlog removes that system. The responsibilities below must therefore be consciously rehomed later or intentionally dropped.

## Responsibilities That Must Be Rehomed Later

### 1. Browser API discovery

Current source:

- `web/src/api/catalog.js`

Current responsibility:

- fetches `/api/control/catalog`,
- maps message ids to browser method chains,
- maps transport-binding metadata into concrete HTTP requests.

Rehoming requirement:

- a future browser API layer must get its route contracts from explicit HTTP contracts or generated clients, not runtime control-catalog metadata.

### 2. Page-level effect and palette contract discovery

Current sources:

- `modules/web_frontend/web/scenes/page.js`
- `modules/web_frontend/web/palettes/page.js`

Current responsibility:

- uses catalog-backed API calls to fetch effect and palette read models,
- builds client-side validation and editing behavior from those live responses.

Rehoming requirement:

- pages that survive runtime teardown need stable route or client contracts for effect and palette queries,
- they must stop depending on the existence of a generic catalog-proxy API surface.

### 3. Transport-binding metadata publication

Current source:

- `src/msgbus/control/ControlCatalogMessages.h`

Current responsibility:

- publishes transport id, binding kind, address template, success semantic, and parameter mapping metadata for registered messages.

Rehoming decision for this backlog:

- this responsibility is not preserved by default,
- future work may reintroduce discovery or contract publication in a different form, but the current transport-binding metadata model should be deleted.

### 4. Request and response schema exposure

Current source:

- msgbus registration and control-catalog entry metadata.

Current responsibility:

- exposes request and response schema strings as part of the live catalog snapshot.

Rehoming requirement:

- if machine-readable contracts are still needed, they should come from explicit contract artifacts such as the dedicated HTTP OpenAPI work, not from the old runtime catalog.

## Responsibilities That Can Be Dropped With The Catalog

- dynamic message-id-to-method proxy generation,
- runtime transport-binding manifests for browser code,
- the built-in `control.catalog.get` discovery contract,
- the assumption that one generic catalog must describe all control transports at runtime.

## Cutover Implications

- HTTP must stop publishing `/api/control/catalog`.
- Browser code must stop importing `createApi()` from `web/src/api/catalog.js` as its semantic application API.
- Scene and palette management flows need explicit successor query contracts if they are to remain fully functional.
- No compatibility endpoint should continue to publish old catalog data once teardown is complete.

## Done Condition

This responsibility list is complete when the repo can distinguish:

- what must be rehomed later,
- what is intentionally dropped with the catalog,
- what surviving HTTP work already owns elsewhere.
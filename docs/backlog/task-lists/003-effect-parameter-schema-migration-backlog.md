# Effect Parameter Schema Migration Backlog

Purpose: define and sequence the work needed to replace typed effect parameter descriptors with OpenAPI or JSON-schema-backed parameter documents, so effect registrations publish schema objects and effect parameter payloads move through the system as JSON documents instead of `std::vector<EffectParameterDescriptor>` metadata.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/06-rendering-and-effects.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/09-build-system.md`

## Problem Statement

The current effect registration and normalization flow uses `EffectParameterDescriptor` as the canonical metadata model for effect settings.

Today that shape is embedded in multiple places:

- `src/EffectRegistration.h` stores `std::vector<EffectParameterDescriptor>` on `EffectRegistration` and `EffectCatalogEntry`
- `src/RenderingManager.cpp` uses those descriptors to fill defaults, reject unknown parameters, and enforce basic type and range validation
- effect catalog publication and generated frontend API clients expose the descriptor list as part of the catalog contract
- runtime parameter application still converts authored parameter lists into id-value pairs after descriptor-driven normalization

This creates two problems:

- the runtime carries a custom metadata type that overlaps with schema concepts we already publish elsewhere through JSON and OpenAPI surfaces
- effect parameter payloads and effect parameter metadata are modeled differently, which makes schema reuse, contract publication, and future generic tooling harder than necessary

The target direction is to make the parameter object schema itself the canonical contract.

Each effect registration should publish a schema factory:

- `std::function<JsonDocument()> getJsonSchema;`

Instead of handing around `std::vector<EffectParameterDescriptor>` metadata, the system should hand around the JSON document that describes the effect parameter object and validate or normalize authored parameter documents against that schema-driven contract.

## Target Model

### Registration surface

- `EffectRegistration` no longer owns a `parameters` vector.
- `EffectRegistration` gains `getJsonSchema` and treats the returned JSON document as immutable caller-consumed metadata.
- `EffectCatalogEntry` publishes the schema document for the effect parameter object instead of a descriptor array.

### Authored parameter payload surface

- Configured effect-stage parameter values are carried as one JSON object document per effect stage rather than as a vector of id-value DTOs.
- Default filling, unknown-key rejection, and type validation are derived from the published schema rather than from a parallel descriptor model.
- Render-side parameter application converts the authored JSON object into the effect-facing parameter set at the last responsible boundary.

### Contract surface

- The HTTP effect catalog and generated OpenAPI artifacts expose a schema object for each effect's parameters.
- Frontend and other clients use that schema object as the source of truth for editors, defaults, and validation behavior.

## Non-Goals

- Do not redesign palette parameter transport in the first pass unless a concrete shared migration plan is intentionally approved.
- Do not require palette catalog or palette parameter metadata to migrate off descriptor-era types as part of this effect-focused refactor.
- Do not introduce a generic global schema registry unrelated to the owning effect or catalog boundary.
- Do not keep `EffectParameterDescriptor` alive as a shadow compatibility model after the schema-backed path becomes authoritative.
- Do not broaden this backlog into a full frontend editor rewrite.
- Do not change effect runtime semantics unless required to preserve the existing parameter-validation behavior under the new schema contract.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| EPSCHEMA-DEC-1 | done | Use JSON Schema as the canonical published effect-parameter schema dialect | Treat the schema document as JSON Schema rather than carrying an OpenAPI-specific schema variant in runtime-owned registration metadata |
| EPSCHEMA-DEC-2 | done | `getJsonSchema` returns a fresh `JsonDocument` on each call | Call frequency is expected to be low, and returning a new document avoids shared-mutation concerns |
| EPSCHEMA-DEC-3 | done | `BaseEffect::setParameters` accepts `JsonObjectConst`, then uses the spec and normalization framework to deserialize and normalize the object | Schema interpretation stays in the spec-backed path instead of effect-local helpers or descriptor-era validation code |
| EPSCHEMA-DEC-4 | done | Persist the authored parameter object | Configured state preserves authored intent rather than a default-filled normalized object |
| EPSCHEMA-DEC-5 | done | Unknown-key policy is not a separate migration decision for this backlog | Existing framework behavior already drops unknown keys, so the backlog does not need a second policy layer here |
| EPSCHEMA-DEC-6 | done | Use the existing spec-based normalization framework instead of introducing a new schema-to-runtime helper layer | Avoid rebuilding descriptor-like extraction helpers when spec-backed normalization already owns this responsibility |
| EPSCHEMA-DEC-7 | done | Land the effect schema migration as one big cutover rather than a staged compatibility rollout | Do not preserve a temporary dual-path registration, normalization, or runtime-parameter bridge for effect metadata |
| EPSCHEMA-DEC-8 | done | Author effect parameter schemas using the `lumalink::json` system | Schema authoring should stay inside the existing project JSON spec system rather than introducing a second schema-authoring DSL |
| EPSCHEMA-DEC-9 | done | Effect schema metadata will ultimately be owned by the catalog controller | Registration-time publication feeds catalog-owned metadata rather than making `RenderingManager` the long-term schema owner |
| EPSCHEMA-DEC-10 | done | Split ownership and boundary responsibilities across catalog metadata, rendering configured state, and `BaseEffect::setParameters` render-time application | Registration metadata belongs to the catalog, configured render state belongs to `RenderingManager`, and render-time application lands on the updated `BaseEffect::setParameters(JsonVariantConst)` seam |

## Phase A - Architecture Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EPSCHEMA-01 | done | Document `lumalink::json` as the authoring system for effect parameter schemas | none | The backlog fixes `lumalink::json` as the authoring system for effect parameter schemas and does not introduce a second schema-authoring path |
| EPSCHEMA-02 | done | Define catalog-controller ownership for published effect schema metadata and `RenderingManager` ownership for authored configured parameter documents | EPSCHEMA-01 | Ownership is explicit: schema metadata is destined for the catalog controller, while configured effect parameter documents remain part of manager-owned render state |
| EPSCHEMA-03 | done | Define the migration boundary between catalog-owned registration metadata, `RenderingManager`-owned configured state, and render-time `BaseEffect::setParameters` application | EPSCHEMA-01, EPSCHEMA-02 | The design fixes the boundary: registration metadata is catalog-owned, configured render state is owned by `RenderingManager`, and render-time application occurs through the updated `BaseEffect::setParameters(JsonVariantConst)` seam |
| EPSCHEMA-04 | done | Commit to a one-big-cutover removal strategy for effect-owned descriptor-era registration and normalization paths | EPSCHEMA-01 | The backlog explicitly commits to one cutover and does not allow a temporary dual-path bridge for effect registration, effect catalog publication, or effect normalization |

## Phase B - Registration And Catalog Model Refactor

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EPSCHEMA-10 | todo | Replace `EffectRegistration.parameters` with `std::function<JsonDocument()> getJsonSchema` | EPSCHEMA-03, EPSCHEMA-04 | Registrations no longer store descriptor arrays and every effect can publish its parameter schema through the new callback |
| EPSCHEMA-11 | todo | Replace `EffectCatalogEntry.parameters` with a schema document field | EPSCHEMA-10 | Catalog entries publish one parameter-object schema instead of descriptor lists |
| EPSCHEMA-12 | todo | Remove effect-owned descriptor usage, move any still-shared descriptor types out of `EffectRegistration.h`, and delete effect-only descriptor codecs or helpers while leaving palette-owned descriptor dependencies out of scope | EPSCHEMA-10, EPSCHEMA-11 | No effect registration, effect catalog, or effect normalization path depends on descriptor-era types, and any remaining shared descriptor types have been relocated out of `EffectRegistration.h` for palette-owned callers outside this refactor |
| EPSCHEMA-13 | todo | Update default effect or fallback registration code to publish a valid empty-object schema | EPSCHEMA-10 | The built-in fallback effect participates in the new schema contract without special-case metadata handling |

## Phase C - Configured Render State And Normalization Refactor

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EPSCHEMA-20 | todo | Replace effect-stage parameter DTO vectors in configured state with JSON object documents | EPSCHEMA-03, EPSCHEMA-10 | Configured effect stages carry one parameter document per stage instead of id-value arrays |
| EPSCHEMA-21 | todo | Replace descriptor-driven normalization in `RenderingManager` with schema-driven normalization | EPSCHEMA-20 | Validation and normalization flow are derived from the schema contract and the existing spec-backed normalization path rather than from descriptor metadata |
| EPSCHEMA-22 | todo | Persist authored effect parameter documents while validating them against the schema-backed normalization path | EPSCHEMA-20, EPSCHEMA-21, EPSCHEMA-DEC-4 | Render-state persistence stores the authored JSON object form and round-trips deterministically without rewriting it into a default-filled canonical object |
| EPSCHEMA-23 | todo | Update render-command and configured-state diff logic to compare parameter documents correctly | EPSCHEMA-20, EPSCHEMA-22 | Runtime change detection no longer depends on ordered parameter arrays and treats object-based settings consistently |

## Phase D - Render-Time Parameter Application

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EPSCHEMA-30 | todo | Update `BaseEffect::setParameters` to accept `JsonObjectConst` as the effect-runtime parameter view | EPSCHEMA-03, EPSCHEMA-DEC-3 | The runtime has one clear parameter boundary: authored object documents arrive as `JsonObjectConst` at effect application time |
| EPSCHEMA-31 | todo | Refactor render-pipeline effect parameter application to pass object-shaped parameter documents into `BaseEffect::setParameters` | EPSCHEMA-20, EPSCHEMA-30 | Render-time effect application no longer reconstructs parameter lists from descriptor-backed DTOs and instead forwards the object view expected by the effect seam |
| EPSCHEMA-32 | todo | Wire effect implementations through the existing spec-based deserialization and normalization framework | EPSCHEMA-30 | Effect implementations consume spec-backed normalized values without introducing a new helper layer that restates schema behavior |

## Phase E - HTTP, OpenAPI, And Catalog Publication

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EPSCHEMA-40 | todo | Update effect catalog HTTP projection to publish parameter schema documents | EPSCHEMA-11 | The effect catalog API returns schema objects instead of parameter descriptor arrays |
| EPSCHEMA-41 | todo | Update generated OpenAPI artifacts and client types to reflect schema-backed effect parameters | EPSCHEMA-40 | Generated clients no longer assume `parameters: Array<...descriptor...>` for effect catalog entries |
| EPSCHEMA-42 | todo | Define whether authored effect-stage payload contracts also move to object-shaped JSON bodies in the same cutover | EPSCHEMA-20, EPSCHEMA-40 | The backlog explicitly states whether write-side HTTP contracts change in this migration or in a follow-on task |
| EPSCHEMA-43 | todo | Document the catalog and control-plane schema semantics for external consumers | EPSCHEMA-40, EPSCHEMA-41 | API docs explain defaults, required keys, enum handling, numeric bounds, and the fact that unknown authored keys are dropped by the framework path |

## Phase F - Validation, Tests, And Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| EPSCHEMA-50 | todo | Add schema-generation and schema-publication tests for effect registrations and catalog entries | EPSCHEMA-10, EPSCHEMA-11 | Tests prove that each registration exposes valid schema documents and catalog projection preserves them |
| EPSCHEMA-51 | todo | Add normalization tests covering defaults, numeric bounds, enum validation, required fields, and unknown-key rejection | EPSCHEMA-21 | Native tests cover the descriptor-to-schema behavior parity expected from `RenderingManager` |
| EPSCHEMA-52 | todo | Add configured-state persistence and diff tests for object-shaped parameter documents | EPSCHEMA-22, EPSCHEMA-23 | Persistence and change detection are stable for normalized parameter objects |
| EPSCHEMA-53 | todo | Add render-pipeline tests proving effect application still receives the expected parameter values | EPSCHEMA-31, EPSCHEMA-32 | Existing effects continue to observe correct values after the JSON-object cutover |
| EPSCHEMA-54 | todo | Update ownership and control-interface docs to replace descriptor terminology with schema terminology | EPSCHEMA-02, EPSCHEMA-43 | Docs no longer describe `EffectParameterDescriptor` as a live contract surface |
| EPSCHEMA-55 | todo | Delete descriptor-era settings applicators, parser helpers, dead constants, and compatibility seams that no longer serve the schema-backed flow | EPSCHEMA-12, EPSCHEMA-31, EPSCHEMA-32 | No unused applicator code, parser helper code, descriptor-era constants, or compatibility shims remain once the schema-backed path is authoritative |
| EPSCHEMA-56 | todo | Remove obsolete or superseded tests that only validate descriptor-era plumbing | EPSCHEMA-50, EPSCHEMA-51, EPSCHEMA-53, EPSCHEMA-55 | Test coverage reflects the live schema-backed architecture without retaining dead tests for deleted descriptor-only behavior |
| EPSCHEMA-57 | todo | Define exit criteria for deleting all remaining descriptor-era code paths and scaffolding | EPSCHEMA-55, EPSCHEMA-56, EPSCHEMA-54 | The backlog states the code, test, contract, and documentation conditions required to declare the migration complete |

## Sequencing Notes

- Lock the JSON Schema dialect and ownership rules before refactoring runtime code.
- Prefer one canonical effect-parameter object schema per effect rather than field-by-field descriptor translation layers.
- Author effect parameter schemas through the existing `lumalink::json` system rather than inventing a second schema-authoring surface.
- Keep schema interpretation localized to the existing spec-backed normalization seams instead of spreading ad hoc JSON validation across modules.
- Treat object-key order as non-semantic once parameter payloads become JSON objects.
- Persist the authored parameter object and avoid rewriting stored state into a default-filled canonical object unless a later, separate persistence design requires that change.
- The effect-runtime seam should move directly to `JsonObjectConst`; do not preserve `EffectParameterSet` as a parallel compatibility boundary longer than necessary.
- Treat this migration as one big cutover for effect-owned paths; do not add temporary dual registration, dual catalog, or dual normalization bridges for effect metadata.
- Keep ownership explicit across the three seams: catalog-owned registration metadata, `RenderingManager`-owned configured state, and render-time application through `BaseEffect::setParameters(JsonVariantConst)`.
- Phase B cleanup is effect-scoped: remove effect-owned descriptor usage immediately, and if shared descriptor types still remain for palette catalog, move them out of `EffectRegistration.h` into a palette-appropriate or shared non-effect seam rather than keeping them attached to the old effect header.
- Treat deletion of obsolete scaffolding as part of the migration, not follow-up cleanup: remove superseded settings applicators, parser helpers, dead constants, and one-off compatibility code as soon as the schema-backed path replaces them.
- When replacing descriptor-era tests, keep only tests that still validate live behavior; delete tests that exist solely to preserve removed internal seams.
- If the HTTP write-side contract is not migrated in the first cut, isolate any temporary translation layer and delete it as soon as the object-shaped payload path is live.
- Update the generated API artifacts only after the runtime and HTTP projection shapes are stable enough to avoid churn.

## Known Impacted Areas

- `src/EffectRegistration.h`
- any new shared or palette-owned header introduced to relocate descriptor-era types that remain outside the effect migration
- `src/IFindEffectRegistrations.h`
- `src/RenderingManager.h`
- `src/RenderingManager.cpp`
- `src/RenderingConfigs.h`
- `src/render/RenderPipeline.h`
- `src/render/RenderPipeline.cpp`
- `src/render/RenderCommand.h`
- `modules/http/firmware/RenderingService.h`
- `modules/frontend_core/web/src/api/openapi.json`
- `modules/frontend_core/web/src/api/generated-client.ts`

## Exit Intent

This backlog is complete when effect registrations publish schema documents, configured effect settings move through the system as JSON objects, effect-owned descriptor-era dependencies are removed, any still-shared descriptor types are moved out of `EffectRegistration.h`, descriptor-era settings applicators and parser helpers are removed, dead constants and unused tests are deleted, and the catalog plus control surfaces describe effect settings exclusively through schema-backed contracts.
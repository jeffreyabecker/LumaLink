# Spec-Based Validation Migration Backlog

Purpose: replace ad-hoc request, identifier, and payload validation helpers with `lumalink-json` spec-based validation so decode-time and encode-time constraints live in the owning JSON specs instead of scattered runtime helper functions.

This backlog treats the `lumalink-json` usage documents as authoritative for the target validation surface. Do not inspect or infer capabilities from upstream headers while planning or implementing this work. The docs listed below are the source of truth even if the tagged dependency in this repo has not caught up yet.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

Repo-local guidance:
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/usage/app-state-ownership.md`

Authoritative `lumalink-json` usage docs:
- `C:\ode\lumalink-json\docs\usage-guide.md`
- `C:\ode\lumalink-json\docs\usage\01-getting-started-and-api.md`
- `C:\ode\lumalink-json\docs\usage\02-supported-spec-nodes.md`
- `C:\ode\lumalink-json\docs\usage\03-supported-options.md`
- `C:\ode\lumalink-json\docs\usage\04-object-binding-and-runtime-behavior.md`
- `C:\ode\lumalink-json\docs\usage\05-schema-and-customization.md`
- `C:\ode\lumalink-json\docs\usage\06-constraints-and-gotchas.md`

## Migration Rules

- Use spec-attached validation as the default path for request and persistence contract validation.
- Prefer built-in options such as `opts::not_empty`, `opts::min_max_value`, `opts::min_max_elements`, and `opts::pattern` before adding custom validators.
- Use `opts::validator_func` only for rules that cannot be expressed with built-in nodes or options.
- Keep validation attached to the owning contract spec rather than duplicating the same rule in controllers, managers, and stores.
- Decode failures should flow through existing parse-error handling where practical so callers receive structured `json::error` context instead of hand-authored strings.
- If a business rule is truly post-decode and service-owned rather than contract-owned, keep it out of the spec and document why it remains runtime validation.
- Do not use upstream headers as the implementation reference for the desired feature set. The usage docs above define the intended target behavior for this migration backlog.

## Problem Statement

Validation is currently split across multiple hand-written helpers and post-decode checks. That creates several problems:

- request validation rules are duplicated outside the JSON contract specs
- parse-time failures lose the richer path and error-code context available from `lumalink-json`
- schema generation does not reflect all runtime validation rules
- controller and store code carry validation responsibilities that should live with the contract spec
- future contract changes require editing both the spec and one or more helper functions

The repo already uses `lumalink::json::deserialize(...)` and `serialize(...)`, but many validation rules still sit in helper methods such as `validateSegmentDefinition(...)` or `validateSceneApplyRequest(...)`. Those should be migrated into the bound specs where the usage docs support that shape.

## Current Known Targets

### Controller-local helper validators

- `modules/effects_core/firmware/api/RenderingController.cpp`
  - `validateSegmentDefinition(...)`
- `modules/effects_core/firmware/api/SceneController.cpp`
  - `validateSceneApplyRequest(...)`
  - `validateHomepageSceneIds(...)`

### Store and manager validators

- `modules/effects_core/firmware/scenes/SceneManager.cpp`
  - `SceneManager::validateSceneId(...)`
- `modules/presets/firmware/PresetValueStore.cpp`
  - `PresetValueStore::validateKey(...)`
- `modules/effects_core/firmware/PaletteCatalogStore.cpp`
  - `PaletteCatalogStore::validateStoppedPaletteId(...)`
  - `PaletteCatalogStore::validateStoppedPaletteDisplayName(...)`
  - `PaletteCatalogStore::validateStoppedPaletteStops(...)`

### Immediate adjacency to review during migration

These are not validator functions themselves, but they will likely need updates once validation moves into specs:

- controller parse-error handling in `modules/effects_core/firmware/api/RenderingController.cpp`
- controller parse-error handling in `modules/effects_core/firmware/api/SceneController.cpp`
- any OpenAPI/schema output that currently understates runtime validation
- persistence decode paths that still accept structurally valid but semantically weak payloads because validation no longer lives beside the spec

## Desired End State

- request and document specs encode the supported structural and value constraints directly
- controllers decode into validated models and stop repeating basic field validation logic
- validation failures return structured parser errors with context where appropriate
- schema generation projects the supported validation rules when the selected spec options support schema output
- post-decode business rules that remain outside specs are explicit, minimal, and justified by ownership rather than habit

## Work Plan

### 1. Validation Inventory And Rule Classification
Status: `todo`

- audit every current `validate*` helper and classify each rule as one of:
  - structural spec rule
  - built-in spec option rule
  - custom `opts::validator_func` rule
  - true service/business rule that should remain post-decode
- audit nearby unnamed validation logic so the migration does not stop at function names only
- record which rules can project to schema and which are runtime-only

### 2. Rendering Contract Migration
Status: `todo`

Scope:
- `modules/effects_core/firmware/api/RenderingController.cpp`
- render contract specs that back `SegmentDefinitionConfigSpec` and related run specs

Tasks:
- move `validateSegmentDefinition(...)` rules into the owning spec graph where supported
- express required segment keys and titles through spec-level constraints instead of controller-local checks
- express run-level non-empty `outputKey` and non-zero or bounded lengths through spec options or validator hooks
- remove controller-local validation once decode provides equivalent or better guarantees
- update parser error handling to preserve useful failure context for invalid segment-definition payloads

### 3. Scene HTTP Contract Migration
Status: `todo`

Scope:
- `modules/effects_core/firmware/api/SceneController.cpp`
- scene apply and homepage curation request specs

Tasks:
- move `validateSceneApplyRequest(...)` rules into `SceneApplyRequestSpec` and any child specs
- ensure `sceneId` and `segmentKeys` constraints use spec validation rather than post-decode loops where supported
- move `validateHomepageSceneIds(...)` constraints into `HomepageSceneCurationRequestSpec`
- remove controller-local request validation once spec-based checks cover the same rules
- keep `sceneApplyMutationResponse(...)` focused on service outcomes only; it should not remain coupled to contract-shape validation

### 4. Scene Identifier Validation Migration
Status: `todo`

Scope:
- `modules/effects_core/firmware/scenes/SceneManager.*`
- scene definition specs and any scene-id wrapper/value seams

Tasks:
- decide whether scene id validity belongs on the raw document spec, a reusable scene-id spec alias, or a dedicated codec wrapper
- migrate `SceneManager::validateSceneId(...)` callers toward spec-based validation for persisted documents and incoming HTTP payloads
- preserve the current identifier semantics while consolidating the rule in one contract-owned place
- leave only business-level checks in `SceneManager` after contract validation is centralized

### 5. Palette Catalog Validation Migration
Status: `todo`

Scope:
- `modules/effects_core/firmware/PaletteCatalogStore.*`
- palette entry and homepage curation specs

Tasks:
- move stopped-palette id, display-name, and stop-string validation out of `PaletteCatalogStore` helper methods and into the owning specs or codecs
- decide whether palette stop-string validation is best modeled as `opts::pattern`, `opts::validator_func`, or a `spec::with_codec` seam
- remove duplicated validation from load and write paths after the spec owns those checks
- verify schema generation remains useful for palette-management HTTP surfaces if those specs are projected externally

### 6. Preset Key Validation Migration
Status: `todo`

Scope:
- `modules/presets/firmware/PresetValueStore.*`
- any preset key contract seams used by the store or HTTP controller

Tasks:
- replace `PresetValueStore::validateKey(...)` with a contract-owned key spec or codec
- keep the storage owner focused on persistence semantics rather than path-shape validation
- preserve current path constraints and error behavior where it matters to callers

### 7. Shared Validation Primitives Review
Status: `todo`

Tasks:
- identify repeated identifier and non-empty string constraints that should become shared spec aliases rather than repeated validators
- avoid introducing generic helper utilities that merely restate standard behavior; only add shared spec aliases or codecs when they represent real contract primitives
- document any reusable contract primitives adopted by multiple domains

### 8. Error Handling And Response Normalization
Status: `todo`

Tasks:
- standardize controller handling of spec-validation failures through `parserErrorResponse(...)` or a successor that preserves `json::error` detail consistently
- make sure migration does not regress useful human-readable messages for expected client failures
- verify whether any existing `problemResponse(...)` branches become unnecessary after spec validation lands

### 9. Test Migration
Status: `todo`

Tasks:
- replace helper-focused validation tests with spec decode and encode tests where the contract now owns the rule
- add coverage for both decode-time and encode-time validation where the docs guarantee both paths validate
- add schema assertions only for rules that the docs say project into schema output
- update controller tests to assert structured parser failures where contract validation now trips during decode

### 10. Documentation Follow-Through
Status: `todo`

Tasks:
- update repo docs that describe request validation or contract behavior once the migration lands
- add local notes where needed to clarify which validation remains business-owned and intentionally not part of the JSON spec
- if the repo adopts new reusable spec aliases or codecs, document where they live and when to use them

## Acceptance Criteria

- every currently identified validator helper has either been removed or explicitly justified as a non-contract business rule
- contract-level validation for migrated payloads lives in specs, options, or codecs rather than controller-local loops
- parse failures for migrated endpoints flow through structured `json::error` handling
- affected tests cover decode, encode, and schema behavior consistent with the authoritative `lumalink-json` docs
- no implementation step in this backlog relies on inspecting upstream headers to override or narrow the documented target surface

## Risks And Open Questions

- some desired spec-validation features may be documented but not yet vendored into the dependency version pinned by this repo
- not every current helper rule necessarily belongs in the spec layer; some may still be true service-level business constraints
- schema projection support depends on the selected option type, so some runtime validation may remain schema-invisible unless a schema literal or codec hook is added explicitly
- id/path validation reused across multiple domains may warrant shared contract primitives, but that should not turn into a new generic-helper layer

## Recommended Execution Order

1. complete the inventory and classify every existing rule
2. migrate controller-local request validators first so the HTTP boundary reflects the intended contract model
3. migrate reusable id/path validators next so stores and managers consume common contract seams
4. migrate persistence-domain validators in palettes, scenes, and presets
5. clean up tests and docs after the contract shapes settle

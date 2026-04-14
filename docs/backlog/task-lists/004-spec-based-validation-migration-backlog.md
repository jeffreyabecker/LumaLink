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

- `modules/http/firmware/RenderingController.cpp`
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

- controller parse-error handling in `modules/http/firmware/RenderingController.cpp`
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
Status: `done`

- audit every current `validate*` helper and classify each rule as one of:
  - structural spec rule
  - built-in spec option rule
  - custom `opts::validator_func` rule
  - true service/business rule that should remain post-decode
- audit nearby unnamed validation logic so the migration does not stop at function names only
- record which rules can project to schema and which are runtime-only

#### Initial Audit: Candidate Runtime-Owned Rules To Review

Use this section as a decision log for rules that may need to remain post-decode. Nothing in this list is pre-classified as service-owned; these are the cases that appear to depend on live manager state, route binding policy, or write-path side effects rather than pure payload shape.

##### Rendering boundary and segment-definition flow

Likely contract-owned and good spec candidates:
- `validateSegmentDefinition(...)` in `modules/http/firmware/RenderingController.cpp`
  - `segment.key` must be non-empty
  - `segment.title` must be non-empty
  - every run `outputKey` must be non-empty
  - every run `physicalLength` must be greater than zero
  - runs within a single segment definition must not overlap on the same output

Review as possible runtime-only or service-owned:
- `RenderingService::upsertSegmentDefinition(...)` in `modules/http/firmware/RenderingService.cpp`
  - segment runs must reference outputs that currently exist in `RenderingManager`
  - segment runs must fit within the currently configured output bounds
  - question for review: these rules depend on live output inventory and configured output lengths, so they look service-owned unless the contract is explicitly defined against current device state
- runtime segment materialization in `src/render/RenderPipeline.cpp`
  - overlapping runs within a single segment definition on the same output are also rejected here as a duplicate enforcement point
  - runs whose computed end exceeds the resolved output pixel range are rejected at runtime
  - question for review: the overlap rule itself appears contract-owned because it only inspects one segment definition, while the output-range check remains runtime-dependent because it uses resolved output pixel counts
- `RenderingController::upsertSegmentDefinition(...)` conflict wording in `modules/http/firmware/RenderingController.cpp`
  - "stay outside the staged render-draft workflow" is not a payload-shape rule; it describes manager workflow ownership and should remain outside JSON specs unless the API contract is intentionally redefined around draft state

##### Scene HTTP and scene-library flow

Likely contract-owned and good spec candidates:
- `validateSceneApplyRequest(...)` in `modules/effects_core/firmware/api/SceneController.cpp`
  - `sceneId` must be non-empty
  - `segmentKeys` must be a non-empty array
  - `segmentKeys` entries must be non-empty
  - each abstract parameter `id` must be non-empty
- `validateHomepageSceneIds(...)` in `modules/effects_core/firmware/api/SceneController.cpp`
  - homepage `sceneIds` entries must be non-empty
- `SceneManager::validateSceneId(...)` in `modules/effects_core/firmware/scenes/SceneManager.cpp`
  - lowercase identifier grammar, separator rules, and non-empty requirement look like a reusable contract primitive rather than service logic

Review as possible runtime-only or service-owned:
- `SceneController::upsertScene(...)` in `modules/effects_core/firmware/api/SceneController.cpp`
  - route parameter `sceneId` and body field `id` must match when the body supplies an id
  - question for review: this is a transport-boundary reconciliation rule, not a raw document-shape rule. It may stay outside the stored document spec even if a reusable scene-id spec is introduced
- `SceneManager::setHomepageSceneIds(...)` and `normalizeHomepageSceneIds(...)` in `modules/effects_core/firmware/scenes/SceneManager.cpp`
  - duplicate scene ids are removed rather than rejected
  - scene ids that do not currently exist in the persisted scene library are removed rather than rejected
  - question for review: both behaviors depend on current manager-owned library state, so they look service-owned unless the request contract is explicitly defined as "normalize against existing library"
- `SceneApplicationService::applyScene(...)` in `modules/effects_core/firmware/scenes/SceneApplicationService.cpp`
  - requested scene must exist
  - abstract parameters must resolve against the selected scene's parameter descriptors and built-in lookup definitions
  - scene stages must resolve against the current effect catalog and runtime snapshot
  - requested segment keys must exist in the current rendering topology
  - duplicate segment keys in a single apply request are rejected
  - question for review: these checks are tightly coupled to live scene, effect, runtime, and rendering-manager state, so they are strong candidates to remain post-decode

##### Palette catalog and homepage curation flow

Likely contract-owned and good spec candidates:
- `PaletteCatalogStore::validateStoppedPaletteId(...)` in `modules/effects_core/firmware/PaletteCatalogStore.cpp`
  - id must be non-empty
  - id character and separator grammar must match the stopped-palette identifier rules
  - reserved literals such as `homepage` and `default` are currently treated as invalid ids; review whether those are domain-primitive rules or manager-owned reserved-name policy
- `PaletteCatalogStore::validateStoppedPaletteDisplayName(...)` in `modules/effects_core/firmware/PaletteCatalogStore.cpp`
  - display name must be non-empty
- `PaletteCatalogStore::validateStoppedPaletteStops(...)` in `modules/effects_core/firmware/PaletteCatalogStore.cpp`
  - stops string must be non-empty
  - stops string must match the stop-string format heuristic used by `paletteSourceLooksLikeStops(...)`
- homepage palette request handling in `modules/effects_core/firmware/api/CatalogController.cpp`
  - `paletteIds` entries must be non-empty

Review as possible runtime-only or service-owned:
- `CatalogController::upsertPalette(...)` in `modules/effects_core/firmware/api/CatalogController.cpp`
  - body field `id` must match route parameter `paletteId` when provided
  - request `kind` must be `stopped`
  - question for review: route/body id reconciliation is boundary-owned; `kind == stopped` may be better modeled either as a dedicated stopped-palette request spec or kept as controller policy if this endpoint intentionally accepts only one variant from a wider catalog record model
- `PaletteCatalogStore::upsertPalette(...)` in `modules/effects_core/firmware/PaletteCatalogStore.cpp`
  - a persisted stopped palette must not overwrite a registered generator palette with the same id
  - question for review: this rule depends on current registered palette inventory and looks service-owned
- `PaletteCatalogStore::setHomepagePaletteIds(...)` and `normalizeHomepagePaletteIds(...)` in `modules/effects_core/firmware/PaletteCatalogStore.cpp`
  - duplicate palette ids are removed rather than rejected
  - ids that do not currently exist in the registered or persisted palette catalog are removed rather than rejected
  - question for review: these behaviors depend on live catalog contents and therefore look service-owned unless homepage curation is intentionally specified as a normalization request
- `PaletteCatalogStore::removePalette(...)` in `modules/effects_core/firmware/PaletteCatalogStore.cpp`
  - removing a stopped palette also removes it from homepage curation if present
  - question for review: this is a manager-owned cascade side effect, not JSON validation, and should stay runtime-owned

##### Preset key and preset-value flow

Likely contract-owned and good spec candidates:
- `PresetValueStore::validateKey(...)` in `modules/presets/firmware/PresetValueStore.cpp`
  - key must be non-empty
  - key must not exceed `MaxKeyLength`
  - key must not begin or end with `/` or `\\`
  - key path segments must be non-empty
  - key path segments must not be `.` or `..`
  - segment characters must match the allowed preset-key grammar

Review as possible runtime-only or service-owned:
- `PresetController::setValue(...)` in `modules/presets/firmware/PresetController.cpp`
  - serialized MsgPack payload size must not exceed `PresetValueStore::MaxValueBytes`
  - question for review: this is a persistence and transport budget constraint over an opaque stored value, not a JSON-field rule, so it likely remains runtime validation even if preset-key validation moves into a shared contract primitive

##### Suggested decision outcome to capture for each reviewed rule

For each candidate above, record one of these outcomes during migration:
- `contract-owned`: move into the owning spec, shared spec alias, or codec
- `boundary-owned`: keep outside the stored document spec but enforce at the transport adapter boundary and document why
- `service-owned`: keep runtime-side because the rule depends on live manager, catalog, render, or persistence state
- `hybrid`: keep a spec-level minimum constraint and retain a narrower stateful check at runtime for live-environment validation

Outcome:
- All named validator helpers identified at backlog start were classified and either migrated into specs/codecs or retained as explicit boundary-owned or service-owned rules.
- Contract-owned rules now live in spec options, shared aliases such as `IdSpec` and `PresetKeySpec`, or owner-local codecs such as `StoppedPaletteCatalogEntrySpec` and `SegmentDefinitionConfigSpec`.
- Boundary-owned rules that remain outside raw document specs are route/body reconciliation and endpoint-specific variant policy such as `kind == stopped` on the stopped-palette upsert route.
- Service-owned rules that remain runtime-side are the checks that depend on live manager state, such as scene existence, palette catalog collisions, homepage normalization against current inventory, and rendering output-bounds validation.

### 2. Rendering Contract Migration
Status: `done`

Scope:
- `modules/http/firmware/RenderingController.cpp`
- render contract specs that back `SegmentDefinitionConfigSpec` and related run specs

Tasks:
- move `validateSegmentDefinition(...)` rules into the owning spec graph where supported
- express required segment keys and titles through spec-level constraints instead of controller-local checks
- express run-level non-empty `outputKey` and non-zero or bounded lengths through spec options or validator hooks
- remove controller-local validation once decode provides equivalent or better guarantees
- update parser error handling to preserve useful failure context for invalid segment-definition payloads

Outcome:
- `SegmentDefinitionConfigSpec` now owns non-empty `title`, non-empty `key`, non-empty run `outputKey`, positive `physicalLength`, and same-output overlap rejection.
- `RenderingController::upsertSegmentDefinition(...)` now relies on structured `parserErrorResponse(...)` output for contract failures instead of local string assembly.
- `RenderingService::upsertSegmentDefinition(...)` keeps only live-state validation for referenced outputs and current output bounds.

### 3. Scene HTTP Contract Migration
Status: `done`

Scope:
- `modules/effects_core/firmware/api/SceneController.cpp`
- scene apply and homepage curation request specs

Tasks:
- move `validateSceneApplyRequest(...)` rules into `SceneApplyRequestSpec` and any child specs
- ensure `sceneId` and `segmentKeys` constraints use spec validation rather than post-decode loops where supported
- move `validateHomepageSceneIds(...)` constraints into `HomepageSceneCurationRequestSpec`
- remove controller-local request validation once spec-based checks cover the same rules
- keep `sceneApplyMutationResponse(...)` focused on service outcomes only; it should not remain coupled to contract-shape validation

Outcome:
- `SceneApplyRequestSpec` now owns non-empty `sceneId`, non-empty `segmentKeys`, non-empty `segmentKeys` entries, and non-empty abstract parameter ids.
- `HomepageSceneCurationRequestSpec` now owns non-empty `sceneIds` entries.
- `SceneController` now relies on structured parser errors for request-shape failures and keeps only boundary-owned route/body reconciliation for saved-scene upserts.

### 4. Scene Identifier Validation Migration
Status: `done`

Scope:
- `modules/effects_core/firmware/scenes/SceneManager.*`
- scene definition specs and any scene-id wrapper/value seams

Tasks:
- decide whether scene id validity belongs on the raw document spec, a reusable scene-id spec alias, or a dedicated codec wrapper
- migrate `SceneManager::validateSceneId(...)` callers toward spec-based validation for persisted documents and incoming HTTP payloads
- preserve the current identifier semantics while consolidating the rule in one contract-owned place
- leave only business-level checks in `SceneManager` after contract validation is centralized

Outcome:
- Scene id grammar now lives in shared `IdSpec` and is reused by scene documents, scene apply requests, homepage curation payloads, and scene-id responses.
- The spec projects both `minLength` and a schema `pattern`, so the identifier contract is visible in generated schema output.
- The unused `SceneManager::validateSceneId(...)` helper was removed; `SceneManager` now relies on contract validation instead of owning a duplicate identifier parser.

### 5. Palette Catalog Validation Migration
Status: `done`

Scope:
- `modules/effects_core/firmware/PaletteCatalogStore.*`
- palette entry and homepage curation specs

Tasks:
- move stopped-palette id, display-name, and stop-string validation out of `PaletteCatalogStore` helper methods and into the owning specs or codecs
- decide whether palette stop-string validation is best modeled as `opts::pattern`, `opts::validator_func`, or a `spec::with_codec` seam
- remove duplicated validation from load and write paths after the spec owns those checks
- verify schema generation remains useful for palette-management HTTP surfaces if those specs are projected externally

Outcome:
- Shared palette specs now own palette id grammar, non-empty display names, and stop-string shape validation.
- `StoppedPaletteCatalogEntrySpec` now validates persisted and upserted stopped palettes, while `PaletteCatalogEntrySpec` keeps the shared palette field constraints for catalog payloads.
- Homepage palette request and persistence specs now validate palette id entries directly, and controller/store loops for empty ids were removed.
- `PaletteCatalogStore` now retains only live-catalog rules such as registered-palette collision checks and homepage normalization against current catalog contents.

### 6. Preset Key Validation Migration
Status: `done`

Scope:
- `modules/presets/firmware/PresetValueStore.*`
- any preset key contract seams used by the store or HTTP controller

Tasks:
- replace `PresetValueStore::validateKey(...)` with a contract-owned key spec or codec
- keep the storage owner focused on persistence semantics rather than path-shape validation
- preserve current path constraints and error behavior where it matters to callers

Outcome:
- `PresetKeySpec` now owns preset-key path grammar and is reused by both `PresetKeysSpec` and single-key responses.
- `PresetValueStore` now validates keys through the spec instead of a handwritten `validateKey(...)` helper.
- `PresetController` now reports invalid route keys via structured parser errors derived from the shared preset-key spec, while keeping value-size checks runtime-owned.

### 7. Shared Validation Primitives Review
Status: `done`

Tasks:
- identify repeated identifier and non-empty string constraints that should become shared spec aliases rather than repeated validators
- avoid introducing generic helper utilities that merely restate standard behavior; only add shared spec aliases or codecs when they represent real contract primitives
- document any reusable contract primitives adopted by multiple domains

Outcome:
- Shared reusable contract primitives now include `IdSpec` in `src/IdSpec.h`, `PresetKeySpec` in `modules/presets/firmware/PresetValueStore.h`, `PaletteDisplayNameSpec`, `PaletteStopsSpec`, and owner-local codec seams such as `StoppedPaletteCatalogEntrySpec`.
- The migration avoided introducing generic validation helper layers; each shared primitive maps to a real repeated contract shape or a domain-specific codec boundary.
- Output, segment, scene, and palette contracts now reuse the same identifier primitive instead of carrying duplicated local validators.

### 8. Error Handling And Response Normalization
Status: `done`

Tasks:
- standardize controller handling of spec-validation failures through `parserErrorResponse(...)` or a successor that preserves `json::error` detail consistently
- make sure migration does not regress useful human-readable messages for expected client failures
- verify whether any existing `problemResponse(...)` branches become unnecessary after spec validation lands

Outcome:
- Migrated decode-time contract failures now flow through `parserErrorResponse(...)` in `RenderingController`, `SceneController`, `CatalogController`, and `PresetController` instead of hand-authored invalid-request branches.
- Remaining `problemResponse(...)` branches now primarily cover boundary-owned reconciliation, service-owned conflicts or not-found cases, and response-serialization failures rather than duplicated payload-shape validation.
- Human-readable endpoint messages were kept where they still communicate boundary or service outcomes instead of raw contract-shape failures.

### 9. Test Migration
Status: `done`

Tasks:
- replace helper-focused validation tests with spec decode and encode tests where the contract now owns the rule
- add coverage for both decode-time and encode-time validation where the docs guarantee both paths validate
- add schema assertions only for rules that the docs say project into schema output
- update controller tests to assert structured parser failures where contract validation now trips during decode

Outcome:
- Native integration tests now exercise decode-time, encode-time, and schema-generation behavior for rendering, scene, palette, output, and preset validation rules owned by specs.
- Palette and preset store tests were updated to assert current shared-contract behavior rather than the removed handwritten helper semantics.
- The native suite now validates the shared `IdSpec` projection and the spec-backed palette and preset primitives instead of targeting deleted helper functions.

### 10. Documentation Follow-Through
Status: `done`

Tasks:
- update repo docs that describe request validation or contract behavior once the migration lands
- add local notes where needed to clarify which validation remains business-owned and intentionally not part of the JSON spec
- if the repo adopts new reusable spec aliases or codecs, document where they live and when to use them

Outcome:
- This backlog now records the final ownership split between contract-owned, boundary-owned, and service-owned validation rules.
- `docs/usage/cqrs-contract-boundaries.md` now explicitly describes spec-owned validation placement, reusable contract primitives, and boundary handling of structured parser errors.
- Shared reusable validation primitives adopted during the migration are documented in-place in the owning backlog and CQRS boundary guidance.

### 11. Shared Id Spec Generalization
Status: `done`

Scope:
- `src/IdSpec.h`
- palette, scene, output, and segment specs that currently carry local id aliases or local id helper functions

Tasks:
- rename the palette-local id helpers and alias to shared id names with no palette-specific prefix
- move the shared id grammar into `src/IdSpec.h`
- update palette, scene, output, and segment specs to consume the shared `IdSpec`
- keep reserved names such as `homepage` and `default` valid unless a domain-specific runtime rule explicitly forbids them elsewhere

Outcome:
- A shared `IdSpec` now lives in `src/IdSpec.h` and owns the common lowercase identifier grammar used across palettes, scenes, outputs, and segments.
- Palette- and scene-local id helper functions were removed in favor of the shared core primitive.
- Output and segment contracts now project the same shared id shape in schema output and validation behavior.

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

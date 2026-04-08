# Spec-Based JSON Codec Migration Backlog

Purpose: sequence the work needed to replace fragile member-owned, trait-backed, and hand-written JSON codecs with owner-owned specs backed by `lumalink-json`, while keeping `ConfigurationManager` as a raw byte gateway, preserving current published document shapes by default, and calling out the few explicit redesigns needed to make the remaining seams spec-friendly.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: planning baseline locked; several upstream and policy tasks are already settled, and the remaining work is the app-side codec migration.

The current app has several JSON and MessagePack serialization styles in flight at the same time:

- `src/util/Json.h` provides a generic helper layer around member codecs, `JsonContractTraits<T>`, schema lookup, and implicit defaulting contracts.
- owner-side manual codecs exist in `src/kernel/SceneManager.cpp`, `src/kernel/PaletteCatalogStore.cpp`, `src/kernel/RenderingManager.cpp`, `src/kernel/EffectRegistration.h`, and `src/render/RenderingJsonSupport.h`.
- render and HTTP contract schema fragments are hand-maintained separately in `src/render/RenderingJsonSupport.h`, `src/render/OutputFactory.cpp`, and `modules/http/firmware/`.
- native tests already lock in meaningful behavior around fallback, ordering, variant preservation, and persistence, but direct codec coverage is uneven across domains.

The target shared library for the migration is `C:\ode\lumalink-json`.

## Scope

- production JSON codecs that currently hand-walk ArduinoJson objects or variants
- MessagePack-backed persisted documents that already flow through `JsonDocument` before byte encoding
- output-type config parsing and validation under `modules/outputs/` that currently inspect compact JSON objects directly
- request or read-model codecs that still depend on `src/util/Json.h` patterns or duplicated field-mapping logic
- stream or transport projections that still assemble `JsonDocument` trees by hand before JSON or MessagePack emission
- schema and specification surfaces that currently restate migrated JSON shapes by hand
- regression coverage needed to migrate domain-by-domain without changing existing published shapes by accident

## Non-Goals

- replacing `ConfigurationManager` raw byte read or write APIs
- changing persisted document keys, file names, or wire formats by default
- redesigning scene, palette, rendering, or preset ownership boundaries
- migrating opaque preset JSON values into typed models without a separate domain need
- changing frontend behavior beyond the contract updates required to complete explicit shape redesigns called out in this backlog

## Architectural Rules

- Keep `ConfigurationManager` codec-neutral and raw-byte-only.
- Keep domain owners responsible for defaults, validation, migrations, and fallback policy.
- Migrate to spec-backed codecs first; any shape change must be explicit in this backlog rather than smuggled in during a codec cutover.
- Use `lumalink-json` for JSON tree traversal, validation, and typed mapping, not for filesystem policy.
- Keep MessagePack persistence on the owner side by decoding or encoding `JsonDocument` payloads around spec-backed models until a separate decision changes that boundary.
- Do not add new uses of `JsonContractTraits<T>`, member `fromJsonObject(...)`, member `toJsonObject()`, or member-owned `writeJsonObject(...)` patterns for domains that are on this migration path.
- Treat duplicated specification output as an explicit choice. If OpenAPI or JSON-schema fragments remain manual after a codec migration, document them as derived or intentionally manual instead of letting them drift silently.
- Every serialization or deserialization seam on the migration path must end with a named owner or projection spec. Generic JSON tree walking is allowed only at explicit raw-byte boundaries or in temporary OpenAPI-composition infrastructure.
- When a current shape is not spec-friendly, redesign it once at the owner boundary and migrate downstream adapters to the new owner spec instead of teaching `lumalink-json` permanent app-specific escape hatches.
- Place each spec next to the object, DTO, or owner model it serializes or deserializes. Do not introduce a generic central spec registry for unrelated domains.
- Do not fork an existing owner model into a mirrored `*Projection` twin solely to replace borrowed members such as `std::string_view` or `std::span` for spec binding. First prefer converting the owner model to owned storage and preserving one canonical type. Introduce a separate projection model only when the JSON contract is genuinely distinct from the owner contract.
- Keep owner-local spec headers in the owner namespace. Do not open `lumalink::json::traits` blocks as the organizing namespace for a spec header. If a spec needs `enum_strings` customization, declare only the required explicit specialization with a qualified name and keep the rest of the header beside the owning type.

## Comprehensive Spec Inventory

Spec names in this section are descriptive rather than prescriptive. The concrete header, function, or namespace names can differ, but the migration should not be considered complete until each listed contract is covered by one owner-local spec or one explicit projection spec.

### Shared Foundation Specs

- `ProblemResponseSpec`: shared HTTP problem envelope with `code` and `message`.
- `AcceptedEnvelopeSpec`: shared accepted-response envelope with optional `stateVersion` and `previousStateVersion`.
- `MutationEnvelopeSpec`: shared mutation-response envelope used by scene and rendering mutations.
- `ScalarValueSpec`: loose scalar or JSON value union currently shared by common OpenAPI components, preset mutations, and some rendering or scene request payloads.
- `NamedValueSpec`: shared `{ id, value }` projection used by rendering requests and responses.
- `EffectParameterValueTypeSpec`: enum-string binding for `integer`, `float`, `boolean`, `enum`, and `color`.
- `EffectParameterControlTypeSpec`: enum-string binding for `auto`, `slider`, `numeric`, `color-picker`, `radio`, and `select`.
- `EffectParameterValueSpec`: declared-type-aware value union used by effect metadata and render-state parameter values.
- `EffectParameterNumericValueSpec`: integer or float numeric union used by effect metadata bounds.
- `SegmentRenderModeSpec`: enum-string binding for `off`, `effect`, and `external`.
- `SceneAbstractParameterTypeSpec`: enum-string binding for `Slider`, `Toggle`, `Select`, and `Lookup`.
- `SceneLookupChoiceValueSpec`: `int32_t`, `double`, or `std::string` union used by scene lookup choices.
- `SceneAbstractParameterInputValueSpec`: `int32_t`, `bool`, or `std::string` union used by scene-apply input.
- `OutputTypePropertyKindSpec`: enum binding for output capability metadata property kinds.

### Owner And Persisted Document Specs

- `EffectParameterOptionSpec`: owner spec for `render::EffectParameterOption`.
- `EffectParameterDescriptorSpec`: owner spec for `render::EffectParameterDescriptor`.
- `StoppedPaletteRecordSpec`: in-memory palette-library record shape.
- `StoppedPaletteDocumentSpec`: persisted stopped-palette document with `schemaVersion`, `kind`, `id`, `displayName`, and `stops`.
- `HomepagePaletteCurationDocumentSpec`: persisted homepage palette curation document with `schemaVersion`, `kind`, and ordered `paletteIds`.
- `SceneLookupChoiceSpec`: owner spec for `SceneLookupChoice`.
- `SceneBuiltInLookupDefinitionSpec`: projection spec for built-in scene lookup definitions returned over HTTP.
- `SceneAbstractParameterDescriptorSpec`: owner spec for abstract scene parameter descriptors.
- `SceneStageParameterBindingSpec`: scene-stage parameter binding spec for the owner model, with discriminated stage parameter values decoded through a scene-local custom decoder rather than a generic upstream union rule.
- `SceneStageParametersSpec`: collection spec for scene-stage parameter bindings, including the custom-decoded discriminated value branch used by scene documents.
- `SceneStageRecordSpec`: owner spec for one scene stage.
- `SceneDefinitionDocumentSpec`: persisted scene-definition document including `schemaVersion`, `kind`, abstract parameters, and stage bindings.
- `HomepageSceneCurationDocumentSpec`: persisted homepage scene curation document with `schemaVersion`, `kind`, and ordered `sceneIds`.
- `OutputDocumentSpec`: persisted compact-key output configuration object currently stored inside `outputs.msgpack`.
- `OutputConfigUnionSpec`: tagged union over all built-in output config families used by `OutputDocumentSpec`.
- `OutputsConfigDocumentSpec`: persisted `outputs.msgpack` collection document.
- `SegmentRunConfigSpec`: owner spec for one segment run binding.
- `SegmentDefinitionConfigSpec`: owner spec for a segment-definition record.
- `SegmentConfigDocumentSpec`: persisted `segments.msgpack` collection document.
- `RenderEffectParameterConfigSpec`: owner spec for one render-state parameter binding.
- `RenderEffectStageConfigSpec`: owner spec for one configured effect stage.
- `SegmentRenderStateConfigSpec`: owner spec for one segment render-state record.
- `RenderStateConfigDocumentSpec`: persisted `render-state.msgpack` collection document.

### Output Config Family Specs

- `OutputTypePropertyMetadataSpec`: projection spec for output capability property metadata, including schema overrides and const or enum hints.
- `OutputTypeMetadataSpec`: projection spec for output capability metadata records.
- `OutputCapabilitySpec`: HTTP projection spec for one published output capability record.
- `StripTimingSpec`: shared timing-object spec for one-wire strip outputs.
- `DebugOnlyStripConfigSpec`: typed config spec for the debug-only strip descriptor.
- `BuiltinStripConfigBaseSpec`: shared compact-key strip-output base spec covering key, type, length, inversion, and shared transport fields.
- `OneWireStripConfigSpec`: shared one-wire strip config spec layered on the base strip spec plus timing and idle-high fields.
- `ClockedStripConfigSpec`: shared clocked strip config spec layered on the base strip spec plus pin-pair and optional frequency fields.
- `PwmLightConfigSpec`: typed config spec for PWM light outputs with channel-pin mapping.
- `Ws2812xOutputConfigSpec`: concrete tagged one-wire strip config spec for `Ws2812x`.
- `Tm1829OutputConfigSpec`: concrete tagged one-wire strip config spec for `Tm1829`.
- `Tm1814OutputConfigSpec`: concrete tagged one-wire strip config spec for `Tm1814`.
- `DotStarOutputConfigSpec`: concrete tagged clocked-strip config spec for `DotStar`.
- `Lpd8806OutputConfigSpec`: concrete tagged clocked-strip config spec for `Lpd8806`.
- `Lpd6803OutputConfigSpec`: concrete tagged clocked-strip config spec for `Lpd6803`.
- `Ws2801OutputConfigSpec`: concrete tagged clocked-strip config spec for `Ws2801`.
- `P9813OutputConfigSpec`: concrete tagged clocked-strip config spec for `P9813`.

### Catalog And Preset HTTP Specs

- `EffectCatalogEntrySpec`: HTTP projection spec for one effect-catalog entry.
- `EffectCatalogResponseSpec`: HTTP response spec for the full effect catalog.
- `PaletteCatalogEntrySpec`: HTTP projection spec for one palette-catalog entry.
- `PaletteCatalogResponseSpec`: HTTP response spec for the registered palette catalog.
- `StoppedPaletteListResponseSpec`: HTTP response spec for the persisted stopped-palette list.
- `StoppedPaletteItemResponseSpec`: HTTP response spec for one persisted stopped palette.
- `StoppedPaletteMutationRequestSpec`: HTTP request spec for upserting a stopped palette.
- `StoppedPaletteMutationResponseSpec`: HTTP mutation-response spec for stopped-palette writes and deletes.
- `HomepagePaletteCurationRequestSpec`: HTTP request spec for homepage palette curation updates.
- `HomepagePaletteCurationResponseSpec`: HTTP response spec for homepage palette curation reads and writes.
- `PresetKeysResponseSpec`: HTTP response spec for preset-key listing.
- `PresetValueResponseSpec`: HTTP response spec for single preset lookup.
- `PresetMutationRequestSpec`: HTTP request spec for setting a preset value.
- `PresetMutationResponseSpec`: HTTP mutation-response spec for preset writes and deletes.

### Scene HTTP Specs

- `SceneLibraryListResponseSpec`: HTTP response spec for listing stored scene definitions.
- `SceneLibraryItemResponseSpec`: HTTP response spec for one stored scene definition.
- `SceneBuiltInLookupListResponseSpec`: HTTP response spec for built-in lookup discovery.
- `SceneApplyAbstractParameterInputSpec`: HTTP projection spec for one scene-apply abstract-parameter input.
- `SceneApplyRequestSpec`: HTTP request spec for applying a scene to one or more segments.
- `SceneMutationResponseSpec`: HTTP mutation-response spec for scene writes and deletes.
- `HomepageSceneCurationRequestSpec`: HTTP request spec for homepage scene curation updates.
- `HomepageSceneCurationResponseSpec`: HTTP response spec for homepage scene curation reads and writes.

### Rendering HTTP Specs

- `OutputDefinitionRequestSpec`: HTTP request spec for output-definition upsert.
- `OutputsResponseSpec`: HTTP response spec for the output-definition list.
- `OutputResponseSpec`: HTTP response spec for one output definition.
- `SegmentRunSpec`: HTTP projection spec for one segment run entry.
- `SegmentDefinitionRequestSpec`: HTTP request spec for segment-definition upsert.
- `SegmentDefinitionResponseSpec`: HTTP response spec for one segment definition.
- `ConfiguredRenderEffectStageSpec`: HTTP projection spec for one configured render-effect stage.
- `SegmentStateSpec`: HTTP projection spec for one effective or staged segment state.
- `SegmentStateResponseSpec`: HTTP response spec for one segment state.
- `SegmentStatesResponseSpec`: HTTP response spec for the segment-state list.
- `SegmentsOverviewItemSpec`: HTTP projection spec for one segment-overview item.
- `SegmentsOverviewResponseSpec`: HTTP response spec for the segment overview list.
- `OutputCapabilitiesResponseSpec`: HTTP response spec for output capability discovery.
- `SegmentRenderModeRequestSpec`: HTTP request spec for segment render-mode mutation.
- `SegmentEnabledRequestSpec`: HTTP request spec for segment enabled-state mutation.
- `SegmentPaletteRequestSpec`: HTTP request spec for palette-source and palette-parameter mutation.
- `SegmentDisplayRequestSpec`: HTTP request spec for direct display-color mutation.
- `SegmentEffectStagesRequestSpec`: HTTP request spec for whole-stage-list mutation.
- `SegmentEffectStageRequestSpec`: HTTP request spec for single-stage mutation.

### System And Projection Specs

- `RuntimeStatusResponseSpec`: HTTP response spec for runtime status.
- `BrightnessRangeSpec`: shared projection spec for global-light brightness bounds.
- `GlobalLightSnapshotSpec`: HTTP response spec for global-light state.
- `GlobalLightPowerRequestSpec`: HTTP request spec for power mutation.
- `GlobalBrightnessRequestSpec`: HTTP request spec for brightness mutation.
- `HardwareResourcePoolSpec`: HTTP projection spec for one hardware resource pool.
- `HardwareAllocationSpec`: HTTP projection spec for one hardware allocation.
- `HardwareSnapshotResponseSpec`: HTTP response spec for the hardware snapshot.
- `RenderSnapshotSegmentSpec`: render-stream projection spec for one streamed segment snapshot.
- `RenderSnapshotEnvelopeSpec`: render-stream MessagePack projection spec for the full snapshot envelope.

### Explicit Raw Or Generic Boundaries

- `ConfigurationManager` remains a raw-byte boundary. It should not gain typed spec helpers.
- `PresetValueStore` stored values remain opaque strings or bytes. Only its request, response, and mutation envelopes move onto specs.
- `HttpOpenApiAccessorImpl` and the current fragment-composition helpers may remain generic JSON merge infrastructure until the repo chooses spec-derived OpenAPI generation.

## Spec-to-Phase Mapping

This mapping ensures every spec named in the "Comprehensive Spec Inventory" is explicitly assigned to a migration phase and covered by a per-phase verification task. Owners should add the individual spec header and direct codec tests as part of the phase listed below.

- Shared Foundation Specs → Phase 1 (Upstream Readiness) / Phase 2 (App Integration)
- Owner And Persisted Document Specs → Phase 3 (Smaller Owner Migrations) and Phase 4 (Scene Definition Migration) for scene-related persisted documents
- Output Config Family Specs → Phase 5 (Rendering Persistence And Compact Key Shapes)
- Catalog And Preset HTTP Specs → Phase 6 (HTTP Contract And Specification Cleanup)
- Scene HTTP Specs → Phase 4 (Scene Definition Migration)
- Rendering HTTP Specs → Phase 5 (Rendering Persistence) and Phase 6 (HTTP Cleanup)
- System And Projection Specs → Phase 6 (HTTP) and Phase 6A (Stream Projection Cleanup)
- Explicit Raw Or Generic Boundaries → N/A (remain owner-local; ensure owner-level specs are colocated)

Action: Each phase must include/update a per-phase verification task that lists the concrete spec names assigned to that phase and verifies:

1. The spec header exists beside the owning type.
2. Direct unit tests validate encoding and decoding for representative payloads (golden tests and invalid-payload tests).
3. Any OpenAPI `registerComponent("schemas", ...)` calls are updated to use spec-derived component registration and the replaced hard-coded schema strings are removed.

Use the existing per-phase `A` tasks (for example `JSPEC-15A`) as the place to enumerate the concrete spec names for that phase.

## Work Phases

## Phase 0 - Baseline And Freeze

Phase note: for every migration phase below, update any affected OpenAPI `registerComponent("schemas", ...)` call sites and remove the corresponding hard-coded schema-string fragments when the migrated specs become the canonical authority for that domain.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-01 | done | Freeze the current migration inventory for helper, owner-codec, schema-string, output-config, and projection surfaces | none | The backlog and companion plan identify the concrete files, test anchors, and canonical spec inventory that define current behavior |
| JSPEC-02 | done | Lock the rule that code calling spec-backed serialize or deserialize entry points should use the upstream expected types directly instead of routing through an app-local generic translation layer | JSPEC-01 | The backlog and follow-on migration tasks assume callers consume the new expected results directly and perform only owner-local translation where required |
| JSPEC-03 | done | Stop new production use of `src/util/Json.h` generic decode or encode helpers and trait-backed codec entry points | JSPEC-01 | Coding guidance and review expectations treat the old helper layer as migration-only legacy surface |
| JSPEC-04 | done | Lock the migration-complete criterion that all serialization and deserialization flows go through tested specs | JSPEC-01 | The backlog states that migration is complete only when all serialization and deserialization goes through tested specs and the legacy helper path is gone |
| JSPEC-04A | done | Record the per-phase requirement that affected OpenAPI component registration and schema-fragment strings move with each codec migration instead of accumulating as end-of-project cleanup | JSPEC-01 | The backlog explicitly requires each phase to update impacted `registerComponent("schemas", ...)` flows and remove the matching hard-coded schema strings once specs are authoritative |

## Phase 1 - Upstream Readiness In `lumalink-json`

Phase note: Phase 1 should identify which current OpenAPI schema-string fragments can be replaced by spec-derived component registration as soon as upstream support is available, so later app phases do not preserve legacy string specs by default.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-05 | done | Compare app invariants against current `lumalink-json` coverage and upstream the missing cases from [../plan/lumalink-json-upstream-invariants-plan.md](../plan/lumalink-json-upstream-invariants-plan.md) | JSPEC-01 | The library test suite covers the app-shaped behaviors that the migration will rely on instead of assuming them implicitly |
| JSPEC-06 | done | Verify and, where needed, add support and tests for compact alias-key object specs used by persisted rendering documents | JSPEC-05 | The library can bind stable short keys such as `seg`, `rm`, `pal`, `stg`, `outs`, and `segs` without forcing shape changes |
| JSPEC-07 | done | Define and lock the scene-local custom decoder contract for discriminated stage-parameter values before scene cutover | JSPEC-05 | Scene stage parameter discriminants are handled by a tested owner-local custom decoder instead of an upstream generic discriminated-union rule |
| JSPEC-08 | done | Verify and, where needed, add tests for mixed scalar variant preservation and optional-field omission expectations used by scene and catalog documents | JSPEC-05 | The library test suite locks in app-relevant behavior for `string`, `int32_t`, `double`, and `bool` values plus absent optional fields |
| JSPEC-09 | done | Lock the rule that published schema and OpenAPI output should be generated from the canonical specs | JSPEC-05 | The repo has one documented policy: published schema output is generated from specs instead of being maintained by hand in parallel |
| JSPEC-09A | todo | Define the initial spec-to-component-registration path that later phases will use in place of parsing hard-coded schema JSON strings | JSPEC-05, JSPEC-09 | The migration has one approved pattern for replacing `registerSchemaComponents(...)` string inputs with spec-derived component registration as domains cut over |

Phase 1 - Spec list (foundation)

- ProblemResponseSpec
- AcceptedEnvelopeSpec
- MutationEnvelopeSpec
- ScalarValueSpec
- NamedValueSpec
- EffectParameterValueTypeSpec
- EffectParameterControlTypeSpec
- EffectParameterValueSpec
- EffectParameterNumericValueSpec
- SegmentRenderModeSpec
- SceneAbstractParameterTypeSpec
- SceneLookupChoiceValueSpec
- SceneAbstractParameterInputValueSpec
- OutputTypePropertyKindSpec

## Phase 2 - App Integration And Guidance

Phase note: guidance changes in this phase should make controller-level `registerOpenApi(...)` maintenance part of each owner migration, not a separate documentation-free cleanup pass.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-10 | done | Use the upstream spec-backed deserialize and serialize entry points against `JsonVariantConst` and `JsonDocument` directly instead of building a second app-local bridge layer | JSPEC-02, JSPEC-05 | App migration tasks target the upstream API directly and do not plan a repo-local adapter layer |
| JSPEC-12 | done | Update project guidance so specs live next to the objects they serialize or deserialize, and keep MessagePack handoff rules at that same owner boundary | JSPEC-10 | [../../vision-plan/02-coding-guidelines.md](../../vision-plan/02-coding-guidelines.md) and [../../vision-plan/04-configuration-system.md](../../vision-plan/04-configuration-system.md) state that specs live next to their owning types and that MessagePack handoff stays owner-local |
| JSPEC-12A | done | Document that migrating a domain also means updating its `registerOpenApi(...)` or `registerComponent("schemas", ...)` usage and deleting superseded schema strings in the same slice | JSPEC-09A, JSPEC-12 | Backlog guidance and implementation docs tell contributors to land spec authority, component-registration updates, and string-spec removal together for each domain |

Phase 2 - Spec list (foundational + small output-capability seams)

- Foundation specs (if owner-local headers required for app-side projections)
- OutputTypePropertyMetadataSpec (bind the owner metadata type directly; no mirrored projection twin)
- OutputTypeMetadataSpec
- OutputCapabilitySpec

## Phase 3 - Smaller Owner Codec Migrations

Phase note: each owner migration in this phase should update any matching HTTP component registration and remove owner-local hard-coded schema fragments that restate the migrated shapes.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-13 | todo | Migrate `EffectParameterOption` and `EffectParameterDescriptor` JSON codecs in `src/kernel/EffectRegistration.h` to owner-side specs and add direct codec tests | JSPEC-10 | Effect metadata no longer depends on member-owned JSON helpers and has direct serialization coverage |
| JSPEC-14 | todo | Migrate palette stopped-palette documents and homepage curation documents in `PaletteCatalogStore` to spec-backed codecs while preserving current MessagePack storage and filtering rules | JSPEC-10 | The palette library keeps the same persisted shape and load behavior but no longer hand-walks JSON objects |
| JSPEC-15 | todo | Migrate scene homepage curation documents to spec-backed codecs before the full scene-definition document migration | JSPEC-10 | The simple scene list document no longer depends on manual field access, reducing surface area before the full scene document cutover |
| JSPEC-15A | todo | Update affected catalog, palette, and simple scene OpenAPI component registration to consume the migrated specs and delete the corresponding hard-coded schema strings | JSPEC-09A, JSPEC-13, JSPEC-14, JSPEC-15 | Smaller owner migrations do not leave behind parallel string-schema fragments or stale `registerComponent("schemas", ...)` payload builders for those domains |

Phase 3 - Spec list (owner & persisted docs)

- EffectParameterOptionSpec
- EffectParameterDescriptorSpec
- StoppedPaletteRecordSpec
- StoppedPaletteDocumentSpec
- HomepagePaletteCurationDocumentSpec
- SceneLookupChoiceSpec
- SceneBuiltInLookupDefinitionSpec
- SceneAbstractParameterDescriptorSpec
- SceneStageParameterBindingSpec (note: scene discriminants remain custom-decoded at Phase 4)
- SceneStageParametersSpec
- SceneStageRecordSpec
- SceneDefinitionDocumentSpec
- HomepageSceneCurationDocumentSpec
- OutputDocumentSpec (placeholder for outputs.msgpack items where small)
- OutputConfigUnionSpec (owner-side union for small migrations)
- OutputsConfigDocumentSpec (small collection fragments)
- SegmentRunConfigSpec
- SegmentDefinitionConfigSpec
- SegmentConfigDocumentSpec
- RenderEffectParameterConfigSpec
- RenderEffectStageConfigSpec
- SegmentRenderStateConfigSpec
- RenderStateConfigDocumentSpec

## Phase 4 - Scene Definition Migration

Phase implementation note: Phase 4 uses the owner spec system for the scene document, but scene stage-parameter discriminants are decoded through a scene-local custom decoder rather than a generic upstream discriminated-union rule.
Phase note: when the scene document cuts over, update scene controller component registration in the same phase and remove the old handwritten scene schema strings rather than carrying them into later cleanup work.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-16 | todo | Replace `SceneManager::parseSceneDocument(...)` with spec-backed decode while using a scene-local custom decoder for discriminated stage-parameter values and keeping owner-owned validation for scene id rules, built-in lookup existence, and sequential stage ordering | JSPEC-07, JSPEC-08, JSPEC-15 | Scene decode uses owner specs for the document shape and a custom decoder only for the discriminated stage-parameter branch instead of open-coded whole-document inspection |
| JSPEC-17 | todo | Replace `SceneManager::serializeSceneDocument(...)` with spec-backed encode while preserving the approved field names, omission rules, ordering, and the custom-decoded discriminated stage-parameter contract | JSPEC-16 | The comprehensive scene round-trip tests still pass with spec-backed encode and decode |
| JSPEC-18 | todo | Add direct scene codec golden tests that sit beside the existing manager integration tests | JSPEC-16, JSPEC-17 | The scene document shape is protected by dedicated codec tests instead of only broader manager behavior |
| JSPEC-18A | todo | Replace scene OpenAPI component registration that still parses handwritten schema JSON with spec-derived registration and remove the superseded scene schema strings | JSPEC-09A, JSPEC-16, JSPEC-17 | Scene OpenAPI registration is driven from the scene specs and no longer depends on handwritten schema-string blobs |

Phase 4 - Spec list (scene documents)

- SceneStageParameterBindingSpec
- SceneStageParametersSpec
- SceneStageRecordSpec
- SceneDefinitionDocumentSpec
- HomepageSceneCurationDocumentSpec
- SceneLibraryListResponseSpec
- SceneLibraryItemResponseSpec
- SceneBuiltInLookupListResponseSpec
- SceneApplyAbstractParameterInputSpec
- SceneApplyRequestSpec
- SceneMutationResponseSpec
- HomepageSceneCurationRequestSpec
- HomepageSceneCurationResponseSpec

## Phase 5 - Rendering Persistence And Compact Key Shapes

Phase note: rendering and output migrations should remove render-domain schema strings and update any matching component-registration plumbing as each compact-key family becomes spec-backed.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-19 | todo | Replace `RenderingManager.cpp` `DocumentTraits` persistence helpers with explicit owner-side spec codecs for `outputs.msgpack`, `segments.msgpack`, and `render-state.msgpack` | JSPEC-06, JSPEC-10 | Rendering persistence is spec-backed and no longer hides per-domain shape logic inside a generic template helper |
| JSPEC-20 | todo | Migrate `src/render/RenderingJsonSupport.h`, the persisted output-config union, and built-in output config parsing or validation under `modules/outputs/` to spec-backed codecs without changing published compact keys or per-driver constraints | JSPEC-19 | The render and output-config domains keep their compact storage contract while moving field mapping and config validation out of ad hoc JSON helpers |
| JSPEC-21 | todo | Decide whether render schema strings in `src/render/RenderingJsonSupport.h` and `src/render/OutputFactory.cpp` can be derived from migrated specs or must remain manual | JSPEC-09, JSPEC-20 | The repo has one clear authority for render-shape specification instead of silent duplication |
| JSPEC-22 | todo | Add direct invalid-payload and round-trip tests for rendering documents because current coverage is mostly indirect through managers and HTTP routes | JSPEC-19, JSPEC-20 | Outputs, segment definitions, and render-state persistence are protected by dedicated serialization tests |
| JSPEC-22A | todo | Convert rendering and output OpenAPI component registration away from hard-coded schema JSON strings as the render-domain specs land | JSPEC-09A, JSPEC-20, JSPEC-21 | Render-domain `registerComponent("schemas", ...)` flows are updated to the approved spec-derived path and the replaced schema strings are deleted |

Phase 5 - Spec list (output config family & rendering HTTP)

- OutputTypePropertyMetadataSpec
- OutputTypeMetadataSpec
- OutputCapabilitySpec
- StripTimingSpec
- DebugOnlyStripConfigSpec
- BuiltinStripConfigBaseSpec
- OneWireStripConfigSpec
- ClockedStripConfigSpec
- PwmLightConfigSpec
- Ws2812xOutputConfigSpec
- Tm1829OutputConfigSpec
- Tm1814OutputConfigSpec
- DotStarOutputConfigSpec
- Lpd8806OutputConfigSpec
- Lpd6803OutputConfigSpec
- Ws2801OutputConfigSpec
- P9813OutputConfigSpec
- OutputDefinitionRequestSpec
- OutputsResponseSpec
- OutputResponseSpec
- SegmentRunSpec
- SegmentDefinitionRequestSpec
- SegmentDefinitionResponseSpec
- ConfiguredRenderEffectStageSpec
- SegmentStateSpec
- SegmentStateResponseSpec
- SegmentStatesResponseSpec
- SegmentsOverviewItemSpec
- SegmentsOverviewResponseSpec
- OutputCapabilitiesResponseSpec
- SegmentRenderModeRequestSpec
- SegmentEnabledRequestSpec
- SegmentPaletteRequestSpec
- SegmentDisplayRequestSpec
- SegmentEffectStagesRequestSpec
- SegmentEffectStageRequestSpec

## Phase 6 - HTTP Contract And Specification Cleanup

Phase note: HTTP cleanup in this phase should finish the remaining controller registration cutovers and remove any last schema-string fragments left only because an earlier owner had not migrated yet.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-23 | todo | Migrate HTTP-facing scene, palette, preset, system, and rendering DTO codecs plus request parsers that still duplicate domain field mapping logic | JSPEC-13, JSPEC-14, JSPEC-17, JSPEC-20 | Transport-facing codecs consume the same owner specs or explicit owner projections instead of re-encoding the same rules manually |
| JSPEC-24 | todo | Align hand-maintained OpenAPI and JSON-schema fragments under `modules/http/firmware/` with the migrated spec authority or documented derivation process | JSPEC-09, JSPEC-23 | HTTP schema text no longer drifts independently from the codec layer |
| JSPEC-24A | todo | Finish migrating controller `registerOpenApi(...)` and shared `registerComponent("schemas", ...)` helpers to the spec-derived component path and delete the remaining hard-coded schema-string payloads | JSPEC-23, JSPEC-24 | HTTP controllers and shared OpenAPI helpers no longer deserialize handwritten schema JSON blobs in order to register components |

Phase 6 - Spec list (catalogs, presets, system, projections)

- EffectCatalogEntrySpec
- EffectCatalogResponseSpec
- PaletteCatalogEntrySpec
- PaletteCatalogResponseSpec
- StoppedPaletteListResponseSpec
- StoppedPaletteItemResponseSpec
- StoppedPaletteMutationRequestSpec
- StoppedPaletteMutationResponseSpec
- HomepagePaletteCurationRequestSpec
- HomepagePaletteCurationResponseSpec
- PresetKeysResponseSpec
- PresetValueResponseSpec
- PresetMutationRequestSpec
- PresetMutationResponseSpec
- RuntimeStatusResponseSpec
- BrightnessRangeSpec
- GlobalLightSnapshotSpec
- GlobalLightPowerRequestSpec
- GlobalBrightnessRequestSpec
- HardwareResourcePoolSpec
- HardwareAllocationSpec
- HardwareSnapshotResponseSpec

## Phase 6A - Stream Projection Cleanup

Phase note: stream work should also remove any projection-specific schema strings or component registration detours that duplicate the new snapshot specs.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-28 | todo | Replace the handwritten render-stream MessagePack projection in `modules/render_stream/firmware/RenderStreamModule.cpp` with spec-backed encode using shared snapshot specs | JSPEC-10, JSPEC-19 | Render-stream snapshot publication no longer assembles `JsonDocument` trees by hand before MessagePack encode |
| JSPEC-28A | todo | Update any render-stream or snapshot-related component registration to use the shared snapshot specs and remove duplicated projection schema strings | JSPEC-09A, JSPEC-28 | Stream projection documentation and component registration no longer depend on separate hard-coded schema text for the snapshot family |

Phase 6A - Spec list (stream projections)

- RenderSnapshotSegmentSpec
- RenderSnapshotEnvelopeSpec
- any additional projection-level small DTO specs used by the stream projection

## Phase 7 - Legacy Helper Removal And Validation

Phase note: final validation must confirm there are no leftover domain-specific schema-string blobs or stale component-registration adapters still shadowing the migrated specs, and the legacy `src/util/Json.h` helper layer should be deleted once no production callers remain.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-25 | todo | Remove production uses of the legacy generic helper layer in `src/util/Json.h`, eliminate remaining `JsonContractTraits<T>` or member-codec entry points on the migration path, and delete `src/util/Json.h` once no production callers remain | JSPEC-13, JSPEC-14, JSPEC-17, JSPEC-20, JSPEC-23 | The app no longer depends on the old generic JSON helper model for migrated domains and the legacy `src/util/Json.h` header has been removed |
| JSPEC-26 | todo | Remove or reduce redundant manual schema strings and ad hoc helper code once migrated specs are canonical | JSPEC-21, JSPEC-24, JSPEC-25 | The repo does not carry duplicate specification logic without an explicit reason |
| JSPEC-27 | todo | Run the full native regression set plus targeted restart and persistence tests, then close any remaining direct codec coverage gaps | JSPEC-18, JSPEC-22, JSPEC-25, JSPEC-26, JSPEC-28 | Migration sign-off is backed by both dedicated codec tests and existing end-to-end persistence tests |
| JSPEC-27A | todo | Add a final audit for leftover `registerComponent("schemas", ...)` string payloads and controller registration paths that still bypass the migrated specs | JSPEC-24A, JSPEC-26, JSPEC-27 | Final migration sign-off includes verifying that OpenAPI component registration no longer depends on handwritten schema-string payloads for migrated domains |

## Sequencing Notes

- Upstream missing app-shaped invariants into `lumalink-json` before cutting over the scene and rendering domains.
- Treat the spec inventory above as canonical migration scope. If a handwritten serializer or parser is still in use, either map it to one of those specs or document why it remains an explicit raw boundary.
- Migrate one owner at a time and keep published shapes stable during the first pass.
- Keep each spec next to the object or DTO it serializes or deserializes instead of building a generic central spec registry.
- Scene migration uses a scene-local custom decoder for discriminated stage-parameter parsing. Keep that discriminator handling owner-local instead of teaching the library a scene-specific generic rule.
- Treat built-in output config parsing and validation as first-class migration work. Do not leave `modules/outputs/` on handwritten compact-key object inspection after the rest of rendering moves to specs.
- Prefer direct codec tests for each migrating owner before deleting the legacy implementation.
- Treat render persistence as the highest-risk migration wave because it combines compact keys, MessagePack storage, and under-tested direct codec surfaces.
- Once render owner specs exist, migrate the render-stream MessagePack projection so the repo does not keep a parallel hand-built JSON tree for the same data family.
- Keep preset value payloads opaque unless a later requirement explicitly introduces typed preset documents.
- Treat specification output as a first-class part of the migration. Do not leave schema strings behind as accidental forks of the canonical shape.

## Source References

- [../plan/lumalink-json-upstream-invariants-plan.md](../plan/lumalink-json-upstream-invariants-plan.md)
- [../../vision-plan/02-coding-guidelines.md](../../vision-plan/02-coding-guidelines.md)
- [../../vision-plan/04-configuration-system.md](../../vision-plan/04-configuration-system.md)
- [../../../src/util/Json.h](../../../src/util/Json.h)
- [../../../src/kernel/SceneManager.cpp](../../../src/kernel/SceneManager.cpp)
- [../../../src/kernel/PaletteCatalogStore.cpp](../../../src/kernel/PaletteCatalogStore.cpp)
- [../../../src/kernel/RenderingManager.cpp](../../../src/kernel/RenderingManager.cpp)
- [../../../src/module/OutputTypeDescriptor.h](../../../src/module/OutputTypeDescriptor.h)
- [../../../src/render/RenderingJsonSupport.h](../../../src/render/RenderingJsonSupport.h)
- [../../../src/render/OutputFactory.cpp](../../../src/render/OutputFactory.cpp)
- [../../../modules/http/firmware/HttpCommonSerialization.cpp](../../../modules/http/firmware/HttpCommonSerialization.cpp)
- [../../../modules/http/firmware/HttpRenderingSerialization.cpp](../../../modules/http/firmware/HttpRenderingSerialization.cpp)
- [../../../modules/http/firmware/HttpRenderingOpenApi.cpp](../../../modules/http/firmware/HttpRenderingOpenApi.cpp)
- [../../../modules/http/firmware/HttpSceneController.cpp](../../../modules/http/firmware/HttpSceneController.cpp)
- [../../../modules/http/firmware/HttpCatalogController.cpp](../../../modules/http/firmware/HttpCatalogController.cpp)
- [../../../modules/http/firmware/HttpPresetController.cpp](../../../modules/http/firmware/HttpPresetController.cpp)
- [../../../modules/http/firmware/HttpSystemController.cpp](../../../modules/http/firmware/HttpSystemController.cpp)
- [../../../modules/outputs/firmware/DebugOnlyOutputTypeDescriptor.h](../../../modules/outputs/firmware/DebugOnlyOutputTypeDescriptor.h)
- [../../../modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptorCommon.h](../../../modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptorCommon.h)
- [../../../modules/outputs/firmware/platform/arduino/ArduinoOneWireOutputTypeDescriptors.h](../../../modules/outputs/firmware/platform/arduino/ArduinoOneWireOutputTypeDescriptors.h)
- [../../../modules/outputs/firmware/platform/arduino/ArduinoClockedOutputTypeDescriptors.h](../../../modules/outputs/firmware/platform/arduino/ArduinoClockedOutputTypeDescriptors.h)
- [../../../modules/outputs/firmware/platform/arduino/ArduinoLightOutputTypeDescriptors.h](../../../modules/outputs/firmware/platform/arduino/ArduinoLightOutputTypeDescriptors.h)
- [../../../modules/render_stream/firmware/RenderStreamModule.cpp](../../../modules/render_stream/firmware/RenderStreamModule.cpp)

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

## Work Phases

## Phase 0 - Baseline And Freeze

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-01 | done | Freeze the current migration inventory for helper, owner-codec, schema-string, output-config, and projection surfaces | none | The backlog and companion plan identify the concrete files, test anchors, and canonical spec inventory that define current behavior |
| JSPEC-02 | done | Lock the rule that code calling spec-backed serialize or deserialize entry points should use the upstream expected types directly instead of routing through an app-local generic translation layer | JSPEC-01 | The backlog and follow-on migration tasks assume callers consume the new expected results directly and perform only owner-local translation where required |
| JSPEC-03 | done | Stop new production use of `src/util/Json.h` generic decode or encode helpers and trait-backed codec entry points | JSPEC-01 | Coding guidance and review expectations treat the old helper layer as migration-only legacy surface |
| JSPEC-04 | done | Lock the migration-complete criterion that all serialization and deserialization flows go through tested specs | JSPEC-01 | The backlog states that migration is complete only when all serialization and deserialization goes through tested specs and the legacy helper path is gone |

## Phase 1 - Upstream Readiness In `lumalink-json`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-05 | done | Compare app invariants against current `lumalink-json` coverage and upstream the missing cases from [../plan/lumalink-json-upstream-invariants-plan.md](../plan/lumalink-json-upstream-invariants-plan.md) | JSPEC-01 | The library test suite covers the app-shaped behaviors that the migration will rely on instead of assuming them implicitly |
| JSPEC-06 | done | Verify and, where needed, add support and tests for compact alias-key object specs used by persisted rendering documents | JSPEC-05 | The library can bind stable short keys such as `seg`, `rm`, `pal`, `stg`, `outs`, and `segs` without forcing shape changes |
| JSPEC-07 | todo | Redesign scene stage parameter bindings into an explicit spec-friendly shape and lock the new invariants in tests before scene cutover | JSPEC-05 | Scene stage parameters no longer depend on scalar-or-one-key-object map values, and the approved replacement shape is covered by direct tests and downstream contract updates |
| JSPEC-08 | done | Verify and, where needed, add tests for mixed scalar variant preservation and optional-field omission expectations used by scene and catalog documents | JSPEC-05 | The library test suite locks in app-relevant behavior for `string`, `int32_t`, `double`, and `bool` values plus absent optional fields |
| JSPEC-09 | done | Lock the rule that published schema and OpenAPI output should be generated from the canonical specs | JSPEC-05 | The repo has one documented policy: published schema output is generated from specs instead of being maintained by hand in parallel |

## Phase 2 - App Integration And Guidance

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-10 | done | Use the upstream spec-backed deserialize and serialize entry points against `JsonVariantConst` and `JsonDocument` directly instead of building a second app-local bridge layer | JSPEC-02, JSPEC-05 | App migration tasks target the upstream API directly and do not plan a repo-local adapter layer |
| JSPEC-12 | todo | Update project guidance so specs live next to the objects they serialize or deserialize, and keep MessagePack handoff rules at that same owner boundary | JSPEC-10 | [../../vision-plan/02-coding-guidelines.md](../../vision-plan/02-coding-guidelines.md) and [../../vision-plan/04-configuration-system.md](../../vision-plan/04-configuration-system.md) state that specs live next to their owning types and that MessagePack handoff stays owner-local |

## Phase 3 - Smaller Owner Codec Migrations

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-13 | todo | Migrate `EffectParameterOption` and `EffectParameterDescriptor` JSON codecs in `src/kernel/EffectRegistration.h` to owner-side specs and add direct codec tests | JSPEC-10 | Effect metadata no longer depends on member-owned JSON helpers and has direct serialization coverage |
| JSPEC-14 | todo | Migrate palette stopped-palette documents and homepage curation documents in `PaletteCatalogStore` to spec-backed codecs while preserving current MessagePack storage and filtering rules | JSPEC-10 | The palette library keeps the same persisted shape and load behavior but no longer hand-walks JSON objects |
| JSPEC-15 | todo | Migrate scene homepage curation documents to spec-backed codecs before the full scene-definition document migration | JSPEC-10 | The simple scene list document no longer depends on manual field access, reducing surface area before the full scene document cutover |

## Phase 4 - Scene Definition Migration

Phase implementation note: Phase 4 uses the owner spec system for the scene document, but scene stage-parameter discriminants are decoded through a scene-local custom decoder rather than a generic upstream discriminated-union rule.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-16 | todo | Replace `SceneManager::parseSceneDocument(...)` with spec-backed decode while using a scene-local custom decoder for discriminated stage-parameter values and keeping owner-owned validation for scene id rules, built-in lookup existence, and sequential stage ordering | JSPEC-07, JSPEC-08, JSPEC-15 | Scene decode uses owner specs for the document shape and a custom decoder only for the discriminated stage-parameter branch instead of open-coded whole-document inspection |
| JSPEC-17 | todo | Replace `SceneManager::serializeSceneDocument(...)` with spec-backed encode while preserving the approved field names, omission rules, ordering, and the custom-decoded discriminated stage-parameter contract | JSPEC-16 | The comprehensive scene round-trip tests still pass with spec-backed encode and decode |
| JSPEC-18 | todo | Add direct scene codec golden tests that sit beside the existing manager integration tests | JSPEC-16, JSPEC-17 | The scene document shape is protected by dedicated codec tests instead of only broader manager behavior |

## Phase 5 - Rendering Persistence And Compact Key Shapes

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-19 | todo | Replace `RenderingManager.cpp` `DocumentTraits` persistence helpers with explicit owner-side spec codecs for `outputs.msgpack`, `segments.msgpack`, and `render-state.msgpack` | JSPEC-06, JSPEC-10 | Rendering persistence is spec-backed and no longer hides per-domain shape logic inside a generic template helper |
| JSPEC-20 | todo | Migrate `src/render/RenderingJsonSupport.h`, the persisted output-config union, and built-in output config parsing or validation under `modules/outputs/` to spec-backed codecs without changing published compact keys or per-driver constraints | JSPEC-19 | The render and output-config domains keep their compact storage contract while moving field mapping and config validation out of ad hoc JSON helpers |
| JSPEC-21 | todo | Decide whether render schema strings in `src/render/RenderingJsonSupport.h` and `src/render/OutputFactory.cpp` can be derived from migrated specs or must remain manual | JSPEC-09, JSPEC-20 | The repo has one clear authority for render-shape specification instead of silent duplication |
| JSPEC-22 | todo | Add direct invalid-payload and round-trip tests for rendering documents because current coverage is mostly indirect through managers and HTTP routes | JSPEC-19, JSPEC-20 | Outputs, segment definitions, and render-state persistence are protected by dedicated serialization tests |

## Phase 6 - HTTP Contract And Specification Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-23 | todo | Migrate HTTP-facing scene, palette, preset, system, and rendering DTO codecs plus request parsers that still duplicate domain field mapping logic | JSPEC-13, JSPEC-14, JSPEC-17, JSPEC-20 | Transport-facing codecs consume the same owner specs or explicit owner projections instead of re-encoding the same rules manually |
| JSPEC-24 | todo | Align hand-maintained OpenAPI and JSON-schema fragments under `modules/http/firmware/` with the migrated spec authority or documented derivation process | JSPEC-09, JSPEC-23 | HTTP schema text no longer drifts independently from the codec layer |

## Phase 6A - Stream Projection Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-28 | todo | Replace the handwritten render-stream MessagePack projection in `modules/render_stream/firmware/RenderStreamModule.cpp` with spec-backed encode using shared snapshot specs | JSPEC-10, JSPEC-19 | Render-stream snapshot publication no longer assembles `JsonDocument` trees by hand before MessagePack encode |

## Phase 7 - Legacy Helper Removal And Validation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JSPEC-25 | todo | Remove production uses of the legacy generic helper layer in `src/util/Json.h` and eliminate remaining `JsonContractTraits<T>` or member-codec entry points on the migration path | JSPEC-13, JSPEC-14, JSPEC-17, JSPEC-20, JSPEC-23 | The app no longer depends on the old generic JSON helper model for migrated domains |
| JSPEC-26 | todo | Remove or reduce redundant manual schema strings and ad hoc helper code once migrated specs are canonical | JSPEC-21, JSPEC-24, JSPEC-25 | The repo does not carry duplicate specification logic without an explicit reason |
| JSPEC-27 | todo | Run the full native regression set plus targeted restart and persistence tests, then close any remaining direct codec coverage gaps | JSPEC-18, JSPEC-22, JSPEC-25, JSPEC-26, JSPEC-28 | Migration sign-off is backed by both dedicated codec tests and existing end-to-end persistence tests |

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

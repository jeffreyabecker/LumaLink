# Output Definition Codec Cleanup Backlog

Purpose: sequence the cleanup work required to make `OutputDefinitionCodec` the single supported path for decoding, encoding, schema emission, and descriptor dispatch for output definitions, while removing the remaining legacy output-definition seams.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Background

The output-definition migration is partially landed, but the codebase still has two overlapping models:

- the newer descriptor contract in `src/render/OutputFactory.h`, where `OutputDefinition` carries `type` plus a `std::any variant`, and `OutputTypeDescriptor` exposes `decode(const OutputDefinition&, JsonObjectConst)`, `encode(const std::any&, JsonVariant)`, `emitSchema(JsonVariant)`, and `build(const OutputDefinition&)`
- the older codec assumptions in `src/module/OutputTypeDescriptor.h`, which still reference legacy fields and older descriptor call patterns

Several descriptor files have already been pushed toward the newer shape, but the cleanup is incomplete and uneven. This backlog captures the remaining work needed to make the codec seam authoritative and delete the old output-definition system instead of continuing to patch both models.

## Goals

- make `OutputDefinitionCodec` the only supported output-definition decode/encode/schema dispatch seam
- align all output descriptors to the current `OutputTypeDescriptor` contract
- remove legacy `OutputDefinition` field usage such as `discriminator`
- remove the long-lived JSON document form of output definitions once descriptor-owned variant/spec models fully replace it
- eliminate old compatibility document/spec layers that only exist to support the retired path
- restore tests around the codec-driven output-definition flow

## Non-Goals

- redesigning the underlying transport or protocol implementations
- changing runtime rendering semantics outside the needs of the codec migration
- introducing new output types or new frontend functionality
- broad refactors unrelated to output-definition dispatch and serialization

## Phase 0 - Baseline and Exit Criteria

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ODC-00 | todo | Write explicit exit criteria for retiring the old output-definition path | none | The repo has a concrete checklist for when the codec migration is complete, including compile, test, and dead-code removal expectations |
| ODC-01 | todo | Audit all output-definition seams and classify each as codec-authoritative, compatibility-only, or obsolete | ODC-00 | Every file that owns output definition decode, encode, schema, or dispatch logic is listed with an intended end state |

## Phase 1 - Canonical Codec Contract

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ODC-10 | todo | Align `OutputDefinitionCodec::decode` with the current `OutputDefinition` and `OutputTypeDescriptor` contract | ODC-01 | `src/module/OutputTypeDescriptor.h` no longer relies on retired field names or retired descriptor signatures when decoding |
| ODC-11 | todo | Align `OutputDefinitionCodec::encode` with the current `OutputDefinition` shape and descriptor payload encode contract | ODC-10 | The codec writes the current shared fields and calls descriptors through the `std::any` payload seam instead of legacy `OutputDefinition` encode assumptions |
| ODC-12 | todo | Align `OutputDefinitionCodec::emit_schema` branch generation with the current descriptor-owned schema model | ODC-10 | Schema emission is driven entirely by descriptor `emitSchema` implementations with no legacy schema glue left in the codec |
| ODC-13 | todo | Remove all legacy `discriminator`-based codec behavior and standardize on `type` as the canonical output type key | ODC-10, ODC-11 | The codec and its callers no longer read or write `discriminator`; only the current type field remains |

## Phase 2 - Descriptor Migration Completion

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ODC-20 | todo | Bring all remaining output descriptors onto the current `OutputTypeDescriptor` method signatures | ODC-10 | Every descriptor implementation in the repo compiles against the active `decode`/`encode`/`emitSchema`/`build` contract |
| ODC-21 | todo | Ensure each descriptor uses a typed variant payload and spec-driven schema emission instead of legacy hand-built document bridges | ODC-20 | Descriptor decode and encode paths revolve around their variant/spec types, not compatibility document models |
| ODC-22 | todo | Remove descriptor-local compatibility code that only exists to preserve the retired output-definition path | ODC-20, ODC-21 | Legacy parse/encode/schema shims are deleted where the codec-driven path is fully in place |

## Phase 3 - Compatibility Layer Removal

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ODC-30 | todo | Delete obsolete output document/spec models that are no longer needed once descriptor variant/spec ownership is complete | ODC-21, ODC-22 | `modules/outputs/firmware/OutputConfigJsonSpecs.h` and related seams contain only still-live models |
| ODC-31 | todo | Remove the long-lived JSON document representation of output definitions and treat unknown descriptor types as validation errors instead of preserving opaque document fallbacks | ODC-13, ODC-22, ODC-30 | Known output definitions no longer persist or round-trip through a dedicated JSON-document model, and unknown descriptor types fail validation instead of being retained as document-backed fallbacks |
| ODC-32 | todo | Remove stale output-definition property metadata and legacy descriptor validation seams that no longer participate in the codec path | ODC-22, ODC-30, ODC-31 | Dead metadata and validation code is deleted instead of being kept as unreachable compatibility baggage |
| ODC-33 | todo | Remove any remaining builder or registry code paths that bypass `OutputDefinitionCodec` for output definition dispatch | ODC-13, ODC-22, ODC-31 | There is one supported output-definition dispatch path, and it flows through the codec |

## Phase 4 - Verification and Test Recovery

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ODC-40 | todo | Add or restore native tests that cover codec decode of known and unknown output definitions | ODC-10, ODC-20 | Tests prove descriptor-backed output definitions decode correctly and unknown definitions round-trip as opaque documents |
| ODC-41 | todo | Add or restore native tests that cover codec encode and schema emission for descriptor-backed outputs | ODC-11, ODC-12, ODC-20 | Tests prove encode and schema output come from descriptor payload/spec ownership rather than legacy bridges |
| ODC-42 | todo | Add regression tests for descriptor registration lifetime and dispatch safety | ODC-10, ODC-33 | Tests cover registration binding, lookup, unknown-type validation failures, and factory teardown behavior |
| ODC-43 | todo | Add regression tests proving known output definitions no longer require a dedicated JSON document model and that unknown descriptor types fail cleanly | ODC-31, ODC-40, ODC-41 | Tests prove typed outputs stay on the variant/spec path and unknown descriptor types are rejected with explicit validation failures |
| ODC-44 | todo | Run and stabilize the affected native test coverage for output-definition and render-factory seams | ODC-40, ODC-41, ODC-42, ODC-43 | The targeted native tests pass and known codec migration regressions are either fixed or explicitly deferred |

## Phase 5 - Documentation Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ODC-50 | todo | Update relevant architecture and usage docs to describe `OutputDefinitionCodec` as the authoritative output-definition seam | ODC-33 | Documentation no longer describes the retired output-definition path as current behavior |
| ODC-51 | todo | Record the final output descriptor ownership rules for variant payloads, specs, schema emission, and build dispatch | ODC-20, ODC-50 | The expected descriptor pattern is documented clearly enough to keep new output types on the codec-driven path |

## Sequencing Notes

- Finish the codec contract cleanup before doing broad dead-code deletion; otherwise compatibility paths are hard to reason about.
- Prefer deleting legacy field usage in the codec early, because it forces the remaining mismatches to surface clearly.
- Descriptor migration and compatibility-layer removal should proceed together file by file, but only once the canonical codec contract is stable.
- Tests should be restored before the final cleanup pass so dead-code deletion is guarded by real coverage.

## Source References

- `src/module/OutputTypeDescriptor.h`
- `src/render/OutputFactory.h`
- `modules/outputs/firmware/DebugOnlyOutputTypeDescriptor.h`
- `modules/outputs/firmware/OutputConfigJsonSpecs.h`
- `modules/outputs/firmware/platform/arduino/ArduinoLightOutputTypeDescriptors.h`
- `modules/outputs/firmware/platform/arduino/ArduinoOneWireOutputTypeDescriptors.h`
- `modules/outputs/firmware/platform/arduino/ArduinoClockedOutputTypeDescriptors.h`
- `modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptorCommon.h`
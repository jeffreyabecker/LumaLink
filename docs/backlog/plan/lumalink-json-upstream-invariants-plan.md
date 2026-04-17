# `lumalink-json` Upstream Invariants Plan

Purpose: capture the serialization and specification invariants already encoded in this app's tests, separate the behaviors that belong in `C:\ode\lumalink-json` from the ones that should stay app-owned, and identify the coverage gaps that should be closed before or during the migration.

This is a planning document, not a backlog. It should guide both the app migration backlog and follow-on test additions in `lumalink-json`.

## Reviewed Sources

App tests reviewed for this plan:

- `test/test_native/test_a2_configuration_manager_defaults.cpp`
- `test/test_native/test_a2_configuration_manager_roundtrip.cpp`
- `test/test_native/test_a2_preset_value_store.cpp`
- `test/test_native/test_a5_palette_manager.cpp`
- `test/test_native/test_a5_scene_manager.cpp`
- `test/test_native/test_a9_http_non_rendering.cpp`

App production seams reviewed for migration context:

- `src/util/Json.h`
- `modules/effects_core/firmware/CatalogTypes.h`
- `modules/effects_core/firmware/CatalogSpecs.h`
- `src/kernel/CatalogManager.cpp`
- `src/kernel/RenderingManager.cpp`
- `src/kernel/SceneManager.cpp`
- `src/render/OutputFactory.cpp`
- `modules/http/firmware/HttpCatalogController.cpp`
- `modules/http/firmware/HttpSceneController.cpp`
- `modules/http/firmware/HttpRenderingOpenApi.cpp`

`lumalink-json` coverage reviewed for comparison:

- `C:\ode\lumalink-json\test\test_native\test_phase3_composites.cpp`
- `C:\ode\lumalink-json\test\test_native\test_phase4_validators.cpp`
- `C:\ode\lumalink-json\test\test_native\test_phase5_errors.cpp`
- `C:\ode\lumalink-json\test\test_native\test_phase6_backend.cpp`
- `C:\ode\lumalink-json\test\test_native\test_phase9_round_trip.cpp`

## Current App Invariants From Tests

These behaviors are already asserted by current native tests and should be treated as real compatibility constraints during migration.

### Persistence Gateway And Fallback Rules

Source tests:

- `test/test_native/test_a2_configuration_manager_defaults.cpp`
- `test/test_native/test_a2_configuration_manager_roundtrip.cpp`

Verified invariants:

- Missing documents can resolve to owner-provided fallback values instead of surfacing a hard decode failure.
- Invalid stored JSON can be treated as an empty or cleared `JsonDocument` and then mapped to owner fallback behavior.
- Raw byte payloads round-trip unchanged through `ConfigurationManager::writeDocument(...)` and `readDocument(...)`.
- Nested document keys can be written and listed without changing the logical key shape.

Upstream guidance:

- Keep these behaviors app-owned. They describe persistence gateway policy and owner fallback choices, not generic JSON mapping semantics.

### Opaque Preset Value Storage

Source test:

- `test/test_native/test_a2_preset_value_store.cpp`

Verified invariants:

- Preset values can round-trip as opaque JSON strings under hierarchical keys.
- Invalid preset keys are rejected before persistence.
- Removing a missing key is idempotent and does not reintroduce stored state.

Upstream guidance:

- Keep these behaviors app-owned. The library should not take ownership of key validation, path normalization, or opaque-string persistence policy.

### Palette Library Documents

Source test:

- `test/test_native/test_a5_palette_manager.cpp`

Verified invariants:

- Stopped-palette records persist with `schemaVersion = 1`, `kind = "stopped-palette"`, plus `id`, `displayName`, and `stops`.
- Homepage curation persists with `schemaVersion = 1`, `kind = "palette-homepage-curation"`, and ordered `paletteIds`.
- Stored palette library documents are MessagePack, not JSON.
- Palette library reload prunes missing or duplicate homepage ids while preserving surviving order.
- Palette upserts and deletes survive process restart and remain readable through higher-level HTTP routes.

Upstream guidance:

- The JSON tree shape for the stopped-palette record and homepage curation document is relevant to the shared library.
- The storage format choice, missing-id pruning, duplicate filtering, and version-counter behavior remain app-owned.

### Scene Documents

Source test:

- `test/test_native/test_a5_scene_manager.cpp`

Verified invariants:

- Scene documents persist with `schemaVersion = 1`, `kind = "scene-definition"`, required `id`, `displayName`, `version`, `abstractParameters`, and `stages`.
- Ordered arrays matter. `tags`, `abstractParameters`, `choices`, and `stages` all round-trip in order.
- Scene stage parameters preserve scalar types across `string`, `int32_t`, `double`, and `bool` values.
- Scene stage parameters also preserve the object-wrapped discriminants `{ "expr": ... }` and `{ "ref": ... }`.
- Built-in lookup descriptors omit `choices` when the descriptor uses `builtInType` instead.
- Optional fields such as `unit` and `icon` appear only when populated.
- Scene decode rejects invalid ids, invalid display names, invalid built-in lookup references, and non-sequential stage indices.
- Scene encode and decode round-trip the comprehensive document shape without losing mixed lookup-choice value types.

Upstream guidance:

- The generic parts of these invariants are strong candidates for `lumalink-json` test coverage.
- Domain-specific rules such as scene id validation, built-in lookup existence, and stage-index sequencing remain app-owned.
- The current `{ "expr": ... }` and `{ "ref": ... }` stage-parameter wrapper shape should not be upstreamed into `lumalink-json`; it should be redesigned at the app boundary before scene migration.

### End-To-End Persistence Through HTTP Routes

Source test:

- `test/test_native/test_a9_http_non_rendering.cpp`

Verified invariants:

- Palette and scene library writes survive full app restart and are re-exposed through HTTP read routes.
- Higher-level contract shapes for palette and scene responses remain stable after persistence and reload.

Upstream guidance:

- Keep these tests app-owned. They are valuable migration regressions, but they are end-to-end persistence tests rather than shared-library requirements.

## `lumalink-json` Coverage Already In Place

The library already has good generic coverage for several building blocks that the app migration will use:

- required fields, missing-field errors, deterministic object traversal, optional decode, arrays, tuples, and ordered `one_of` resolution
- validators on decode and encode, plus logical-name annotations in error context
- error-code coverage, nested path context, context policy selection, and first-failure behavior
- backend parse error mapping from ArduinoJson status codes to library error codes
- round-trip coverage for scalars, nested objects, arrays, tuples, optionals, enums, validators, and simple variants

This means the upstream work should focus on app-shaped structures and omission or discriminant policy, not on re-proving the already-covered generic mechanics.

## Candidate Upstream Invariants

These are the app-derived behaviors most worth upstreaming into `lumalink-json` because they are either missing from current library coverage or only indirectly implied today.

### 1. Mixed Scalar Variant Preservation Inside Nested Object Fields

Why it matters:

- Scene lookup choices and stage parameter values currently preserve `string`, `int32_t`, `double`, and `bool` without collapsing everything into one numeric or string representation.

Evidence:

- `test/test_native/test_a5_scene_manager.cpp` mixed `choices` values and mixed stage parameter values

Recommended upstream work:

- Add library tests that round-trip mixed scalar variants when they appear as object field values rather than as top-level variant payloads.
- Keep numeric ambiguity rules explicit so integer-looking values do not silently change branch selection.

### 2. Optional Field Omission As An Encode Policy

Why it matters:

- App contracts use field absence, not explicit `null`, for several optional fields.
- Scene tests implicitly depend on omission behavior for `choices`, `unit`, and `icon`.

Evidence:

- `test/test_native/test_a5_scene_manager.cpp` assertions around absent `choices` for built-in lookups and conditional optional fields

Recommended upstream work:

- Add explicit library golden tests for encode-time omission of disengaged optionals.
- Make the omission policy part of the documented contract instead of leaving it implicit in round-trip behavior.

### 3. Compact Alias-Key Object Graphs

Why it matters:

- Persisted rendering documents use stable short keys such as `seg`, `rm`, `pal`, `stg`, `outs`, and `segs`.
- The migration will need strong alias-key support if it is going to replace the current open-coded rendering helpers without changing stored data.

Evidence:

- `src/kernel/RenderingManager.cpp`

Historical note: this plan originally referenced the legacy `RenderingJsonSupport.h` helper. The remaining persisted rendering documents now flow through spec-based document models in `RenderingManager.cpp` and `RenderingConfigs.h`.

Recommended upstream work:

- Add library tests for larger nested object specs that use short published keys.
- Add app-side direct rendering codec tests first, because current coverage is mostly indirect and does not yet lock these shapes down well enough.

### 4. App-Sized Error Context For Nested Specs

Why it matters:

- The library already has strong generic error-context coverage, but the app will depend on readable context when a deep scene or render document fails.

Evidence:

- `C:\ode\lumalink-json\test\test_native\test_phase5_errors.cpp` already covers generic nested context
- `test/test_native/test_a5_scene_manager.cpp` currently checks success and failure behavior but not detailed library-style context output

Recommended upstream work:

- Keep the existing library context tests.
- Add at least one app-shaped nested golden test if the migration starts to depend on library context at the owner boundary.

## Behaviors That Should Stay App-Owned

These are important invariants, but they should not be pushed into `lumalink-json` as generic library rules.

- Missing-document fallback behavior and ignore-invalid-stored-payload behavior
- `ConfigurationManager` atomic-write, raw-byte, and document-listing semantics
- MessagePack vs JSON storage choices per owner
- Scene stage parameter wrapper shapes such as `{ "expr": ... }` and `{ "ref": ... }`; the app should replace them with a spec-friendly binding model instead of upstreaming them as a generic library pattern
- Palette and scene homepage normalization against currently known ids
- Domain validation such as scene id rules, stopped-palette id rules, built-in lookup existence, and sequential stage indices
- Library or catalog version counters and other owner-managed lifecycle semantics
- Newline termination of persisted JSON files
- HTTP restart and end-to-end controller behavior

## Coverage Gaps To Close In The App

These gaps matter because they weaken the migration safety net even if the shared library is ready.

- There are no strong direct round-trip tests for persisted rendering documents (`outputs.msgpack`, `segments.msgpack`, `render-state.msgpack`). Most current coverage is indirect through managers or HTTP flows.
- There are no dedicated direct tests for effect metadata JSON codecs even though catalog metadata and codecs still carry app-owned helper patterns.
- There is no explicit app test that proves encode-time omission of disengaged optional fields as a stable contract.
- There is no legacy-vs-spec golden comparison harness yet for high-risk migrations such as scenes and rendering.
- There is no direct app test for how library error details will be translated into current owner-facing `bool` or fallback APIs.

## Recommended Work Order

1. Add missing app tests for rendering persistence shapes and effect metadata codecs.
2. Upstream app-shaped library tests for mixed scalar variants in nested fields, optional omission behavior, and compact alias-key object graphs.
3. Redesign the scene stage-parameter binding shape in the app before migrating scene codecs to the shared spec system.
4. Keep end-to-end app persistence tests in place during migration instead of replacing them with library-level tests.
5. Migrate palette and scene codecs before the rendering persistence layer.
6. Treat render schema and OpenAPI duplication as an explicit follow-on decision, not as accidental leftover work.

## Source References

- [../task-lists/003-spec-based-json-codec-migration-backlog.md](../task-lists/003-spec-based-json-codec-migration-backlog.md)
- [../../../test/test_native/test_a2_configuration_manager_defaults.cpp](../../../test/test_native/test_a2_configuration_manager_defaults.cpp)
- [../../../test/test_native/test_a2_configuration_manager_roundtrip.cpp](../../../test/test_native/test_a2_configuration_manager_roundtrip.cpp)
- [../../../test/test_native/test_a2_preset_value_store.cpp](../../../test/test_native/test_a2_preset_value_store.cpp)
- [../../../test/test_native/test_a5_palette_manager.cpp](../../../test/test_native/test_a5_palette_manager.cpp)
- [../../../test/test_native/test_a5_scene_manager.cpp](../../../test/test_native/test_a5_scene_manager.cpp)
- [../../../test/test_native/test_a9_http_non_rendering.cpp](../../../test/test_native/test_a9_http_non_rendering.cpp)
- [../../../src/kernel/SceneManager.cpp](../../../src/kernel/SceneManager.cpp)
- [../../../src/kernel/CatalogManager.cpp](../../../src/kernel/CatalogManager.cpp)
- [../../../src/kernel/RenderingManager.cpp](../../../src/kernel/RenderingManager.cpp)

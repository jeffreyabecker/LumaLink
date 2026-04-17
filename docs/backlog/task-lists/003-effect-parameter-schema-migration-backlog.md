# Zero-Descriptor Parameter Schema Cutover Backlog

Purpose: define and sequence the work needed to completely remove the legacy `EffectParameterDescriptor` system and replace it with schema-backed settings contracts, schema-first editor inference, and object-shaped authored parameter payloads for both effects and parameterized palettes.

This backlog supersedes the narrower effect-only migration framing. The end state is not "effects use schema while palettes still use descriptors." The end state is that no live runtime, catalog, scene, frontend, or persistence surface depends on `EffectParameterDescriptor` or its JSON codec shape.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/app-state-ownership.md`
- `docs/usage/web-ui-authoring-guidance.md`
- `docs/vision-plan/06-rendering-and-effects.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/14-palette-catalog-and-storage.md`
- `docs/vision-plan/15-scene-library-and-storage.md`
- `docs/vision-plan/16-effect-settings-spec-and-scene-resolution.md`

## Problem Statement

The repo is already in a mixed state:

- effect registrations publish schema documents through `getJsonSchema`
- effect catalog entries already serialize a schema document instead of a descriptor array
- `BaseEffect::setParameters` already accepts `JsonVariantConst`

But the descriptor system still exists as live contract infrastructure:

- `src/render/EffectParameterDescriptor.h` still defines the legacy metadata model
- palette registration and palette catalog publication still use `std::vector<EffectParameterDescriptor>`
- scene application still reasons about effect parameter metadata in descriptor-era terms
- frontend scene editing still expects effect parameter descriptor arrays and derives editor behavior from them
- some configured-state and test surfaces still preserve descriptor-era or DTO-era assumptions

That mixed state has three costs:

- the runtime still carries two metadata models for the same conceptual problem
- UI/editor behavior still depends on descriptor-only hints instead of deriving from the settings schema wherever the schema is already sufficient
- the descriptor type cannot actually be deleted until both effect and palette callers have moved to one schema-backed contract

## Target Outcome

The target architecture has one parameter contract model:

- published settings metadata is one JSON Schema document per setting-bearing item
- authored parameter values are one JSON object document per effect stage or palette instance
- runtime normalization uses the existing `lumalink::json` spec-backed decode path
- frontend editors infer control behavior from JSON Schema wherever possible, using only narrow schema extensions for metadata that does not otherwise appear in the schema
- Scene abstract parameters remain the editor-facing input model for Scene binding behavior rather than being replaced by effect-owned UI hints
- no effect, palette, scene, catalog, persistence, or frontend code depends on `EffectParameterDescriptor`

## Scope

This backlog is explicitly in scope for:

- effect settings-schema publication
- palette settings-schema publication
- minimal schema-extension publication for metadata that cannot be inferred from JSON Schema alone
- configured render-state migration to object-shaped parameter documents
- scene-stage parameter contract updates where needed to align with schema-backed effect metadata
- frontend/editor migration from descriptor arrays to schema-first inference
- deletion of the descriptor type and its codecs once the cutover is complete

This backlog is explicitly out of scope for:

- redesigning unrelated scene abstract-parameter contracts
- introducing a generic global schema registry disconnected from the owning catalog or runtime seam
- changing effect runtime semantics beyond what is needed to preserve current behavior under schema-backed validation
- broad visual redesign of frontend pages

## Canonical Contract Rules

### 1. Canonical schema dialect

Use JSON Schema as the published contract dialect. Author schemas through the existing `lumalink::json` system and generated schema documents.

### 2. Canonical authored payload shape

Authored effect and palette parameters are JSON objects keyed by stable parameter id.

Do not preserve ordered arrays of `{ parameterId, value }` or `{ id, value }` as the long-term authored contract for effect or palette settings.

### 3. Canonical schema-first editor model

The JSON Schema document is the primary contract for setting identity, shape, defaults, validation, and most editor inference.

Editor behavior should be inferred from schema whenever the schema is already sufficient.

Use schema extensions only for metadata that does not otherwise belong to standard JSON Schema, such as icons or rare presentation overrides.

### 4. No shadow compatibility model

Do not keep `EffectParameterDescriptor` alive as a compatibility bridge once the schema-backed path becomes authoritative.

### 5. Ownership stays explicit

- catalog or control-boundary controllers own published settings schema metadata
- Scene-owned contracts remain the owner of Scene abstract-parameter behavior and binding semantics
- `RenderingManager` owns persisted configured parameter documents
- scene application owns authored-to-committed translation policy
- effect and palette runtime seams consume already-authored object-shaped parameters at the last responsible boundary

## Proposed Schema-First Editor Shape

Standard JSON Schema should carry everything it already can:

- `type`
- `title`
- `description`
- `default`
- `minimum` and `maximum`
- `enum`
- `required`
- `additionalProperties`

The descriptor system currently carries several UI-facing concepts. Most of those should not survive as a separate descriptor family if they can be inferred directly from the schema.

The goal is to make the schema itself sufficient for most editors:

- `boolean` implies toggle-style control inference
- `integer` or `number` implies numeric control inference
- numeric bounds inform range-aware controls
- string enums should be emitted in a labeled form that allows option labels without a parallel descriptor list
- object property names and `title` fields provide stable field identity and labels

### Settings schema example

```jsonc
{
  "type": "object",
  "title": "Fill Effect Settings",
  "additionalProperties": false,
  "properties": {
    "scrollDurationSeconds": {
      "type": "number",
      "title": "Scroll Duration",
      "description": "Cycle duration in seconds.",
      "default": 10.0,
      "minimum": 0.0
    },
    "scalePalette": {
      "type": "boolean",
      "title": "Scale Palette",
      "default": false
    }
  }
}
```

### Labeled enum schema shape

Assume `lumalink::json` emits enum choices using labeled `oneOf` plus `const` so editors do not need a separate enum-label descriptor:

```jsonc
{
	"type": "string",
	"title": "Waveform",
	"default": "sine",
	"oneOf": [
		{
			"const": "sine",
			"title": "Sine"
		},
		{
			"const": "triangle",
			"title": "Triangle"
		},
		{
			"const": "square",
			"title": "Square"
		}
	]
}
```

### Minimal extension shape

Only add extensions for metadata that JSON Schema does not already express cleanly:

```jsonc
{
	"type": "number",
	"title": "Scroll Duration",
	"default": 10.0,
	"minimum": 0.0,
	"x-ui-icon": "timer"
}
```

If a concrete case appears where schema inference is still insufficient, add a narrowly named extension for that one concern instead of reintroducing a broad descriptor model.

For Scene editing specifically, keep using the existing Scene abstract-parameter model and `SceneAbstractParameterType` from `SceneManager` for Scene binding behavior rather than adding effect-owned binding metadata back into the effect contract.

### Inference rules

- settings schema remains authoritative for value semantics, defaults, and validation
- infer control kind from schema shape whenever possible instead of registering it explicitly
- use labeled `oneOf` plus `const` enum emission to eliminate parallel enum-label metadata
- schema extensions must be narrow and additive, and must not restate information that is already present in the schema
- `x-ui-icon` is a good example of acceptable extension metadata because iconography is not standard schema semantics
- do not add effect-owned schema extensions for Scene binding behavior that already belongs to the Scene model

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| ZD-DEC-1 | done | JSON Schema is the canonical published metadata dialect | Runtime-owned parameter metadata should not use a parallel OpenAPI-specific model |
| ZD-DEC-2 | done | `getJsonSchema` returns a fresh `JsonDocument` on each call | Avoids shared-mutation concerns for published metadata |
| ZD-DEC-3 | done | Effect runtime application lands on `BaseEffect::setParameters(JsonVariantConst)` | The legacy span-based parameter bridge should not remain the canonical effect seam |
| ZD-DEC-4 | done | Authored configured effect parameter state is persisted as object-shaped JSON | Persistence should preserve authored intent rather than descriptor-expanded DTO lists |
| ZD-DEC-5 | done | Use narrowly named `lumalink::json::schema_meta` vendor helpers for individually approved schema extension keys | This locks the mechanism and policy: vendor metadata is emitted through explicit helpers rather than arbitrary `x-*` hooks or post-generation patching |
| ZD-DEC-6 | done | Palette runtime application also moves to object-shaped JSON in the same cutover | Yes. Temporary adapters are only acceptable if isolated to one deletion-marked transition seam in this same backlog |
| ZD-DEC-7 | done | Scene-stage persisted payloads also move from ordered arrays to object-shaped payloads in the same cutover | Yes. Treat any OpenAPI or client churn as part of the contract cutover rather than a reason to keep the old array shape |
| ZD-DEC-8 | done | Prefer schema-first editor inference over a separate UI-descriptor publication path | Control inference should come from schema unless a concrete non-schema concern remains |
| ZD-DEC-9 | done | Keep the initial extension vocabulary to `x-ui-icon` only | This locks the first-pass contents to one narrow UI hint and explicitly avoids descriptor-era metadata creep |

### ZD-DEC-5: vendor-extension authoring pattern

`ZD-DEC-5` is different from `ZD-DEC-9`.

- `ZD-DEC-5` asks how extended schema metadata is represented in code, emitted into generated schema, and carried through the OpenAPI and frontend pipeline.
- `ZD-DEC-9` asks which specific extension keys are allowed once that mechanism exists.

Considered options for `ZD-DEC-5`:

1. Add narrowly named `lumalink::json::schema_meta` vendor helpers for individual approved keys.
2. Add one generic extended-schema vendor hook and let call sites write arbitrary `x-*` keys.
3. Keep generated schema standard-only and patch `JsonDocument` instances after `generate_schema(...)` returns.

Chosen direction:

- Model approved extensions as explicit schema metadata helpers so effect and palette specs stay declarative next to the owning field or enum value.
- Preserve the existing schema generation path as the authoritative source of truth instead of layering a second mutation pass over published `JsonDocument` instances.
- Do not allow arbitrary `x-*` emission from feature code. If a new vendor key is needed, add one deliberate helper and document the reason.

Guardrails for the recommended approach:

- vendor extensions are additive only and must not restate standard schema semantics such as `type`, `default`, numeric bounds, enum values, or `title`
- vendor extensions must survive the current schema-to-OpenAPI export path unchanged
- the extension authoring surface should be small enough that reviewers can audit all approved keys centrally
- field-level metadata is preferred for UI hints such as `x-ui-icon`; do not attach effect-wide UI bundles when the hint belongs to one property

### ZD-DEC-9: initial extension vocabulary

The initial approved schema-extension vocabulary is one key only:

- `x-ui-icon`

Rationale:

- iconography is a real UI concern that standard JSON Schema does not model
- it is narrow, additive, and local to one field or enum choice
- it does not duplicate validation or defaulting semantics that already belong to standard schema keywords

Not approved in the initial vocabulary:

- explicit control kind hints such as slider, toggle, select, radio, or numeric mode
- enum label side channels when labeled `oneOf` plus `const` already covers the need
- numeric presentation hints that merely restate bounds or step semantics already inferable from the schema
- Scene binding or abstract-parameter metadata, which remains Scene-owned rather than effect-owned
- effect-wide or palette-wide UI metadata bundles when the concern belongs to a specific property

Rule for expanding beyond `x-ui-icon` later:

- add another key only when there is a concrete editor requirement that cannot be represented by standard JSON Schema, cannot stay browser-owned, and cannot remain Scene-owned under the existing ownership model

## Current State Snapshot

Already landed:

- effect registration schema publication through `getJsonSchema`
- effect catalog publication of schema documents
- effect runtime seam accepting JSON parameters

Still blocking deletion of `EffectParameterDescriptor`:

- scene application and control-plane validation are not yet schema-backed end to end
- frontend scene editor descriptor-driven rendering
- descriptor codecs, header deletion, and residual descriptor-only test/doc cleanup

## Phase A - Contract Lock And Schema Metadata Design

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ZD-01 | done | Update the schema-first editor rules to reflect the locked extension policy and the `x-ui-icon`-only first-pass vocabulary | ZD-DEC-5, ZD-DEC-9 | Covered in `docs/vision-plan/07-web-and-http.md` and `docs/vision-plan/16-effect-settings-spec-and-scene-resolution.md` |
| ZD-02 | done | Define the concrete `lumalink::json` authoring pattern for labeled enums and explicit `schema_meta` vendor helpers | ZD-01 | Covered in `docs/vision-plan/16-effect-settings-spec-and-scene-resolution.md` with `oneOf` plus `const` enum guidance and explicit `schema_meta` helper rules |
| ZD-03 | done | Update ownership docs to state that editor behavior is schema-first and that Scene binding semantics remain Scene-owned | ZD-01 | Covered in `docs/usage/app-state-ownership.md` and `docs/vision-plan/16-effect-settings-spec-and-scene-resolution.md` |

## Phase B - Registration And Catalog Cutover

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ZD-10 | done | Effects publish one parameter schema document per registration | none | `EffectRegistration` uses `getJsonSchema` and effect catalog entries serialize schema documents |
| ZD-11 | done | Introduce palette registration schema publication that mirrors the effect model, including the approved `schema_meta` helper path for retained UI hints | ZD-01, ZD-02 | Palette registrations now publish schema documents through the same generated-schema path as effects |
| ZD-12 | done | Update palette catalog entry contracts to publish schema documents | ZD-11 | `PaletteCatalogEntry` now persists and publishes schema documents instead of descriptor arrays |
| ZD-13 | done | Remove effect and palette registration ownership of descriptor-era metadata | ZD-10, ZD-12 | Registration and catalog surfaces no longer carry descriptor arrays |
| ZD-14 | done | Ensure fallback and empty-schema registrations publish valid empty-object schema documents | ZD-10 | Default effect and stopped-palette paths publish valid empty-object schemas |

## Phase C - Configured State And Persistence Cutover

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ZD-20 | done | Configured effect stages persist parameter documents as JSON objects | ZD-10 | `RenderEffectStageConfig` and configured render state carry JSON objects for effect parameters |
| ZD-21 | done | Replace palette parameter DTO vectors in configured render state with JSON object documents | ZD-11 | Palette settings now persist and move through configured render state as object-shaped documents |
| ZD-22 | doing | Remove remaining DTO-era conversion helpers that only exist to build object docs from id-value arrays | ZD-20, ZD-21 | Palette DTO transport was removed, but effect-stage helper seams still use ordered DTOs in some paths |
| ZD-23 | done | Update configured-state diff logic to compare object-shaped parameter documents correctly | ZD-21 | Palette parameter equality and diff-adjacent state comparison now treat object-key order as non-semantic |

## Phase D - Scene Application And Control-Plane Cutover

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ZD-30 | doing | Replace descriptor-driven effect parameter validation in scene application with schema-driven validation | ZD-01, ZD-20 | Registration-owned typed validation callbacks now exist, but scene application still needs the authored-scene-to-public-schema bridge before enforcement can move fully to schema validation |
| ZD-31 | todo | Replace descriptor-driven palette parameter validation in scene or apply flows with schema-driven validation | ZD-21, ZD-30 | Palette parameter validation is also schema-backed |
| ZD-32 | todo | Implement object-shaped scene-stage parameter payloads where effect-stage authored values are persisted or transported | ZD-DEC-7, ZD-30 | Scene payloads no longer depend on ordered per-parameter arrays for effect-stage authored values |
| ZD-33 | done | Keep Scene binding-mode legality owned by Scene control contracts and out of effect schema extensions | ZD-01, ZD-30 | The locked docs and schema rules keep Scene binding semantics Scene-owned rather than effect-owned metadata |

## Phase E - Frontend And OpenAPI Cutover

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ZD-40 | todo | Update OpenAPI artifacts and generated clients to preserve schema-backed settings metadata and the retained `x-ui-icon` vendor extension | ZD-12 | Generated types no longer imply descriptor arrays for effect or palette catalog entries, and the OpenAPI export path preserves approved `x-*` keys unchanged |
| ZD-41 | todo | Replace descriptor-driven editor rendering with schema-first inference plus Scene-owned control metadata where Scene behavior is involved | ZD-01, ZD-40 | Frontend editing no longer assumes effect-owned descriptor arrays |
| ZD-42 | todo | Update stale-binding detection in frontend scene tooling to use schema property keys and Scene-owned control legality rules | ZD-41 | The editor no longer depends on `effect.parameters[number].id` descriptor arrays |
| ZD-43 | todo | Document schema-first editor semantics for external consumers, including the `x-ui-icon`-only first-pass extension vocabulary | ZD-40, ZD-41 | API docs explain what editors infer from schema, that `x-ui-icon` is the only approved initial extension, and that Scene binding metadata remains Scene-owned |

## Phase F - Runtime Cleanup And Descriptor Deletion

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ZD-50 | done | Remove all includes and references to `src/render/EffectParameterDescriptor.h` from live runtime code | ZD-13, ZD-31 | Live runtime code no longer includes the descriptor header |
| ZD-51 | todo | Delete descriptor codecs, enum mappings, validation helpers, and dead compatibility code | ZD-50 | No descriptor-owned codec or validation code remains |
| ZD-52 | todo | Delete `src/render/EffectParameterDescriptor.h` | ZD-51 | The file is gone and the build no longer references it |

## Phase G - Tests And Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ZD-60 | doing | Add tests for settings-schema publication, labeled enum emission, and `x-ui-icon` pass-through on effect and palette control surfaces | ZD-12 | Native tests now cover schema publication and labeled enum emission, but `x-ui-icon` and OpenAPI pass-through coverage is still pending |
| ZD-61 | todo | Add tests for object-shaped configured-state persistence and diff behavior | ZD-21, ZD-23 | Persistence and change detection are stable for effect and palette parameter objects |
| ZD-62 | todo | Add scene-application tests covering schema-driven defaults, numeric bounds, enum validation, and binding legality | ZD-30, ZD-33 | Scene application parity is proven without descriptor-era validation |
| ZD-63 | todo | Add frontend tests for schema-driven control rendering and stale-binding detection | ZD-41, ZD-42 | Frontend tests no longer use descriptor-shaped fixtures |
| ZD-64 | doing | Update docs to remove descriptor terminology from live architecture descriptions | ZD-52 | Core architecture docs were updated, but descriptor cleanup is not fully complete while the header and remaining compat seams still exist |
| ZD-65 | doing | Delete obsolete tests that only preserve descriptor-era plumbing | ZD-60, ZD-61, ZD-62, ZD-63 | Several descriptor-era and phase-bucket suites were removed, but the full cleanup is not finished yet |

## Sequencing Notes

- Do not try to delete the descriptor header before palette registration and scene/editor flows are migrated.
- Standard JSON Schema should be preferred for value semantics and most editor inference.
- Do not create a runtime descriptor-to-schema translator or a schema-extension-based replacement for every old descriptor field.
- Treat labeled enum emission through `oneOf` plus `const` as part of the schema contract, not as a separate UI side channel.
- Treat frontend editor migration as contract work, not just UI work. The editor is one of the remaining descriptor-era consumers, but Scene-owned control metadata remains the preferred source for Scene binding behavior.
- If scene-stage payloads cannot move to object form in the same cutover, isolate the temporary translation seam and mark it for deletion in this same backlog.
- Object key order is non-semantic for authored parameter payloads and must not participate in equality or diff behavior.

## Known Impacted Areas

- `src/render/EffectParameterDescriptor.h`
- `src/RenderingConfigs.h`
- `src/render/RenderStateTypes.h`
- `src/RenderingManager.cpp`
- `src/render/BaseEffect.h`
- `modules/effects_core/firmware/PaletteCatalogStore.h`
- `modules/effects_core/firmware/PaletteCatalogStore.cpp`
- `modules/effects_core/firmware/api/CatalogController.cpp`
- `modules/effects_core/firmware/api/EffectCatalogEntry.h`
- `modules/effects_core/firmware/scenes/SceneApplicationService.cpp`
- `modules/effects_core/firmware/EffectsCoreModule.cpp`
- `modules/fire/firmware/FireModule.cpp`
- `modules/frontend_core/web/src/api/openapi.json`
- `modules/frontend_core/web/src/api/generated-client.ts`
- `modules/frontend_scenes_manager/web/composables/useScenes.ts`
- `modules/frontend_scenes_manager/web/pages/ScenesPage/SceneStageEditor.vue`

## Exit Criteria

This backlog is complete when all of the following are true:

- effects and parameterized palettes both publish schema documents as their only parameter metadata contract
- effect and palette authored settings move through runtime and persistence as object-shaped JSON documents
- scene tooling and scene application derive parameter behavior from schema and Scene-owned contracts, not from descriptor structs
- generated clients and frontend editors no longer model effect or palette parameters as descriptor arrays
- `EffectParameterDescriptor` and its codecs are deleted
- tests and docs no longer preserve descriptor-era behavior as a live contract
# Effect Settings Contract And Scene-Owned Resolution

This document defines the target architecture for effect settings, Scene resolution, and authored-value normalization.

The key direction is explicit:

- effect implementations are render engines,
- effect implementations do not own UI-facing settings metadata,
- effect implementations do not perform control-surface parameter normalization,
- Scene-side application and control-side contracts own authored-value validation and compilation.

## Related Docs

- `docs/vision-plan/02-coding-guidelines.md`
- `docs/vision-plan/04-configuration-system.md`
- `docs/vision-plan/06-rendering-and-effects.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/15-scene-library-and-storage.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/cqrs-contract-boundaries.md`

## Design Summary

- The device-owned effect settings contract is defined outside effect runtime classes.
- The catalog API is produced from that contract and not from effect registration metadata.
- Scene application owns binding resolution, coercion, validation, default fill, and authored-to-runtime compilation.
- `RenderingManager` persists authored values but does not own full effect-specific normalization policy.
- Effects consume compiled runtime settings and do not parse UI parameter descriptors.
- Persisted configured render state and Scene stage bindings remain authored-domain data.

## Problem Statement

The current pipeline still leaves too much contract responsibility in effect-oriented seams:

- effect registration carries UI metadata,
- `RenderingManager` must normalize against effect descriptors,
- effect `setParameters(...)` still performs authored-to-runtime conversion,
- Scene authoring and Scene apply must reason across split sources of truth.

This causes avoidable coupling:

1. Effects indirectly own control and UI semantics.
2. Scene resolution is not the single owner of parameter policy.
3. Runtime classes still parse loosely typed key-value settings at render boundaries.
4. Metadata, normalization, and runtime conversion are duplicated across seams.

## Goals

- Eliminate all UI-facing responsibility from the effect runtime system.
- Make Scene application the primary owner of authored parameter normalization.
- Keep authored parameter grammar simple and stable: `int32_t`, `float`, `bool`, `string`.
- Keep runtime settings private, compiled, and effect-optimized.
- Preserve existing state ownership boundaries for configured render state and Scene storage.

## Non-Goals

- No render-side Scene execution model.
- No trait-based repo-wide serialization framework.
- No permanent dual semantics for old and new Scene parameter domains.
- No requirement that effects expose authored metadata in their runtime registration type.

## Terms

### Authored Value

A value used by control clients and Scene bindings, such as:

- `2.5` for a cycle duration in seconds,
- `0.65` for normalized intensity,
- `"sine"` for waveform,
- `true` for a boolean toggle.

Authored values are persisted in configured render state and referenced by Scene definitions.

### Runtime Value

A compiled value consumed by effect render logic, such as:

- a derived rate,
- an integer-fixed-point unit interval,
- a concrete runtime enum.

Runtime values are not persisted and are not part of public transport contracts.

### Effect Settings Contract

A device-owned metadata and compilation definition that describes:

- authored field identifiers,
- authored types and defaults,
- authored constraints,
- UI-facing descriptor metadata for catalog/control clients,
- authored-to-runtime compilation behavior.

Important: this contract is not owned by effect runtime classes.

## Ownership Model

| Concern | Owner | Notes |
| --- | --- | --- |
| Effect runtime behavior and pixel output | Effect implementation classes | Pure render behavior and runtime-state consumption |
| Effect identity and factory registration | `EffectManager` and module boot code | No required UI parameter descriptor ownership |
| UI-facing parameter contract metadata | Scene/control-side effect settings contract provider | Source for catalog and authoring tools |
| Scene binding grammar (`literal`, `expr`, `ref`) | `SceneApplicationService` and Scene-facing contracts | Effect metadata does not model source forms |
| Authored coercion, validation, defaulting | `SceneApplicationService` (or delegated resolver under it) | Single owner for parameter policy |
| Authored-to-runtime compilation | Scene-owned resolver using owner-local compile functions | Effects receive compiled runtime values |
| Configured render-state persistence | `RenderingManager` | Persists authored values |
| Scene-definition persistence | `SceneManager` | Owns Scene record shape and storage |

This keeps `SceneManager` as storage owner, `RenderingManager` as configured-state owner, and moves parameter policy ownership to the Scene application side.

## Core Model

### Thin Effect Registration

`EffectRegistration` should remain a runtime registration envelope for:

- `id`
- `displayName`
- `sourceModule`
- `description`
- `tags`
- `stageKind`
- `factory`

It should not be the authoritative source for UI-facing parameter descriptors.

### Externalized Settings Contract

Each effect family has an owner-local settings contract definition near its module domain, but separate from runtime effect class responsibilities.

That contract defines:

- authored fields,
- catalog metadata,
- validation constraints,
- compile strategy to runtime structures.

The effect runtime class consumes only compiled runtime settings.

### Runtime Boundary Contract

Render-time effect parameter application should move from key-value authored parsing toward compiled runtime payload application.

Target direction:

- Scene-side resolver computes a complete, validated authored snapshot,
- resolver compiles authored snapshot into runtime payload,
- render pipeline passes compiled payload to the effect instance,
- effect implementation does not parse or validate authored UI values.

## Control And Scene Pipeline

### 1. Catalog And Authoring Surface

Catalog endpoints and generated clients are emitted from the externalized effect settings contract.

Result:

- browser/editor control affordances are derived from one device-owned contract,
- frontend no longer infers compatibility from effect runtime types.

### 2. Scene Binding Resolution

`SceneApplicationService` resolves stage parameter sources:

- literal
- expression
- abstract parameter reference
- lookup-backed value

into candidate authored values.

### 3. Authored Normalization

`SceneApplicationService` owns:

- unknown id rejection,
- missing-value default fill,
- type coercion,
- range clamping,
- enum/color validation.

This is the primary normalization owner.

### 4. Authored-To-Runtime Compilation

After normalization, Scene-side resolver compiles authored values into effect runtime payloads using effect-family compile logic exposed through the externalized settings contract.

### 5. Commit And Apply

- `RenderingManager` stores authored values in configured state.
- runtime apply path uses compiled payloads for effect execution.

## Scene Contract Rules

### Stage Binding Shape

Scene stage binding remains the existing authored form:

```json
{
  "stageIndex": 1,
  "effectId": "intensity_in_time",
  "parameters": [
    { "parameterId": "cycle_rate", "value": { "expr": "speed * 0.4 + 1.0" } },
    { "parameterId": "waveform", "value": { "ref": "waveform" } },
    { "parameterId": "background_mode", "value": "black" }
  ]
}
```

### Coercion Matrix Ownership

The authored-type coercion matrix is Scene-side policy, not effect runtime policy.

`SceneApplicationService` owns target-type coercion and source-form handling.

### Expression Rule

Expression evaluation must preserve numeric precision until assignment into the target authored type.

- Float targets keep float values through clamp.
- Integer targets round only at integer assignment.

## HTTP And Frontend Implications

### HTTP

Required behavior:

- emit settings contract metadata from the Scene/control-side contract provider,
- keep configured render-state and Scene payloads on authored-value grammar,
- avoid transport-specific alternate parameter semantics.

### Frontend

Required behavior:

- render controls from emitted contract metadata,
- use emitted Scene lookup inventories,
- avoid local per-effect compatibility hard-coding,
- treat Scene source-form support as Scene editor behavior, not effect metadata.

## Migration Plan

### Phase 0 - Freeze Invariants

- Keep authored values as persisted configured state.
- Keep runtime compiled values non-persisted.
- Keep Scene storage palette-independent.

### Phase 1 - Extract Contract Ownership

- Define externalized settings contracts for pilot effects.
- Stop treating `EffectRegistration::parameters` as authoritative UI contract.
- Emit catalog metadata from the externalized contracts.

### Phase 2 - Scene-Owned Normalization

- Move full authored normalization into `SceneApplicationService` (or an owned resolver seam).
- Reduce `RenderingManager` normalization responsibility to commit-time guardrails only.

### Phase 3 - Scene-Owned Compilation

- Move authored-to-runtime conversion out of effect `setParameters(...)` logic.
- Pass compiled runtime payloads across the render boundary.
- Keep effect classes focused on runtime rendering behavior.

### Phase 4 - Effect Boundary Simplification

- Remove effect runtime dependency on UI descriptor shapes.
- Remove effect runtime authored parsing where compile-time payloads are available.
- Keep only runtime-state application in effect classes.

### Phase 5 - Rollout

- Migrate effect families in batches.
- Validate parity with native tests for Scene apply, render behavior, and catalog metadata.

## Compatibility Notes

### Persisted Configured Render State

No format break is required if existing documents already store authored scalar values.

### Saved Scenes

If old scenes relied on legacy backend-domain assumptions, use a manager-owned one-time migration path rather than introducing long-lived multi-semantic contracts.

## Outcome

When this architecture is complete:

- effects are runtime render engines with no UI-facing responsibility,
- Scene application owns parameter policy end-to-end,
- one device-owned contract drives catalog metadata and authored validation,
- runtime compilation is centralized outside effect runtime classes,
- authored contracts stay stable for HTTP and Scene documents,
- render internals stay private and optimized.
- Effect-internal runtime settings remain derived values and are never serialized.
- Scene binding compatibility is derived from the same effect settings definition rather than reimplemented in browser code and Scene apply code.
- `RenderingManager` remains the owner of committed configured render state.
- `SceneManager` remains the owner of persisted Scene-definition records.
- `SceneApplicationService` remains the control-side resolver that turns a saved Scene into ordinary `effectStages[]` mutations.
- The design stays owner-local. It must not become a repo-wide generic trait registry or a framework that hides domain rules.

## Problem Statement

The current effect settings pipeline spreads one logical contract across multiple seams:

- effect metadata is authored in module registration code,
- control-side type and range validation is implemented separately in `RenderingManager`,
- effect-local runtime conversion is implemented again in per-effect `setParameters(...)` applicators,
- Scene authoring and Scene apply have to infer compatibility from the effect catalog plus separate local coercion rules,
- frontend Scene editing keeps its own validation and binding affordances.

This duplication has three concrete costs:

1. Adding or changing one effect parameter requires coordinated changes in multiple places.
2. Scene authoring is forced to reason about parameter behavior that is not fully described by the catalog surface.
3. Runtime-oriented conversions such as duration-to-rate or unit-interval-to-`uint16_t` are encoded in effect code rather than being visible as part of the authored settings contract.

There is also one important Scene mismatch to avoid preserving:

- historical Scene notes described expressions resolving directly into backend integer domains,
- current runtime code already treats committed render-state values as authored scalars,
- the target model should keep Scenes on the same authored-value surface as ordinary render-state mutations instead of teaching Scenes about internal `uint16_t` and rate domains.

## Goals

- Define one owner-local settings spec per effect family.
- Keep the public persisted and transport-facing value grammar simple: `int32_t`, `float`, `bool`, and `string`.
- Make authored values human-meaningful, stable, and Scene-friendly.
- Keep runtime settings integer-native or otherwise effect-optimized where that improves render behavior.
- Reuse small shared compile helpers for repeated semantic families such as duration, normalized unit interval, and palette step.
- Allow explicit owner-local custom compile hooks for effects with genuinely custom semantics.
- Keep Scene storage palette-independent.
- Keep control-side ownership boundaries intact.

## Non-Goals

- No render-side Scene execution model.
- No generic repo-wide schema registry.
- No trait-based serialization framework.
- No move of effect-local runtime math into `RenderingManager`.
- No requirement that every effect share one identical typed authored-settings struct.
- No redesign of the current effect stage model, segment ownership model, or palette ownership model.

## Terms

### Authored Setting Value

An authored setting value is the value a user, HTTP client, or Scene definition works with directly.

Examples:

- `2.5` seconds for a cycle duration
- `0.65` for a normalized blend amount
- `"sine"` for waveform
- `true` for `scale_palette`

Authored values are the values that may be persisted in configured render state and saved Scene documents.

### Runtime Setting Value

A runtime setting value is the effect-local compiled form used while rendering.

Examples:

- `rendering_rate_t` derived from seconds and `millisecondsPerTick`
- closed `0..65535` unit-interval values used by integer-native waveform math
- enum values such as `Waveform` or `BackgroundMode`
- `PaletteSampleOptions` assembled from authored wrap and blend settings

Runtime values are not serialized and are not part of the public HTTP or Scene document contract.

### Effect Settings Definition

An effect settings definition is the owner-local field table that describes:

- public field identity and UI metadata,
- authored value type and authored default,
- authored validation rules,
- Scene binding capability,
- compile strategy from authored value to runtime value.

### Compile Strategy

A compile strategy is the owner-local rule that converts a validated authored value into the effect's runtime form.

Examples:

- direct pass-through,
- duration-seconds to render rate,
- normalized float to closed `uint16_t` unit interval,
- palette-step clamping to an unsigned domain,
- enum string to runtime enum.

Compile strategy metadata is owner-local implementation detail. It is not a public transport contract.

## Ownership Model

| Concern | Owner | Notes |
| --- | --- | --- |
| Effect field definitions and compile strategies | Owning effect module | Must live beside the effect family, not in a central registry |
| Effect catalog publication | `EffectManager` plus owning module registration code | Catalog DTOs are projected from the field definitions |
| Configured render-state persistence and canonicalization | `RenderingManager` | Persists authored values only |
| Saved Scene-definition records and homepage curation | `SceneManager` | Owns document shape, storage, and structural validation |
| Scene resolution into configured render-state mutations | `SceneApplicationService` | Uses effect settings definitions to coerce Scene bindings into authored effect parameter values |
| HTTP request and response wiring | HTTP controllers | Boundary-only parsing and serialization |
| Browser editor behavior | Browser scene and rendering pages | Must consume emitted metadata rather than inventing a separate compatibility model |

This keeps the same ownership split already established in `app-state-ownership.md` and `15-scene-library-and-storage.md`.

## Core Model

### One Owner-Local Definition Per Effect

Each effect should own one field definition table and two owner-local data shapes:

- an authored settings shape,
- a runtime settings shape.

Illustrative example for a fill-style effect:

```cpp
struct FillAuthoredSettings
{
    float scrollDurationSeconds = 10.0f;
    std::string wrapMode = "circular";
    std::string blendMode = "linear";
    bool scalePalette = false;
    int32_t paletteStep = 1;
};

struct FillRuntimeSettings
{
    rendering_rate_t scrollRate = rateFromCycleDurationSeconds(10.0f);
    lw::colors::palettes::WrapMode wrapMode = lw::colors::palettes::WrapMode::Circular;
    lw::colors::palettes::BlendMode blendMode = lw::colors::palettes::BlendMode::Linear;
    bool scalePalette = false;
    uint32_t paletteStep = 1U;
};
```

The authored shape is what control surfaces understand. The runtime shape is what render math uses.

### Required Definition Fields

Each owner-local field definition should provide at least:

- `id`
- `displayName`
- `description`
- `icon`
- `valueType`
- `controlType`
- `initialValue`
- `minValue` and `maxValue` when numeric
- `options` when enum-backed
- `unit`
- `step`
- `precision`
- `group`
- `order`
- `compileStrategy`

The current `EffectParameterDescriptor` already carries part of this surface. The target model extends it so the effect catalog can become the real source of truth for authored effect values and ordinary control affordances instead of a lossy subset.

### Public Catalog DTO

The public effect catalog can continue to use `EffectParameterDescriptor` as the transport DTO, but it should grow the missing authored-contract fields.

Recommended additive fields:

- `description`
- `step`
- `precision`
- `group`
- `order`

Do not add a field that describes whether Scene bindings arrive as literals, refs, expressions, or any future source form. That is Scene-resolution policy owned by `SceneApplicationService` and Scene authoring surfaces, not effect-owned metadata. Effect settings should describe only the target authored value contract that Scene resolution must produce.

Example projected catalog entry:

```json
{
  "id": "cycle_rate",
  "displayName": "Cycle Duration",
  "description": "How long one full waveform cycle takes.",
  "icon": "timer",
  "valueType": "float",
  "controlType": "numeric",
  "initialValue": 2.5,
  "minValue": 0.25,
  "maxValue": 60.0,
  "unit": "sec",
  "step": 0.05,
  "precision": 2,
  "group": "timing",
  "order": 10
}
```

### Compile Strategies

The target system should support a small shared set of compile strategies for the repeated families already present in the codebase.

Recommended shared strategies:

- `direct`
- `duration_seconds_to_rate`
- `unit_interval_float_to_u16`
- `palette_step_to_u32`
- `enum_string_to_runtime_enum`
- `custom`

Rules:

- Use shared strategies only when the semantic rule is already repeated across multiple effects.
- Keep `custom` compile hooks beside the owning effect when the conversion is genuinely effect-specific.
- Do not force every effect through a reflection-heavy generic framework.

### Owner-Local Functions

Each effect family should provide owner-local functions equivalent to:

- build catalog descriptors from the field table,
- normalize raw authored values into a complete authored settings snapshot,
- compile authored settings into runtime settings,
- optionally project authored settings back into the flat parameter list form used by configured render state.

This allows existing control seams to stay simple while removing duplicated hand-authored parameter logic.

## Control-Side Settings Pipeline

### 1. Registration

At module startup, the owning effect module registers each effect with:

- effect identity and display metadata,
- catalog descriptors projected from the owner-local field definition table,
- factory for effect instances,
- owner-local compile helpers that remain private to the effect family.

The registration path must stop hand-authoring one descriptor list while the effect implementation separately hard-codes another view of the same parameters.

### 2. Mutation Input And Canonicalization

When `RenderingManager` receives configured effect-stage parameter updates:

- unknown parameter ids are rejected,
- missing parameters are filled from authored defaults,
- authored type validation uses the projected descriptor,
- authored numeric range checks use the projected descriptor,
- enum and color validation use the projected descriptor,
- optional owner-local authored normalization hooks may run when generic validation is insufficient.

`RenderingManager` should persist only authored values. It must not compile values into effect-internal runtime domains during persistence.

### 3. Render-State Persistence

The persisted configured render-state shape can stay structurally the same:

```json
{
  "effectId": "intensity_in_time",
  "parameters": [
    { "id": "cycle_rate", "value": 2.5 },
    { "id": "waveform", "value": "sine" },
    { "id": "maximum_level", "value": 1.0 }
  ],
  "enabled": true
}
```

Semantics change only in this sense:

- the values are explicitly authored values,
- no control client or Scene needs to know the effect's runtime `uint16_t`, enum, or rate domains,
- compilation into runtime settings happens later and locally.

### 4. Runtime Compilation

When `RenderPipeline` applies a configured stage to a live effect instance:

- it passes the authored parameter list to the effect boundary,
- the effect boundary reconstructs authored settings from the flat list using the same field definition table,
- the effect boundary compiles authored settings into runtime settings,
- render code consumes only runtime settings.

This may be implemented by evolving or replacing the current `DynamicSettingsApplicator` pattern, but the important invariant is that the same field definition drives both catalog publication and runtime compilation.

## Scene Integration

### Scene Documents Continue To Store Stage Bindings, Not Runtime Settings

Saved Scene-definition records remain owned by `SceneManager` and continue to store:

- Scene identity,
- abstract parameter descriptors,
- ordered stage definitions,
- stage parameter bindings.

Scene documents do not store:

- palette selection,
- compiled runtime settings,
- copied effect metadata.

### Stage Parameter Binding Shape

Scene stage parameter bindings should keep the current array form used by the shipped Scene document contract:

```json
{
  "stageIndex": 1,
  "effectId": "intensity_in_time",
  "parameters": [
    { "parameterId": "cycle_rate", "value": { "expr": "speed * 0.4 + 1.0" } },
    { "parameterId": "waveform", "value": { "ref": "waveform" } },
    { "parameterId": "background_mode", "value": "black" }
  ]
}
```

Rules:

- `parameterId` values must be unique within one stage entry.
- Unknown parameter ids are rejected at apply time and should be surfaced as validation failures in authoring flows.
- Parameter order is not semantically meaningful, but UIs should present them in catalog order.

### Scene Bindings Target Authored Domains

This proposal intentionally moves Scenes away from backend runtime domains.

Scene expressions and literals should target the authored value domains exposed by the effect catalog.

Examples:

- `cycle_rate` uses seconds, not a compiled tick span.
- `maximum_level` uses `0.0..1.0`, not an internal `0..65535` runtime unit interval.
- `waveform` uses authored enum ids such as `"sine"`.

This keeps Scene authoring aligned with ordinary control surfaces and removes effect-internal knowledge from Scene documents.

### Scene Resolution Ownership Split

The effect settings definition should remain ignorant of how a Scene arrives at a candidate authored value.

Effect-owned settings metadata is responsible for:

- target authored type,
- authored defaults,
- numeric bounds,
- enum or string option sets,
- compile strategy into runtime settings.

`SceneApplicationService` is responsible for:

- the Scene binding grammar,
- resolving literals, refs, expressions, and any future binding source forms,
- evaluating those source forms into candidate authored values,
- coercing and validating those candidate values against the effect's target authored contract.

This means the effect contract does not need to know whether a value came from a constant, an explicit literal, a calculated expression, a lookup, or any future resolver path. The effect contract only needs to know whether the final authored value is valid for that field.

### Scene Value Coercion Matrix

`SceneApplicationService` should own Scene source-form handling and use the effect settings definition only for target authored-type coercion and validation.

| Target authored type | Literal | `expr` result | `ref` result | Coercion rule |
| --- | --- | --- | --- | --- |
| Integer | integer or float literal | numeric result | numeric lookup | round only at integer assignment, then clamp to authored integer range |
| Float | integer or float literal | numeric result | numeric lookup | clamp as float; do not pre-round |
| Boolean | boolean literal | boolean or numeric result | bool or numeric lookup | `0` is false; non-zero is true |
| Enum string | string literal | not supported by default | string lookup | validate against the field's option ids |
| Color string | hex string literal | not supported by default | string lookup | validate color format |

Important rule:

- expression evaluation must not round before target-type dispatch.

That means float-target fields keep float expression results until final float clamping, while integer-target fields still round at assignment time.

### Abstract Scene Parameters

The existing Scene abstract parameter model may remain mostly intact for the first rollout:

- `Slider`
- `Toggle`
- `Select`
- `Lookup`

For the initial migration, integer-backed abstract numeric parameters are acceptable as long as Scene expression results can still resolve into float target fields.

Follow-on extension, only when needed:

- allow float-backed abstract numeric parameters by widening Scene numeric input types and numeric default or range fields.

That follow-on is optional. The initial spec-based settings migration does not depend on it.

### Built-In Lookup Exposure

The built-in Scene lookup list belongs in the emitted API surface and generated client.

Required behavior:

- `/api/scenes/lookups` remains the device-owned source of built-in lookup inventories,
- the route is emitted into OpenAPI,
- generated clients expose the lookup contract,
- browser Scene editors consume the emitted contract rather than hard-coding an empty lookup list or a stale local inventory.

### Scene Owner Responsibilities

`SceneManager` responsibilities remain structural and persisted-record oriented:

- document identity and top-level validation,
- stage entry structure and duplicate-id checks,
- homepage curation ownership,
- manager-owned storage and migration.

`SceneApplicationService` responsibilities remain live-state and effect-catalog aware:

- resolve abstract parameter inputs,
- evaluate expressions,
- coerce results into authored effect parameter values,
- validate stage bindings against the current effect catalog,
- apply the resolved authored values through `RenderingManager`.

This keeps live effect compatibility checks out of the persisted-record owner.

## HTTP And Frontend Implications

### HTTP

HTTP adapters remain boundary-owned.

Required contract changes:

- emit the richer effect parameter descriptor shape,
- emit Scene built-in lookups in the generated surface,
- keep configured render-state and Scene documents on the authored-value grammar,
- avoid introducing transport-specific alternate settings payloads.

### Frontend

The frontend should stop maintaining a separate compatibility matrix for effect parameters and Scene bindings.

Frontend rules:

- render effect controls from the emitted effect parameter descriptors,
- render Scene stage binding affordances from the Scene editor's supported binding grammar together with emitted target metadata such as `valueType`, `controlType`, numeric bounds, and enum options,
- validate abstract parameter refs against emitted lookup inventories and emitted effect metadata,
- avoid local special cases for waveform, background mode, palette step, and similar effect families when the emitted metadata is already sufficient.

This is especially important for Scene editing because the current browser path still duplicates authoring rules that should be device-owned.

## Migration Plan

### Phase 0 - Freeze Invariants

- Treat persisted render-state values as authored values.
- Keep render-side runtime settings explicitly non-persisted.
- Keep Scene storage palette-independent.
- Keep field definitions owner-local.

### Phase 1 - Pilot One Source And One Filter Effect

Pilot recommended:

- `FillEffect`
- `IntensityInTimeOverlay`

Definition of done:

- one owner-local field definition table exists for each pilot effect,
- catalog descriptors are projected from that table,
- effect-local runtime compilation also uses that table,
- hand-coded duplicate parameter metadata is removed for the pilot effects.

### Phase 2 - Move `RenderingManager` To The New Contract

- keep generic type and range validation in `RenderingManager`,
- add optional owner-local authored normalization hooks where needed,
- preserve authored-value persistence,
- reject unknown ids and fill defaults from the same field definition source.

### Phase 3 - Move Scene Resolution To Authored Domains

- update Scene coercion to target authored parameter types,
- stop treating Scene expressions as backend integer-domain math,
- preserve the literal / `expr` / `ref` grammar,
- fix float expression handling so float targets are not pre-rounded.

### Phase 4 - Emit The Full Device-Owned Authoring Contract

- add the richer parameter metadata to the effect catalog surface,
- emit Scene built-in lookups in OpenAPI,
- update generated clients,
- remove frontend-local fallback assumptions that the emitted surface does not need.

### Phase 5 - Roll Out Effect Families

After the pilot, migrate the remaining effects in consistent batches:

- palette motion and sampling effects,
- waveform overlays,
- sparkle and flicker families,
- fire-specific families.

The migration should proceed family-by-family rather than one helper at a time across the whole tree.

## Compatibility Notes

### Persisted Render State

Configured render-state documents should not require a format break if they already store authored scalar values.

### Saved Scenes

Saved Scene documents are more sensitive because older notes described backend-domain expressions.

Target policy:

- do not add a permanent generic schema-version system just for this migration unless real device data proves it is necessary,
- treat current Scene-definition storage as pre-stable while this cutover is in flight,
- if preserving legacy authored Scenes becomes necessary, implement a manager-owned one-time migration rather than teaching the public Scene contract multiple long-lived semantics.

### Historical Note

Older architecture notes described client-side Scene resolution and backend integer-domain expression targets. The target model defined here supersedes that for effect settings and Scene apply.

Under the target design:

- `SceneApplicationService` remains the device-side resolver,
- Scene bindings target authored effect parameter domains,
- effect-internal runtime domains stay private to the effect implementation.

## Worked Examples

### Example 1 - Fill Effect

Authored values:

- `scroll_rate = 8.0`
- `wrap_mode = "circular"`
- `blend_mode = "linear"`
- `scale_palette = false`
- `palette_step = 1`

Compiled runtime values:

- `scrollRate = rateFromCycleDurationSeconds(8.0, context)`
- `wrapMode = WrapMode::Circular`
- `blendMode = BlendMode::Linear`
- `scalePalette = false`
- `paletteStep = 1U`

Persisted configured stage and Scene stage bindings should both use the authored values above, not the compiled runtime values.

### Example 2 - Intensity In Time Overlay

Authored values:

- `cycle_rate = 2.5`
- `phase_offset_fraction = 0.1`
- `phase_skew = 0.5`
- `minimum_level = 0.2`
- `maximum_level = 0.9`
- `waveform = "sine"`
- `background_mode = "black"`

Compiled runtime values:

- `cycleRate = rateFromCycleDurationSeconds(2.5, context)`
- `phaseOffset = sanitizeUnitIntervalU16(0.1)`
- `phaseSkew = sanitizeUnitIntervalU16(0.5)`
- `minimumLevel = sanitizeUnitIntervalU16(0.2)`
- `maximumLevel = sanitizeUnitIntervalU16(0.9)`
- `waveform = Waveform::Sine`
- `backgroundMode = BackgroundMode::Black`

Scene example using authored domains:

```json
{
  "parameterId": "cycle_rate",
  "value": { "expr": "speed * 0.4 + 1.0" }
}
```

If `speed = 4`, the authored result is `2.6`. That value is then clamped as a float and only later compiled into the runtime rate domain.

This is the intended behavior. Scene expressions should not be forced to know the effect's internal rate representation.

## Outcome

When this design is in place, LumaLink has one coherent effect settings contract:

- the same owner-local definition explains the catalog,
- the same owner-local definition validates authored values,
- the same owner-local definition controls Scene binding affordances,
- the same owner-local definition compiles runtime settings,
- Scenes and ordinary control surfaces target the same authored-value surface,
- render-side code stays effect-local and runtime-optimized.

That is the intended end-state for spec-based effect settings serialization and Scene-aware settings resolution.
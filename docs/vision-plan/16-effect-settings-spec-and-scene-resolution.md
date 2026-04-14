# Scene Application Contract And Runtime Compilation

This document defines the target architecture for Scene application, authored-value normalization, and runtime compilation.

The direction is explicit:

- effect and palette runtime implementations are render engines,
- runtime implementations do not own UI-facing descriptor contracts,
- Scene Application owns binding resolution, coercion, validation, and authored-to-runtime compilation,
- palette controls must not reuse effect parameter descriptor contracts.

## Related Docs

- `docs/vision-plan/02-coding-guidelines.md`
- `docs/vision-plan/04-configuration-system.md`
- `docs/vision-plan/06-rendering-and-effects.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/15-scene-library-and-storage.md`
- `docs/usage/app-state-ownership.md`
- `modules/effects_core/firmware/scenes/SceneManager.h`

## Design Summary

- Replace effect-owned descriptor contracts with Scene-Application-owned control contracts.
- Define separate control models for effects and palettes.
- Stop using effect parameter descriptors for palette UI controls.
- Keep `RenderingManager` as persisted configured-state owner.
- Keep `SceneManager` as persisted Scene-definition owner.
- Keep `SceneApplicationService` as resolution and application owner.
- Keep runtime types private to render code and non-serialized.

## Problem Statement

Current behavior couples runtime seams to UI control contracts:

- effect parameter descriptors leak into control surfaces,
- palette controls currently reuse effect-style descriptor shape,
- normalization and compilation responsibilities are split across runtime and control seams,
- Scene resolution is not the only owner of authored-value policy.

This makes evolution harder and creates accidental coupling between unrelated domains (effect controls versus palette controls).

## Goals

- Make Scene Application the single policy owner for authored-value resolution and normalization.
- Define an effect-specific control contract model for effect stage authored values.
- Define a palette-specific control contract model for palette authored values.
- Remove palette dependency on effect parameter descriptors.
- Preserve existing Scene abstract parameter model (`Slider`, `Toggle`, `Select`, `Lookup`) as the Scene input abstraction.

## Non-Goals

- No render-side Scene execution.
- No trait-heavy generic schema framework.
- No permanent dual-contract strategy for palette controls.
- No runtime-class ownership of browser-facing descriptor metadata.

## Terms

### Scene Application Model

The control-side model used by `SceneApplicationService` to:

- resolve stage and palette bindings,
- coerce authored values,
- apply defaults,
- validate ids and ranges,
- compile to runtime payloads.

### Effect Control Model

A Scene-Application-owned descriptor set for effect stage authored fields.

### Palette Control Model

A Scene-Application-owned descriptor set for palette authored fields.

Important: Palette Control Model is separate from Effect Control Model. Shared primitives are allowed, but no type aliasing that makes palette controls an effect descriptor reuse.

### Runtime Payload

A compiled payload consumed by effect or palette runtime code. Runtime payloads are never serialized.

## Ownership Model

| Concern | Owner | Notes |
| --- | --- | --- |
| Scene-definition persistence | `SceneManager` | Owns `SceneDefinitionRecord`, abstract parameters, and stage bindings |
| Scene abstract parameter input kinds (`Slider`, `Toggle`, `Select`, `Lookup`) | `SceneManager` document contract | Stable Scene input abstraction |
| Effect control model metadata | Scene Application contract provider | Not owned by effect runtime classes |
| Palette control model metadata | Scene Application contract provider | Not derived from effect descriptors |
| Scene binding grammar (`literal`, `expr`, `ref`) | `SceneApplicationService` | Source-form policy owner |
| Authored normalization | `SceneApplicationService` | Single owner for coercion, defaulting, validation |
| Authored-to-runtime compilation | `SceneApplicationService` plus family compile hooks | Produces runtime payloads |
| Configured render-state persistence | `RenderingManager` | Persists authored configured state |
| Runtime rendering behavior | Effect and palette runtime implementations | Consume compiled payloads only |

## Core Model

### Thin Runtime Registration

Runtime registrations remain thin envelopes (identity, tags, factory) and are not authoritative sources for browser-facing descriptor contracts.

### Separate Control Contracts

The control boundary exposes two explicit descriptor families:

1. Effect Control Model for effect-stage authored fields.
2. Palette Control Model for palette authored fields.

Both models may share small primitive enums or scalar types, but each remains semantically distinct and versioned independently.

### Scene Application As Compiler

`SceneApplicationService` becomes the compiler from authored domains to runtime payloads:

- resolve Scene abstract parameter references,
- resolve stage and palette authored values,
- validate against effect and palette control models,
- compile to runtime payloads,
- apply via existing manager seams.

Runtime classes do not parse authored UI metadata.

## Scene Contract Rules

### Abstract Parameters Stay Stable

The existing Scene abstract parameter kinds remain the input abstraction:

- `Slider`
- `Toggle`
- `Select`
- `Lookup`

### Stage Binding Value Sources

`SceneStageParameterValue` source forms remain:

- scalar literal,
- expression,
- abstract-parameter reference.

### Coercion Ownership

All coercion rules are owned by `SceneApplicationService` and target either Effect Control Model fields or Palette Control Model fields.

## HTTP And Frontend Implications

### HTTP

Expose separate contract payloads:

- effect control descriptors from Effect Control Model,
- palette control descriptors from Palette Control Model.

Do not expose palette controls through effect descriptor schemas.

### Frontend

Frontend rendering rules:

- effect editors bind to Effect Control Model descriptors,
- palette editors bind to Palette Control Model descriptors,
- Scene editors bind to Scene abstract parameter model plus resolved target model metadata.

This removes palette UI coupling to effect parameter descriptor semantics.

## Migration Plan

### Phase 0 - Freeze Invariants

- Persisted configured state remains authored-domain.
- Runtime payloads remain non-persisted.

### Phase 1 - Introduce Palette Control Model

- Add explicit palette descriptor contracts at control boundary.
- Stop deriving palette UI metadata from effect parameter descriptor structures.

### Phase 2 - Introduce Effect Control Model

- Move effect descriptor ownership to Scene Application contract provider.
- Keep runtime registration thin.

### Phase 3 - Scene-Owned Normalization

- Centralize effect and palette authored normalization in `SceneApplicationService`.
- Reduce `RenderingManager` normalization role to commit-time guardrails.

### Phase 4 - Scene-Owned Compilation

- Compile both effect and palette authored values to runtime payloads inside Scene Application.
- Remove runtime-class authored parsing dependencies.

### Phase 5 - Frontend Contract Split Rollout

- Update frontend modules to consume split descriptor families.
- Validate no regressions in palette parameter UI controls.

## Compatibility Notes

### Persisted State

No format break is required when authored scalar values remain stable.

### Scene Definitions

If legacy Scene records depend on earlier coercion semantics, use one-time manager-owned migration where required.

## Outcome

When complete:

- Scene Application is the single owner of authored-value policy,
- effect runtime code is UI-agnostic,
- palette runtime code is UI-agnostic,
- palette controls use a palette-specific model,
- effect controls use an effect-specific model,
- both are exposed through Scene Application contracts,
- configured and Scene persistence ownership remains unchanged.# Effect Settings Contract And Scene-Owned Resolution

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
- Frontend palette parameter controls currently consume the same descriptor shape (`valueType`, `controlType`, numeric bounds, options) used by effect parameter metadata.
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
- Preserve palette parameter UI controls while effect metadata ownership is refactored.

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

Current finding to preserve during migration:

- The frontend palette UI also renders configurable palette parameters from descriptor metadata that is shape-compatible with effect parameter descriptors.
- Decoupling effects from UI-facing metadata must not remove or regress palette parameter UI controls.
- If effect and palette metadata ownership diverges, introduce a shared control-descriptor contract at the control boundary rather than re-coupling palette UI to effect runtime internals.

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
- Validate parity with native tests for Scene apply, render behavior, catalog metadata, and palette parameter UI behavior.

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
- render internals stay private and optimized,
- palette parameter UI controls remain device-contract-driven and unaffected by effect runtime decoupling.# Effect Settings Contract And Scene-Owned Resolution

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
- Frontend palette parameter controls currently consume the same descriptor shape (`valueType`, `controlType`, numeric bounds, options) used by effect parameter metadata.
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

Current finding to preserve during migration:

- The frontend palette UI also renders configurable palette parameters from descriptor metadata that is shape-compatible with effect parameter descriptors.
- Decoupling effects from UI-facing metadata must not remove or regress palette parameter UI controls.
- If effect and palette metadata ownership diverges, introduce a shared control-descriptor contract at the control boundary rather than re-coupling palette UI to effect runtime internals.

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
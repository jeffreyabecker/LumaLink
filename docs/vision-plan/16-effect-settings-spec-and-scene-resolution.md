# Effect Settings Contract And Scene-Owned Resolution

This document defines the target architecture for effect settings, Scene resolution, authored-value normalization, and authored-to-runtime compilation.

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
- `docs/usage/cqrs-contract-boundaries.md`

## Design Summary

- Replace effect-owned descriptor contracts with Scene-Application-owned control contracts.
- Define separate control models for effects and palettes.
- Stop using effect parameter descriptors for palette UI controls.
- Keep `RenderingManager` as persisted configured-state owner.
- Keep `SceneManager` as persisted Scene-definition owner.
- Keep `SceneApplicationService` as resolution, normalization, and application owner.
- Keep runtime payload types private to render code and non-serialized.

## Problem Statement

Current behavior still couples runtime seams to UI control contracts:

- effect parameter descriptors leak into control surfaces,
- palette controls still depend on descriptor shapes historically coupled to effect metadata,
- normalization and compilation responsibilities are split across runtime and control seams,
- Scene resolution is not the only owner of authored-value policy.

This makes evolution harder and creates accidental coupling between unrelated domains such as effect controls and palette controls.

## Goals

- Make Scene Application the single policy owner for authored-value resolution and normalization.
- Define an effect-specific control contract model for effect stage authored values.
- Define a palette-specific control contract model for palette authored values.
- Remove palette dependency on effect parameter descriptors.
- Preserve existing Scene abstract parameter model (`Slider`, `Toggle`, `Select`, `Lookup`) as the Scene input abstraction.
- Preserve existing configured-state and Scene-definition persistence ownership boundaries.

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

## Phase A Architecture Lock

Phase A locks the following repo-level decisions:

- Runtime effect and palette implementations are not owners of browser-facing descriptor metadata.
- `EffectRegistration` remains a thin runtime registration seam for identity, tags, and factory binding only.
- Scene Application owns authored-value resolution, coercion, defaulting, validation, and authored-to-runtime compilation.
- Effect Control Model and Palette Control Model are distinct control-contract families. Shared primitives are allowed, but palette controls are not a reuse alias of effect descriptors.
- `RenderingManager` remains the persisted configured-state owner, and `SceneManager` remains the persisted Scene-definition owner.
- HTTP and other control surfaces must expose effect and palette contract metadata through explicit control-boundary providers rather than runtime registration metadata.

## Core Model

### Thin Runtime Registration

Runtime registrations remain thin envelopes for identity, tags, and factory binding. They are not authoritative sources for browser-facing descriptor contracts.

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
- Scene editors bind to the Scene abstract parameter model plus resolved target model metadata.

This removes palette UI coupling to effect parameter descriptor semantics while preserving device-owned metadata for both surfaces.

## Migration Plan

### Phase 0 - Freeze Invariants

- Persisted configured state remains authored-domain.
- Runtime payloads remain non-persisted.

### Phase 1 - Introduce Palette Control Model

- Add explicit palette descriptor contracts at the control boundary.
- Stop deriving palette UI metadata from effect parameter descriptor structures.

### Phase 2 - Introduce Effect Control Model

- Move effect descriptor ownership to a Scene-Application contract provider.
- Keep runtime registration thin.

### Phase 3 - Scene-Owned Normalization

- Centralize effect and palette authored normalization in `SceneApplicationService`.
- Reduce `RenderingManager` normalization role to commit-time guardrails.

### Phase 4 - Scene-Owned Compilation

- Compile both effect and palette authored values to runtime payloads inside Scene Application.
- Remove runtime-class authored parsing dependencies.

### Phase 5 - Frontend Contract Split Rollout

- Update control-surface consumers to use the split descriptor families.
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
- configured and Scene persistence ownership remains unchanged.
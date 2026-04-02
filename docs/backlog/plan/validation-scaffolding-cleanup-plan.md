# Validation Scaffolding Cleanup Plan

Purpose: define how to remove validation and envelope helpers that only exist to support the old runtime while keeping durable business rules visible.

This artifact supports `RESET-16` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Core Principle

Delete scaffolding, keep documented rules.

The removal target is not validation itself. The removal target is validation and serialization code that exists only because of the old msgbus envelope, transport-binding, and registration architecture.

## Cleanup Candidates

Likely scaffolding-only targets:

- msgbus request-envelope parsing helpers,
- response serialization helpers that only exist for msgbus JSON dispatch,
- control-catalog schema and transport-binding descriptor helpers,
- domain registration helpers whose only remaining job is msgbus exposure.

Likely mixed files requiring selective cleanup:

- `src/msgbus/system/SystemControlMessageRegistration.h`
- `src/msgbus/rendering/RenderingMessageRegistration.h`
- `src/msgbus/presets/PresetValueMessageRegistration.h`
- `src/msgbus/palettes/PaletteCatalogMessageRegistration.h`
- `src/msgbus/effects/EffectCatalogMessageRegistration.h`

## Cleanup Rules

- Preserve the business rules captured in `docs/backlog/plan/control-plane-validation-requirements-capture.md`.
- Delete envelope- or transport-specific parse and serialize helpers when their only caller is removed.
- Do not keep validation helpers alive merely because they are convenient copy sources.
- If a rule is still needed later, it should move to the surviving owner or be referenced from the replacement backlog, not left behind in dead msgbus files.

## Verification Focus

- removed helpers are truly runtime-specific scaffolding,
- no critical business rule exists only in deleted code without a documented surviving home,
- surviving code does not include dead msgbus validation utilities with no caller.
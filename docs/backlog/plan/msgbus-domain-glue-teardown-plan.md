# Msgbus Domain Glue Teardown Plan

Purpose: identify the domain registration and runtime glue that should be removed as part of control-plane teardown, without deleting the business rules that those files currently encode.

This note satisfies `RESET-09` from `docs/backlog/task-lists/004-control-plane-architecture-reset-backlog.md`.

## Core Teardown Principle

Domain owners are not the problem. Msgbus-specific registration, serialization, and transport-binding glue are the problem.

The goal is therefore:

- preserve documented business rules,
- delete msgbus-specific registration and transport glue.

## Registration Root To Unwind

Primary bootstrap file:

- `src/module/BootModule.cpp`

Current registration root:

- `registerEffectCatalogMessages(...)`
- `registerPaletteCatalogMessages(...)`
- `registerPresetValueMessages(...)`
- `MsgBus::Rendering::registerRenderingMessages(...)`
- `MsgBus::System::registerSystemControlMessages(...)`

Teardown implication:

- `BootModule` is the central production wiring point for the old runtime,
- once replacement ingress paths exist or temporary feature loss is accepted, these registrations should be removed rather than left dormant.

## Domain Glue Targets

### System

Primary file:

- `src/msgbus/system/SystemControlMessageRegistration.h`

Glue to remove later:

- msgbus handler registration,
- payload parse and serialization helpers that exist only for msgbus envelopes,
- transport-binding exposure.

Business rules to preserve separately:

- global light enum and field rules,
- brightness range and field rules,
- runtime shutdown rejection semantics,
- hardware snapshot labeling semantics.

### Rendering

Primary file:

- `src/msgbus/rendering/RenderingMessageRegistration.h`

Glue to remove later:

- rendering msgbus handler registration,
- message parse and serialize helpers coupled to old message ids,
- transport-binding exposure and snapshot-schema builders that only exist for old runtime publication.

Business rules to preserve separately:

- render-mode enum and segment-key requirements,
- effect-stage ordering and index semantics,
- display-color encoding rules,
- sparse configured-state assumptions.

### Presets

Primary file:

- `src/msgbus/presets/PresetValueMessageRegistration.h`

Glue to remove later:

- preset msgbus handler registration,
- msgbus payload parsers and result serializers,
- transport-binding exposure.

Business rules to preserve separately:

- preset key validation,
- prefix filtering safety rules,
- value size limits,
- readiness and persistence-failure behavior.

### Effects and palettes

Primary files:

- `src/msgbus/effects/EffectCatalogMessageRegistration.h`
- `src/msgbus/palettes/PaletteCatalogMessageRegistration.h`

Glue to remove later:

- catalog msgbus handler registration,
- response serialization for the old runtime,
- transport-binding publication.

Business rules to preserve separately:

- effect catalog read-model fields,
- palette catalog read-model fields,
- palette-store readiness failure behavior.

### Control catalog metadata

Primary file:

- `src/msgbus/control/ControlCatalogMessages.h`

Glue to remove later:

- `ControlCatalogSnapshot` and related DTOs,
- transport-binding descriptor model,
- built-in `control.catalog.get` contract.

Business rules to preserve separately:

- none by default; this file is primarily runtime scaffolding.

## Teardown Sequencing Rule

1. Remove serial ingress.
2. Cut HTTP off from msgbus-generated routes and control-catalog publication.
3. Remove browser dependence on the catalog.
4. Remove `BootModule` msgbus registrations.
5. Delete domain-specific msgbus glue files once no active ingress depends on them.

## Done Condition

This teardown plan is satisfied when each affected domain has:

- one list of business rules that survive,
- one list of msgbus-specific files or helpers to delete,
- one clear place where production wiring to the old runtime gets removed.
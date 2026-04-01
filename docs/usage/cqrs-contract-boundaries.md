# CQRS Contract Boundaries

## Purpose

This note defines where CQRS contract DTOs should live in PicoLED, what they are allowed to depend on, and what must remain inside the control subsystem implementation.

The immediate goal is to make `P1-07` actionable:

- command DTOs,
- query DTOs,
- read-model DTOs,
- JSON schema metadata,

should remain transport-agnostic contract types rather than gradually becoming wrappers around control services, adapter envelopes, or subsystem internals.

Message-runtime note:

- Commands and queries are contract categories over one control model.
- They should not imply separate runtime transport implementations.
- The new `src/msgbus/` path is the shared runtime direction; command/query distinction should stay in intent, read-model expectations, and compatibility-facing vocabulary rather than in separate bus mechanics.

This document complements:

- [08-control-interfaces.md](../vision-plan/08-control-interfaces.md)
- [A2-configuration-and-cqrs-control-core.md](../backlog/plan/architecture/A2-configuration-and-cqrs-control-core.md)
- [00-execution-backlog-seed.md](../backlog/task-lists/00-execution-backlog-seed.md)
- [msgbus-transport-bindings.md](./msgbus-transport-bindings.md)

## The Boundary

There are three separate concerns that should not collapse into one layer.

### 1. CQRS Contract DTOs

These are the public control-model types that describe intent and state shape:

- commands,
- queries,
- read models,
- per-type JSON schema metadata,
- schema version fields,
- state version fields on read models.

Examples in the current tree:

- [src/control/contracts/system/SystemControlContracts.h](../../src/control/contracts/system/SystemControlContracts.h)
- [src/control/contracts/palette/PaletteControlContracts.h](../../src/control/contracts/palette/PaletteControlContracts.h)
- [src/control/contracts/catalog/ControlCatalogContracts.h](../../src/control/contracts/catalog/ControlCatalogContracts.h)

These types are the stable contract seen by adapters, tests, and dynamic clients.

Runtime implication:

- A command DTO is still a command because it represents mutation intent.
- A query DTO is still a query because it represents a read request.
- Neither category should require a distinct runtime bus once the shared `MessageBus` path replaces the legacy split.

### 2. Control Subsystem Implementation

These are the executable application-layer pieces that apply policy and mutate state:

- command handlers,
- query handlers,
- control services or owner-registered CQRS integration code,
- dispatcher registration,
- catalog publication,
- handler-owned validation pipeline orchestration.

Examples in the current tree:

- [src/control/services/SystemControlService.h](../../src/control/services/SystemControlService.h)
- [src/control/services/SystemControlService.cpp](../../src/control/services/SystemControlService.cpp)
- [src/kernel/PaletteCatalogStore.h](../../src/kernel/PaletteCatalogStore.h)
- [src/kernel/PaletteCatalogStore.cpp](../../src/kernel/PaletteCatalogStore.cpp)
- [src/kernel/RenderingManager.h](../../src/kernel/RenderingManager.h)
- [src/kernel/RenderingManager.cpp](../../src/kernel/RenderingManager.cpp)
- [src/control/ControlDispatcher.h](../../src/control/ControlDispatcher.h)
- [src/msgbus/MessageBus.h](../../src/msgbus/MessageBus.h)

These files may depend on CQRS DTOs, but CQRS DTO headers must not depend back on these service or dispatcher types.

Current transition note:

- `CommandBus`, `QueryBus`, and `ControlDispatcher` remain the active legacy runtime surface.
- The shared `src/msgbus/` implementation is the new runtime direction and should stay transport-agnostic.
- JSON binding registration, endpoint registration helpers, and `JsonDocument` dispatch belong to the control-boundary implementation layer, not to the contract DTO layer.

Command-side implementation note:

- `CommandBus` owns command-handler registration, dispatch, correlation ids, and execution observation.
- Validation orchestration belongs to the registered `ICommandHandler<TCommand>` for that command type, not to a second bus-registered validator interface.
- A command handler may use private helper methods or service-local validation helpers, but those helpers are implementation details, not separate public CQRS contracts.

### 3. Transport and Adapter Support DTOs

These are not CQRS commands or queries. They are transport-facing wrappers used to move CQRS contracts across serial, HTTP, or DDP:

- request envelopes,
- response envelopes,
- contract catalog descriptors,
- framing/parsing helpers,
- transport-neutral dispatch helpers.

Example in the current tree:

- [src/control/support/ControlSupport.h](../../src/control/support/ControlSupport.h)

This layer may reference contract schemas and type ids, but it should not become the place where domain command/query/read-model DTOs are defined.
- [src/control/contracts/rendering/RenderingControlContracts.h](../../src/control/contracts/rendering/RenderingControlContracts.h)

In the unified message path, this same boundary also owns:

- message-id keyed JSON decode/encode bindings,
- endpoint-registration helpers that wire typed handlers plus JSON bindings together,
- transport-exposure metadata that tells adapters which operations can be projected onto HTTP, websocket RPC, or future transport surfaces,
- `JsonDocument` request/response dispatch wrappers for adapters or modules that should not depend on typed message-bus details.

Transport-binding metadata rule:

- `transportId`, `bindingKind`, `addressTemplate`, parameter-source mapping, and transport success policy belong to the control-boundary metadata layer, not to command/query/read-model DTO headers.
- Adapters may consume that metadata to generate routes or envelopes, but the metadata should remain descriptive rather than becoming handwritten adapter code in each domain.
- Built-in/core msgbus messages should not assume every transport exists in every build; transport owners should attach their own bindings for those shared operations.
- The stable vocabulary for those fields is defined in [msgbus-transport-bindings.md](./msgbus-transport-bindings.md).

Unified message registration rule:

- Prefer direct registration helpers that call `MessageBus::registerHandler(...)` and capture required owner/service references in the `std::function` fields on `HandlerRegistration`.
- Avoid dedicated `*MessageHandlers` classes when they only forward to existing owner/service methods and do not own real runtime state beyond captured references.

Unified msgbus codec and implementation rule:

- Treat `src/msgbus/` as a narrow transport/runtime seam, not as a generic DTO utility layer.
- Do not use `JsonContractTraits<T>`, `DocumentTraits`, or other trait-based codec patterns for new `src/msgbus/` message contracts, msgbus result DTOs, or other firmware-owned DTOs in that seam.
- Do not use member-owned codec patterns such as static `T::fromJsonObject(...)`, `writeJsonObject(...)`, or `toJsonObject()` for new `src/msgbus/` DTOs.
- Prefer explicit, well-named free codec functions next to the owning msgbus type or boundary code.
- Add only the codec direction that an active caller needs in the same change. If only outbound transport serialization is used, do not also add inbound parsing helpers. If only inbound parsing is used, do not also add outbound serialization helpers.
- Prefer one concrete free function per msgbus endpoint implementation, such as `handlePostSystemRebootMessage(...)`, over generic helper templates such as `dispatchThing(...)` when the helper would only hide straightforward endpoint logic.
- If an implementation helper exists only to share one or two lines of setup or result mapping, prefer keeping that setup local unless the shared code has already become repeated enough to justify a named helper.
- `src/msgbus/system/SystemControlMessages.h` and `src/msgbus/system/SystemControlMessageRegistration.h` are the current known-good example of this split: domain DTOs and codecs live together in the message file, while the registration helper owns the `MessageBus::registerHandler(...)` wiring, payload validation, and result serialization.
- `test/test_a2_system_message_phase_f/test_main.cpp` is the current known-good proof shape for a msgbus domain because it verifies the message ids, typed dispatch, JSON dispatch, validation rejection, and registration-descriptor output together.

Current control-support note:

- `ControlResponseEnvelope` may expose top-level `ok`, `code`, `message`, `correlationId`, `stateVersion`, `catalogGeneration`, and `payloadJson` fields.
- For command rejections discovered before execution, the same envelope may also carry `validationErrors`, which is a transport-facing serialization of command-handler validation results rather than a second command contract.

## What `P1-07` Should Enforce

Completing `P1-07` should mean the following rules are true across the codebase.

### Rules for command DTOs

- A command type represents intent only.
- A command type must not contain transport metadata such as `actor`, `source`, `correlationId`, framing data, or envelope status fields.
- A command type may expose JSON schema metadata, but transport or persistence serialization should live in well-named free functions owned by the boundary rather than on the DTO.
- A command type may depend on value/config DTOs when those values are part of the contract.
- A command type must not depend on `Kernel`, services, dispatcher classes, adapter classes, or module runtime objects.

### Rules for query DTOs

- A query type represents request shape only.
- A query type must stay side-effect free by design.
- A query type may expose JSON schema metadata, but transport or persistence serialization should live in well-named free functions owned by the boundary rather than on the DTO.
- A query type must not include adapter or subsystem implementation details.

### Rules for read models

- A read model represents the client-facing projection of state.
- A read model must include `schemaVersion`.
- A read model must include `stateVersion` where applicable.
- A read model must not expose internal handler/service state that only exists to implement mutation logic.
- A read model should not be reused as the mutable storage structure owned by a subsystem.

### Rules for transport support types

- Envelope DTOs belong to adapter/control-support code, not CQRS contract headers.
- Transport support types may wrap command/query/read-model payloads, but they are not substitutes for them.
- A transport support type may include `correlationId`, `actor`, `kind`, envelope `code`, `payloadJson`, or serialized validation-error details.
- A CQRS contract type must not acquire those fields just because one adapter needs them.

## Recommended Dependency Direction

Use this dependency rule everywhere:

`adapters -> control support / msgbus boundary wrappers -> CQRS contracts -> control integration/runtime`

More precisely:

- adapters may depend on control support and CQRS contract headers,
- control support may depend on CQRS contract metadata,
- msgbus boundary wrappers may depend on CQRS contract metadata and the shared typed message runtime,
- control services or owner-side control integration code may depend on CQRS contract headers,
- CQRS contract headers must not depend on adapters or control services.

If a DTO header needs to include `Kernel`, `ControlDispatcher`, `Serial`, or a service implementation header, the boundary is already being violated.

## Physical Layout Guidance

### Near-term rule

The current `*Contracts.h` pattern is acceptable and does not need a large refactor just to satisfy `P1-07`.

That means this is fine for now:

- `control/contracts/system/SystemControlContracts.h`
- `control/contracts/palette/PaletteControlContracts.h`
- `control/contracts/catalog/ControlCatalogContracts.h`
- other future contract-only headers under `control/contracts/`

### Preferred longer-term layout

If the number of control domains grows, move toward an explicit contracts subtree:

```text
src/control/
  contracts/
    system/
      SystemCommands.h
      SystemQueries.h
      SystemReadModels.h
    palette/
      PaletteCommands.h
      PaletteQueries.h
      PaletteReadModels.h
    module/
      ModuleCatalogQueries.h
      ModuleCatalogReadModels.h
  support/
    ControlEnvelopes.h
    ControlContractDescriptor.h
    ControlSchemaSupport.h
  services/
    SystemControlService.h
  ControlDispatcher.h
  ControlCatalogProvider.h
```

This is a recommendation, not a prerequisite for `P1-07`.

The important part is the boundary, not the rename.

## Current Repo Guidance

Given the current codebase, the practical split should be:

- `src/control/contracts/**`
  - owns commands, queries, read models, catalog descriptors, and per-type schema metadata.
- `src/control/support/ControlSupport.h`
  - owns request/response envelopes, parsing/formatting helpers, transport-facing validation-error serialization, and transport-facing shared support.
- `src/control/services/*Service.*`
  - owns handler execution, handler-local validation orchestration, and mutation/query logic when that logic is not already owned by the authoritative runtime owner.
- authoritative owner classes such as `src/kernel/PaletteCatalogStore.*` and `src/kernel/RenderingManager.*`
  - may own handler execution, handler-local validation orchestration, and control registration directly when they are already the single runtime owner for that state domain.
- `src/control/ControlDispatcher.*` and `src/control/ControlCatalogProvider.*`
  - own contract registration, lookup, and adapter dispatch orchestration.

For example:

- `RebootCommand` and `TurnOffLightsCommand` belong in contracts headers.
- `SystemStateReadModel` belongs in a contracts header.
- `ReplaceOutputsConfigCommand`, `ReplaceSegmentConfigCommand`, `ReplaceRenderStateConfigCommand`, `SetSegmentEnabledCommand`, `SetSegmentPaletteCommand`, `SetSegmentEffectStageCommand`, `SetSegmentEffectStagesCommand`, `RemoveSegmentEffectStageCommand`, `GetOutputQuery`, `GetSegmentDefinitionQuery`, and `GetSegmentStateQuery` belong in rendering contracts headers.
- `GetControlCatalogQuery` and `ControlCatalogReadModel` belong in a contracts header.
- `ControlRequestEnvelope` does not belong in a contracts header for the system domain; it belongs in control support.
- `JsonMessage` decode/encode bindings and the `JsonDocument` dispatcher wrapper do not belong in CQRS contract headers; they belong in control-boundary implementation code.
- `RebootCommandHandler` and `TurnOffLightsCommandHandler` belong in the service layer, not in contract headers.
- Command validation failures belong to command-handler implementation flow, not to transport envelopes or command DTOs.

Terminology rule:

- Keep command/query naming where it clarifies intent and client expectations.
- Do not use command/query naming to justify separate runtime transport stacks once the shared `MessageBus` path is available.
- A command or query contract may be cataloged separately without requiring a command-only or query-only bus implementation.

For rendering specifically:

- output and segment descriptor mutation belongs behind rendering CQRS handlers registered by `RenderingManager` rather than direct adapter access to its mutation methods,
- configured per-segment render intent (`enabled`, embedded `PaletteSourceConfig`, ordered effect stages, and validated stage parameters) belongs behind rendering CQRS handlers as a separate `render-state` contract surface rather than being smuggled through topology DTOs,
- read models such as `OutputsConfigReadModel` and `SegmentConfigReadModel` are projections over manager-owned state, not the mutable store itself,
- `RenderStateConfigReadModel` is the projection for committed render intent and remains separate from the descriptor `segments` read model,
- transport adapters should only see rendering contract ids, schemas, and JSON payloads, not `RenderingManager` implementation details.

## Smells That Mean the Boundary Is Slipping

Treat these as refactor triggers:

- A command/query/read-model type includes transport-only fields.
- A command/query/read-model type assumes that its category implies a dedicated runtime bus or transport lane.
- A read model is reused as the mutable internal storage object for a subsystem.
- A contracts header includes dispatcher, adapter, or service implementation headers.
- A service header starts defining JSON envelope DTOs.
- A second public validator interface appears beside `ICommandHandler` for the same command-side acceptance seam.
- An adapter header starts defining domain command or read-model types because "it only uses them here".
- A read model exposes fields whose only purpose is to help a handler perform mutation.
- A firmware-owned DTO or `src/msgbus/` DTO grows trait-based codecs, member-owned codecs, `ConfigurationManager`-owned typed serialization helpers, or unused reverse-direction codecs that no live caller needs.
- A `src/msgbus/` endpoint implementation is hidden behind a generic helper template or wrapper class instead of a direct free function with the real behavior visible at the call site.

## What This Means for `P1-07`

If `P1-07` is implemented well, it should do two things at once:

1. Enforce serialization and schema metadata for CQRS DTOs.
2. Freeze the boundary between CQRS contract types, transport support types, and control subsystem implementation.

So the success condition for `P1-07` is not just "every DTO can be serialized somehow".

It is also not "put helpers on every DTO".

It is also:

- clients can consume DTOs without knowing control-service internals,
- adapters can wrap CQRS contracts without redefining them,
- handlers can evolve without forcing transport schema churn,
- read models remain projections, not leaked subsystem state,
- serialization stays in explicit, well-named free functions owned by the relevant boundary instead of traits, DTO members, or `ConfigurationManager` typed helper APIs.

## Suggested Review Checklist

When adding a new command/query/read model, review it with these checks:

- Is this type a contract DTO, a transport envelope, or a service/runtime type?
- Does the file location match that role?
- Does the type expose only contract fields?
- Does it include schema metadata where required?
- If serialization is needed, does it live in well-named free functions beside the owning boundary rather than on the DTO itself?
- If it is a read model, does it include `schemaVersion` and `stateVersion`?
- Can adapters consume it without including service headers?
- Can handlers use it without pushing implementation-only fields into the contract?

When adding a new `src/msgbus/` endpoint, also review it with these checks:

- Did I avoid `JsonContractTraits<T>`, `DocumentTraits`, `ConfigurationManager`-owned typed helpers, and member-owned codec patterns for the msgbus DTOs?
- Did I add only the codec direction that the active caller needs?
- Is the endpoint implementation a direct free function rather than a wrapper class or generic helper template?
- If I introduced a helper, is it carrying real repeated domain semantics rather than hiding a few obvious lines?

If all of those are true, the repo is preserving the CQRS boundary correctly.
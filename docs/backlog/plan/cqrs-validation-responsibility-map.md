# CQRS Validation Responsibility Map

## Purpose

This note classifies PicoLED control-path validation into structural, semantic, and policy layers.

It exists to complete `JQ-02` in [../task-lists/04-cqrs-json-simplification-backlog.md](../task-lists/04-cqrs-json-simplification-backlog.md).

The goal is not just to name the layers. The goal is to assign clear ownership so future simplification work can remove duplication without weakening behavior.

## Layer Definitions

### Structural validation

Structural validation answers:

- Is the payload parseable?
- Does the request contain the required envelope fields?
- Does the payload have the right top-level shape and field types?
- Can this request be decoded into the intended command or query contract shape?

Structural validation should not decide whether a request is allowed by domain rules. It only decides whether the request is well-formed enough to be dispatched.

### Semantic validation

Semantic validation answers:

- Does the request make sense for this domain?
- Are ranges, dependencies, ownership rules, and state-dependent invariants satisfied?
- Can the requested mutation/query be meaningfully executed right now?

Semantic validation is business logic. It belongs with the service/handler layer, not with transport parsing.

### Policy validation

Policy validation answers:

- May this source or actor perform this operation?
- Does runtime mode or deployment policy allow this command now?
- Is the request blocked by safety, capability, or authorization rules?

Policy validation is distinct from domain semantics. A command can be structurally valid and semantically valid but still disallowed by source, role, mode, or safety policy.

## Current Ownership Map

### Structural validation currently happens in multiple places

Current locations:

- [../../src/modules/serial_control/SerialControlAdapter.cpp](../../src/modules/serial_control/SerialControlAdapter.cpp)
  - transport JSON parse failure returns `CTL_PARSE_FAILED`
- [../../src/control/support/ControlSupport.h](../../src/control/support/ControlSupport.h)
  - `ControlRequestEnvelope::fromJsonObject(...)` extracts envelope fields and payload
  - `parseControlPayload(...)` reparses payload JSON into a typed contract
- [../../src/control/ControlDispatcher.h](../../src/control/ControlDispatcher.h)
  - `dispatchCommand(...)` and `dispatchQuery(...)` return `CTL_PAYLOAD_INVALID` if typed payload decode fails
- contract headers under [../../src/control/contracts](../../src/control/contracts)
  - `fromJsonObject(...)` methods perform field extraction/defaulting
  - `JsonSchema` metadata exists but is not yet enforced as a single explicit runtime gate

Assessment:

- Structural validation is currently fragmented.
- The adapter owns transport parse validity.
- The dispatcher owns payload-decode validity.
- Contract types themselves own a portion of structural decode logic.
- This is the most duplicated validation layer in the current design.

### Semantic validation currently lives mostly in services and runtime-owned operations

Current locations:

- [../../src/control/services/SystemControlService.cpp](../../src/control/services/SystemControlService.cpp)
  - validates that `ApplySystemStateCommand` contains at least one field
  - validates brightness range
- [../../src/kernel/PaletteCatalogStore.h](../../src/kernel/PaletteCatalogStore.h) and its implementation path
  - palette upsert/remove/reorder success/failure is decided by palette-domain runtime rules
- [../../src/control/services/PaletteControlService.cpp](../../src/control/services/PaletteControlService.cpp)
  - command failures such as `PALETTE_UPSERT_FAILED`, `PALETTE_REMOVE_FAILED`, and `PALETTE_REORDER_FAILED` are surfaced from runtime/business decisions
  - query failures such as `PALETTE_NOT_FOUND` are domain-read failures, not transport failures

Assessment:

- Semantic validation is already closer to the right home than structural validation is.
- The main weakness is not placement; it is that some business failures are expressed directly as execute-time command failures instead of being split cleanly into pre-execution semantic validation vs execution failure.

### Policy validation is mostly modeled but not materially implemented yet

Current locations:

- [../../src/control/CommandBus.h](../../src/control/CommandBus.h)
  - `CommandValidationStage` includes `Policy`
  - validation pipeline order is `Schema -> Semantic -> Policy`
- `CommandContext` already carries `source` and `actor`

Current gaps:

- There are no meaningful policy validators registered in the current control path.
- There is no implemented authorization or safety-policy layer using `ControlSource` or `actor`.

Assessment:

- Policy is a designed extension point, not an active responsibility owner today.
- This means future simplification work should preserve the policy stage concept even if the structural layer is reduced or moved.

## Recommended Ownership After Simplification

### Structural validation owner: adapter edge plus dispatch decode boundary

Recommended responsibilities:

- Adapter edge should own:
  - transport parse validity,
  - envelope field presence and basic envelope shape,
  - request-kind/id presence,
  - request framing constraints.
- Dispatch decode boundary should own:
  - mapping payload JSON into the selected command/query contract shape,
  - request-shape failure codes for a known command/query id,
  - optional schema validation against the chosen contract metadata.

Recommended non-responsibilities:

- Structural validation should not decide business rules such as palette existence, brightness meaning, or runtime readiness.

Practical consequence:

- Structural validation should stop being spread across adapters, DTO defaulting behavior, and handlers at once.
- If PicoLED keeps typed contracts, decoding/schema checks should be centralized in codec/dispatch infrastructure rather than embedded across every DTO body.

### Semantic validation owner: service and domain-runtime layer

Recommended responsibilities:

- command meaning and invariants,
- state-dependent preconditions,
- domain-specific range/dependency rules,
- existence checks where they are logically domain checks rather than routing checks.

Examples:

- `brightness` must be within the supported system-state domain range,
- a palette query for a missing id returns `PALETTE_NOT_FOUND`,
- a palette reorder is rejected when the requested order is invalid for the active catalog.

Practical consequence:

- Simplification should not push these rules back into JSON field-parsing code.
- Even a more JSON-owned command model still needs a clear service/domain semantic layer.

### Policy validation owner: command-bus validation stage with policy-specific validators

Recommended responsibilities:

- source restrictions,
- actor/role restrictions,
- mode/safety gating,
- feature/capability restrictions.

Examples of future use:

- serial-only maintenance command blocked over DDP,
- write command blocked in safe/demo mode,
- privileged command blocked for anonymous actor.

Practical consequence:

- The `Policy` stage in [../../src/control/CommandBus.h](../../src/control/CommandBus.h) should remain even if schema/structural behavior is redesigned.

## Recommended Error-Code Ownership

### Structural layer

Owns codes like:

- `CTL_PARSE_FAILED`
- `CTL_PAYLOAD_INVALID`
- future `CMD_SCHEMA_INVALID` or equivalent typed-decode/schema-failure codes

### Semantic layer

Owns codes like:

- `CMD_SEMANTIC_INVALID`
- `PALETTE_NOT_FOUND`
- `PALETTE_UPSERT_FAILED`
- `PALETTE_REMOVE_FAILED`
- `PALETTE_REORDER_FAILED`

### Policy layer

Should own codes like:

- future `CMD_UNAUTHORIZED`
- future safety/mode restriction codes

## Decision Pressure for the Next Phase

This classification sharpens the next decision:

- If PicoLED keeps typed contracts, structural validation should move into external codecs and dispatch-owned schema checks.
- If PicoLED adopts more JSON-owned command flow, structural validation still belongs at the edge and decode boundary, not inside business handlers.
- In both models, semantic validation should remain service/domain-owned.
- In both models, policy should remain a separate bus-stage concept even if it is not heavily used yet.

## Recommended Follow-on for `JQ-03`

`JQ-03` should evaluate the candidate models against this ownership rule:

1. Structural validation must have one clear primary owner.
2. Semantic validation must stay out of adapter JSON parsing.
3. Policy validation must remain independently composable.
4. Read-model projection stability must not be weakened just to reduce command DTO count.
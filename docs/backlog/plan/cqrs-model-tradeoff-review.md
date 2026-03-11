# CQRS Model Tradeoff Review

## Purpose

This note compares the three candidate control-path models identified in the CQRS simplification backlog:

- current typed contracts with embedded codecs,
- hybrid typed business contracts with external codecs and edge-owned structural validation,
- JSON-owned command flow with less typed decoding.

It exists to complete `JQ-03` in [../task-lists/04-cqrs-json-simplification-backlog.md](../task-lists/04-cqrs-json-simplification-backlog.md).

This review is specific to PicoLED's current architecture, not a generic CQRS style comparison.

## Requirements the Decision Must Preserve

From the current architecture and control-interface docs, the chosen model must preserve all of the following:

1. Transport parity across serial, future HTTP, and future DDP control paths.
2. One shared validation path regardless of ingress interface.
3. Stable, versioned read models for clients and discovery/catalog surfaces.
4. Thin adapters that do not absorb business logic.
5. Deterministic command ordering and source-tagged command context.
6. A future policy/authorization stage distinct from business validation.
7. Firmware-safe ownership and lifetime behavior on embedded targets.
8. Reasonable test ergonomics in native and firmware lanes.

## Candidate A - Current Typed Contracts with Embedded Codecs

### Summary

This is the current repo direction:

- typed command/query/read-model contracts,
- per-type `TypeKey`,
- per-type `JsonSchema`,
- per-type `fromJsonObject(...)` and `toJsonObject()`,
- temporary `JsonDocument` state embedded in DTO bodies.

### Strengths

- Strong typed handler boundaries in the command and query buses.
- Clear contract ids and schema metadata for discovery/catalog surfaces.
- Strong fit for versioned read models.
- Good business-logic test ergonomics because handlers operate on typed values.
- No need to redesign the buses immediately.

### Weaknesses

- Highest DTO boilerplate burden.
- Structural validation is still spread across adapter parsing, DTO decode behavior, dispatcher payload parsing, and validators.
- The envelope model still causes payload reparse cost.
- DTOs carry too many responsibilities: contract shape, codec, schema registry, and temporary serialization storage.
- Simple commands and tiny queries pay almost the same type/codec overhead as richer contracts.

### Assessment Against PicoLED Requirements

- Transport parity: strong.
- Read-model stability: strong.
- Ownership/lifetime safety: acceptable, but noisy due to embedded temporary `JsonDocument` use.
- Test ergonomics: strong for business logic, weaker for transport/structural-path clarity.
- Firmware cost: worst of the three on code repetition and likely template/codegen expansion.

### Bottom Line

Candidate A preserves architecture intent but overpays in boilerplate and duplicate ownership. It is defensible only if the repo decides the compile-time contract shape is worth the current ergonomics and maintenance burden.

## Candidate B - Hybrid Typed Business Contracts with External Codecs

### Summary

Under this model:

- business-layer commands, queries, and read models remain typed,
- structural decoding and schema logic move out of DTO bodies into external codecs or traits,
- adapter/dispatcher infrastructure owns structural validation and decode failure handling,
- services retain semantic validation,
- the bus stays typed at the business boundary.

### Strengths

- Preserves typed handler boundaries where they provide the most value.
- Preserves typed, versioned read models and catalog metadata.
- Directly addresses the main current pain: DTOs owning too many responsibilities.
- Gives structural validation one clearer owner without forcing business logic into JSON field access.
- Creates a cleaner path to future schema enforcement in `P1-07`.
- Keeps policy validation independently composable through the existing bus-stage model.

### Weaknesses

- Does not eliminate typed commands and queries entirely.
- Requires refactoring bus concepts and schema publication helpers.
- Introduces another abstraction layer in the short term: codecs/traits beside contract types.
- Requires discipline to avoid drifting back into half-embedded DTO codecs.

### Assessment Against PicoLED Requirements

- Transport parity: strong.
- Read-model stability: strong.
- Ownership/lifetime safety: stronger than Candidate A because JSON ownership stays closer to the edge and DTOs stop carrying temporary serialization state.
- Test ergonomics: strongest overall balance; service tests stay typed while structural-path tests can target codecs/edge behavior directly.
- Firmware cost: lower than Candidate A and likely safer than Candidate C.

### Bottom Line

Candidate B appears to capture most of the simplification upside without sacrificing the core architectural properties that PicoLED still needs.

## Candidate C - JSON-Owned Command Flow

### Summary

Under this model:

- adapters and dispatch pass owned JSON payloads deeper into the command path,
- command-specific DTOs are reduced or removed for some or most mutations,
- handlers or a JSON-aware command layer operate more directly on JSON payload ownership,
- read models may remain typed or be partially decoupled from command typing.

### Strengths

- Lowest command DTO count.
- Lowest short-term cost for rapidly changing command shapes.
- Potentially simpler adapter-to-dispatch plumbing if the system stops reparsing payloads into many bespoke types.
- Makes it easier to support patch-like or sparse command payloads without a bespoke type for each one.

### Weaknesses

- Weakens typed handler boundaries.
- Risks pushing structural and semantic validation back together in handler logic.
- Pushes JSON ownership and lifetime concerns deeper into the core control plane.
- Makes the bus feel less coherent because the command bus becomes effectively a dynamic dispatch layer over JSON rather than typed intent messages.
- Makes future policy and schema composition less elegant if commands are mostly dynamic while queries/read models remain typed.
- Likely worsens business-logic test readability.

### Assessment Against PicoLED Requirements

- Transport parity: potentially good, but only if JSON semantics remain rigorously normalized at the edge.
- Read-model stability: acceptable only if read models remain typed/versioned; weak if the dynamic model spreads there too.
- Ownership/lifetime safety: weakest of the three because ArduinoJson concerns travel deeper.
- Test ergonomics: weaker for domain tests; stronger only for transport-level tests.
- Firmware cost: lower DTO count, but unclear net win once additional JSON field-walking and safety checks are added.

### Bottom Line

Candidate C is attractive as a reaction to boilerplate, but it solves the symptom more directly than the architectural cause. It should be prototyped for one small command family, but it is not currently the best default choice for the whole control plane.

## Comparison Matrix

| Criterion | Candidate A: Typed + Embedded Codecs | Candidate B: Hybrid Typed Core + External Codecs | Candidate C: JSON-Owned Command Flow |
|---|---|---|---|
| Transport parity | Strong | Strong | Medium-strong |
| Read-model stability | Strong | Strong | Medium unless read models stay typed |
| Structural validation ownership | Weak | Strong | Medium |
| Semantic validation clarity | Strong | Strong | Medium-weak |
| Policy-stage compatibility | Strong | Strong | Medium |
| JSON ownership safety | Medium | Strong | Weakest |
| Business test ergonomics | Strong | Strong | Weakest |
| Boilerplate reduction | Weak | Strong | Strongest |
| Migration risk | Lowest | Medium | Highest |
| Overall fit for PicoLED | Medium | Strongest | Medium-weak |

## Recommended Outcome for the Next Decision Step

The strongest current recommendation is:

- do not keep the current embedded-codec model as the long-term shape,
- do not adopt JSON-owned command flow as the default architecture yet,
- use the hybrid typed-core plus external-codec model as the leading candidate for `JQ-04`.

In other words:

- typed read models should remain,
- typed business commands and queries should remain unless a specific command family proves not worth it,
- DTO bodies should stop owning schema, parsing, serialization storage, and other codec responsibilities directly,
- structural validation should move to edge/dispatch-owned codec infrastructure.

## What the Hybrid Recommendation Actually Means

If PicoLED adopts the hybrid model, the practical consequences are:

1. Contract structs become closer to plain contract data and type identity.
2. JSON schema publication moves to contract traits/codecs rather than living in every DTO body.
3. Structural decode/validation becomes an adapter/dispatcher responsibility.
4. Semantic validation remains in services and domain runtime code.
5. Policy validation remains a separate bus-stage concept.
6. JSON ownership stays near the transport edge rather than becoming a pervasive business-layer dependency.

## Rejected Positions for Now

### Rejected as a default: stay fully embedded

Reason:

- It leaves the main duplication problem in place and does not materially simplify validation ownership.

### Rejected as a default: go full JSON-owned command flow

Reason:

- It weakens handler boundaries and pushes JSON concerns too deep before the repo has evidence that the simplification win outweighs the architectural loss.

## Recommended Next Steps for `JQ-04`

`JQ-04` should record the following tentative decision unless a prototype disproves it:

1. Adopt the hybrid model as the target architecture.
2. Keep typed read models as non-negotiable.
3. Keep typed business contracts by default.
4. Allow narrowly scoped JSON-owned exceptions only if a prototype shows clear benefit.
5. Prototype codec externalization and JSON-owned command flow on the `system.state` family before wider rollout.
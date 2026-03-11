# CQRS `P1-07` Architecture Decision

## Decision

For PicoLED `P1-07`, adopt a hybrid CQRS contract model:

- keep typed business-layer commands, queries, and read models,
- keep typed, versioned read models as a hard requirement,
- move JSON schema publication and JSON decode/encode responsibilities out of DTO bodies over time,
- keep structural validation at the adapter edge and dispatch decode boundary,
- keep semantic validation in services and domain runtime code,
- keep policy validation as a separate bus-stage concept,
- do not adopt JSON-owned command flow as the default architecture.

This decision is based on:

- [cqrs-json-control-path-audit.md](cqrs-json-control-path-audit.md)
- [cqrs-validation-responsibility-map.md](cqrs-validation-responsibility-map.md)
- [cqrs-model-tradeoff-review.md](cqrs-model-tradeoff-review.md)

## Why This Decision Was Chosen

The current pain is real:

- too many DTO-like types,
- too much repeated JSON/schema boilerplate,
- duplicate structural parsing responsibility,
- reparsing of payload JSON inside the dispatcher path.

However, the review shows that the root problem is not simply that PicoLED uses typed contracts.

The root problem is that PicoLED's current contract types also act as:

- schema carriers,
- codec implementations,
- temporary serialization containers,
- part of the structural-validation layer.

The hybrid model removes the most expensive part of that coupling while preserving the parts that still fit the architecture well:

- typed handler boundaries,
- stable read-model projections,
- transport parity,
- future policy-stage extensibility.

## What `P1-07` Now Means

`P1-07` should no longer be interpreted as:

- "every contract DTO must embed JSON methods and schema strings directly in the type body".

Instead, `P1-07` should mean:

1. Commands, queries, and read models remain explicit contract types.
2. Read models remain versioned and transport-agnostic.
3. Schema publication remains available per contract.
4. Structural validation has a clear owner rather than being split across adapters, DTO bodies, and handlers.
5. CQRS contracts remain separated from transport envelopes and service/runtime internals.

## Explicitly Rejected Defaults

### Rejected default: keep the current embedded-codec model

Reason:

- It preserves too much boilerplate and leaves validation ownership fragmented.

### Rejected default: move to JSON-owned command flow everywhere

Reason:

- It would push ArduinoJson ownership too deep into the control plane,
- weaken typed handler boundaries,
- and risk collapsing structural and semantic validation back together.

That model may still be used as a narrowly scoped exception in the future, but only if a prototype proves a clear advantage for a specific command family.

## Guardrails for Future Work

The following rules apply until a later decision explicitly changes them.

### 1. Read models stay typed

Read models must continue to provide:

- explicit field shape,
- `schemaVersion`,
- `stateVersion` where applicable,
- stable transport-agnostic meaning.

### 2. Business handlers stay typed by default

Command and query handlers should continue to receive typed inputs by default.

If a command family is considered for a JSON-owned exception, that should be justified by a prototype and measured against:

- boilerplate reduction,
- transport parity,
- handler readability,
- ownership/lifetime safety,
- validation clarity.

### 3. Structural validation moves outward

Structural validation should converge toward:

- adapter-owned transport parsing and envelope checks,
- dispatch/codec-owned payload decode and schema checks.

Handlers and services should not become the home for low-level JSON shape validation.

### 4. Semantic validation stays in services/domain logic

Range checks, dependency checks, existence checks, and state-dependent rules remain business validation concerns unless they are purely payload-shape concerns.

### 5. Policy remains a distinct stage

Even though policy validation is lightly used today, the control path should continue to preserve a distinct policy stage for future source/actor/mode restrictions.

## Immediate Implementation Implications

The next implementation steps should assume:

1. The target architecture is typed contracts plus external codecs/traits.
2. The first prototype family is `system.state`.
3. The repo should compare:
   - current embedded DTO codec behavior,
   - external codec behavior,
   - one JSON-owned command exception path.
4. No broad repo-wide rewrite should happen before those prototypes are measured.

## Success Criteria for the Chosen Direction

This decision is considered successful if follow-on work achieves all of the following:

- less per-contract JSON/schema boilerplate,
- one clearer owner for structural validation,
- no regression in serial/HTTP/DDP parity expectations,
- no weakening of typed read-model stability,
- no accidental leakage of transport fields into CQRS contracts,
- no migration of business validation into ad hoc JSON field-walking code.
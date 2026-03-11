# PicoLED CQRS and JSON Simplification Backlog

Purpose: seriously evaluate whether PicoLED should keep the current typed CQRS contract model, move to a hybrid typed-core plus external codec model, or allow more direct JSON ownership through the control path to reduce DTO and validation overhead.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency or decision
- `deferred`: intentionally postponed

## Current Audit Summary

The current control path has real advantages, but it is carrying more machinery than originally expected:

- The command and query buses are strongly typed and currently assume contract types satisfy `TypeKey`, JSON schema metadata, and JSON serialization helpers.
- Command, query, and read-model DTOs currently own a mix of responsibilities: contract fields, schema strings, parsing, serialization, and temporary `JsonDocument` storage.
- Adapter flow currently parses transport JSON into `ControlRequestEnvelope`, then often reparses payload JSON into a typed CQRS contract before business logic runs.
- Structural validation and semantic validation are conceptually separated, but the repo still pays for both a schema-centric contract layer and bespoke validation code in handlers/services.
- Read models appear to justify typed/versioned contracts more strongly than commands and simple queries do.
- The biggest pain is not just “too many DTOs”; it is that the DTOs are also acting as schema carriers, codecs, and contract metadata registries.

Evaluation rule for this backlog:

- Do not assume the answer is “more JSON everywhere” or “keep everything typed”.
- Compare three models explicitly:
  - current typed contracts with embedded codecs,
  - hybrid typed business contracts with external codecs/edge validation,
  - JSON-owned command flow with less typed decoding.

Non-goals for this backlog:

- Do not rewrite the entire control plane before the decision is made.
- Do not break transport parity between serial, future HTTP, and future DDP adapters.
- Do not remove versioned read-model contracts unless a replacement preserves stable projection semantics.
- Do not mix business validation and structural validation more than they already are just to reduce line count.

## Phase A - Audit and Decision Framing

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JQ-01 | doing | Inventory current DTO, schema, and validation overhead in the control path | none | One document identifies where DTO boilerplate, payload reparsing, and duplicated validation live today |
| JQ-02 | todo | Classify validation responsibilities into structural, semantic, and policy layers | JQ-01 | The repo has a concrete map of which validation should live at adapter edge, dispatcher layer, or service layer |
| JQ-03 | todo | Compare typed-contract, hybrid-codec, and JSON-owned command models against current requirements | JQ-01, JQ-02 | A written tradeoff review covers transport parity, read-model stability, ownership/lifetime safety, test ergonomics, and firmware cost |
| JQ-04 | todo | Record the architecture decision for `P1-07` follow-on work | JQ-03 | One chosen direction is documented with explicit rejected alternatives and migration guardrails |

## Phase B - Low-Risk Prototypes

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JQ-05 | todo | Prototype external contract codecs for the `system.state` command/query/read-model family | JQ-04 | The prototype removes embedded JSON methods from one representative contract family without changing behavior |
| JQ-06 | todo | Prototype edge-owned structural validation before command/query dispatch | JQ-02, JQ-04 | One adapter/dispatcher path performs payload shape validation before business handlers run |
| JQ-07 | todo | Prototype a JSON-owned command execution path for one representative command | JQ-04 | One command can flow from adapter to handler without a bespoke DTO, and the tradeoffs are documented |
| JQ-08 | todo | Measure code size, memory behavior, and test ergonomics across prototype approaches | JQ-05, JQ-06, JQ-07 | The decision is backed by concrete repo-local evidence rather than intuition |

## Phase C - Targeted Simplification Rollout

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JQ-09 | todo | If hybrid wins, extract JSON schema/codec responsibilities out of control DTO bodies | JQ-08 | Contracts no longer own parsing/serialization storage, and adapters/dispatch continue to work |
| JQ-10 | todo | If JSON-owned command flow wins, redesign command dispatch around owned JSON payloads and typed read models | JQ-08 | Command flow can operate on JSON ownership safely while read-model/version contracts remain explicit |
| JQ-11 | todo | Collapse duplicated structural validation paths after the chosen model lands | JQ-09, JQ-10 | Structural validation logic has one primary home instead of being spread across DTOs and handlers |
| JQ-12 | todo | Preserve or improve serial parity and control catalog behavior under the simplified model | JQ-09, JQ-10, JQ-11 | Serial control, dispatcher catalog metadata, and direct bus execution still agree on supported contract behavior |

## Phase D - Documentation and Completion Gates

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| JQ-13 | todo | Update `cqrs-contract-boundaries.md` to reflect the chosen simplification model | JQ-04, JQ-09, JQ-10 | Boundary guidance matches the architecture actually used in code |
| JQ-14 | todo | Update execution backlog references to replace the old assumptions behind `P1-07` | JQ-04 | `P1-07` and related work items point at the chosen model instead of the superseded assumptions |
| JQ-15 | todo | Add native tests that lock in the chosen control-path ownership and validation behavior | JQ-11, JQ-12 | Regression tests fail if the control path drifts back into the rejected model or reintroduces duplicate structural parsing |

## Recommended Execution Order

1. Finish the current-state audit before changing bus or DTO code.
2. Decide whether read models remain typed before reconsidering command payload ownership.
3. Prototype the hybrid path and the JSON-owned path on one small command family instead of arguing in the abstract.
4. Use measurements from native tests and firmware builds before expanding any simplification across all control domains.
5. Update boundary docs only after the code direction is chosen.

## Exit Criteria

This backlog is complete when:

- PicoLED has a documented decision on how far JSON ownership should travel through the control plane.
- The control path no longer pays for unnecessary DTO/schema/validation duplication.
- Structural validation has one clear owner.
- Business validation remains explicit and testable.
- Read-model stability, transport parity, and catalog/discovery behavior remain intact under the simplified design.
# PicoLED CommandBus and QueryBus Unification Backlog

Purpose: consolidate the duplicated command/query bus infrastructure behind one shared typed-dispatch core while preserving the distinct CQRS-facing semantics of `CommandBus` and `QueryBus`.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: proposed.

The repo currently has two buses that are functionally equivalent in their registry and dispatch shape, but still maintain separate implementations:

- `CommandBus` and `QueryBus` both register handlers by `TypeKey`, reject duplicate registrations, unregister by owner, enumerate owner registrations, and dispatch through a typed handler interface.
- Both buses normalize caller-visible success results by restoring the active `correlationId` and filling default success `code` and `message` values when handlers leave them blank.
- `QueryContext` is already an alias of `CommandContext`, which means the runtime invocation context is effectively shared today.
- `QueryBus` currently depends on `CommandBus.h` for common concepts and helpers such as `HasBusTypeKey`, `IsCommandContract`, `busTypeKey()`, `ControlSource`, and `CommandContext`.
- `CommandBus` adds command-specific behavior on top of the shared shape: validation-failure transport via `std::expected`, collapse back to outward `CommandResult`, correlation-id allocation convenience overloads, and execution observation.
- `QueryBus` adds query-specific behavior on top of the shared shape: `QueryResult<TResponse>` and `SimpleQueryHandler` for read-only reference-backed snapshots.

The design is coherent, but the duplicated registry and dispatch plumbing now obscures the fact that both buses are the same infrastructure with different edge semantics.

## Current Audit Summary

The current divergence is smaller than the code layout suggests:

- `CommandBus` stores `std::vector<CommandRegistration>` and `QueryBus` stores `std::vector<QueryRegistration>`, but the registration payloads are structurally identical: `typeKey`, `owner`, and `handler`.
- Both buses implement the same owner-lifecycle behavior with separate `findRegistration()`, `unregisterOwner()`, `registeredTypeKeysForOwner()`, and `handlerCount()` code paths.
- Both buses dispatch by static-casting a stored base handler pointer back to the typed handler interface after type-key lookup.
- Both buses rely on `TType::TypeKey` and the same contract constraints for typed dispatch, but the shared concept is named `IsCommandContract` even when used for queries.
- The query side already imports command-side infrastructure directly, which is a layering smell even though the underlying functionality is legitimately shared.
- `CommandBus` has a second execution surface, `executeDetailed()`, because command dispatch needs to preserve validation failures separately from outward compatibility-oriented results.
- `QueryBus` does not currently have an equivalent detailed path because it does not have a parallel validation-error channel or observation path.
- The native command and query tests both prove the same registration lifecycle rules independently, which is good coverage but also evidence of repeated infrastructure.

The goal should be to unify the repeated infrastructure, not to pretend commands and queries are identical at the API boundary.

## Target Design Direction

The target architecture should be:

- Keep `CommandBus` and `QueryBus` as distinct public types.
- Extract one shared internal registry and typed-dispatch helper for owner registration, type-key lookup, owner cleanup, and deterministic registration listing.
- Move shared type-key and request-contract helpers behind neutral naming so the query path does not depend on command-named concepts for its core mechanics.
- Centralize any shared context construction logic for `source`, `correlationId`, `timestampMs`, and `actor` generation so future bus convenience overloads do not duplicate that logic.
- Preserve command-only behavior as command-only extensions: expected-based validation failures, validation collapse, and execution observation.
- Preserve query-only behavior as query-only extensions: response-wrapping helpers and reference-backed simple handlers.
- Prefer a small compositional shared helper over a generic "mega-bus" template that makes the command and query seams harder to read.

Recommended naming direction for neutral shared helpers:

- Keep `HasBusTypeKey` unless a clearer shared name emerges.
- Replace command-centric request constraints with a shared concept such as `IsBusRequestContract` or `IsControlRequestContract`.
- Keep `CommandContext` and `QueryContext` aliases only if the shared context type has a neutral home and the aliases remain useful at the API edge.

Recommended unification boundary:

- Shared: handler registry storage, duplicate-registration checks, owner-based lifecycle operations, type-key lookup, and any equivalent result-normalization helpers.
- Command-only: `CommandValidationResult`, `CommandExecutionResult`, `collapseValidationFailures()`, `executeDetailed()`, and execution-observer hooks.
- Query-only: `QueryResult<TResponse>`, `SimpleQueryHandler`, and any query-specific response helpers.

## Non-Goals

- Do not collapse `CommandBus` and `QueryBus` into one public runtime type.
- Do not force query execution into a command-style validation or `std::expected` error channel.
- Do not erase the distinction between mutating command flows and side-effect-free query flows.
- Do not require query handlers to emit observer events just because command execution currently can.
- Do not couple this work to transport-adapter redesign, web UI work, or control-catalog restructuring.
- Do not introduce a highly abstract template stack if a smaller shared registry/helper layer achieves the same result with less complexity.

## Proposed Internal Shape

The exact implementation can stay flexible, but the intended direction should look like this:

```cpp
template <typename THandlerBase>
struct OwnedBusRegistration
{
    std::string_view typeKey;
    std::string_view owner;
    THandlerBase* handler = nullptr;
};

template <typename THandlerBase>
class OwnedBusRegistry
{
  public:
    bool registerHandler(std::string_view typeKey, std::string_view owner, THandlerBase& handler);
    void unregisterOwner(std::string_view owner);
    std::vector<std::string> registeredTypeKeysForOwner(std::string_view owner) const;
    std::size_t handlerCount() const;

    THandlerBase* find(std::string_view typeKey);
    const THandlerBase* find(std::string_view typeKey) const;
};
```

With that shape:

- `CommandBus` composes the shared registry and layers command-only execution semantics on top.
- `QueryBus` composes the same registry and layers query-only response semantics on top.
- Shared context-factory helpers, if needed, should be separate utilities rather than extra template parameters pushed through the registry itself.

## Migration Strategy

The migration should stay incremental and keep the public CQRS surfaces readable throughout.

1. Introduce shared neutral helpers and names first, without changing public command/query behavior.
2. Extract registry ownership and lookup logic into one shared helper while preserving the current public bus method names.
3. Move any truly equivalent result-normalization or context-construction code behind shared helpers.
4. Leave command-only and query-only behavior in their respective buses rather than forcing parity where no real shared requirement exists.
5. Update tests and docs only after the implementation seam is real.

This keeps the refactor focused on the root cause: duplicated bus infrastructure, not a mistaken assumption that commands and queries should become the same abstraction.

## Backlog Phases

## Phase A - Define The Shared Boundary

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-01 | todo | Audit and document which bus behaviors are truly shared versus intentionally command-only or query-only | none | The repo has one agreed boundary note identifying the common registry/dispatch responsibilities and the asymmetries that must remain |
| CQBUS-02 | todo | Introduce neutral shared naming for request-contract and context helpers used by both buses | CQBUS-01 | Query-side infrastructure no longer depends on command-centric names for its foundational concepts |
| CQBUS-03 | todo | Decide whether query dispatch gains a convenience overload that builds context from `ControlSource` and `actor`, or explicitly document why it should remain context-only | CQBUS-01, CQBUS-02 | The public surface asymmetry is either removed for a concrete reason or retained intentionally with documentation and tests |

## Phase B - Extract Shared Registry Infrastructure

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-04 | todo | Extract shared owner/type-key registration storage and lookup helpers used by both buses | CQBUS-01 | The repeated registration structs and lookup loops no longer exist independently in both bus headers |
| CQBUS-05 | todo | Move `unregisterOwner()`, `registeredTypeKeysForOwner()`, and `handlerCount()` onto the shared helper | CQBUS-04 | Both buses preserve identical owner-lifecycle behavior through one implementation seam |
| CQBUS-06 | todo | Keep `ICommandHandler` and `IQueryHandler` as thin public CQRS seams over the shared registry core | CQBUS-04, CQBUS-05 | The shared implementation does not leak a generic public bus type into module or adapter-facing code |

## Phase C - Align Shared Dispatch Mechanics Without Erasing Semantics

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-07 | todo | Extract shared context-construction helpers for correlation-id, timestamp, source, and actor population where that logic is actually shared | CQBUS-02 | Any auto-generated invocation context behavior lives behind one shared helper rather than bus-local duplication |
| CQBUS-08 | todo | Extract shared post-handler normalization helpers for correlation-id and default success code/message where command and query behavior is equivalent | CQBUS-04, CQBUS-07 | Duplicate result-normalization logic is removed without changing outward command or query results |
| CQBUS-09 | todo | Preserve command-only detailed execution, validation collapse, and execution observation as extensions around the shared core | CQBUS-06, CQBUS-08 | `CommandBus` retains `executeDetailed()`, validation-failure handling, and observer behavior without pushing command semantics into `QueryBus` |
| CQBUS-10 | todo | Preserve query-only response wrapping and `SimpleQueryHandler` ergonomics while moving shared dispatch mechanics underneath | CQBUS-06, CQBUS-08 | `QueryBus` remains lightweight and read-model focused after the shared-core extraction |

## Phase D - Rebuild Tests Around The Shared Core

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-11 | todo | Add or refresh lifecycle tests that prove duplicate-registration rejection, owner cleanup, and type-key listing stay aligned across both buses | CQBUS-05 | The two bus suites fail if shared lifecycle behavior diverges unintentionally |
| CQBUS-12 | todo | Update command and query tests to prove their preserved asymmetric behavior after the infrastructure unification | CQBUS-09, CQBUS-10 | Command tests still prove validation and observer behavior; query tests still prove read-model response semantics and non-mutating execution |
| CQBUS-13 | todo | Add regression coverage for the intended include and layering boundary so the query path no longer depends directly on command-only headers or symbols | CQBUS-02, CQBUS-10 | The compile-time seam reflects a neutral shared infrastructure layer rather than command-owned query dependencies |

## Phase E - Documentation And Ownership Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CQBUS-14 | todo | Update `08-control-interfaces.md` to describe distinct command/query surfaces over shared bus infrastructure | CQBUS-09, CQBUS-10 | The control-interfaces doc explains what is shared and what remains intentionally different between command and query flows |
| CQBUS-15 | todo | Update `app-state-ownership.md` to reflect the ownership and lifecycle of any shared bus registry/helper state | CQBUS-05, CQBUS-07 | The state-ownership doc makes it clear whether shared infrastructure remains transitively owned by each bus or becomes an explicit common owner concern |
| CQBUS-16 | todo | Update `cqrs-contract-boundaries.md` so neutral shared bus terminology does not imply that queries are command-special cases | CQBUS-02, CQBUS-14 | The CQRS boundary doc uses shared terminology for common bus mechanics while preserving distinct command and query semantics |

## Verification Gates

- Native command-bus and query-bus tests remain green after each extraction step.
- There is no duplicated owner/type-key registration storage implementation left in both bus headers once the refactor is complete.
- Query infrastructure no longer depends directly on command-owned helper names or command-only headers beyond the intentionally shared neutral layer.
- `CommandBus` retains current outward behavior for validation collapse, `executeDetailed()`, and execution observation.
- `QueryBus` retains current outward behavior for read-model responses, unknown-query failure mapping, and `SimpleQueryHandler` reference semantics.
- If query convenience overloads are added, correlation-id and timestamp generation are deterministic and covered by tests.
- The shared implementation remains small enough that module and adapter authors still read `CommandBus` and `QueryBus` as separate CQRS seams rather than one obscured generic framework.

## Exit Criteria

This backlog is complete when:

- `CommandBus` and `QueryBus` remain distinct public CQRS surfaces.
- Shared registry and dispatch infrastructure is implemented once rather than duplicated across both buses.
- Common type-key, request-contract, and context helpers use neutral shared terminology.
- Command-only and query-only semantics remain explicit and test-covered.
- Ownership and CQRS boundary docs describe the implemented shared-core design accurately.

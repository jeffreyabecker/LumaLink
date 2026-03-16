# PicoLED CommandBus Handler Consolidation Backlog

Purpose: consolidate the command-side bus contract so command handlers own both validation and execution through one `ICommandHandler` interface whose `execute()` method returns `std::expected<CommandResult, std::vector<CommandValidationResult>>`, removing the separate `ICommandValidator` registration path while preserving staged validation semantics and current transport-facing command results.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: implemented.

The repo now uses a single command-side handler seam in `CommandBus`:

- `ICommandHandler<TCommand>` is the only public command-side handler interface.
- `ICommandHandler<TCommand>::execute()` returns `std::expected<CommandResult, std::vector<CommandValidationResult>>`.
- `CommandBus` no longer owns a validator registry or validator registration API.
- `CommandBus::execute()` still collapses validation failures back into the outward `CommandResult` shape for compatibility-oriented callers.
- `CommandBus::executeDetailed()` exposes the full expected-based command result for dispatcher and adapter-facing code.
- `ControlResponseEnvelope` now carries the full `validationErrors` vector while still promoting the first failure to top-level `code` and `message` fields.
- Native command-bus and adapter-parity coverage was updated to exercise the consolidated path.

## Current Audit Summary

The current command-side control path splits one logical responsibility across two interfaces and two registration paths:

- `CommandBus` owns one handler registry plus a second validator registry keyed by command type and `CommandValidationStage`.
- `ICommandHandler<T>` returns `CommandResult`, while `ICommandValidator<T>` returns one `CommandValidationResult` at a time.
- `CommandBus::execute()` runs validators in stage order (`Schema`, `Semantic`, `Policy`), stops at the first failing validator result, then either returns a mapped failure `CommandResult` or calls the handler.
- `SystemControlService` is the clearest in-tree example of the split seam: `RebootCommandHandler` and `TurnOffLightsCommandHandler` implement both interfaces, and registration requires both `registerHandler()` and `registerValidator()` calls.
- The native `test_a2_command_bus` suite encodes the current behavior directly with separate validator objects and assertions about stage ordering and short-circuiting.
- Most other in-tree command handlers do not use separate validators today, which means the split interface adds infrastructure cost even where handlers already own the relevant precondition knowledge.
- The repo standard for this API shape is the project compatibility header `expected.hpp`, not direct `<expected>` usage, even though the public contract should still be expressed as `std::expected`.

The current design is workable, but it makes command ownership less explicit than it should be. Validation and execution are both command-side application logic, and the bus-level split introduces extra types, extra registration calls, and duplicated migration surface when handlers evolve.

## Target Design Direction

The target command-side seam should be:

- One public command interface: `ICommandHandler<TCommand>`.
- One command execution return type: `std::expected<CommandResult, std::vector<CommandValidationResult>>`.
- `unexpected(...)` is reserved for validation or precondition failures discovered before the command is accepted for execution.
- `CommandResult` continues to represent execution outcomes, including domain-level failures that occur after validation has passed.
- `CommandBus` continues to own dispatch, correlation ids, and execution observation.
- Separate validator registration is removed from the bus once all in-tree handlers are migrated.

Recommended validation semantics for the `std::vector<CommandValidationResult>` error channel:

- Preserve current stage ordering: `Schema` before `Semantic` before `Policy`.
- Allow a handler to accumulate multiple failures within the first failing stage.
- Do not continue into later stages after an earlier stage has produced failures.
- Require every returned validation entry to have `ok == false` and a stable machine-readable `code`.

Recommended bus compatibility semantics during the migration:

- `CommandBus::execute()` may continue returning `CommandResult` initially so adapters and existing tests do not all need to change in the first step.
- When a handler returns `unexpected(validationFailures)`, `CommandBus` should collapse that vector into the existing outward `CommandResult` failure shape.
- The collapsed result should preserve the current correlation-id behavior and use the first validation entry as the primary outward `code` and `message` when present.
- Dispatcher and adapter-facing code may use a detailed command execution path and preserve the full validation vector in transport response envelopes while keeping the compatibility collapse behavior available for legacy callers.

## Non-Goals

- Do not redesign the query-side bus as part of this work.
- Do not move transport adapters or `ControlDispatcher` toward a second parallel validation abstraction.
- Do not remove `CommandValidationStage` unless the replacement staged semantics are implemented and covered by tests.
- Do not force every handler to report multiple validation failures; a single-entry vector is valid.
- Do not couple this work to web UI implementation or to transport-envelope redesign.
- Do not change command DTO ownership rules in `control/contracts`; this is a command execution seam refactor, not a contract relocation project.

## Proposed API Shape

The exact helper aliases can be adjusted during implementation, but the intended direction should look like this:

```cpp
#include "expected.hpp"

template <typename TCommand>
    requires IsCommandContract<TCommand>
class ICommandHandler : public ICommandHandlerBase
{
  public:
    virtual std::expected<CommandResult, std::vector<CommandValidationResult>> execute(
        const TCommand& command, const CommandContext& context) = 0;
};
```

Handlers may still keep private helper methods such as:

- `validateSchema(...)`
- `validateSemantic(...)`
- `validatePolicy(...)`
- `collectValidationFailures(...)`

What changes is that those helpers stop being bus-registered interfaces. The handler becomes the one authoritative command-side seam.

## Migration Strategy

The migration should be incremental so the command adapters and the current tests do not need a flag day.

1. Introduce the expected-based handler return type and the bus-side collapse helper first.
2. Migrate the small in-tree dual-interface handlers (`SystemControlService`) to prove the pattern.
3. Migrate the command-bus tests away from separate validator registration and toward staged handler-local validation behavior.
4. Remove `registerValidator()`, `ICommandValidator`, validator registries, and related plumbing after all in-tree usage is gone.
5. Update control-plane docs once the implementation seam is real rather than speculative.

This keeps the refactor focused on the root cause: command validation and command execution are part of one command acceptance pipeline and should be owned together.

## Backlog Phases

## Phase A - Lock The Contract And Failure Semantics

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CBUS-01 | done | Define the expected-based command handler result alias and include strategy around `expected.hpp` | none | The repo has one agreed command-side API shape for `std::expected<CommandResult, std::vector<CommandValidationResult>>` that follows project compatibility-header rules |
| CBUS-02 | done | Specify how staged validation maps into the returned validation vector | CBUS-01 | The implementation plan states whether failures accumulate within one stage, how ordering is preserved, and when later stages stop running |
| CBUS-03 | done | Specify how `CommandBus::execute()` collapses validation vectors back into outward `CommandResult` failures during migration | CBUS-01, CBUS-02 | Correlation-id, primary error-code, and primary error-message mapping rules are documented and agreed before code churn starts |

## Phase B - Refactor The CommandBus Core

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CBUS-04 | done | Change `ICommandHandler` to return the expected-based command execution result | CBUS-01 | Command handlers compile against the new contract and the expected type is available through the project compatibility header |
| CBUS-05 | done | Add a bus-side helper that converts handler validation failures into the current outward `CommandResult` failure shape | CBUS-03, CBUS-04 | `CommandBus::execute()` can preserve existing caller-visible failure behavior while consuming expected-based handler results |
| CBUS-06 | done | Remove validator registry plumbing from `CommandBus` behind the migrated handler contract | CBUS-04, CBUS-05 | `CommandBus` no longer stores `CommandValidatorRegistration` entries or runs a separate `validate()` pass before handler execution |
| CBUS-07 | done | Remove `ICommandValidatorBase`, `ICommandValidator`, and `registerValidator()` from the public command-bus API | CBUS-06 | There is only one public command-side registration path and no in-tree code depends on validator registration |

## Phase C - Migrate In-Tree Handlers And Services

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CBUS-08 | done | Migrate `RebootCommandHandler` and `TurnOffLightsCommandHandler` to the consolidated handler contract | CBUS-04, CBUS-05 | The system control handlers stop inheriting from `ICommandValidator` and return validation failures through `unexpected(...)` when appropriate |
| CBUS-09 | done | Collapse `SystemControlService` registration to handler-only command registration | CBUS-07, CBUS-08 | `registerHandlers()` for the system service no longer performs paired handler and validator registration calls |
| CBUS-10 | done | Audit remaining command handlers for local validation helpers or newly justified shared validation utilities | CBUS-08 | In-tree command handlers use either direct handler-local validation or one explicitly justified shared helper, not bus-registered validator types |

## Phase D - Rebuild Tests Around The New Seam

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CBUS-11 | done | Rewrite `test_a2_command_bus` to model staged validation through consolidated handlers instead of separate validator objects | CBUS-05, CBUS-07 | Native command-bus tests still prove stage ordering, short-circuit behavior, and execution gating without `registerValidator()` |
| CBUS-12 | done | Update adapter parity scaffold tests to register command handlers once and keep parity assertions intact | CBUS-09, CBUS-11 | `test_a5_adapter_parity_scaffold` no longer depends on validator registration and still verifies transport-facing command parity scaffolding |
| CBUS-13 | done | Add coverage for multiple validation failures returned in one vector and the bus collapse behavior for outward results | CBUS-05, CBUS-11 | Tests prove the chosen aggregation semantics, outward error-code selection, and correlation-id preservation |

## Phase E - Documentation And Follow-On Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CBUS-14 | done | Update `08-control-interfaces.md` to describe the unified command acceptance path instead of separate bus-level validator registration | CBUS-07, CBUS-11 | The control-interfaces doc describes one command-side validation and execution seam across transports |
| CBUS-15 | done | Update `cqrs-contract-boundaries.md` so command handlers clearly own validation orchestration as part of command execution | CBUS-07, CBUS-11 | The CQRS boundary doc reflects that validation remains command-side application logic but no longer lives in a separate bus-registered interface |
| CBUS-16 | done | Review dependent backlog items that mention duplicate command validate or execute flow and align them to the implemented seam | CBUS-11 | Existing backlog notes such as hardware-manager command-intake work no longer describe an outdated validator-registration design |

## Verification Gates

- Native command-bus tests remain green after each migration step.
- There is no remaining in-tree use of `ICommandValidator` or `registerValidator()` once the refactor is complete.
- Validation stage ordering remains deterministic and covered by tests.
- Handler execution still does not run when validation failures are returned.
- Correlation ids, primary outward error codes, and primary outward error messages remain stable for existing callers while the bus API still returns `CommandResult`.
- Dispatcher and adapter-facing command responses preserve the full validation vector for rejected commands.
- The command-side refactor does not introduce transport-specific validation forks in HTTP, serial, or DDP control paths.

## Exit Criteria

This backlog is complete when:

- `ICommandHandler` is the only public command-side handler interface.
- The handler contract returns `std::expected<CommandResult, std::vector<CommandValidationResult>>`.
- `CommandBus` no longer owns a separate validator registry or validator registration API.
- In-tree command handlers own their validation and execution pipeline through one command-side seam.
- Tests and docs reflect the consolidated design rather than the former split handler and validator model.
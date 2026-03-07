# A2 — Configuration and CQRS Control Core

## Objective

Establish a single transport-agnostic command/query model for all mutable system behavior so REST, Serial, and DDP operate at peer sophistication.

## Scope

- Command bus and handler registration.
- Query bus and versioned read-models.
- Validation, authorization, and error model.
- Config persistence policy (atomic writes + debounce).

## Required Capabilities

1. Commands mutate state; queries never mutate state.
2. Uniform validation path across all ingress adapters.
3. Read model versioning and compatibility guardrails.
4. Source-tagged mutations and correlation ids.
5. Deterministic command ordering under concurrency.
6. Core-affine execution model: Core 0 owns control/CQRS/storage/UI ingress; Core 1 owns rendering loop.
7. Cross-core communication uses queues/snapshots only; no unsynchronized shared mutable state.
8. Command commit and state version increment occur on Core 0 exactly once per mutation.
9. Render-visible state handoff from Core 0 to Core 1 is atomic at frame-safe boundaries.

## Command/Query Interface Model

```cpp
enum class ControlSource : uint8_t { Http, Serial, Ddp, Module };

struct CommandContext
{
    ControlSource source;
    uint32_t correlationId;
    uint32_t timestampMs;
    std::string_view actor;
};

struct CommandResult
{
    bool ok;
    std::string code;
    std::string message;
    std::optional<uint32_t> newStateVersion;
};

class ICommandHandlerBase
{
public:
    virtual ~ICommandHandlerBase() = default;
};

template<typename TCommand>
class ICommandHandler : public ICommandHandlerBase
{
public:
    virtual CommandResult execute(const TCommand& cmd, const CommandContext& ctx) = 0;
};

class CommandBus
{
public:
     template<typename TCommand>
     CommandResult execute(const TCommand& cmd, const CommandContext& ctx);
};

class QueryBus
{
public:
     template<typename TQuery, typename TResult>
     TResult fetch(const TQuery& query) const;
};
```

Recommended envelope expansion:

```cpp
struct CommandResult
{
     bool ok;
     std::string code;
     std::string message;
     uint32_t correlationId;
     std::optional<uint32_t> previousStateVersion;
     std::optional<uint32_t> newStateVersion;
};
```

## Multi-Core Execution Model

Platform split:

- Core 0: communications, I/O, storage, control adapters, command/query execution, persistence coordination, UI/control-plane responses.
- Core 1: rendering loop, effect/palette runtime stepping, output `show()` orchestration.

Core-affinity rules:

- `CommandBus::execute(...)` and command handlers run on Core 0 control context.
- `QueryBus::fetch(...)` serves adapter-facing queries on Core 0 using stable read-model snapshots.
- Render runtime mutable structures are owned by Core 1 and are not mutated directly by Core 0.
- Core 0 sends render-impacting changes to Core 1 via render-command queue/snapshot handoff.

Synchronization rules:

- Prefer single-producer/single-consumer queues where topology allows.
- Use mutexes only for low-frequency metadata/snapshot publication, never in render hot path.
- Do not use volatile flags as synchronization primitives.

## Command Pipeline (Normative)

Every command follows this deterministic path:

1. **Ingress normalization**
    - Adapter parses transport payload into typed command.
    - `CommandContext` populated (`source`, `correlationId`, `timestampMs`, `actor`).
2. **Pre-validation**
    - Schema and required-field validation.
3. **Semantic validation**
    - Domain checks (range, dependency, ownership, mode constraints).
4. **Authorization/policy**
    - Validate whether source/actor may perform command.
5. **Execution**
    - Handler mutates domain/config state.
6. **Version update + event emission**
    - State version increments for successful mutations.
    - Mutation event published for adapters/UI/diagnostics.
7. **Persistence scheduling**
    - Dirty flag set and write coordinator triggered (debounced).

No adapter may bypass this pipeline.

Cross-core commit note:

- Command success (`ok=true`) means mutation was committed in Core 0 domain state and versioned.
- Render-side application may occur on next Core 1 frame boundary, but ordering remains consistent with command queue order.

## Deterministic Ordering and Concurrency Rules

- Single command queue defines global mutation order.
- Commands execute serially at core domain boundary.
- Queries are side-effect free and may run concurrently if they observe a stable snapshot.
- Core 0 publishes monotonic state versions after each successful command mutation.
- Core 1 consumes render command/snapshot updates in the same enqueue order.
- No command handler may block waiting for Core 1 frame completion.
- Long-running command handlers must be split into:
  - command acceptance + async work scheduling,
  - follow-up completion event/state transition.

Render/state consistency model:

- `stateVersion` reflects committed control state on Core 0.
- Render pipeline tracks last applied control-state version on Core 1 (e.g., `renderAppliedStateVersion`).
- Diagnostics/query surfaces may expose both values for drift/latency visibility.

## Validation and Error Taxonomy

Suggested stable result codes:

- `CMD_PARSE_FAILED`
- `CMD_SCHEMA_INVALID`
- `CMD_SEMANTIC_INVALID`
- `CMD_UNAUTHORIZED`
- `CMD_CONFLICT`
- `CMD_NOT_SUPPORTED`
- `CMD_INTERNAL_ERROR`

Each failed command should include:

- stable `code`,
- concise `message`,
- originating `correlationId`,
- diagnostics/log event with source and scope.

## Read Model Contracts

- `SystemStateReadModel` (power, brightness, active segments/effects, version).
- `CapabilitiesReadModel` (supported commands, adapters, module contracts).
- `DiagnosticsReadModel` (health, counters, recent issues).

Each read model includes:

- `schemaVersion` (integer),
- `generatedAtMs`,
- `stateVersion`.

Read model rules:

- Must be backward-compatible within major schema version.
- Must not expose transport-specific artifacts.
- Must support partial projection for constrained adapters (serial/DDP).
- Must be generated from stable Core 0 snapshots and never read mutable Core 1 internals directly.

Recommended cross-core read model fields:

- `stateVersion` (Core 0 committed version).
- `renderAppliedStateVersion` (latest version observed/applied on Core 1).
- `coreSplit` metadata (`controlCore=0`, `renderCore=1`).

## Integration Contracts

- A2→A5: adapters call command/query buses only.
- A2→A4: render mutations use command handlers (`AssignEffect`, `SetPalette`, `SetSegmentBounds`).
- A2→A3: output reconfigure operation is command-driven.
- A2→A8: every command emits success/failure diagnostics event.
- A2→A1: task/core pinning and queue ownership must satisfy the Core 0/Core 1 contract defined here.

## Persistence Policy

- Commands that mutate config set `dirty` flag.
- Debounced flush window (e.g., 250–1000 ms configurable).
- Atomic write via temp file + rename.
- Crash-safe recovery prefers last valid JSON snapshot.

Write coordinator behavior:

- Coalesce multiple command mutations into one write window.
- Expose write telemetry (`writes_total`, `writes_failed`, `last_write_ms`).
- On write failure, keep dirty state and retry with capped backoff.

Core affinity:

- Persistence scheduling and file I/O execute on Core 0 only.
- Core 1 render path must never perform blocking configuration writes.

## Backlog Breakdown

- A2.1 Command bus + typed handler registration.
- A2.2 Query bus + read-model providers.
- A2.3 Validation framework (`schema + semantic checks`).
- A2.4 Config write coordinator (debounce + atomic commit).
- A2.5 State versioning and mutation event publisher.
- A2.6 Cross-core command/render handoff queues and snapshot protocol.
- A2.7 Core-aware read model projection (`stateVersion` vs `renderAppliedStateVersion`).
- A2.8 Cross-interface parity harness.

## Ticket Seeds (Ready for Tracking)

### A2-T1 Command Bus and Handler Registry

- Story: Implement typed command bus with deterministic dispatch and registry lifecycle.
- Depends on: A1-T1.
- Deliverables:
    - command handler registry,
    - dispatch path,
    - standardized `CommandResult`.
- DoD:
    - unknown command types return `CMD_NOT_SUPPORTED`.
    - dispatch path includes correlation id propagation.

### A2-T2 Validation Pipeline

- Story: Add schema + semantic validation stages shared by all adapters.
- Depends on: A2-T1.
- Deliverables:
    - validator interfaces,
    - error-code mapping,
    - test cases for invalid payloads.
- DoD:
    - invalid commands fail before mutation with stable codes.

### A2-T3 Query Bus and Versioned Read Models

- Story: Implement query bus and versioned read model projection.
- Depends on: A2-T1.
- Deliverables:
    - read model providers,
    - schema/version fields,
    - compatibility tests.
- DoD:
    - all core queries include `schemaVersion` and `stateVersion`.

### A2-T4 Persistence Write Coordinator

- Story: Implement debounced atomic persistence with retry/backoff and telemetry.
- Depends on: A2-T1, A2-T2.
- Deliverables:
    - dirty-state tracker,
    - debounce scheduler,
    - atomic commit path.
- DoD:
    - power-fail simulation preserves last valid snapshot.

### A2-T5 Mutation Events and Versioning

- Story: Emit mutation events and maintain monotonic state version.
- Depends on: A2-T1.
- Deliverables:
    - version counter,
    - mutation event DTO,
    - adapter-facing subscription path.
- DoD:
    - successful mutation updates version exactly once.

### A2-T6 Cross-Core Handoff Contract

- Story: Implement deterministic Core 0 -> Core 1 handoff for render-impacting mutations.
- Depends on: A2-T1, A4 render pipeline wiring.
- Deliverables:
    - render command/snapshot queue contract,
    - ordering and overflow policy,
    - applied-version tracking on render side.
- DoD:
    - queued mutations are applied in order without direct cross-core mutable sharing.

### A2-T7 Core-Aware Read Model Projection

- Story: Expose committed vs render-applied version telemetry in read models.
- Depends on: A2-T3, A2-T6.
- Deliverables:
    - read-model field extensions,
    - diagnostics for version lag,
    - adapter projection updates.
- DoD:
    - adapters can observe whether Core 1 has applied latest committed version.

### A2-T8 Cross-Interface Parity Harness

- Story: Verify same command semantics across HTTP/Serial/DDP adapters.
- Depends on: A2-T2, A2-T3, A5 adapter slices.
- Deliverables:
    - parity matrix,
    - golden expected results,
    - CI hook.
- DoD:
    - equivalent commands yield same result code and state diff.

## Acceptance Criteria

- Equivalent commands from HTTP and Serial produce identical state and error code.
- Query endpoints return explicit `schemaVersion`.
- Invalid commands fail before mutation and include reason codes.
- Config durability survives power loss during write window.
- Core split is enforced: control-plane mutation on Core 0, rendering on Core 1.
- Render-applied version converges to committed state version without violating command order.

## Test Plan (Minimum)

- Unit:
    - Command handler registration/lookup.
    - Validation stage behavior and code mapping.
    - Write coordinator debounce/retry logic.
- Integration:
    - End-to-end command from adapter -> bus -> state mutation -> event.
    - Query projection consistency for same `stateVersion`.
    - Core 0 command commit followed by Core 1 render application under load.
- Conformance:
    - Cross-interface parity for top 10 core commands.
    - Cross-core ordering parity between command queue sequence and render-applied sequence.

## Open Decisions

- Whether authorization is source-only (`ControlSource`) or actor/role-based.
- Whether query snapshots should be eventually consistent or strictly serialized to command queue state.
- Whether command acknowledgements should optionally wait for Core 1 apply (`sync`) or remain commit-only (`async`) by default.

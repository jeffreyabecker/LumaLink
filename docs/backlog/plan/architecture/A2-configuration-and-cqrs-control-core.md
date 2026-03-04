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
```

## Read Model Contracts

- `SystemStateReadModel` (power, brightness, active segments/effects, version).
- `CapabilitiesReadModel` (supported commands, adapters, module contracts).
- `DiagnosticsReadModel` (health, counters, recent issues).

Each read model includes:

- `schemaVersion` (integer),
- `generatedAtMs`,
- `stateVersion`.

## Integration Contracts

- A2→A5: adapters call command/query buses only.
- A2→A4: render mutations use command handlers (`AssignEffect`, `SetPalette`, `SetSegmentBounds`).
- A2→A3: output reconfigure operation is command-driven.
- A2→A8: every command emits success/failure diagnostics event.

## Persistence Policy

- Commands that mutate config set `dirty` flag.
- Debounced flush window (e.g., 250–1000 ms configurable).
- Atomic write via temp file + rename.
- Crash-safe recovery prefers last valid JSON snapshot.

## Backlog Breakdown

- A2.1 Command bus + typed handler registration.
- A2.2 Query bus + read-model providers.
- A2.3 Validation framework (`schema + semantic checks`).
- A2.4 Config write coordinator (debounce + atomic commit).
- A2.5 State versioning and mutation event publisher.

## Acceptance Criteria

- Equivalent commands from HTTP and Serial produce identical state and error code.
- Query endpoints return explicit `schemaVersion`.
- Invalid commands fail before mutation and include reason codes.
- Config durability survives power loss during write window.

# A5 — Control Adapters (REST, Serial, DDP)

## Objective

Provide peer-level transport adapters that expose the same command/query capabilities and behavior semantics across HTTP, Serial, and DDP.

## Scope

- Transport parsing/framing.
- Adapter-to-CQRS mapping.
- Conflict policy and precedence handling.
- Capability discovery and standardized error envelopes.

## Required Capabilities

1. Thin adapters with no business logic duplication.
2. Uniform command and error semantics across interfaces.
3. Multi-source conflict strategy with deterministic ordering.
4. Discovery contract for supported capabilities and schemas.
5. Source-aware observability and latency metrics.

## Core Interfaces

```cpp
class IControlAdapter
{
public:
    virtual ~IControlAdapter() = default;
    virtual void begin() = 0;
    virtual void poll() = 0;
    virtual std::string_view name() const = 0;
};

struct AdapterResultEnvelope
{
    bool ok;
    std::string code;
    std::string message;
    uint32_t correlationId;
    std::optional<uint32_t> stateVersion;
};
```

## Conflict and Precedence Model

- All commands enter a single ordered command queue.
- Optional override windows (e.g., DDP streaming override) are explicit policy entries.
- Conflicts return structured codes (`Conflict/OverrideActive/InvalidScope`).

## Integration Contracts

- A5→A2: adapters invoke command/query buses only.
- A5→A6: REST provides web client transport + mutation event stream.
- A5→A8: adapter metrics and parse/validation failures emitted as diagnostics.

## Backlog Breakdown

Implementation order note: deliver control adapters in this sequence — **Serial first, DDP second, Web/REST third**.

- A5.1 Serial protocol framing spec + parser implementation.
- A5.2 DDP control-plane mapping and precedence manager.
- A5.3 REST adapter CQRS migration.
- A5.4 Interface parity test matrix and golden cases.

## Acceptance Criteria

- Same command sent via REST and Serial yields same state version and result code.
- DDP precedence behavior is deterministic and documented.
- Adapter capability endpoint reflects enabled command/query contracts.

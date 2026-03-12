# A5 — Control Adapters (REST, Serial, DDP)

## Objective

Provide peer-level transport adapters that expose the same command/query capabilities and behavior semantics across HTTP, Serial, and DDP.

## Scope

- Transport parsing/framing.
- Adapter-to-CQRS mapping.
- Conflict policy and precedence handling.
- Capability discovery and standardized error envelopes.
- Module capability projection and module state query/mutation flows.

## Required Capabilities

1. Thin adapters with no business logic duplication.
2. Uniform command and error semantics across interfaces.
3. Multi-source conflict strategy with deterministic ordering.
4. Discovery contract for supported capabilities and schemas.
5. Source-aware observability and latency metrics.
6. Internal components and modules advertise control functionality through one transport-agnostic contract catalog.
7. Adapters expose module-contributed commands/queries without adapter-specific module code.
8. Module state is managed via CQRS handlers and versioned read models, never direct adapter mutation.
9. Adapters execute on Core 0 and never directly touch Core 1 render-owned mutable runtime structures.
10. Adapter results and discovery can expose committed (`stateVersion`) and render-applied (`renderAppliedStateVersion`) progress.
11. Adapters may be hosted by modules (for example `http`, `mqtt`, `artnet`) but must still implement the shared adapter contract and CQRS path.

## Core Interfaces

```cpp
enum class ControlContractKind : uint8_t
{
    Command,
    Query,
    Event,
};

struct ControlContractDescriptor
{
    std::string id;                    // e.g. "output.reconfigure"
    ControlContractKind kind;
    std::string provider;              // module or core component id
    std::string requestSchemaRef;
    std::string responseSchemaRef;
    bool enabled = true;
    bool stateMutating = false;
    std::optional<std::string> capabilityTag;
};

struct ControlCatalogSnapshot
{
    uint32_t generation = 0;
    uint32_t stateVersion = 0;
    std::vector<ControlContractDescriptor> contracts;
};

class IControlCatalogProvider
{
public:
    virtual ~IControlCatalogProvider() = default;
    virtual ControlCatalogSnapshot snapshot() const = 0;
};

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
    std::optional<uint32_t> renderAppliedStateVersion;
    std::optional<uint32_t> catalogGeneration;
};
```

## Core Affinity Model

- Core 0 owns transport parsing, adapter polling, CQRS dispatch, and response envelopes.
- Core 1 owns render-loop application of render-impacting mutations.
- Adapters return committed command outcomes immediately per A2 policy and may additionally report render-applied progress.
- Adapters must not block on Core 1 unless an explicit sync command mode is selected.

Adapter hosting note:

- Hosting location (kernel-owned vs module-owned) does not change semantics.
- A module-hosted adapter must remain transport-only and forward intents through A2 command/query services.
- Module-hosted adapters must emit the same envelope/error/version behavior as core-hosted adapters.

Module-facing state projection model:

```cpp
struct ModuleStateSliceDescriptor
{
    std::string module;
    std::string queryId;               // CQRS query that returns module state slice
    std::string schemaRef;
    bool writable;
};
```

## Conflict and Precedence Model

- All commands enter a single ordered command queue.
- Optional override windows (e.g., DDP streaming override) are explicit policy entries.
- Conflicts return structured codes (`Conflict/OverrideActive/InvalidScope`).

Module-related conflict rules:

- Module commands use the same global queue and precedence rules as core commands.
- Module command conflicts must use stable error taxonomy (`CMD_CONFLICT`, `CMD_NOT_SUPPORTED`, `CMD_SEMANTIC_INVALID`).
- Adapter must not special-case module commands by transport.

## Capability Advertisement Model

- Core components and modules both publish `ControlContractDescriptor` entries into one catalog.
- Adapters consume catalog snapshots and render transport-specific discovery payloads from the same source.
- Catalog updates are generation-based and atomic.
- Unknown/disabled contracts are rejected before command dispatch with stable envelope codes.

Serialization expectations:

- REST: full JSON catalog with schema references and provider metadata.
- Serial: JSON payloads and envelopes using a serial-appropriate framing layer over the configured Arduino serial interface, with compact projections allowed inside the JSON document when needed.
- DDP: JSON payloads and envelopes for the control plane, with minimal command/query maps plus generation ids for cache invalidation where appropriate.

Implementation note:

- Treat JSON as the canonical control serialization format across all control adapters.
- HTTP/REST uses JSON directly as the wire contract.
- `serial.control` should not invent a second ad hoc command language; it should carry the same command/query and envelope semantics in JSON, differing only in framing.
- On device, `serial.control` should bind directly to one configured Arduino serial global instead of adding a second UART abstraction layer.
- On RP Pico targets, that binding should be configurable as `Serial`, `Serial1`, or `Serial2`, with `Serial` as the default when unspecified.
- `ddp.control` should use JSON for control-plane messages and envelopes; this does not apply to DDP's binary pixel-stream transport when used for raw frame data.
- If payload size becomes a concern on Serial or DDP control-plane paths, reduce verbosity via field selection, paging, or schema/version references instead of replacing JSON with a different semantic format.
- Discovery, command, query, and error-envelope shapes should stay semantically aligned across REST, Serial, and DDP so parity testing can compare decoded JSON meaning rather than transport-specific bespoke grammars.

## Module Integration Contract

- Modules register control contracts through A7 lifecycle and A2 command/query registration only.
- Modules may contribute command handlers, query handlers, capability metadata, and optional adapter hints for discovery rendering.
- Modules may optionally host adapter ingress loops (for example MQTT or Art-Net listeners) provided they conform to `IControlAdapter` semantics.
- Adapters must treat module-contributed contracts exactly like core contracts.
- Catalog generation changes update adapter discovery state and invalidate stale adapter caches.

## Module State Management Model

- Modules own their mutable internals.
- Adapters never mutate module state directly.
- Mutations occur via module command handlers on the central command bus.
- Reads occur via module query handlers and versioned read models.
- Each module should expose at least one state slice query for diagnostics and UI.
- Persisted module configuration follows A2 write coordinator and versioning rules.
- Long-running module work must return accepted/pending semantics and complete via events or follow-up state transitions.

State consistency expectations:

- Adapter responses include `stateVersion` after successful mutations.
- Adapter responses may include `renderAppliedStateVersion` when available.
- Discovery/state endpoints include `catalogGeneration` to detect module contract changes.
- If a module disappears between discovery and command execution, return `CMD_NOT_SUPPORTED` with provider/module context.

## Integration Contracts

- A5→A2: adapters invoke command/query buses only.
- A5→A6: REST provides web client transport + mutation event stream.
- A5→A8: adapter metrics and parse/validation failures emitted as diagnostics.
- A5→A7: module lifecycle changes update control catalog generation and provider visibility.
- A5→A3/A4: adapter contract discovery includes module-contributed output/effect/palette controls from those domains.

## Backlog Breakdown

Implementation order note: deliver control adapters in this sequence — **Serial first, DDP second, Web/REST third**.

- A5.1 Serial protocol framing spec + parser implementation over the configured Arduino serial interface.
- A5.2 DDP control-plane mapping and precedence manager.
- A5.3 REST adapter CQRS migration.
- A5.4 Interface parity test matrix and golden cases.
- A5.5 Unified control catalog provider + generation tracking.
- A5.6 Module state slice query conventions and adapter projections.

## Ticket Seeds (Ready for Tracking)

### A5-T1 Unified Control Catalog

- Story: Implement transport-agnostic contract catalog for core + module command/query advertisement.
- Depends on: A2-T1, A7.2.
- Deliverables: `ControlContractDescriptor` model, generation counter, snapshot query endpoint/service.
- DoD: REST/Serial/DDP discovery payloads derive from the same catalog snapshot.

### A5-T2 Module Contract Lifecycle Propagation

- Story: Propagate module load/unload and contract enablement changes into adapter-visible catalog updates.
- Depends on: A5-T1, A7 module manager hooks.
- Deliverables: module provider registration bridge, generation bump semantics, adapter cache invalidation strategy.
- DoD: module reload updates discovery outputs without adapter restart.

### A5-T3 Module State Slice Conventions

- Story: Define and implement conventions for module state read models and mutation responses across adapters.
- Depends on: A2-T3, A5-T1.
- Deliverables: module state slice descriptor/query shape, stateVersion + catalogGeneration envelope rules, conformance tests for at least two modules.
- DoD: module state is queryable and mutable consistently over REST/Serial/DDP.

## Acceptance Criteria

- Same command sent via REST and Serial yields same state version and result code.
- DDP precedence behavior is deterministic and documented.
- Adapter capability endpoint reflects enabled command/query contracts.
- Module-contributed contracts appear in discovery surfaces across all adapters without adapter-specific module code.
- Module state mutations and reads use the same CQRS semantics and result envelopes as core functionality.
- Adapters remain Core 0-only and do not introduce direct Core 1 coupling.

# A7 — Module Ecosystem and Extension Model

## Objective

Define a stable extension model where modules contribute functionality (commands, queries, routes, metadata) without coupling or kernel bloat.

## Scope

- Module lifecycle and registration model.
- Module-provided control contracts (CQRS).
- Module capability discovery metadata.
- Module-level isolation and health reporting.

## Required Capabilities

1. Modules register contracts once and expose them across all adapters.
2. Module configuration schema registration is centralized and versioned.
3. Module capability metadata is discoverable via query APIs.
4. Module faults are isolated and reported without destabilizing render path.
5. Module ownership boundaries are explicit (no cross-module mutable internals).

## Core Interfaces

```cpp
struct ModuleCapability
{
    std::string name;
    bool enabled;
    std::vector<std::string> commands;
    std::vector<std::string> queries;
    std::vector<std::string> endpoints;
};

class Module
{
public:
    virtual ~Module() = default;
    virtual std::string_view name() const = 0;

    virtual void configure(Kernel& kernel) {}
    virtual void setup(Kernel& kernel) {}
    virtual void begin(Kernel& kernel) {}
    virtual void loop(Kernel& kernel) {}

    virtual void configureRoutes(Kernel& kernel, WebServerConfig& server) {}
    virtual void registerControlContracts(CommandBus& commands, QueryBus& queries) {}
    virtual ModuleCapability capability() const = 0;
};
```

## Integration Contracts

- A7→A2: modules register command/query handlers during setup.
- A7→A5: route and adapter visibility derived from capability metadata.
- A7→A8: module health, error counts, and readiness exported diagnostically.
- A7→A1: module criticality contributes to degraded/faulted startup outcomes.

## Safety/Isolation Rules

- Module `loop()` must not block render-critical paths.
- Long IO operations must use async/event-driven patterns where available.
- Module-to-module calls occur through contracts/events, not direct mutable object sharing.

## Backlog Breakdown

- A7.1 Module capability descriptor format and serialization.
- A7.2 CQRS registration hook implementation and manager orchestration.
- A7.3 Module health heartbeat + diagnostic integration.
- A7.4 Module conformance tests (lifecycle, contracts, isolation).

## Acceptance Criteria

- Newly added module can expose controls in REST/Serial/DDP without adapter-specific code.
- Module capability list is complete and machine-consumable.
- Module failure results in isolated degradation, not global instability.

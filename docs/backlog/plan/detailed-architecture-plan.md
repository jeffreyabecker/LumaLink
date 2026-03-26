# PicoLED — Detailed Architecture Plan (Backlog Seed)

## Purpose

This document translates the Vision Plan into a low-level implementation plan that can be decomposed into sprint backlog items.

It is intentionally implementation-oriented:

- Breaks architecture into deliverable subsections.
- Defines required features per subsection.
- Defines core interfaces and integration points.
- Provides example code contracts to reduce ambiguity.
- Establishes acceptance criteria and sequencing for delivery.

---

## Scope and Planning Assumptions

### Scope

- Firmware architecture (kernel services, modules, rendering, output).
- Multi-interface control plane (REST, Serial, DDP) with CQRS.
- Web UI/API integration contracts.
- Build/test/release architecture needed to ship reliably.

### Out of Scope (for this document)

- Pixel-art quality tuning of individual effects.
- Final visual design system polish.
- Hardware SKU-specific pin maps beyond interface contracts.

### Source Documents

- [00-overview.md](00-overview.md)
- [03-module-system.md](03-module-system.md)
- [04-configuration-system.md](04-configuration-system.md)
- [05-output-management.md](05-output-management.md)
- [06-rendering-and-effects.md](06-rendering-and-effects.md)
- [07-web-and-http.md](07-web-and-http.md)
- [08-control-interfaces.md](08-control-interfaces.md)
- [11-freertos-tasks.md](11-freertos-tasks.md)

---

## Split Document Set (Primary Backlog Inputs)

Use the following section plans as the authoritative backlog-seeding documents for implementation grooming:

| Section | Detailed Plan |
|---------|---------------|
| A1 | [architecture/A1-kernel-composition-and-lifecycle.md](architecture/A1-kernel-composition-and-lifecycle.md) |
| A2 | [architecture/A2-configuration-and-cqrs-control-core.md](architecture/A2-configuration-and-cqrs-control-core.md) |
| A3 | [architecture/A3-output-runtime-lumawave-integration.md](architecture/A3-output-runtime-lumawave-integration.md) |
| A4 | [architecture/A4-rendering-domain-effects-and-palettes.md](architecture/A4-rendering-domain-effects-and-palettes.md) |
| A5 | [architecture/A5-control-adapters-rest-serial-ddp.md](architecture/A5-control-adapters-rest-serial-ddp.md) |
| A6 | [architecture/A6-web-ui-runtime-and-ux-contract.md](architecture/A6-web-ui-runtime-and-ux-contract.md) |
| A7 | [architecture/A7-module-ecosystem-and-extension-model.md](architecture/A7-module-ecosystem-and-extension-model.md) |
| A8 | [architecture/A8-observability-diagnostics-and-operational-safety.md](architecture/A8-observability-diagnostics-and-operational-safety.md) |
| A9 | [architecture/A9-build-test-and-delivery-architecture.md](architecture/A9-build-test-and-delivery-architecture.md) |
| A10 | [architecture/A10-client-preset-value-store.md](architecture/A10-client-preset-value-store.md) |
| A11 | [architecture/A11-native-app-host-runtime.md](architecture/A11-native-app-host-runtime.md) |

This document remains the master index and cross-section integration map.

Fine-grained execution tasks are tracked in:

- [../task-lists/00-execution-backlog-seed.md](../task-lists/00-execution-backlog-seed.md)

---

## Architectural Decomposition (Implementation Sections)

| Section | Goal | Primary Owners | Key Dependencies |
|---------|------|----------------|------------------|
| A1 Kernel Composition | Deterministic startup and service wiring | Kernel + Infra | Config, ModuleManager |
| A2 Configuration + CQRS | Shared command/query control model | Config + Control Plane | Module contracts, JSON schemas |
| A3 Output Runtime | Robust LumaWave output orchestration | OutputManager | Config descriptors, RenderPipeline |
| A4 Rendering Domain | Deterministic frame pipeline | Rendering + Effects | Output runtime, palettes |
| A5 Control Adapters | Peer-level REST/Serial/DDP ingress | HTTP + Serial + DDP | CQRS services |
| A6 Web UI Runtime | Metadata-driven, phone-first control UX | Web | REST/query contracts |
| A7 Module Ecosystem | Modular capabilities and route/event contribution | ModuleManager | Config + CQRS |
| A8 Observability | Uniform diagnostics, structured logging, and source-aware mutation tracing | Core + Interfaces | Event bus, control adapters |
| A9 Build/Test Delivery | Reproducible builds + architectural conformance checks | Build + CI | All sections |
| A10 Client Preset Store | Client-owned opaque preset persistence without creating a second mutation path | Preset Module + Control Plane | A2, A7, A9 |
| A11 Native App Host Runtime | Long-lived desktop-native process ownership, lifecycle, and delivery | Native Runtime + Infra | A1, A2, A5, A7, A9 |

---

## A1 — Kernel Composition and Lifecycle

### Required Features

1. Deterministic boot order:
   - `ConfigurationManager` → `OutputManager`/`PaletteManager`/`EffectManager` → `ModuleManager` → modules.
2. Split startup phases:
   - `configure()` (read config, bind policy),
   - `setup()` (resource allocation, route registration),
   - `begin()` (runtime start).
3. Clear ownership graph (no globals/singletons).
4. Graceful partial-degradation boot (module failure does not crash kernel unless critical).

### Core Interfaces

```cpp
class Kernel
{
public:
    Kernel();

    void configure();
    static void setUp();
    void begin();
    void loop();

    ConfigurationManager& config();
    OutputManager& outputs();
    RenderPipeline& rendering();
    ModuleManager& modules();
    EffectManager& effects();
    PaletteManager& palettes();
};
```

### Integration Points

- A1→A2: CQRS services receive references to kernel service layer.
- A1→A7: Module lifecycle hooks invoked in deterministic order.
- A1→A9: Boot diagnostics and startup timing exported for CI smoke checks.

### Backlog Slices

- `A1.1` Boot state machine and startup phases.
- `A1.2` Service dependency validation.
- `A1.3` Module fault-isolation policy.

---

## A2 — Configuration + CQRS Control Core

### Required Features

1. Distinct command and query interfaces for all mutable runtime/config state.
2. Shared validation path for all ingress adapters.
3. Versioned read-model DTOs for UI/tools.
4. Source-tagged mutations (`http`, `serial`, `ddp`, `module`).
5. Atomic config persistence with write batching/debouncing.

### Core Interfaces

```cpp
enum class ControlSource : uint8_t
{
    Http,
    Serial,
    Ddp,
    Module,
};

struct CommandContext
{
    ControlSource source;
    uint32_t requestId;
    uint32_t timestampMs;
};

struct CommandResult
{
    bool ok;
    std::string code;
    std::string message;
};

class ICommand
{
public:
    virtual ~ICommand() = default;
};

class IQuery
{
public:
    virtual ~IQuery() = default;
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

### Integration Points

- A2→A5: REST/Serial/DDP adapters call only command/query services.
- A2→A4: Rendering parameters and segment/effect changes expressed as commands.
- A2→A8: Every command emits mutation events and structured diagnostics.

### Backlog Slices

- `A2.1` Command bus + handler registry.
- `A2.2` Query services + read-model schema versioning.
- `A2.3` Config write policy (debounce + atomic write + dirty tracking).
- `A2.4` Cross-interface parity tests for core commands.

---

## A3 — Output Runtime (LumaWave Integration)

### Required Features

1. Descriptor-driven output creation (addressable + non-addressable models are explicit).
2. Deterministic segment-to-output mapping views for addressable surfaces.
3. `isReadyToUpdate()` gating and staged `show()` behavior.
4. Output reconfiguration on hardware config change.
5. Aggregated addressable outputs as a first-class use case.

### Core Interfaces

```cpp
class IOutputSurface
{
public:
    virtual ~IOutputSurface() = default;

    virtual bool isAddressable() const = 0;
    virtual std::span<Color> pixels() = 0;      // addressable only
    virtual bool isReadyToUpdate() const = 0;
    virtual void show() = 0;
};

class OutputManager
{
public:
    explicit OutputManager(ConfigurationManager& config);
    void begin();
    bool reconfigureFromHardwareConfig();
    std::optional<lw::PixelView<Color>> pixelsForRange(uint32_t globalStart,
                                                       uint32_t length);
    void show();
};
```

### Integration Points

- A3→A4: Segment writes obtain precomputed `PixelView` windows/chunks from `OutputManager` mapping.
- A3→A2: Output descriptors read from config query model; reconfigure via command path.
- A3→A8: Expose per-output readiness, dropped frame counters, update latency.

Classification rule:

- Single-point endpoints are `Light` outputs, not `Strip` outputs.
- This remains true even when a light is implemented with `LightBus` or a one-pixel `IPixelBus<Color>`.
- Multiple lights may be composed into an explicit aggregate strip surface for A4 rendering, but member lights remain logically distinct from strips.

Concrete config rule:

- Hardware config uses `outputs[]` with explicit `kind: "strip" | "light" | "aggregateStrip"` entries.
- Typed config DTOs should mirror that split directly (`HardwareConfig`, `StripOutputConfig`, `LightOutputConfig`, `AggregateStripOutputConfig`).

### Backlog Slices

- `A3.1` Output descriptor parser + validation.
- `A3.2` Addressable mapping-view table.
- `A3.3` Reconfiguration transaction model.
- `A3.4` Output telemetry endpoint.

---

## A4 — Rendering Domain (Segments, Effects, Palettes)

### Required Features

1. Render task as exclusive owner of segment/effect runtime state.
2. Non-null `EffectInstance` assignment per segment.
3. Effect↔palette explicit contract where every effect is palette-backed.
4. Variable-size palettes and deterministic sampling.
5. Frame scheduling per instance with stable delay semantics.

### Core Interfaces

```cpp
struct EffectDescriptor
{
    std::string_view id;
    std::string_view name;
    std::span<const EffectParameterDescriptor> parameters;
    std::string_view paletteBlendPolicy = "replace";
};

class Effect
{
public:
    virtual ~Effect() = default;
    virtual const EffectDescriptor& descriptor() const = 0;
    virtual std::unique_ptr<EffectInstance> createInstance() const = 0;
};
```

### Integration Points

- A4→A6: Effect metadata drives UI control generation.
- A4→A5: Commands like `AssignEffect`, `SetPalette`, `SetEffectParam` mutate rendering state.
- A4→A8: Expose frame time, skipped frames, effect render error counters.

### Backlog Slices

- `A4.1` Segment store + thread ownership guards.
- `A4.2` Effect manager assignment and lifecycle.
- `A4.3` Palette manager + JSON serialization.
- `A4.4` Effect/palette behavior conformance tests.

---

## A5 — Control Adapters (REST, Serial, DDP)

### Required Features

1. Thin transport adapters, no duplicated business logic.
2. Command/query parity across all control interfaces.
3. Deterministic multi-source conflict policy.
4. Standardized error model and result envelope.
5. Capability discovery for dynamic clients.

### Core Interfaces

```cpp
class IControlAdapter
{
public:
    virtual ~IControlAdapter() = default;
    virtual void begin() = 0;
    virtual void poll() = 0;
    virtual std::string_view name() const = 0;
};

class HttpControlAdapter final : public IControlAdapter { /* ... */ };
class SerialControlAdapter final : public IControlAdapter { /* ... */ };
class DdpControlAdapter final : public IControlAdapter { /* ... */ };
```

### Integration Points

- A5→A2: only ingress to command/query buses.
- A5→A6: Web UI uses REST adapter and listens for mutation notifications.
- A5→A8: Adapter-level metrics (request rate, parse errors, command latency).

### Backlog Slices

- `A5.1` REST adapter migration to CQRS services.
- `A5.2` Serial protocol framing + command mapping.
- `A5.3` DDP control-plane integration + precedence window.
- `A5.4` Interface parity matrix tests.

---

## A6 — Web UI Runtime and UX Contract

### Required Features

1. Metadata-driven effect and module control generation.
2. Explicit state ownership and dependency visibility.
3. Phone-first interaction model for common operations.
4. Reconciliation of external mutations (serial/DDP updates).
5. Capability discovery from `/api/modules` and control metadata endpoints.

### Core Interfaces

```javascript
export async function fetchControlCapabilities() {
    const [modules, effects, state] = await Promise.all([
        api.get('/api/modules'),
        api.get('/api/effects'),
        api.get('/api/state')
    ]);

    return { modules, effects, state };
}

export function applyMutationEvent(store, evt) {
    // evt: { source, command, scope, payload, version }
    return store.reconcile(evt);
}
```

### Integration Points

- A6→A5: REST routes and optional event stream.
- A6→A4: effect registrations, palette participation semantics, and parameter descriptors.
- A6→A8: Client-visible diagnostics for conflicts/overrides.

### Backlog Slices

- `A6.1` Capability bootstrap and module panel discovery.
- `A6.2` Effect parameter renderer v2 (typed + conditional).
- `A6.3` Mobile-first common-edit workflow.
- `A6.4` External mutation reconciliation UX.

---

## A7 — Module Ecosystem and Extension Model

### Required Features

1. Modules can contribute commands, queries, routes, and UI metadata.
2. Module config schemas registered centrally.
3. Module capability discovery exposed in control plane.
4. Lifecycle hooks isolated from render hot path.

### Core Interfaces

```cpp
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
};
```

### Integration Points

- A7→A2: module-specific command/query handlers.
- A7→A5: module route registration and transport adapters.
- A7→A8: module health and diagnostics surfaced in query models.

### Backlog Slices

- `A7.1` Module contract extensions for CQRS registration.
- `A7.2` Module capability descriptor format.
- `A7.3` Module conformance tests.

---

## A8 — Observability, Diagnostics, and Operational Safety

### Required Features

1. Structured logs with source, subsystem, severity, and correlation id.
2. Metrics for rendering, outputs, adapters, and command handling.
3. Diagnostic query endpoints and serial diagnostic commands.
4. Fault taxonomy (validation vs transport vs runtime).
5. Graceful fallback behavior for non-critical faults.

### Core Interfaces

```cpp
struct DiagnosticEvent
{
    uint32_t timestampMs;
    std::string_view subsystem;
    std::string_view code;
    std::string_view message;
    ControlSource source;
    uint32_t correlationId;
};

class DiagnosticsService
{
public:
    void publish(const DiagnosticEvent& evt);
    void snapshot(JsonObject out) const;
};
```

### Integration Points

- A8 consumes events from A2/A3/A4/A5/A7.
- A8 exports read-models used by A5/A6.

### Backlog Slices

- `A8.1` Diagnostics service and event schema.
- `A8.2` Metrics aggregation and reporting endpoints.
- `A8.3` Runtime health dashboard data model.
- `A8.4` Structured logging schema, sinks, and retention policy.

---

## A9 — Build, Test, and Delivery Architecture

### Required Features

1. Reproducible firmware + web bundle pipeline.
2. Architecture conformance checks in CI.
3. Interface parity tests across REST/Serial/DDP.
4. Golden-schema tests for effect/module metadata.
5. Smoke tests for boot, render, and output path.

### Test Taxonomy (Minimum)

- Unit: command handlers, palette sampling, segment mapping.
- Integration: control adapters → command/query buses.
- Conformance: same command semantics across interfaces.
- System smoke: boot + one segment + one effect + show loop.

### Backlog Slices

- `A9.1` CI matrix with static checks + unit tests.
- `A9.2` Control-parity test harness.
- `A9.3` Firmware smoke workflow for release branches.

---

## Integration Matrix (System-Wide)

| Producer | Consumer | Contract | Failure Handling |
|----------|----------|----------|------------------|
| Control Adapters (A5) | CommandBus (A2) | `execute(cmd, ctx)` | Typed error code + diagnostics event |
| QueryBus (A2) | Web/Tools (A6/A5) | Versioned read model DTOs | Schema version gate + fallback |
| RenderPipeline (A4) | OutputManager (A3) | Segment writes + `show()` | Output busy gating + frame skip accounting |
| ModuleManager (A7) | HTTP/Control adapters (A5) | Route/contract registration | Module disable + warning event |
| All subsystems | Diagnostics (A8) | `DiagnosticEvent` | Ring-buffer with drop counters |

---

## Low-Level Backlog Seed (Initial Epic Structure)

### Epic E1 — Control Core Unification

- E1-S1: Implement `CommandBus` and handler registry.
- E1-S2: Implement `QueryBus` and read-model providers.
- E1-S3: Migrate `/api/state` writes to command handlers.
- E1-S4: Add mutation source tagging and correlation ids.

### Epic E2 — Interface Parity

- E2-S1: Serial adapter command framing and parser.
- E2-S2: DDP control command mapping and precedence policy.
- E2-S3: Parity test matrix for core operations.

### Epic E3 — Rendering and Palette Contract Completion

- E3-S1: Add clear palette participation semantics to effect descriptors.
- E3-S2: Implement palette/effect conformance tests.
- E3-S3: Expose palette participation and blend behavior through the effect contract API.

### Epic E4 — Mobile-First UX Reliability

- E4-S1: Common operations panel (power/bri/segment/effect/palette).
- E4-S2: Dependency visibility hints for coupled settings.
- E4-S3: External mutation reconciliation banner + merge behavior.

### Epic E5 — Diagnostics and Operational Confidence

- E5-S1: Diagnostic event schema + in-memory ring buffer.
- E5-S2: Health snapshot endpoint/command.
- E5-S3: Render/output telemetry counters.

---

## Delivery Sequence (Recommended)

1. A2 control core first (enables all adapters).
2. A5 adapter migration second (REST first, then Serial, then DDP).
3. A4/A3 contract hardening in parallel with parity tests.
4. A6 UX simplification once metadata contracts stabilize.
5. A8/A9 hardening before release candidates.

---

## Definition of Done for This Plan

This architecture plan is considered executable when:

- Every section (A1–A9) has epics and sprint-sized stories.
- Every integration point has an owner and a test strategy.
- Command/query parity is testable (not aspirational).
- Interface contracts are documented and versioned.
- CI enforces core architectural invariants.

---

## Notes for Backlog Grooming Sessions

When converting this into tickets, every story should include:

- Interface delta (what contract changes).
- Integration impact (who consumes it).
- Observability impact (what new metrics/logs).
- Test additions (unit/integration/conformance).
- Rollout strategy (feature flags/phased enablement where needed).

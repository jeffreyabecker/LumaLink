# A7 — Module Ecosystem and Extension Model

## Objective

Define a stable extension model where modules contribute functionality (commands, queries, routes, metadata) without coupling or kernel bloat.

## Scope

- Module lifecycle and registration model.
- Module-provided control contracts (CQRS).
- Module capability discovery metadata.
- Module-level isolation and health reporting.
- Known module catalog and implementation staging.

## Required Capabilities

1. Modules register contracts once and expose them across all adapters.
2. Module configuration schema registration is centralized and versioned.
3. Module capability metadata is discoverable via query APIs.
4. Module faults are isolated and reported without destabilizing render path.
5. Module ownership boundaries are explicit (no cross-module mutable internals).
6. Module catalog captures rank, capability surface, and implementation status.
7. Module lifecycle can add/remove contracts, routes, and UI extensions with generation-aware discovery updates.
8. Modules that host control ingress (HTTP/MQTT/Art-Net, etc.) must expose adapter behavior through the shared A5 adapter contract.

## Core Interfaces

```cpp
enum class ModuleStatus : uint8_t
{
    Planned,
    Stubbed,
    Implemented,
};

struct ModuleCapability
{
    std::string name;
    bool enabled;
    uint16_t rank = 100;                  // lower value = more core/foundational
    ModuleStatus status = ModuleStatus::Planned;
    std::vector<std::string> commands;
    std::vector<std::string> queries;
    std::vector<std::string> endpoints;
    std::vector<std::string> uiExtensions;   // A6 descriptors, if any
    std::vector<std::string> hostedAdapters; // optional, e.g. "http", "mqtt", "artnet"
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

## Current Implementation Reality

- `src/module/ModuleRegistry.h` currently registers no concrete modules.
- The catalog below is the authoritative known/planned set derived from architecture and roadmap docs.
- As modules are implemented, status should move `Planned -> Stubbed -> Implemented`.

Ranking semantics:

- `0` = core/foundational.
- Higher numbers indicate more optional/specialized functionality.
- Rank is used for planning/ordering/discovery significance, not as a hard realtime priority.

## Known Module Catalog (Baseline)

| Module | Status | Rank | Primary Responsibility | Typical Control Surface |
|---|---|---|---|---|
| `serial.control` | Planned | 0 | Serial control ingress adapter hosting | Serial adapter commands/queries over compact framing on configured Arduino `Serial`/`Serial1`/`Serial2`; hosted adapter: `serial` |
| `effects.*` (family) | Planned | 1 | Additional effect packs contributed as modules | Effect catalog entries (`/api/effects` via A4), effect params contracts |
| `ddp.control` | Planned | 2 | DDP control ingress adapter hosting and precedence integration | DDP control-plane intents + override signaling; hosted adapter: `ddp` |
| `ota` | Planned | 3 | Firmware upload/update flow, safety checks (transport-agnostic: HTTP/serial/UDP ingress options) | `/api/ota/*`; `ota.begin`, `ota.commit` |
| `wifi` | Planned | 4 | AP/client connectivity, reconnect strategy, network state events | `/api/wifi/config`, `/api/wifi/status`; `wifi.*` commands/queries |
| `preset` | Planned | 4 | Preset CRUD, apply, cycle scheduling | `/api/presets`; `preset.save`, `preset.apply`, `preset.delete` |
| `mqtt` | Planned | 4 | Broker connectivity, pub/sub control bridge, autodiscovery, MQTT control ingress | `/api/mqtt/config`, `/api/mqtt/status`; `mqtt.*` commands; hosted adapter: `mqtt` |
| `mdns` | Planned | 5 | Local service advertisement (`*.local`) | `/api/mdns/config`, `/api/mdns/status` |
| `ntp` | Planned | 5 | Time sync, timezone rules, timed action support | `/api/ntp/config`, `/api/ntp/status`; `time.sync` |
| `http` | Planned | 6 | HTTP server hosting, core API registration, module route host, HTTP control ingress | `/api/*` core routes; module route registration hooks; hosted adapter: `http` |
| `ui.extensions.*` (family) | Planned | 5 | Module-provided A6 UI extensions (settings/effect editor/overrides) | `/api/ui/extensions` descriptors |
| `sensors.*` (family) | Planned | 6 | Sensor polling modules (environment/audio/etc.) | Module-specific `/api/<module>/status`, state slice queries |
| `ir` | Planned | 6 | IR command ingestion and mapping to control contracts | `/api/ir/config`, `ir.*` commands |
| `dmx` | Planned | 6 | DMX protocol ingress/egress interoperability and control integration | `/api/dmx/config`, `/api/dmx/status`; mapped command/query bindings |
| `e131` | Planned | 6 | E1.31/sACN ingress hosting and control-plane mapping | `/api/e131/config`, `/api/e131/status`; hosted adapter: `e131` |
| `artnet` | Planned | 6 | Art-Net ingress hosting and control-plane mapping | `/api/artnet/config`, `/api/artnet/status`; hosted adapter: `artnet` |
| `output.builder.*` (family) | Planned | 7 | Custom protocol/transport builders for `IPixelBus` | A3 output-builder registrations + descriptor support for custom pixel output implementations |


Notes:

- `effects.*`, `output.builder.*`, `ui.extensions.*`, and `sensors.*` are module families that may contain multiple concrete modules.
- Requested ordering is encoded: `effects.*` rank < `ddp.control` rank < `ota` rank < `wifi/preset` rank < `mdns/ntp` rank < `http` rank.

## Module Capability Taxonomy

- `Connectivity`: wifi, mqtt, mdns.
- `Control Adapters`: serial.control, ddp.control, http, mqtt, e131, artnet (when hosting ingress).
- `Control Integrations`: ir, dmx, e131, artnet.
- `State/Automation`: preset, ntp.
- `Runtime Extension`: effects.*, output.builder.*, sensors.*.
- `UX Extension`: ui.extensions.*.

Each module should declare at least:

- `name`, `rank`, `status`,
- control contracts (`commands`, `queries`),
- route endpoints,
- optional A6 UI extensions.

When applicable, modules should also declare:

- `hostedAdapters` (transport ingress hosted by the module).

Adapter conformance rule:

- Module-hosted adapters are still A5 adapters: thin transport/framing + auth, no duplicated business logic.
- All module-hosted ingress paths must dispatch through A2 command/query services and emit standard envelopes.

## Integration Contracts

- A7→A2: modules register command/query handlers during setup.
- A7→A5: route and adapter visibility derived from capability metadata.
- A7→A8: module health, error counts, and readiness exported diagnostically.
- A7→A1: module rank informs startup ordering defaults and operator-facing importance.
- A7→A3: module families may register output builder providers.
- A7→A4: modules may register effect and palette/generator catalog entries.
- A7→A6: module capability metadata includes UI extension descriptors for runtime mounting.

## Safety/Isolation Rules

- Module `loop()` must not block render-critical paths.
- Long IO operations must use async/event-driven patterns where available.
- Module-to-module calls occur through contracts/events, not direct mutable object sharing.

## Backlog Breakdown

- A7.1 Module capability descriptor format and serialization.
- A7.2 CQRS registration hook implementation and manager orchestration.
- A7.3 Module health heartbeat + diagnostic integration.
- A7.4 Module conformance tests (lifecycle, contracts, isolation).
- A7.5 Known module catalog bootstrap and status tracking.
- A7.6 Module family scaffolds (`effects.*`, `output.builder.*`, `ui.extensions.*`, `sensors.*`).

## Ticket Seeds (Ready for Tracking)

### A7-T1 Known Module Catalog Bootstrap

- Story: Seed module manager with the known baseline catalog and expose status/rank metadata.
- Depends on: A7.1.
- Deliverables:
    - catalog DTO,
    - status transitions (`Planned/Stubbed/Implemented`),
    - `/api/modules` projection parity.
- DoD:
    - UI/control adapters can enumerate module catalog with status and capability surface.

### A7-T2 Rank-0 Baseline Module Set

- Story: Implement and register rank-0 baseline module(s), starting with `serial.control`, with startup guardrails.
- Depends on: A1-T3, A7.2.
- Deliverables:
    - module registration wiring,
    - rank-aware startup ordering,
    - degraded/faulted transitions.
- DoD:
    - missing/failing rank-0 module produces expected A1 startup outcome.

### A7-T3 Optional Module Wave 1

- Story: Scaffold and register next-ranked modules (`effects.*`, `ddp.control`, `ota`, `wifi`, `preset`, `mdns`, `ntp`, `http`, then remaining rank wave).
- Depends on: A7-T1, A7.2.
- Deliverables:
    - module stubs + capability metadata,
    - route + CQRS registration hooks,
    - health reporting surface.
- DoD:
    - optional module failures degrade gracefully without render-path instability.

## Acceptance Criteria

- Newly added module can expose controls in REST/Serial/DDP without adapter-specific code.
- Module capability list is complete and machine-consumable.
- Module failure results in isolated degradation, not global instability.
- Known module catalog is explicitly represented with status and rank, and reflected in discovery responses.

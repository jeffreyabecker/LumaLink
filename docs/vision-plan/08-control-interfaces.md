# PicoLED — Control Interfaces

## Overview

Web UI + REST is important, but it is not the only control path and should not be treated as the authoritative one.

PicoLED should support **peer-level control interfaces** where:

- Web/REST,
- Serial,
- DDP,

can each fully control the system with comparable sophistication and correctness.

The architecture goal is capability parity at the command/query layer, with transport-specific differences only in framing, auth, and delivery semantics.

Implementation status note:

- The repo now has a unified message-runtime parallel port under `src/msgbus/`.
- That new path provides the shared typed `MessageBus`, explicit JSON binding registration, endpoint registration helpers, and a `JsonDocument` dispatcher wrapper.
- The existing `CommandBus`, `QueryBus`, and `ControlDispatcher` remain the active legacy surface until caller migration is completed in a later replacement phase.
- Commands and queries remain useful domain vocabulary, but they should no longer imply separate runtime transport lanes.

Control-hosting rule:

- Serial control, DDP control, and HTTP/REST control should all be hosted by modules.
- The web control surface should be delivered through the `http` module plus `ui.extensions.*` runtime contributions rather than a special kernel-owned UI path.
- Adapters remain thin, but their lifecycle, discovery metadata, and enable/disable behavior should follow the module system.

---

## Problem Statement

In many LED systems, HTTP becomes the implicit source of truth and other interfaces become second-class adapters. This causes:

- Feature drift (some features only available in web routes).
- Inconsistent behavior between interfaces.
- Duplicate validation and business logic.
- Hard-to-debug race conditions when multiple interfaces mutate state.

PicoLED should avoid this by defining one core control model and exposing it through multiple transports.

---

## Design Principles

1. **Transport-agnostic core**
   - Business logic lives in shared command/query services, not in endpoint handlers.

2. **Peer-level interfaces**
   - Serial and DDP are first-class control interfaces, not debug-only or reduced subsets.

3. **Single validation path**
   - All writes pass through the same validation and policy rules regardless of ingress interface.

4. **Deterministic conflict handling**
   - Concurrent commands from different interfaces follow explicit ordering and conflict rules.

5. **UI is a client, not the authority**
   - Web UI consumes query APIs and emits commands like any other control client.

6. **Transport hosts are modules**
   - `serial.control`, `ddp.control`, and `http` own their ingress adapters as module-hosted control surfaces.

---

## Interface Roles

### REST / Web UI

- Human-facing control and configuration UX.
- Module discovery and rich metadata-driven forms.
- Strong fit for setup, diagnostics, and complex editing.

### Serial

- Local/recovery control when network is unavailable.
- Scriptable automation from host tools.
- Device provisioning and low-level operational workflows.

### DDP

- Real-time external control path for pixel data / streaming use cases.
- Interoperability with lighting tools and controllers.
- Can operate concurrently with local effect/config control with explicit precedence rules.

---

## CQRS Requirement

Configuration and runtime-control services should follow CQRS:

- **Commands** mutate state through explicit intent messages.
- **Queries** return read models optimized for clients.

Do not couple read DTOs directly to mutation internals.

### Command Side

Commands remain intent categories over the shared message runtime. They should not require a distinct runtime bus once migration completes.

Command handlers should provide:

- Intent-specific command contracts (e.g., `SetBrightness`, `ApplySegmentEffect`, `SetPaletteSelection`).
- Centralized validation and authorization.
- Idempotency where practical.
- Clear success/failure outcomes with machine-readable errors.
- Event emission for state-change notifications.

Current command acceptance seam:

- Each command type registers one `ICommandHandler<TCommand>` with `CommandBus`.
- `ICommandHandler<TCommand>::execute()` returns `std::expected<CommandResult, std::vector<CommandValidationResult>>`.
- Handlers own staged validation ordering and should evaluate `Schema`, then `Semantic`, then `Policy` rules before accepting execution.
- Handlers may accumulate multiple failures within the first failing stage and return them through `unexpected(...)`.
- `CommandBus` remains responsible for dispatch, correlation ids, and execution observation.
- `CommandBus::execute()` still collapses validation failures back into `CommandResult` for compatibility-oriented callers that only consume the legacy command-result shape.
- `CommandBus::executeDetailed()` exposes the full expected-based command result for transport and dispatcher code that needs the full validation vector.
- The control response envelope may now carry the full `validationErrors` array while still promoting the first failure into the top-level outward `code` and `message` fields.

Unified-runtime direction:

- The new `src/msgbus/` path uses one typed `MessageBus` runtime for all message categories.
- Command-style messages should migrate onto that shared runtime through control-owned endpoint registration helpers rather than through a separate command-only transport lane.
- JSON request and response serialization now belongs to explicit control-boundary bindings and the `JsonDocument` dispatcher wrapper, not to command DTOs or handler internals.

### Query Side

Queries remain read-model categories over the shared message runtime. They should not require a distinct runtime bus once migration completes.

Query services should provide:

- Stable, versioned read models for clients.
- Interface-neutral views of state (same meaning across REST/Serial/DDP).
- Capability and schema discovery for dynamic clients.
- Efficient snapshots for constrained devices.

Unified-runtime direction:

- Query-style messages should migrate through the same `MessageBus` runtime used by commands and any future message categories.
- Query-specific behavior should stay in the contract and handler semantics, not in a separate runtime transport stack.
- Boundary serialization should continue to happen through control-owned JSON bindings and the `JsonDocument` dispatcher wrapper.

---

## Control Plane Architecture

```
Clients
   ├─ Web UI
   ├─ CLI/Tools
   └─ Controllers
                │
                ▼
Module-Hosted Control Surfaces
   ├─ http
   │   └─ HttpControlAdapter
   ├─ serial.control
   │   └─ SerialControlAdapter
   └─ ddp.control
         └─ DdpControlAdapter
                │
                ▼
Control Application Layer (transport-agnostic)
   ├─ MessageBus (parallel-port runtime under `src/msgbus/`)
   ├─ Endpoint registration helpers + JSON binding registry
   ├─ JsonDocument dispatcher wrapper / module-facing JSON dispatcher
   ├─ Legacy CommandBus / QueryBus / ControlDispatcher compatibility surface
   └─ Handler-owned Validation + Policy + Concurrency rules
                │
                ▼
Domain + Services
   ├─ ConfigurationManager
   ├─ OutputManager / Rendering services
   ├─ EffectManager / ModuleManager
   └─ Persistence + event queue
```

Adapters should remain thin and never duplicate domain rules, but they should still be owned and surfaced by modules for lifecycle, discovery, and capability reporting.

Implementation note:

- `src/msgbus/` is the intended shared runtime path for future control dispatch.
- JSON decode and encode behavior is now modeled as an explicit control-boundary concern through message bindings rather than as an implicit requirement on all message contracts.
- `MessageEndpointRegistrar` is the intended one-call helper for wiring typed handler registration plus transport serialization at the control boundary.
- `IJsonDocumentDispatcher` is the intended module-facing seam for adapters or modules that should only know about transport-shaped `JsonDocument` requests and responses.
- The legacy control buses remain in place until a later replacement phase ports callers and handlers incrementally.
- The command bus no longer owns a separate validator-registration path.
- Validation orchestration lives with the registered command handler for that command type.
- Transport adapters should decode once, dispatch once, and rely on the shared command handler seam rather than introducing adapter-local semantic validation forks.
- Adapter-facing response envelopes should preserve the full validation vector when a command is rejected before execution, rather than collapsing transport-visible error detail to one failure entry.
- For concrete in-tree guidance today, treat `src/msgbus/system/SystemControlMessages.h` plus `src/msgbus/system/SystemControlMessageRegistration.h` as the known-good control-message pattern to copy when introducing new `src/msgbus/` domains.

---

## Minimum Capability Parity

At minimum, all interfaces should be able to:

- Read current power/brightness/transition state.
- Read and modify segment assignment and effect selection.
- Read and modify effect parameters and palette selection.
- Discover module capabilities and relevant control endpoints/topics/commands.

Preset note:

- Preset-oriented commands and queries can be added later, but they are not part of the minimum first-pass control contract.

Where transport constraints exist (e.g., payload size), use chunking/paging or alternative framing, not feature removal.

---

## Concurrency and Precedence

PicoLED should define explicit multi-interface arbitration:

- Global ordering model for commands (task/queue-based, monotonic application).
- Explicit policy for streaming-vs-local control precedence (e.g., DDP override window).
- Clear ownership/scoping rules for global state vs segment state.
- Observable source tagging for mutations (`source=http|serial|ddp`).

This should integrate with task/queue architecture from [11-freertos-tasks.md](11-freertos-tasks.md).

---

## API and Protocol Implications

- REST routes in the `http` module should be an adapter over command/query services.
- Serial protocol in the `serial.control` module should expose the same command/query intents with compact framing.
- DDP integration in the `ddp.control` module should map stream and control intents into the same internal command model where applicable.
- Module-provided controls should register command/query contracts once and be available through all interfaces.
- The web control experience should be hosted by the `http` module and extended through `ui.extensions.*` descriptors rather than a separate non-module UI control path.

Migration note:

- While the legacy control buses remain active, adapters may still enter through `ControlDispatcher`.
- The replacement target is one shared `src/msgbus/` runtime plus control-owned JSON binding and dispatch seams.
- Caller migration and legacy retirement remain deferred until the new path is fully implemented and vetted.

Serial hosting note:

- `serial.control` should use the Arduino serial interface directly on device rather than introducing a second runtime transport abstraction for UART/USB serial.
- On RP Pico targets, `serial.control` should support an optional configuration field that selects `Serial`, `Serial1`, or `Serial2` as the bound interface.
- Default to `Serial` when no explicit selection is configured.
- Native tests may still use a fake or shimmed stream implementation so framing and CQRS dispatch can be exercised on host builds.

Implementation note:

- All control interfaces should use JSON as the canonical command/query payload model.
- HTTP/REST already treats JSON as part of the external contract.
- DDP control-plane messages should also use JSON for command/query payloads and envelopes; this note does not change the separate binary pixel-streaming side of DDP when that is in use.
- The serial control interface should use JSON as well, with transport-specific framing such as line-delimited JSON, length-prefixed JSON, or another bounded framing format chosen for reliability, layered directly over the configured Arduino serial interface.
- Transport differences should be limited to framing, auth, delivery, and payload-size constraints, not to semantic payload shape.
- Command ids, query ids, parameter objects, error envelopes, and discovery payloads should retain the same JSON meaning across HTTP, serial, and DDP control surfaces.

---

## UX Implications

Because Web UI is a peer client, it should:

- Reflect authoritative state from query models (not local assumptions).
- Surface external mutations quickly (e.g., Serial/DDP-originated changes).
- Show conflict/override states clearly (especially during streaming control).
- Stay phone-first and simple for common operations.

---

## Phased Adoption

1. Define common command/query contracts for core rendering/config operations.
2. Refactor the `http` module's REST handlers to call those services only.
3. Add `serial.control` module parity for core commands/queries.
4. Add `ddp.control` module integration for peer-level operation.
5. Add web `ui.extensions.*` integration on top of the `http` module using build-selected module metadata.
6. Add cross-interface conformance tests for parity and conflict semantics.

---

## Success Criteria

- Any operation available in Web/REST is also available via Serial and DDP (or documented transport-equivalent).
- Validation and conflict semantics are identical regardless of ingress interface.
- Adding a new command/query does not require duplicating business logic in adapters.
- Users can fully operate and recover the system without relying solely on the web UI.

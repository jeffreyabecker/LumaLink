# PicoLED — Control Interfaces

## Overview

Web UI + REST is important, but it is not the only control path and should not be treated as the authoritative one.

PicoLED should support **peer-level control interfaces** where:

- Web/REST,
- Serial,
- DDP,

can each fully control the system with comparable sophistication and correctness.

The architecture goal is capability parity at the command/query layer, with transport-specific differences only in framing, auth, and delivery semantics.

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

Command handlers should provide:

- Intent-specific command contracts (e.g., `SetBrightness`, `ApplySegmentEffect`, `SavePreset`).
- Centralized validation and authorization.
- Idempotency where practical.
- Clear success/failure outcomes with machine-readable errors.
- Event emission for state-change notifications.

### Query Side

Query services should provide:

- Stable, versioned read models for clients.
- Interface-neutral views of state (same meaning across REST/Serial/DDP).
- Capability and schema discovery for dynamic clients.
- Efficient snapshots for constrained devices.

---

## Control Plane Architecture

```
Clients
  ├─ Web UI (HTTP)
  ├─ CLI/Tools (Serial)
  └─ Controllers (DDP)
           │
           ▼
Ingress Adapters (transport parsing + auth + framing)
  ├─ HttpControlAdapter
  ├─ SerialControlAdapter
  └─ DdpControlAdapter
           │
           ▼
Control Application Layer (transport-agnostic)
  ├─ CommandBus / CommandHandlers
  ├─ QueryServices / ReadModels
  └─ Validation + Policy + Concurrency rules
           │
           ▼
Domain + Services
  ├─ ConfigurationManager
  ├─ OutputManager / Rendering services
  ├─ ModuleManager
  └─ Persistence + event queue
```

Adapters should remain thin and never duplicate domain rules.

---

## Minimum Capability Parity

At minimum, all interfaces should be able to:

- Read current power/brightness/transition state.
- Read and modify segment assignment and effect selection.
- Read and modify effect parameters and palette selection.
- Read and apply presets.
- Discover module capabilities and relevant control endpoints/topics/commands.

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

- REST routes should be an adapter over command/query services.
- Serial protocol should expose the same command/query intents with compact framing.
- DDP integration should map stream and control intents into the same internal command model where applicable.
- Module-provided controls should register command/query contracts once and be available through all interfaces.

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
2. Refactor HTTP handlers to call those services only.
3. Add serial adapter with parity for core commands/queries.
4. Add DDP control-plane integration for peer-level operation.
5. Add cross-interface conformance tests for parity and conflict semantics.

---

## Success Criteria

- Any operation available in Web/REST is also available via Serial and DDP (or documented transport-equivalent).
- Validation and conflict semantics are identical regardless of ingress interface.
- Adding a new command/query does not require duplicating business logic in adapters.
- Users can fully operate and recover the system without relying solely on the web UI.

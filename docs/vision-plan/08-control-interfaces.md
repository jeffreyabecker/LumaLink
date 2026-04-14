# LumaLink — Control Interfaces

## Overview

Web UI + REST is the only shipped control path in the current repo state.

The longer-term architecture may still support **peer-level control interfaces** where:

- Web/REST,
- DDP,

can each fully control the system with comparable sophistication and correctness.

That parity goal remains future-looking. The old serial-control path has been removed as part of the control-plane teardown backlog, so this document should not be read as claiming active serial support in the current implementation.

Implementation status note:

- The Phase E teardown removed the old `src/msgbus/` runtime and the built-in control catalog from the shipped repo state.
- The surviving in-tree control surface is module-hosted HTTP plus the remaining legacy control ownership seams where they are still used internally.
- Any future shared control runtime must be introduced by a separate replacement backlog rather than by reviving the deleted msgbus files.
- Commands and queries remain useful domain vocabulary, but they should no longer imply separate runtime transport lanes.

Control-hosting rule:

- Surviving control transports should be hosted by modules.
- The web control surface should be delivered through the `http` module plus `ui.extensions.*` runtime contributions rather than a special kernel-owned UI path.
- Adapters remain thin, but their lifecycle, discovery metadata, and enable/disable behavior should follow the module system.

---

## Problem Statement

In many LED systems, HTTP becomes the implicit source of truth and other interfaces become second-class adapters. This causes:

- Feature drift (some features only available in web routes).
- Inconsistent behavior between interfaces.
- Duplicate validation and business logic.
- Hard-to-debug race conditions when multiple interfaces mutate state.

LumaLink should avoid this by defining one core control model and exposing it through multiple transports.

---

## Design Principles

1. **Transport-agnostic core**
   - Business logic lives in shared command/query services, not in endpoint handlers.

2. **Peer-level interfaces**
   - Any future non-HTTP interfaces should be first-class control interfaces, not debug-only or reduced subsets.

3. **Single validation path**
   - All writes pass through the same validation and policy rules regardless of ingress interface.

4. **Deterministic conflict handling**
   - Concurrent commands from different interfaces follow explicit ordering and conflict rules.

5. **UI is a client, not the authority**
   - Web UI consumes query APIs and emits commands like any other control client.

6. **Transport hosts are modules**
   - Surviving transport modules should own their ingress adapters as module-hosted control surfaces.

---

## Interface Roles

### REST / Web UI

- Human-facing control and configuration UX.
- Module discovery and rich metadata-driven forms.
- Strong fit for setup, diagnostics, and complex editing.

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

Replacement direction:

- Future command-side unification should be designed as explicit replacement architecture work, not as restoration of the removed `src/msgbus/` runtime.
- JSON request and response serialization should remain boundary-owned rather than being pushed back into generic runtime infrastructure.

### Query Side

Queries remain read-model categories over the shared message runtime. They should not require a distinct runtime bus once migration completes.

Query services should provide:

- Stable, versioned read models for clients.
- Interface-neutral views of state (same meaning across REST and any future non-HTTP control surface).
- Capability and schema discovery for dynamic clients.
- Efficient snapshots for constrained devices.

Replacement direction:

- Query-side unification remains a future architecture problem and should not assume the deleted msgbus runtime returns.
- Query-specific behavior should stay in contract and handler semantics, not in a transport-specific bus split.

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
   └─ ddp.control
         └─ DdpControlAdapter
                │
                ▼
Control Application Layer (transport-agnostic)
   ├─ Legacy CommandBus / QueryBus / ControlDispatcher ownership seams
   ├─ Explicit HTTP contracts and browser-facing API clients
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

Current implementation note:

- The `http` module now follows that adapter rule more directly than the earlier controller plus service split implied.
- System-oriented HTTP routes adapt over the kernel `SystemControlService` seam.
- Rendering routes still use dedicated rendering read and mutation services because they normalize lookup and mutation outcomes in a transport-neutral way.
- Catalog and preset HTTP routes now talk directly to their authoritative owners when an intermediate service would only forward calls.
- Backend OpenAPI publication remains a developer-facing transport aid rather than a control-side ownership seam, so production-oriented firmware builds may compile it out through `LUMALINK_ENABLE_HTTP_OPENAPI=0` without changing the underlying HTTP adapter semantics.

Implementation note:

- The old `src/msgbus/` path is gone from the shipped architecture.
- JSON decode and encode behavior should remain an explicit boundary concern owned by the transport or API layer that exposes it.
- The legacy control buses remain in place until a later replacement phase ports callers and handlers incrementally.
- The command bus no longer owns a separate validator-registration path.
- Validation orchestration lives with the registered command handler for that command type.
- Transport adapters should decode once, dispatch once, and rely on the shared command handler seam rather than introducing adapter-local semantic validation forks.
- Adapter-facing response envelopes should preserve the full validation vector when a command is rejected before execution, rather than collapsing transport-visible error detail to one failure entry.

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

LumaLink should define explicit multi-interface arbitration:

- Global ordering model for commands (task/queue-based, monotonic application).
- Explicit policy for streaming-vs-local control precedence (e.g., DDP override window).
- Clear ownership/scoping rules for global state vs segment state.
- Observable source tagging for mutations (`source=http|ddp|...`).

This should integrate with task/queue architecture from [11-freertos-tasks.md](11-freertos-tasks.md).

---

## API and Protocol Implications

- REST routes in the `http` module should be an adapter over command/query services.
- DDP integration in the `ddp.control` module should map stream and control intents into the same internal command model where applicable.
- Module-provided controls should register command/query contracts once and be available through all interfaces.
- The web control experience should be hosted by the `http` module and extended through `ui.extensions.*` descriptors rather than a separate non-module UI control path.

Migration note:

- While the legacy control buses remain active, adapters may still enter through `ControlDispatcher`.
- Future replacement work should use explicit service and adapter boundaries rather than restoring the removed `src/msgbus/` runtime.
- Caller migration and legacy retirement remain deferred until the new path is fully implemented and vetted.

Serial note:

- The legacy `serial.control` module has been removed from the current architecture.
- If serial control returns later, it should do so under a separate replacement backlog rather than by preserving the removed msgbus-era framing model.

Implementation note:

- All control interfaces should use JSON as the canonical command/query payload model.
- HTTP/REST already treats JSON as part of the external contract.
- DDP control-plane messages should also use JSON for command/query payloads and envelopes; this note does not change the separate binary pixel-streaming side of DDP when that is in use.
- Transport differences should be limited to framing, auth, delivery, and payload-size constraints, not to semantic payload shape.
- Command ids, query ids, parameter objects, error envelopes, and discovery payloads should retain the same JSON meaning across HTTP and any future non-HTTP control surfaces.

---

## UX Implications

Because Web UI is a peer client, it should:

- Reflect authoritative state from query models (not local assumptions).
- Surface external mutations quickly (e.g., DDP-originated changes).
- Show conflict/override states clearly (especially during streaming control).
- Stay phone-first and simple for common operations.

---

## Phased Adoption

1. Define common command/query contracts for core rendering/config operations.
2. Refactor the `http` module's REST handlers to call those services only.
3. Add `ddp.control` module integration for peer-level operation.
4. Re-evaluate whether serial should return under the replacement control backlog.
5. Add web `ui.extensions.*` integration on top of the `http` module using build-selected module metadata.
6. Add cross-interface conformance tests for parity and conflict semantics.

---

## Success Criteria

- Any operation available in Web/REST is also available via the surviving non-HTTP control interfaces that the replacement architecture intentionally ships (or documented transport-equivalent).
- Validation and conflict semantics are identical regardless of ingress interface.
- Adding a new command/query does not require duplicating business logic in adapters.
- Users can fully operate and recover the system without relying solely on the web UI.


# PicoLED HardwareManager Integration Backlog

Purpose: make `HardwareManager` the real kernel-owned authority for runtime hardware claims, collapse duplicate command intake work that reparses heavy payloads, simplify hardware-owner identity, expose read-only hardware diagnostics through the system control surface, and require services or modules to claim resources through the manager instead of treating ownership as implicit.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

The current codebase has the initial `HardwareManager` shape, but it is not yet the authoritative runtime gate the architecture wants:

- `HardwareManager` already owns resource-pool metadata and an allocation table, but current in-tree usage is effectively limited to built-in platform reservations such as the CYW43 Wi-Fi claim path.
- The current ownership model splits identity across `HardwareOwner` plus a free-form `ownerKey`, which creates two competing notions of ownership and makes dynamic owners such as module instances or output instances awkward to model consistently.
- The control path currently decodes and validates command payload JSON in `ControlDispatcher`, then the `CommandBus` runs its own validator pipeline again before execution. That separation is acceptable for lightweight commands but becomes wasteful for heavier payloads and gets worse if adapters introduce explicit validate-then-execute flows.
- `SystemControlService` currently exposes reboot, turn-off-lights, and system-state scaffolding only. There is no system query surface for hardware resource pools, active claims, or owner-scoped allocation diagnostics.
- Services that should arbitrate real hardware use such as rendering, output adoption, serial transport, and other peripheral-owning modules are not yet consistently claiming and releasing resources through `HardwareManager`, so exclusivity is weaker than the intended ownership model.

## Design Direction

- `HardwareManager` remains the single runtime writer for hardware resource inventory and the allocation table.
- Control ingress should deserialize each command payload once per request. Schema validation, semantic validation, and execution should all operate on the same decoded command instance or a normalized intake object derived from it.
- Hardware ownership should become one canonical identifier, not an enum-plus-key pair. The preferred direction is a stable owner id string as the source of truth, with optional compile-time hashing or a thin value type for compact storage and faster comparison.
- The system control surface may expose hardware-manager read models and queries, but it must not expose commands that mutate allocations directly.
- Services, managers, and modules that touch hardware must claim required resources before use and release them on teardown, rollback, or reconfiguration.

## Non-Goals

- Do not add adapter-facing commands that allocate, release, or rewrite hardware claims remotely.
- Do not let transports, UI code, or modules bypass `HardwareManager` and mutate the allocation table directly.
- Do not keep both a canonical string owner id and a second public enum-based ownership model once the migration is complete.
- Do not treat the hardware allocation table as persisted configuration; it remains runtime-owned state.
- Do not couple this work to web UI implementation.

## Backlog Phases

## Phase A - Collapse Duplicate Command Intake

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HWM-01 | todo | Audit the current command validate and execute flow across `ControlDispatcher`, `CommandBus`, and baseline handlers | none | The repo has one agreed design note or implementation plan that identifies where decode, contract validation, semantic validation, and execution currently duplicate work |
| HWM-02 | todo | Introduce a single decoded command intake path shared by validation and execution | HWM-01 | A command payload is deserialized once per request, and the decoded command object or normalized intake result is reused through the rest of the pipeline |
| HWM-03 | todo | Ensure validate-only flows reuse the same intake pipeline instead of reparsing payload JSON | HWM-02 | Any explicit validate endpoint, dry-run path, or preflight path uses the same decode and normalization logic as execute |
| HWM-04 | todo | Update handler and service seams so validation and execution share one canonical command shape | HWM-02 | Command-side services no longer need parallel parse-time and execute-time normalization logic for the same command contract |

## Phase B - Canonicalize Hardware Owner Identity

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HWM-05 | todo | Replace `HardwareOwner` plus `ownerKey` with one canonical owner identifier type | none | Hardware claims, lookups, releases, and diagnostics all use one public owner identity representation |
| HWM-06 | todo | Provide stable identifiers for well-known system owners and dynamic instance owners | HWM-05 | Kernel subsystems, adapters, modules, output instances, and other claimants can produce stable owner ids without ad hoc string conventions scattered through call sites |
| HWM-07 | todo | Update `HardwareManager` storage and comparison logic to use the canonical owner id | HWM-05 | Allocation records no longer store split enum and key fields, and owner comparison does not require dual-field matching |
| HWM-08 | todo | Add native tests that cover owner-id equality, owner-scoped release, and migration safety | HWM-06, HWM-07 | Tests prove that static owners and dynamic instance owners compare and release claims correctly |

## Phase C - Expose Read-Only Hardware Queries Through The System Module

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HWM-09 | todo | Define system-domain read models for hardware pools, allocations, and availability | HWM-05 | The control contracts include read-only DTOs that reflect hardware-manager state without exposing internal mutation APIs |
| HWM-10 | todo | Define query contracts for full inventory and focused hardware diagnostics | HWM-09 | The system module can answer queries such as overall resource inventory, active allocations, and optionally owner-scoped or resource-scoped views |
| HWM-11 | todo | Register the hardware queries in the system catalog and dispatcher without adding mutation commands | HWM-09, HWM-10 | Adapters can discover and execute hardware queries through the system control surface, and no hardware-allocation command contracts are published |
| HWM-12 | todo | Add system-query tests for hardware snapshots and catalog exposure | HWM-11 | Native tests cover DTO encoding, query execution, and catalog or dispatcher registration for the new read-only hardware surface |

## Phase D - Make Services And Modules Claim Hardware Explicitly

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HWM-13 | todo | Define lifecycle rules for when a service or module must claim and release hardware resources | HWM-05 | The project has one clear rule set for begin, configure, adopt, rollback, teardown, and module unload paths |
| HWM-14 | todo | Make rendering and output ownership paths claim required GPIO, PIO, DMA, SPI, I2C, UART, or PWM resources through `HardwareManager` | HWM-07, HWM-13 | Output-building or adoption paths fail cleanly when required resources are unavailable, and successful adoption records the claims in `HardwareManager` |
| HWM-15 | todo | Make transport and adapter owners claim their runtime hardware dependencies through `HardwareManager` | HWM-07, HWM-13 | Serial, Wi-Fi-adjacent, or other peripheral-owning adapters and services use explicit claims rather than implicit ownership assumptions |
| HWM-16 | todo | Make module-owned hardware use claim resources through the manager during setup and release them during teardown | HWM-07, HWM-13 | Module code paths that touch hardware have explicit claim and release behavior tied to module lifecycle |
| HWM-17 | todo | Add rollback-safe release behavior for failed reconfiguration and partial startup paths | HWM-14, HWM-15, HWM-16 | Failed setup or reconfiguration does not leak hardware claims, and tests cover partial-claim rollback |

## Phase E - Ownership And CQRS Documentation Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HWM-18 | todo | Update `app-state-ownership.md` to reflect `HardwareManager` as the enforced authority for runtime hardware claims and read-only system projections | HWM-11, HWM-17 | The ownership doc describes the implemented command, query, and lifecycle boundary for hardware allocations |
| HWM-19 | todo | Update `cqrs-contract-boundaries.md` if needed so hardware read models stay query-only and mutation remains owner-local | HWM-11 | The control-boundary doc explicitly reflects the no-hardware-mutation-command rule if the implementation introduces new system DTOs |
| HWM-20 | todo | Document the chosen owner-id scheme and the command-intake consolidation seam in code-facing docs | HWM-04, HWM-07 | Future work has one documented source of truth for owner identity and the shared validate or execute pipeline |

## Verification Gates

- Heavy command payloads are deserialized once per request path rather than separately for decode-time validation and execute-time validation.
- Hardware claims are discoverable through read-only system queries but are not remotely mutable through CQRS commands.
- Resource-owning services fail fast and predictably when claims cannot be acquired.
- Failed startup, teardown, and reconfiguration paths release any partially acquired claims.
- Dynamic owners such as modules and output instances have stable, testable owner identities.

## Exit Criteria

This backlog is complete when:

- `HardwareManager` is the enforced runtime authority for hardware claims rather than a mostly passive registry.
- The command intake path no longer performs avoidable duplicate deserialization for validate and execute flows.
- Hardware ownership is represented by one canonical identifier type instead of `HardwareOwner` plus `ownerKey`.
- The system module exposes hardware diagnostics through queries and read models only.
- Services and modules that touch hardware explicitly claim and release resources through `HardwareManager` across normal and failure paths.
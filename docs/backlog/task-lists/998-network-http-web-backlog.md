# PicoLED Network, HTTP, and Web Backlog

Purpose: consolidate the network-facing module bootstrap work, HTTP/DDP adapter work, web runtime work, and domain-specific REST/web follow-on items that were previously spread across the execution, palette, and effects backlogs.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Consolidation Rules

- Preserve original task IDs from the source backlogs so existing references and dependencies remain valid.
- Keep serial-first and transport-agnostic runtime/domain work in the source backlog that owns the subsystem.
- Track only network, HTTP, DDP, REST, and browser/web runtime work here.

## Current Scope

This backlog now owns:

- network-facing module bootstrap work such as `wifi`, `mqtt`, `mdns`, `ntp`, `http`, `ddp.control`, `e131`, and `artnet`,
- HTTP/DDP transport completion and parity work,
- web runtime bootstrap and `ui.extensions.*` hosting,
- palette and effect REST/web follow-on work that depends on the shared HTTP/web track.

This backlog intentionally does not absorb:

- serial-first control work,
- runtime-only palette/effect contracts that are needed before HTTP/web parity,
- non-network module work such as `dmx`, `ir`, or `output.builder.*`,
- transport-agnostic observability or delivery-hardening tasks.

## Phase A - Transport Test Foundations

Source backlog: [00-execution-backlog-seed.md](00-execution-backlog-seed.md)

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P0-05 | todo | Add native shims for adapter transport boundaries (serial/ddp/http ingress stubs) | A9, A5 | P0-02 | Parity tests can invoke transport-neutral handlers on host |

## Phase B - Network and Web Module Bootstrap

Source backlog: [00-execution-backlog-seed.md](00-execution-backlog-seed.md)

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P5-06 | todo | Bootstrap `wifi` module registration and health reporting | A7 | P5-05 | `wifi` registers in the expected rank slot and exposes healthy/status metadata and planned config/status routes |
| P5-15 | todo | Bootstrap `mqtt` module registration and health reporting | A7, A5 | P5-14 | `mqtt` registers in the expected rank slot and exposes healthy/status metadata and planned MQTT contract surfaces |
| P5-16 | todo | Bootstrap `mdns` module registration and health reporting | A7 | P5-15 | `mdns` registers in the expected rank slot and exposes healthy/status metadata and planned route surface |
| P5-17 | todo | Bootstrap `ntp` module registration and health reporting | A7 | P5-16 | `ntp` registers in the expected rank slot and exposes healthy/status metadata and planned route surface |
| P5-18 | todo | Bootstrap `http` module registration, route host shell, and health reporting | A7, A5, A6 | P5-17 | `http` registers as the HTTP route host module, exposes healthy/status metadata, and can consume the baseline module catalog query without owning it |
| P5-19 | todo | Bootstrap `ui.extensions.*` module family registration and health reporting | A7, A6 | P5-18 | `ui.extensions.*` family modules register through the module system and expose planned extension descriptors in module metadata |
| P5-20 | todo | Bootstrap `ddp.control` module registration and health reporting | A7, A5 | P5-19 | `ddp.control` registers in the expected rank slot and exposes healthy/status metadata and planned DDP adapter contracts |
| P5-22 | todo | Bootstrap `e131` module registration and health reporting | A7, A5 | P5-21 | `e131` registers independently and exposes healthy/status metadata and planned ingress/config surfaces |
| P5-23 | todo | Bootstrap `artnet` module registration and health reporting | A7, A5 | P5-22 | `artnet` registers independently and exposes healthy/status metadata and planned ingress/config surfaces |

## Phase C - HTTP, DDP, and Web Runtime Completion

Source backlog: [00-execution-backlog-seed.md](00-execution-backlog-seed.md)

Gate policy:

- Keep this track blocked until `P5-18` is complete.
- `P5-18` is the shell/bootstrap gate for transport-complete HTTP and web runtime work.

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P4-01 | blocked | Implement `http` module REST control dispatch via shared dispatcher | A5, A7 | P5-03, P3-03, P3-01 | REST commands/queries map to CQRS services only through the `http` module and shared control dispatcher |
| P4-02 | blocked | Implement `ddp.control` module dispatch via shared dispatcher | A5, A7 | P5-03, P3-03, P3-01 | DDP control operations map to CQRS services only through the module-hosted adapter and shared control dispatcher |
| P4-03 | blocked | Extend adapter discovery/catalog projection for `http` and `ddp.control` | A5, A7 | P5-03, P4-01, P4-02 | Discovery includes `serial.control`, `http`, and `ddp.control` capabilities consistently |
| P4-04 | blocked | Implement web runtime bootstrap contract for metadata-driven startup through the `http` module | A6, A7 | P5-03, P4-01, P1-07 | Web app can bootstrap from runtime metadata served by the module-hosted HTTP surface |
| P4-05 | blocked | Implement `ui.extensions.*` descriptor endpoint and mount rules | A6, A7 | P5-03, P4-04 | Module-provided settings/effect/editor extensions render correctly |
| P4-06 | blocked | Implement conflict/override UX diagnostics projection | A6, A8 | P5-03, P4-04 | UI can display active overrides and reasons |
| P4-07 | blocked | Add adapter parity tests across REST/Serial/DDP | A5, A9 | P5-03, P0-09, P3-09, P4-01, P4-02 | Shared operations produce equivalent status/state outcomes |
| P4-08 | blocked | Add web runtime contract tests for bootstrap payloads | A6, A9 | P5-03, P4-04 | Payload schema changes fail contract tests |
| P4-09 | blocked | Bind file-backed HTTP routes to the shared HTTP-library-compatible filesystem seam | A6, A11 | P5-18, ARD-08, ARD-10 | The `http` module consumes file adapters compatible with `HttpServerAdvanced::IFileSystem` instead of Arduino `FS` and `File` types for static assets or other file-backed responses |

## Phase D - Palette REST and Web Follow-on

Source backlog ownership: runtime palette foundations are captured in [00-execution-backlog-seed.md](00-execution-backlog-seed.md), while the REST/web follow-on tasks live here.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PAL-25 | blocked | Add REST/web palette catalog endpoints once web adapters are unblocked | PAL-24 | HTTP adapter exposes palette catalog data using the same CQRS contracts as serial |
| PAL-26 | blocked | Build a web palette browser and selector tied to runtime catalog data | PAL-25 | UI can list palettes, inspect metadata, and select active palettes without hard-coded catalogs |
| PAL-27 | blocked | Build a web editor for fixed-stop palettes with create/update/delete flows | PAL-26 | UI edits round-trip through firmware contracts and persist through the future palette-definition storage model once introduced |
| PAL-28 | blocked | Add generator palette editing UI and validation messaging | PAL-26, PAL-18 | UI can edit generator-backed palettes using the documented registry ids and params |
| PAL-29 | blocked | Add display-oriented palette assignment flows in the current system UI | PAL-26, PAL-27, PAL-28, PAL-20 | Users can assign palettes to the display/effect path through the same runtime catalog used by firmware |
| PAL-32 | blocked | Add adapter parity tests for palette catalog commands and queries | PAL-24, PAL-25 | Serial and REST return equivalent outcomes for shared palette operations |

## Phase E - Effects REST and Web Follow-on

Source backlog: [03-effects-implementation-backlog.md](03-effects-implementation-backlog.md)

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-35 | blocked | Add REST/web effect catalog and effect assignment endpoints | FX-33, FX-34 | HTTP adapter exposes the same effect catalog and assignment flows once the shared HTTP/web track is unblocked |
| FX-36 | blocked | Build metadata-driven web controls for effect parameters and module-provided effect grouping | FX-35 | UI renders typed controls from effect metadata rather than hard-coded per-effect widgets |

## Sequencing Notes

- Build and register the network-hosting modules before expecting transport-complete HTTP or DDP behavior.
- Treat `P5-18` as the bootstrap gate for the rest of the HTTP/web runtime track.
- Keep file-backed HTTP work aligned with the shared filesystem migration in [999-arduino-removal-backlog.md](999-arduino-removal-backlog.md) so host and firmware HTTP adapters do not grow a second Arduino-specific file path.
- Keep palette and effect web work blocked until the shared HTTP adapter and web runtime surfaces exist.
- Preserve serial-first parity and runtime metadata work in the source domain backlogs; this backlog starts where HTTP/web parity begins.

## Source Backlog Mapping

- [00-execution-backlog-seed.md](00-execution-backlog-seed.md) now owns the non-network execution spine and cross-cutting system work.
- [00-execution-backlog-seed.md](00-execution-backlog-seed.md) now also owns palette runtime, storage, diagnostics, smoke, and completion-gate work.
- [03-effects-implementation-backlog.md](03-effects-implementation-backlog.md) now owns effect runtime, registry, diagnostics, and module-lifecycle work.
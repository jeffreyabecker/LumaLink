# PicoLED Execution Backlog Seed

Purpose: convert A1-A9 architecture plans into fine-grained, sequence-aware tasks.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency

## Phase 0 - Testing Suite + VS Code Integration (Start Here)

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P0-01 | done | Create PlatformIO native environment (`[env:native]`) in `pio/` composition | A9 | none | `pio test -e native` executes and discovers tests |
| P0-02 | done | Add host-safe compile flags/includes for native lane in `pio/common.ini` | A9 | P0-01 | Native build compiles core services without MCU-only headers |
| P0-03 | todo | Add native shims for clock/timing abstractions used by tests | A9, A8 | P0-01 | Unity tests can use deterministic fake time in native lane |
| P0-04 | done | Add native shims for storage/config filesystem touchpoints | A9, A2 | P0-01 | Config-related tests run on host without Pico FS dependencies |
| P0-05 | todo | Add native shims for adapter transport boundaries (serial/ddp/http ingress stubs) | A9, A5 | P0-02 | Parity tests can invoke transport-neutral handlers on host |
| P0-06 | done | Define Unity test folder convention (`test/a1_*` through `test/a9_*`) | A9 | none | Folder skeleton and naming guide committed |
| P0-07 | done | Add baseline Unity test utilities (`fixtures`, fake clock, fake bus) | A9 | P0-03, P0-06 | Reusable utilities used by at least 2 test files |
| P0-08 | done | Add baseline native smoke test (`test_smoke_native`) | A9 | P0-01, P0-07 | `pio test -e native -f test_smoke_native` passes |
| P0-09 | done | Add parity contract test scaffold for A2/A5 commands (no transport execution assertions yet) | A9, A2, A5 | P0-05, P0-07 | Test scaffold compiles in native lane with placeholder/skipped transport parity cases |
| P0-10 | todo | Add A8 schema golden test scaffold (diagnostics/log event shape) | A9, A8 | P0-07 | Golden schema test runs in native lane |
| P0-11 | done | Add VS Code task: `pio run -e pico2w` | A9 | none | `.vscode/tasks.json` runs firmware build from command palette |
| P0-12 | done | Add VS Code task: `pio run -e native` | A9 | P0-01 | Host build task available and successful |
| P0-13 | done | Add VS Code task: `pio test -e native` | A9 | P0-01, P0-06 | Native test task available and successful |
| P0-14 | done | Add VS Code task: `pio test -e pico2w -f test_smoke` | A9 | none | Device smoke task available |
| P0-15 | done | Add VS Code launch profile for native test debugging | A9 | P0-01, P0-13 | Can debug a selected native Unity test in VS Code |
| P0-16 | done | Update `.vscode/extensions.json` recommendations for PlatformIO/C++ test workflow | A9 | none | Recommended extensions include build/test/debug essentials |
| P0-17 | todo | Add CI job for `pio test -e native` on PRs | A9 | P0-08, P0-09, P0-10 | PR fails when native tests fail |
| P0-18 | todo | Add CI build job for `pio run -e pico2w` | A9 | none | PR fails when firmware build fails |
| P0-19 | todo | Add CI summary artifact for test results and schema snapshots | A9, A8 | P0-17 | CI uploads test report artifacts |
| P0-20 | todo | Document local dev loop for build/test/debug in `docs/usage/` | A9 | P0-11, P0-13, P0-15 | New usage doc gives copy-paste commands and expected outputs |

## Phase 1 - Core Bring-Up (A1 + A2)

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P1-01 | done | Implement boot phase state machine (`configure/setup/begin`) | A1 | P0-18 | Kernel exposes deterministic phase transitions |
| P1-02 | done | Add service dependency validation at boot | A1 | P1-01 | Miswired dependencies fail with stable startup codes |
| P1-03 | done | Implement module fault isolation policy in startup path | A1, A7 | P1-01 | Optional module failures degrade, rank-0 failures block startup as designed |
| P1-04 | done | Add CQRS command bus base interfaces and registration | A2 | P1-01 | Command handlers can register and execute via shared bus |
| P1-05 | done | Add CQRS query bus base interfaces and registration | A2 | P1-01 | Query handlers can register and execute without mutation |
| P1-06 | done | Add shared validation pipeline for all adapters | A2, A5 | P1-04 | Validation behavior is source-consistent (http/serial/ddp) |
| P1-07 | todo | Enforce CQRS serialization and schema contracts | A2 | P1-05 | Commands, queries, and read models satisfy JSON-serializable contracts and expose per-type JSON schema metadata; read models also include `schemaVersion` and `stateVersion` |
| P1-08 | blocked | Defer atomic config persistence batching/debouncing for now | A2 | P1-04 | Deferred until later CQRS/config workload justifies batching complexity |
| P1-09 | done | Add command correlation id propagation contract | A2, A8 | P1-04 | Correlation id appears in command result and diagnostics |
| P1-10 | done | Add native tests for command/query invariants | A2, A9 | P1-04, P1-05 | Tests enforce no query mutation and deterministic command ordering |

Implementation note for `P1-07`:

- Use [../../usage/cqrs-contract-boundaries.md](../../usage/cqrs-contract-boundaries.md) as the boundary guide for separating CQRS contract DTOs from control subsystem implementation and transport support DTOs.
- Use [04-cqrs-json-simplification-backlog.md](04-cqrs-json-simplification-backlog.md) to evaluate whether `P1-07` should keep typed CQRS contracts as-is, move to external codecs, or adopt more JSON-owned command flow.

## Phase 2 - Output + Rendering Foundations (A3 + A4)

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P2-01 | done | Implement output descriptor validation pipeline | A3 | P1-04 | Invalid descriptors return stable error codes |
| P2-02 | done | Implement built-in output builders for stock LumaWave strip/light outputs | A3 | P2-01 | Strip/light/aggregate descriptors build without module providers |
| P2-03 | blocked | Defer builder provider registry for module extensions for now | A3, A7 | P2-02 | Deferred until built-in output builders and core output runtime contracts justify module provider complexity |
| P2-04 | done | Implement deterministic segment-to-output mapping views | A3 | P2-02 | Precomputed mapping windows/chunks pass contract tests for contiguous, sliced, and aggregated outputs |
| P2-05 | done | Implement show-cycle skip/busy policy and counters | A3, A8 | P2-02 | Busy outputs increment metrics and preserve runtime stability |
| P2-06 | done | Implement render pipeline frame loop contract | A4 | P2-02 | Render loop drives outputs with deterministic frame cadence |
| P2-07 | done | Implement palette source registry + generator integration | A4, A7 | P2-06 | Static and generated palettes are queryable/runtime-selectable |
| P2-08 | todo | Implement effect catalog and parameter schema contracts | A4, A6 | P2-06 | `/api/effects` metadata parity with runtime effect bindings |
| P2-09 | todo | Implement module add/remove behavior for effects/palettes | A4, A7 | P2-07, P2-08 | Removal triggers fallback/rebind without crash |
| P2-10 | blocked | Defer native tests for output builder resolution order until module provider registry exists | A3, A9 | P2-03 | Deferred until module provider registration is implemented |

Implementation note for `P2-02`:

- Treat built-in output `type` values as protocol-family identifiers, not materialized protocol aliases.
- For protocol families with meaningful type parameters, the config must specify the full parameter set needed to choose the concrete LumaWave descriptor/builder.
- For `Ws2812x`, use one config shape and always specify channel order, timing profile, protocol color model, and idle-high behavior rather than creating separate config types for each alias/materialization.
- Built-in builders should map that explicit family + parameter set to the concrete stock LumaWave strip/light implementation during validation/build, keeping schema/runtime naming stable even if the underlying descriptor aliases change.

## Phase 3 - Serial-First Control Adapter (A5)

Implementation note:

- Treat the serial control interface as the `serial.control` module hosting a thin serial adapter over the shared CQRS control core.
- Treat JSON as the canonical command/query payload model for `serial.control`, matching HTTP/REST and the planned `ddp.control` control-plane semantics, with transport-specific framing only.
- On device, `serial.control` should use the native Arduino serial interface directly rather than adding a second transport abstraction; on RP Pico targets this means binding to one configured serial global such as `Serial`, `Serial1`, or `Serial2`.
- Add an optional `serial.control` configuration field for RP Pico targets that selects which Arduino serial interface the module binds to; default to `Serial`, and only require explicit selection when a deployment needs `Serial1` or `Serial2`.

Design note:

- Do not introduce a monolithic `base.control` module that future transport modules inherit from or route through as a second module layer.
- Instead, keep transport ownership in each adapter module (`serial.control`, later `ddp.control`, later `http`) and add a shared control-support layer under the core control domain for reusable request parsing, envelope formatting, discovery projection, and a kernel-owned control dispatcher/registry over the CQRS buses.
- Future modules should map commands and queries through shared control-support helpers and the central dispatcher over the command/query buses, not through an extra runtime module hop or per-adapter command/query switch statements.

Checklist for `serial.control` to fully work:

- Shared adapter result envelope DTOs must exist for command success/failure, query success/failure, `stateVersion`, and `catalogGeneration` reporting.
- Shared serial-safe JSON framing rules must be defined for requests and responses so native tests and device code use one bounded message format.
- Shared control-support helpers must exist for parsing request envelopes, validating required fields, mapping transport requests to command/query dispatch, and formatting response envelopes.
- Shared control dispatch registration must exist so adapters can invoke contracts by id/kind without each transport adapter hardcoding every command/query type.
- A transport-agnostic control catalog projection must exist so `serial.control`, `http`, and `ddp.control` can all advertise the same command/query surface.
- Module state slice conventions must exist so module-owned state can be queried without adapter-specific special casing.
- A first baseline core control contract set must exist for state/apply/query flows; `serial.control` cannot be useful if the only CQRS contracts available are palette-management and module-catalog internals.
- `serial.control` must register as a rank-0 module and expose its hosted-adapter identity and health through the module catalog.
- Device builds should read and write through the configured Arduino serial global (`Serial`, `Serial1`, or `Serial2` on RP Pico) instead of a serial-specific adapter layer.
- Native tests still need a host ingress shim or fake stream boundary so framing, parsing, and dispatch can be exercised without MCU UART dependencies.
- `serial.control` must translate request envelopes into central command/query bus calls using `ControlSource::Serial` and preserve correlation ids and actor/source tagging.
- `serial.control` must expose discovery/catalog responses derived from the shared control catalog rather than hand-maintained serial-only lists.
- Serial diagnostics and parse/validation failures must emit stable envelope codes and observability events consistent with later HTTP/DDP adapters.
- Native tests must cover framing, parsing, dispatch, envelope formatting, discovery responses, and parity against direct command/query bus execution.

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P3-01 | done | Implement adapter result envelope contract | A5, A2 | P1-04, P1-05 | All adapters return shared envelope shape |
| P3-02 | done | Add kernel-owned control dispatcher registry over CQRS buses | A5, A2 | P3-01 | Core can invoke command/query contracts by id and kind without transport-specific switch statements |
| P3-03 | done | Register core and module contracts with the shared control dispatcher | A5, A7 | P3-02, P5-01 | Adding a contract updates dispatcher and catalog registration through one control-core path |
| P3-04 | done | Refactor `serial.control` to framing/context only over shared dispatcher | A5, A7 | P3-03 | Serial adapter owns transport framing, correlation, actor/source tagging, and Arduino serial binding without hardcoded contract dispatch |
| P3-05 | done | Implement `serial.control` command set baseline (state/apply/query) through dispatcher | A5, A2 | P3-04 | Core control flows available over serial without web/network stack |
| P3-06 | done | Implement `serial.control` diagnostics/error envelope parity | A5, A8 | P3-04 | Serial failures emit stable codes and diagnostics events |
| P3-07 | done | Implement adapter discovery/catalog projection endpoint (serial-first) | A5, A7 | P3-03 | Discovery returns `serial.control` capability and version metadata |
| P3-08 | done | Add `serial.control` contract tests (request parsing, validation, responses) | A5, A9 | P3-04, P3-06 | Native tests cover happy/error paths for serial ingress while device builds run through the configured Arduino serial interface |
| P3-09 | done | Add dispatcher and serial parity assertions vs direct CQRS execution | A5, A9 | P0-09, P3-05, P3-08 | Shared dispatcher and `serial.control` outcomes match direct CQRS execution for covered operations |

## Deferred Track - Web + Network Control Adapters and UI Runtime (A5 + A6)

Deferred policy:

- This entire track is deferred until module system bootstrap is complete.
- Unblock gate: `P5-03` done (baseline module wave established).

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

## Phase 5 - Module Ecosystem + Observability + Delivery Hardening (A7 + A8 + A9)

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| P5-01 | done | Implement module capability DTO and `/api/modules` projection | A7 | P1-01 | Module catalog includes rank/status/contracts/endpoints |
| P5-02 | done | Implement rank-aware startup ordering policy | A7, A1 | P5-01 | Startup honors rank with documented failure behavior |
| P5-03 | done | Bootstrap `serial.control` module registration and health reporting | A7, A5 | P5-02, P3-03 | `serial.control` is registered as a rank-0 module and reports healthy status through the module catalog |
| P5-04 | todo | Bootstrap `effects.*` module family registration and health reporting | A7, A4 | P5-03 | First-party `effects.*` modules register through the module system and report healthy status |
| P5-05 | todo | Bootstrap `ota` module registration and health reporting | A7 | P5-04 | `ota` registers in the expected rank slot and exposes healthy/status metadata even before transport-specific flows are complete |
| P5-06 | todo | Bootstrap `wifi` module registration and health reporting | A7 | P5-05 | `wifi` registers in the expected rank slot and exposes healthy/status metadata and planned config/status routes |
| P5-07 | todo | Implement diagnostics service ring buffer + drop accounting | A8 | P1-09 | Diagnostics snapshot includes dropped event counters |
| P5-08 | todo | Implement logger core + redaction + rate limiting | A8 | P5-07 | Logs obey schema, redaction rules, and suppression metrics |
| P5-09 | todo | Implement observability config model + CQRS update commands | A8, A2 | P5-07 | Runtime config updates validate and apply safely |
| P5-10 | todo | Implement cross-core event handoff telemetry (`stateVersionLag`) | A8, A2, A3 | P5-07 | Snapshot reports commit/apply lag and queue pressure |
| P5-11 | todo | Add CI schema golden checks for A8 logs/diagnostics | A8, A9 | P5-08 | Schema drift fails CI with actionable diff |
| P5-12 | todo | Add hardware smoke flow (`boot -> render -> show -> diagnostics`) | A9 | P5-18, P5-07 | Release candidate requires green smoke result |
| P5-13 | todo | Enforce PlatformIO-only CI command policy | A9 | P0-17, P0-18 | CI templates contain only PlatformIO build/test entrypoints |
| P5-14 | todo | Bootstrap `preset` module registration and health reporting | A7, A2 | P5-06 | `preset` registers in the expected rank slot and exposes healthy/status metadata and planned preset contracts |
| P5-15 | todo | Bootstrap `mqtt` module registration and health reporting | A7, A5 | P5-14 | `mqtt` registers in the expected rank slot and exposes healthy/status metadata and planned MQTT contract surfaces |
| P5-16 | todo | Bootstrap `mdns` module registration and health reporting | A7 | P5-15 | `mdns` registers in the expected rank slot and exposes healthy/status metadata and planned route surface |
| P5-17 | todo | Bootstrap `ntp` module registration and health reporting | A7 | P5-16 | `ntp` registers in the expected rank slot and exposes healthy/status metadata and planned route surface |
| P5-18 | todo | Bootstrap `http` module registration, route host shell, and health reporting | A7, A5, A6 | P5-17 | `http` registers as the HTTP route host module, exposes healthy/status metadata, and can consume the baseline module catalog query without owning it |
| P5-19 | todo | Bootstrap `ui.extensions.*` module family registration and health reporting | A7, A6 | P5-18 | `ui.extensions.*` family modules register through the module system and expose planned extension descriptors in module metadata |
| P5-20 | todo | Bootstrap `ddp.control` module registration and health reporting | A7, A5 | P5-19 | `ddp.control` registers in the expected rank slot and exposes healthy/status metadata and planned DDP adapter contracts |
| P5-21 | todo | Bootstrap `dmx` module registration and health reporting | A7 | P5-20 | `dmx` registers independently and exposes healthy/status metadata and planned config/status routes |
| P5-22 | todo | Bootstrap `e131` module registration and health reporting | A7, A5 | P5-21 | `e131` registers independently and exposes healthy/status metadata and planned ingress/config surfaces |
| P5-23 | todo | Bootstrap `artnet` module registration and health reporting | A7, A5 | P5-22 | `artnet` registers independently and exposes healthy/status metadata and planned ingress/config surfaces |
| P5-24 | todo | Bootstrap `sensors.*` module family registration and health reporting | A7 | P5-19 | `sensors.*` family modules register through the module system and expose healthy/status metadata for sensor-owned state routes |
| P5-25 | todo | Bootstrap `ir` module registration and health reporting | A7, A5 | P5-19 | `ir` registers independently and exposes healthy/status metadata and planned IR control contracts |
| P5-26 | blocked | Bootstrap `output.builder.*` module family registration and health reporting | A7, A3 | P2-03 | Deferred until module-provided output builders are unblocked by the provider-registry work |

## Sequencing Notes

- Do not start Phase 1 until Phase 0 baseline tasks (`P0-01` to `P0-18`) are complete.
- Native test coverage should be expanded in every phase; avoid deferring tests to end of project.
- Keep module and adapter features behind documented capability contracts to preserve parity testing.
- Command transport execution-path parity assertions are intentionally deferred until control adapters/modules are implemented (Phase 3).
- Adapter rollout policy: bootstrap `serial.control` first; keep `http`, `ddp.control`, and `ui.extensions.*` focused on registration/health shells here and defer their transport-complete behavior to the later adapter/UI tracks.
- Deferred track policy: keep all `P4-*` items `blocked` until the `http` bootstrap task `P5-18` is complete.

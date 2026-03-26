# PicoLED Native App Host Runtime Backlog

Purpose: convert the native-app host-runtime architecture into a sequence-aware implementation backlog that turns `native_app` into a first-class long-lived desktop process.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Relationship To Other Backlogs

- Use [997-full-native-app.md](997-full-native-app.md) as the umbrella strategy and phase-level roadmap.
- Use [999-arduino-removal-backlog.md](999-arduino-removal-backlog.md) for generic shared-runtime seam extraction.
- Use [998-network-http-web-backlog.md](998-network-http-web-backlog.md) for transport-specific HTTP/REST/web adapter implementation work.
- This backlog owns host-runtime composition, lifecycle, execution, persistence-root policy, and delivery of the `native_app` process itself.

## Phase A - Runtime Root and Bootstrap Seams

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-01 | todo | Define `NativeAppOptions` and startup input contract for `native_app` | A11, A9 | none | The native entrypoint can resolve data-root, asset-root, and listen-policy inputs without embedding those policies inside shared runtime classes |
| NAPP-02 | todo | Define canonical host path policy for mutable data, static assets, logs, cache, and runtime scratch data | A11 | NAPP-01 | Native startup resolves one canonical path bundle once and passes it through explicit runtime dependencies |
| NAPP-03 | todo | Remove hidden native temp-root filesystem selection from shared `App` startup | A11, 997, 999 | ARD-04, NAPP-02 | Shared runtime code no longer chooses `std::filesystem::temp_directory_path()` internally for the native app |
| NAPP-04 | todo | Introduce a native bootstrap seam that constructs logger, filesystem, config root, and runtime graph explicitly | A11, A1 | NAPP-02, NAPP-03, ARD-05 | `src/main_native.cpp` creates the runtime graph through explicit host bootstrap objects instead of the current implicit global-default path |
| NAPP-05 | todo | Add structured startup report and process exit-code policy for `native_app` | A11, A1, A8 | NAPP-04 | Native startup surfaces stable success, degraded, startup-fault, and runtime-fault outcomes with machine-readable diagnostics |

## Phase B - Long-Lived Lifecycle and Host Scheduling

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-06 | todo | Extend the runtime lifecycle model for host use with `Stopping` and `Stopped` semantics | A11, A1 | NAPP-04 | The native runtime can enter a clean stop path without conflating stop with fault |
| NAPP-07 | todo | Introduce a project-owned host task-runner or executor abstraction for native builds | A11, 999 | ARD-01, ARD-04, NAPP-04 | Native builds use an explicit host scheduler seam rather than marking tasks started without executing them |
| NAPP-08 | todo | Rework `Tasks` integration so native task registrations execute real work loops | A11, 997 | NAPP-07 | Native task registration results in live host execution with pacing and orderly stop behavior |
| NAPP-09 | todo | Add a dedicated render-domain executor aligned with `render-loop-lifecycle.md` | A11, A4 | NAPP-07, NAPP-08 | Render-owned state runs on a dedicated host execution domain with fixed-boundary command application and frame cadence |
| NAPP-10 | todo | Add coordinated shutdown and cancellation across control, render, and module executors | A11, A8 | NAPP-06, NAPP-08, NAPP-09 | A stop request can quiesce listeners, drain or cancel work safely, and leave the runtime in `Stopped` rather than leaking background activity |

## Phase C - Persistence, Assets, and Host Runtime State

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-11 | todo | Implement a durable native data-root layout for config, presets, logs, cache, and runtime scratch data | A11, 997 | NAPP-02, NAPP-04 | Native runs use durable host paths instead of simulator-style temp roots and can explain each directory's ownership purpose |
| NAPP-12 | todo | Finish host filesystem seam migration needed for native-app persistence | A11, 999 | ARD-08, ARD-09, ARD-10, ARD-11, ARD-12, NAPP-11 | Shared persistence code reaches native-app storage only through project-owned filesystem contracts |
| NAPP-13 | todo | Separate shipped static assets from mutable operator-owned host state | A11, A6 | NAPP-11, NAPP-12 | Native packaging and runtime layout distinguish immutable web/runtime assets from mutable config and logs |
| NAPP-14 | todo | Add host-oriented log sink and runtime diagnostics file layout | A11, A8 | NAPP-11, NAPP-12 | Native app emits logs and diagnostics to host-owned sinks without depending on firmware serial boot logging |

## Phase D - Live Control Host and Static Web Serving

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-15 | todo | Promote the shared msgbus runtime from parallel-port seam to live native-app control root | A11, A5 | NAPP-04, NAPP-08 | The native app's live control host dispatches through `src/msgbus/` rather than through a host-only side path |
| NAPP-16 | blocked | Integrate the module-hosted HTTP adapter into the long-lived native app process | A11, 998 | NAPP-15, P5-18, P4-01 | `native_app` can host the `http` module as a real control surface instead of as an unimplemented future capability |
| NAPP-17 | blocked | Serve static web assets on host builds through `HttpServerAdvanced::IFileSystem` and the host file adapter | A11, 998 | NAPP-13, NAPP-16, P4-04 | The HTTP module serves the web shell from a host asset root using the library's filesystem abstraction instead of a native-only custom path |
| NAPP-18 | todo | Add native-app health, readiness, and shutdown control surfaces | A11, A8 | NAPP-05, NAPP-10, NAPP-15 | Operators and tests can observe startup state, degraded reasons, and request orderly shutdown through supported host surfaces |
| NAPP-19 | todo | Add source tagging, correlation, and multi-client control audit policy for host execution | A11, A2, A8 | NAPP-15, NAPP-18 | Concurrent host control sources preserve causality and transport identity without bypassing single-writer ownership rules |

## Phase E - Delegated Output Runtime and Host Module Policy

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-20 | todo | Define a project-owned delegated-output adapter contract for native-app runtime use | A11, A3 | NAPP-04, NAPP-09 | Host-native outputs are modeled as delegated sinks with explicit session, health, and backpressure state |
| NAPP-21 | todo | Integrate delegated output construction and adoption into the native render path | A11, A3 | NAPP-20 | Native render runtime adopts delegated outputs instead of placeholder hardware-local native stubs |
| NAPP-22 | todo | Add output-session degradation, retry, and backpressure telemetry for delegated outputs | A11, A8 | NAPP-21 | Output failures degrade per output/session and remain observable without collapsing native-app runtime ownership |
| NAPP-23 | todo | Classify built-in modules as host-capable, adapter-bound, or firmware-only for native startup policy | A11, A7 | NAPP-04, NAPP-08 | Native-app startup enables modules by explicit capability policy instead of scattered `#ifdef NATIVE_BUILD` behavior |

## Phase F - Verification, Packaging, and Operator Workflow

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-24 | todo | Add native-app integration coverage for startup, shutdown, persistence root, scheduler behavior, and health surfaces | A11, A9 | NAPP-10, NAPP-12, NAPP-18 | Host integration tests cover real process behavior beyond the simulator CLI and current unit tests |
| NAPP-25 | todo | Add a dedicated native-app smoke and CI lane separate from simulator and unit-test lanes | A11, A9 | NAPP-18, NAPP-21, NAPP-24 | CI and local tasks can build and verify `native_app` without conflating it with `native_simulator` or `native_tests` |
| NAPP-26 | todo | Document packaging layout, launch workflow, and operator-facing configuration/bootstrap expectations | A11, A9 | NAPP-13, NAPP-18, NAPP-25 | A developer or operator can install, launch, inspect, and stop the native app using documented host-runtime expectations |

## Sequencing Notes

- Do not treat `native_app` as complete until it has its own startup, shutdown, and verification story distinct from the simulator.
- Keep generic Arduino-removal work in [999-arduino-removal-backlog.md](999-arduino-removal-backlog.md) so this backlog stays focused on host-runtime composition.
- Keep HTTP route semantics, web bootstrap contracts, and UI-extension behavior in [998-network-http-web-backlog.md](998-network-http-web-backlog.md); this backlog only owns how those capabilities are hosted by the native process.
- Preserve the control-domain vs render-domain ownership rules from [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md) even when the host runtime uses threads or executors instead of RP2350 cores.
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
- Treat the shared-runtime extraction formerly tracked under the retired Arduino-removal backlog as completed baseline work.
- Use [998-network-http-web-backlog.md](998-network-http-web-backlog.md) for transport-specific HTTP/REST/web adapter implementation work.
- This backlog owns host-runtime composition, lifecycle, execution, persistence-root policy, and delivery of the `native_app` process itself.

## Phase A - Runtime Root and Bootstrap Seams

Decision note for the first pass:

- `native_app` startup inputs should use CLI flags only.
- Do not introduce a separate native-only config file or environment-variable precedence model unless native-only startup complexity later justifies it.
- The only required startup path input is `dataRoot`.
- `assetRoot` is derived as `${dataRoot}/www`.
- `configRoot` is derived as `${dataRoot}/config`.
- On Windows, default `dataRoot` to the repo-local `data/` path for the first pass.
- Support `foreground` and `service` run modes, but do not model Windows-specific service registration in Phase A.
- First-pass CLI flags are `--data-root`, `--mode`, and `--help`.
- `--data-root` defaults to `${workspaceRoot}/data`.
- `--mode` defaults to `foreground`.
- In Phase A, `service` mode changes almost nothing beyond mode labeling and possible future logging-policy hooks.
- Keep `App` as the shared runtime graph.
- `native_app` should use an explicit `App` instance owned by a native bootstrap/runtime-host object rather than the global `PicoLED::app` singleton.
- Name the native bootstrap/runtime-host type `NativeRuntimeHost`.
- The existing global `PicoLED::app` shape may remain temporarily for Arduino entrypoint compatibility while runtime seams are being extracted.
- Create mutable directories automatically under `dataRoot`, but do not silently invent missing web assets under `${dataRoot}/www`.
- Treat shared task registrations as platform-neutral PicoLED task-role declarations that can be realized by FreeRTOS-backed adapters on firmware and host executors in `native_app`.
- Replace shared Arduino-shaped filesystem usage with filesystem seams that are compatible with `HttpServerAdvanced::IFileSystem` and its host adapters.
- First-pass startup result categories are: invalid CLI, bootstrap/path failure, startup dependency failure, degraded but running, runtime fatal fault, and clean stop.

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-01 | done | Define CLI-only `NativeAppOptions` startup contract for `native_app` | A11, A9 | none | The native entrypoint supports `--data-root`, `--mode`, and `--help`, with defaults of `${workspaceRoot}/data` and `foreground`, and with `assetRoot` and `configRoot` derived from `dataRoot` rather than passed as separate required inputs |
| NAPP-02 | done | Define canonical host path policy for mutable data, static assets, logs, cache, and runtime scratch data | A11 | NAPP-01 | Native startup resolves one canonical path bundle from `dataRoot`, including derived `configRoot=${dataRoot}/config` and `assetRoot=${dataRoot}/www`, with the first-pass Windows default rooted at the repo-local `data/` directory |
| NAPP-03 | done | Remove hidden native temp-root filesystem selection from shared `App` startup | A11, 997 | NAPP-02 | Shared runtime code no longer chooses `std::filesystem::temp_directory_path()` internally for the native app |
| NAPP-04 | done | Introduce `NativeRuntimeHost` to construct host-native dependencies and own an explicit `App` instance | A11, A1 | NAPP-02, NAPP-03 | `src/main_native.cpp` creates a `NativeRuntimeHost` that owns the host-native dependency bundle and an explicit `App` instance instead of relying on the current implicit global-default path |
| NAPP-05 | done | Add structured startup report and process exit-code policy for `native_app` | A11, A1, A8 | NAPP-04 | Native startup surfaces stable invalid-CLI, bootstrap/path-failure, startup-dependency-failure, degraded-but-running, runtime-fatal-fault, and clean-stop outcomes with machine-readable diagnostics |

## Phase B - Long-Lived Lifecycle and Host Scheduling

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-06 | done | Extend the runtime lifecycle model for host use with `Stopping` and `Stopped` semantics | A11, A1 | NAPP-04 | The native runtime can enter a clean stop path without conflating stop with fault |
| NAPP-07 | done | Introduce a project-owned portable task or executor abstraction with FreeRTOS and native adapters | A11, 997 | NAPP-04 | Shared runtime task registration targets PicoLED task-role and lifecycle contracts, with FreeRTOS-backed firmware adapters and host-executor-backed native adapters implementing the same ownership model |
| NAPP-08 | done | Rework `Tasks` integration so registrations execute through the portable task runtime seam | A11, 997 | NAPP-07 | Task registration results in live execution through the project-owned task abstraction, with pacing, stop behavior, and health reporting preserved across both native and FreeRTOS-backed builds |
| NAPP-09 | done | Add a dedicated render-domain executor aligned with `render-loop-lifecycle.md` | A11, A4 | NAPP-07, NAPP-08, RCQ-05 | Render-owned state runs on a dedicated host execution domain with fixed-boundary command application and frame cadence, using the shared locked native queue defined for host runtime and test builds |
| NAPP-10 | done | Add coordinated shutdown and cancellation across control, render, and module executors | A11, A8 | NAPP-06, NAPP-08, NAPP-09 | A stop request can quiesce listeners, drain or cancel work safely, and leave the runtime in `Stopped` rather than leaking background activity |

## Phase C - Persistence, Assets, and Host Runtime State

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-11 | done | Implement a durable native data-root layout for config, presets, logs, cache, and runtime scratch data | A11, 997 | NAPP-02, NAPP-04 | Native runs use durable host paths instead of simulator-style temp roots and can explain each directory's ownership purpose |
| NAPP-12 | done | Bind native-app persistence to the durable host data-root policy | A11, 997 | NAPP-11 | Native-app persistence uses durable host paths through the shared filesystem seam instead of simulator-style temp roots |
| NAPP-13 | done | Separate shipped static assets from mutable operator-owned host state | A11, A6 | NAPP-11, NAPP-12 | Native packaging and runtime layout distinguish immutable web/runtime assets from mutable config and logs while keeping both reachable through the HTTP-library-compatible filesystem model |
| NAPP-14 | todo | Add host-oriented log sink and runtime diagnostics file layout | A11, A8 | NAPP-11, NAPP-12 | Native app emits logs and diagnostics to host-owned sinks without depending on firmware serial boot logging |

## Phase D - Live Control Host and Static Web Serving

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-15 | todo | Promote the shared msgbus runtime from parallel-port seam to live native-app control root | A11, A5 | NAPP-04, NAPP-08 | The native app's live control host dispatches through `src/msgbus/` rather than through a host-only side path |
| NAPP-16 | blocked | Integrate the module-hosted HTTP adapter into the long-lived native app process | A11, 998 | NAPP-15, P5-18, P4-01 | `native_app` can host the `http` module as a real control surface instead of as an unimplemented future capability |
| NAPP-17 | blocked | Serve static web assets on host builds through `HttpServerAdvanced::IFileSystem` and the host file adapter | A11, 998 | NAPP-13, NAPP-16, P4-04, P4-09 | The HTTP module serves the web shell from a host asset root using the library's filesystem abstraction instead of a native-only custom path or Arduino filesystem wrapper |
| NAPP-18 | todo | Add native-app health, readiness, and shutdown control surfaces | A11, A8 | NAPP-05, NAPP-10, NAPP-15 | Operators and tests can observe startup state, degraded reasons, and request orderly shutdown through supported host surfaces |
| NAPP-19 | todo | Add source tagging, correlation, and multi-client control audit policy for host execution | A11, A2, A8 | NAPP-15, NAPP-18 | Concurrent host control sources preserve causality and transport identity without bypassing single-writer ownership rules |

## Phase E - First Host Output Runtime and Host Module Policy

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-20 | todo | Define the native-app LumaWave print transport hookup for console echo output | A11, A3 | NAPP-04, NAPP-09 | Host-native output wiring can realize a concrete console echo path through the LumaWave print transport instead of abstract placeholder stubs |
| NAPP-21 | todo | Integrate console-backed print transport construction and adoption into the native render path | A11, A3 | NAPP-20 | Native render runtime can adopt a host-visible console echo output path instead of placeholder hardware-local native stubs |
| NAPP-22 | todo | Add output-session observability and degradation telemetry for the console print transport path | A11, A8 | NAPP-21 | Console-output failures or pacing issues remain observable without collapsing native-app runtime ownership |
| NAPP-23 | todo | Classify built-in modules as host-capable, adapter-bound, or firmware-only for native startup policy | A11, A7 | NAPP-04, NAPP-08 | Native-app startup enables modules by explicit capability policy instead of scattered `#ifdef NATIVE_BUILD` behavior |

## Phase F - Verification, Packaging, and Operator Workflow

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| NAPP-24 | todo | Add native-app integration coverage for startup, shutdown, persistence root, scheduler behavior, and health surfaces | A11, A9 | NAPP-10, NAPP-12, NAPP-18 | Host integration tests cover real process behavior beyond the simulator CLI and current unit tests |
| NAPP-25 | todo | Add a dedicated native-app smoke and CI lane separate from simulator and unit-test lanes | A11, A9 | NAPP-18, NAPP-21, NAPP-24 | CI and local tasks can build and verify `native_app` without conflating it with `native_simulator` or `native_tests` |
| NAPP-26 | todo | Document packaging layout, launch workflow, and operator-facing configuration/bootstrap expectations | A11, A9 | NAPP-13, NAPP-18, NAPP-25 | A developer or operator can install, launch, inspect, and stop the native app using documented host-runtime expectations |

## Sequencing Notes

- Do not treat `native_app` as complete until it has its own startup, shutdown, and verification story distinct from the simulator.
- Treat Arduino-removal and shared-runtime seam extraction as completed groundwork; keep this backlog focused on host-runtime composition and lifecycle.
- Keep HTTP route semantics, web bootstrap contracts, and UI-extension behavior in [998-network-http-web-backlog.md](998-network-http-web-backlog.md); this backlog only owns how those capabilities are hosted by the native process.
- Preserve the control-domain vs render-domain ownership rules from [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md) even when the host runtime uses threads or executors instead of RP2350 cores.
- First-pass implementation note: `native_app` now owns an explicit `NativeRuntimeHost`, CLI startup contract, durable host path bundle for config/assets/logs/cache/runtime data, host task runtime, dedicated render thread, and coordinated stop path; later phases still need richer health surfaces, file-backed diagnostics sinks, a console-backed LumaWave print transport path, and host control adapters.
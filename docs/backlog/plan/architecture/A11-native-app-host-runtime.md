# A11 — Native App Host Runtime

## Objective

Turn PicoLED's shared runtime into a long-lived desktop-native process with an explicit entrypoint, explicit host platform adapters, a persistent application data root, module-hosted control surfaces, and delegated output adapters while preserving the existing single-writer ownership rules.

## Scope

- `native_app` process entrypoint and bootstrap policy.
- Host-owned platform adapters for filesystem roots, time, logging sinks, and process shutdown.
- Long-lived process lifecycle for startup, running, degraded operation, shutdown, and fault handling.
- Logical control-domain and render-domain execution on host builds.
- Native-app persistence, runtime assets, and static web asset policy.
- Native integration of module-hosted HTTP/web control surfaces.
- Delegated host output runtime shape for remote emitters.
- Verification and delivery expectations for a first-class `native_app` target.

## Non-Goals

- Designing remote output transport protocols, discovery, pairing, or auth.
- Replacing the existing effect, palette, or render-pipeline architecture.
- Turning the native simulator CLI into the native app.
- Defining actual web UI implementation details beyond runtime hosting contracts.
- Making device firmware a deprecated or secondary target.

## Starting Point

The repo now has distinct entry targets, but only one of them represents the future long-lived host runtime:

- `native_tests` owns the unit-test harness.
- `native_render_simulator/src/main_simulator.cpp` owns the render-simulator CLI entrypoint.
- `src/main_native.cpp` owns the `native_app` entrypoint.
- `src/main_arduino.cpp` owns the embedded Arduino entrypoint.

What is still missing is the actual host-runtime architecture behind `native_app`:

- `src/main_native.cpp` starts the host runtime and waits for coordinated shutdown.
- the runtime bootstrap seam now owns the default logger, filesystem, and time binding, but `native_app` still needs the full live host-control root and its process-owned policy surface.
- `native_app` now uses a durable host data-root policy rather than a temp-root default.
- `src/kernel/Tasks.cpp` is now the project-owned task seam, with host-backed execution underneath.
- `src/msgbus/` is still a parallel-port seam instead of the live native control root.
- `pio/env_native_app.ini` now gives us a dedicated build target, but not yet a dedicated host-control runtime architecture, verification lane, or packaging model.

## Required Capabilities

1. The native app has one explicit process entrypoint that owns argument parsing, runtime paths, lifecycle start, and lifecycle stop.
2. Shared runtime code does not silently choose native temp directories or hidden platform singletons.
3. The native app can remain alive as a steady-state process rather than as a one-shot bootstrap.
4. Control-domain ownership and render-domain ownership remain separate on host builds just as they do in the firmware architecture.
5. Module-hosted HTTP, serial, and future DDP surfaces remain thin adapters over shared control/runtime seams.
6. Static web serving on host builds uses the HTTP library's filesystem abstraction rather than ad hoc file-serving code.
7. Shared persistence and file-backed host services migrate away from Arduino `FS` and `File` toward filesystem seams that are directly compatible with `HttpServerAdvanced::IFileSystem`.
8. Native persistence uses an explicit host data-root layout for config, presets, cache, logs, and runtime scratch data.
9. Delegated outputs remain downstream sinks; they do not become authoritative state owners.
10. Startup, degraded operation, and shutdown produce structured diagnostics and stable process exit behavior.
11. Shared task registration and execution rely on project-owned task or executor seams that can be backed by FreeRTOS on firmware and host executors on native builds.
12. `native_app` is validated and delivered as a target distinct from the simulator and from embedded firmware.

## Design Summary

The native app should be modeled as a host process that composes the same PicoLED runtime graph through explicit host adapters rather than through compile-time shortcuts inside shared runtime code.

### Runtime Layers

| Layer | Responsibility | Expected Seams |
|---|---|---|
| Native app entry | Parse arguments, resolve runtime paths, choose startup policy, map shutdown/faults to process exit codes | `src/main_native.cpp` plus new native bootstrap helpers |
| Host platform adapters | Provide filesystem roots, time source, log sinks, signal handling, process stop requests, and other host-only dependency bindings | shared seams under `src/platform/`, concrete adapters under `src/platform/arduino/` or `src/platform/native/`, plus any native-app-specific bootstrap code |
| Native runtime host | Own the host-native dependency bundle and the explicit `App` instance lifetime for `native_app` | new native bootstrap/runtime-host type |
| Shared runtime graph | Own `ConfigurationManager`, `RenderingManager`, `RenderPipeline`, `ModuleManager`, `MessageBus`, `Tasks`, and logger | `App` remains the shared runtime graph |
| Control host | Run module-hosted HTTP and future host adapters over shared control/runtime seams | `http` module and future host-capable control modules |
| Render host | Own frame scheduling, render-command drain, output adoption, and delegated output transmission | host render executor over `RenderPipeline` |
| Delivery shell | Package mutable runtime state separately from built/static assets and operator-facing binaries | build and packaging docs plus native-app verification lane |

The key architectural move is to stop treating `App` as both a runtime graph and a platform-policy owner. The runtime bootstrap seam now owns the default logger, filesystem, and time-provider policy, and `App` remains the shared runtime graph. The remaining move is for `native_app` to replace the global bootstrap-owned `app` path with a dedicated native bootstrap/runtime-host object that owns an explicit `App` instance for process lifetime.

Decision for the initial `native_app` architecture:

- `native_app` should not rely on the global `PicoLED::app` singleton as its runtime root.
- `App` remains the shared runtime graph type.
- A native bootstrap or runtime-host object should own the host-native dependency bundle and the explicit `App` instance used by `native_app`.
- The existing global `PicoLED::app` shape may remain temporarily for Arduino entrypoint compatibility while shared runtime seams are still being extracted.

## Entrypoint Contract

The future `native_app` entrypoint should follow this shape:

1. Parse startup options.
2. Resolve runtime paths.
3. Build host platform adapters.
4. Construct the shared runtime graph.
5. Run explicit lifecycle phases.
6. Start long-lived executors.
7. Wait for shutdown or fatal fault.
8. Stop cleanly and map result to process exit code.

Startup-input policy for the initial `native_app` implementation:

- Use CLI flags only for native-app-specific startup inputs.
- Do not add a separate native-only config file or environment-variable policy in the first pass.
- Keep host-process bootstrap concerns such as path selection and bind policy in the CLI surface.
- Keep long-lived PicoLED runtime behavior in the normal persisted runtime configuration under the resolved data root rather than creating a second native-only settings plane.
- The only required startup path input in the first pass is `dataRoot`.
- `assetRoot` and `configRoot` should be derived from `dataRoot` rather than accepted as independent required inputs.

Recommended startup inputs:

- `dataRoot`: the primary startup path input; root for mutable config, presets, logs, cache, runtime scratch data, and derived static-asset hosting.
- `assetRoot`: derived as `${dataRoot}/www` in the first pass.
- `configRoot`: derived as `${dataRoot}/config` in the first pass.
- `listenAddress` / `listenPort`: optional host control-surface bind policy when live host control surfaces land.
- `runMode`: `foreground` or `service` in the first pass, without modeling OS-specific service-manager integration yet.

Recommended first-pass CLI flags:

- `--data-root <path>` with default `${workspaceRoot}/data`
- `--mode <foreground|service>` with default `foreground`
- `--help`

Recommended first-pass parsing rule:

- `native_app` should accept a small explicit CLI contract for host bootstrap concerns only, then hand off all persisted runtime behavior to the normal PicoLED configuration model loaded from `dataRoot`.
- On Windows, the first-pass default `dataRoot` should be the repo-local `data/` directory.
- The initial service mode should be a lifecycle mode only; do not model Windows-specific service registration or SCM integration in Phase A.
- `src/main_native.cpp` should construct a native runtime-host/bootstrap object that owns both the host-native dependency bundle and the explicit `App` instance for the process lifetime.
- In Phase A, `service` mode should change almost nothing beyond mode labeling and any later logging-policy hooks; it should not introduce platform-specific lifecycle behavior yet.

The native simulator should remain separate. It is acceptable for the simulator to keep a temp-root-oriented policy while `native_app` moves to a durable host data root.

## Lifecycle Model

The firmware lifecycle in A1 remains the base model, but the host process needs two additional terminal phases.

| State | Meaning |
|---|---|
| `Constructed` | Dependencies captured, no side effects yet |
| `Configuring` | Read config, register contracts, resolve runtime policy |
| `SettingUp` | Allocate resources, bind modules, prepare control surfaces |
| `Starting` | Start executors, listeners, and module-owned loops |
| `Running` | Normal steady-state operation |
| `Degraded` | Process remains alive with one or more non-critical services disabled |
| `Stopping` | Stop requested; listeners quiesce and executors drain |
| `Stopped` | Clean shutdown complete |
| `Faulted` | Critical startup or runtime failure; stop path still runs if safe |

The native process must not equate "start succeeded" with "setup returned once". A running host service must remain in `Running` or `Degraded` until an explicit stop request or unrecoverable fault occurs.

## Execution and Ownership Model

The ownership model in `docs/usage/app-state-ownership.md` still applies. On host builds, the two ownership domains should be treated as logical executors rather than literal RP2350 cores.

### Control Domain

The control domain owns:

- configuration persistence,
- command/query or msgbus dispatch,
- module coordination,
- control-surface request handling,
- audit/event publication,
- scheduling of render-impacting state changes.

This domain remains the single writer for control-owned mutable state.

### Render Domain

The render domain owns:

- render-command drain,
- applied render topology,
- live effect instances,
- runtime palette handles,
- delegated output session state,
- frame timing and transmission retry policy.

This domain remains the single writer for render-owned mutable state.

### Host Execution Shape

The host-native implementation does not need to mimic FreeRTOS APIs, but it should preserve the same boundaries:

- one control executor or control thread as the owner of control/runtime mutation,
- one render executor or render thread as the owner of render state and frame cadence,
- optional transport-owned I/O loops that hand work into the control domain rather than mutating shared state directly.

Required handoff rules:

- control-to-render changes go through the render-command queue or an equivalent ordered handoff,
- render truth comes back as passive snapshots or diagnostics projections,
- no transport adapter writes render-owned structures directly,
- no module bypasses the configuration or render owners just because the host process has more CPU or RAM.

### Portable Task Runtime Policy

The portability target is not "make FreeRTOS run everywhere". The target is to keep PicoLED task roles stable while moving platform-specific task APIs behind a project-owned seam.

That means:

- shared runtime code should describe logical task roles, ownership, pacing, and shutdown through PicoLED task or executor contracts rather than through direct `xTaskCreate*`, `TaskHandle_t`, or host-thread calls,
- firmware builds may continue to realize those contracts with FreeRTOS-backed adapters,
- `native_app` should realize the same contracts with host executors or threads,
- lifecycle operations such as start, stop, join, cancellation, and health reporting should be modeled once at the PicoLED seam and mapped to the underlying platform runtime.

The goal is portability of ownership and lifecycle semantics, not identical platform primitives.

## Persistence and Runtime Asset Policy

`native_app` needs an explicit host data-root contract. The current `App.cpp` temp directory policy is useful for tests and simulator flows, but it is not a valid long-lived app policy.

Recommended mutable data-root layout:

| Path | Purpose |
|---|---|
| `config/` | persisted module and runtime configuration |
| `presets/` | client-owned preset store data |
| `logs/` | structured logs and rotation-friendly text logs |
| `cache/` | rebuildable projections, catalogs, or intermediate runtime assets |
| `runtime/` | PID files, sockets, temp outputs, and scratch state safe to delete |

First-pass derived path policy:

- `configRoot = ${dataRoot}/config`
- `assetRoot = ${dataRoot}/www`
- On Windows, default `dataRoot` to the repo-local `data/` path unless the CLI explicitly overrides it.

First-pass directory creation policy:

- Create mutable runtime directories automatically when missing.
- This includes `config/`, `logs/`, `cache/`, and `runtime/` under `dataRoot`.
- Do not silently invent shipped web assets under `assetRoot`; missing expected web assets should remain observable as a startup or readiness problem rather than being auto-generated.

Filesystem migration policy:

- Stop treating Arduino `FS` and `File` as the shared-runtime filesystem model.
- Move shared persistence, file lookup, and static-asset hosting toward filesystem contracts that can either implement or be wrapped directly by `HttpServerAdvanced::IFileSystem`.
- Prefer one compatible path model for both persisted host data access and HTTP static-file access rather than maintaining separate Arduino-flavored and HTTP-flavored abstractions.

Recommended static asset policy:

- shipped web assets are not treated as mutable config,
- the host process should serve them from an explicit asset root,
- mutable host data and shipped assets should not live under the same ownership policy.

This means the native app should distinguish:

- operator-owned mutable state,
- shipped read-only assets,
- ephemeral runtime scratch data.

## HTTP and Web Hosting

The web and REST surfaces remain module-hosted. `native_app` should not grow a special kernel-owned web path.

Host-native HTTP integration should follow the same architecture rule as firmware:

- the `http` module owns the HTTP adapter,
- REST and web surfaces are peers of serial and DDP control adapters,
- the browser UI remains a client of shared control contracts.

The host-native design does, however, gain one useful implementation seam from `HttpServerAdvanced`:

- the static file path already depends on `IFileSystem`,
- the library already provides a host-compatible `Compat::PosixFS`,
- native static-file serving should use that abstraction rather than introducing a second host-only file-serving path.

That implies the native app should not just mount static assets through the HTTP module using the library's existing filesystem abstraction. The broader migration should also retire Arduino-shaped filesystem coupling from shared runtime code so PicoLED-owned persistence seams and HTTP file-serving seams are compatible by construction.

## Delegated Output Model

The native app is intended to be the authoritative owner of render calculation, not a passive shell around remote emitters.

The output model should therefore be:

- control domain owns configured output intent,
- render domain owns applied output runtime state,
- delegated output adapters own transport/session details only,
- remote emitters receive frame data but do not become config or render authorities.

The host-specific additions the architecture needs are:

- delegated output adapter contracts,
- connection and health state per output session,
- retry and backpressure policy,
- degraded-mode behavior when one output or transport family is unavailable.

The process must remain alive when one delegated output fails. Output failure is a degradation condition, not a process-wide crash trigger.

## Module Policy For Host Execution

The native app should classify modules into three groups:

| Module class | Meaning |
|---|---|
| Host-capable | Can run unchanged or with minor host adapters |
| Adapter-bound | Requires a host-specific binding or service adapter |
| Firmware-only | Not available in `native_app` and must remain disabled |

This classification should be explicit and startup-visible rather than implied by scattered `#ifdef NATIVE_BUILD` checks.

Examples:

- effect, palette, preset, and msgbus-oriented modules should generally be host-capable,
- the `http` module should become host-capable through native transport/filesystem bindings,
- firmware-specific board I/O or device-local transport modules may remain firmware-only until a host equivalent exists.

## Observability and Shutdown

The native process needs stronger operational semantics than the current firmware-style `setup()/loop()` shape.

Required host-runtime behavior:

- structured startup report with lifecycle timing and startup issues,
- clear degraded vs faulted distinction,
- operator-visible health/readiness surfaces,
- graceful stop that quiesces listeners before tearing down runtime ownership roots,
- stable process exit codes for clean stop, startup fault, and runtime fatal fault.

Recommended first-pass startup result categories:

- invalid CLI
- bootstrap/path failure
- startup dependency failure
- degraded but running
- runtime fatal fault
- clean stop

## Migration Shape

The recommended sequence is:

1. remove hidden platform policy from `App`,
2. replace Arduino-shaped shared filesystem assumptions with HTTP-compatible filesystem seams,
3. add explicit native bootstrap and runtime-path policy,
4. introduce project-owned task and executor seams with native and FreeRTOS adapters,
5. move host persistence to a durable data-root layout,
6. make msgbus and module-hosted HTTP part of the live native control host,
7. add delegated outputs, verification, and delivery lanes.

This lets the repo preserve the working simulator and embedded targets while turning `native_app` into its own first-class runtime.
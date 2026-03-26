# PicoLED Full Native App Backlog

Purpose: define the long-range work required to run PicoLED as a real desktop-native application that owns control, configuration, render calculation, and delegation to remote outputs rather than only acting as a firmware image or single-segment simulator.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Target Interpretation

For this backlog, "full native app" means:

- PicoLED runs as a long-lived desktop process on a fully fledged computer.
- The native process is the authoritative owner of configured state, control ingress, render planning, and frame calculation.
- Physical light emission is delegated to remote output types that are assumed to exist later as project-owned adapters.
- The host runtime can continue operating even when one or more remote outputs are unavailable.

This backlog intentionally assumes remote output families will exist, but it does not design their transport, discovery, auth, provisioning, or wire protocol details.

## Current Audit Summary

The repository already has meaningful host-native infrastructure, but it stops well short of a real desktop runtime.

Direct constraints and missing seams currently include:

- `src/main_native.cpp`: native-app entry now has its own build target, but it still only calls `app.setUp()` and exits; it is not yet a persistent host application lifecycle.
- `native_render_simulator/src/main_simulator.cpp`: the simulator CLI is now correctly isolated from `native_app`, but it remains a separate single-purpose entrypoint rather than a reusable host runtime root.
- `src/App.h`: public constructor still exposes Arduino `FS&`, which keeps shared runtime startup coupled to Arduino-shaped persistence.
- `src/App.cpp`: shared startup still owns default filesystem selection through `appFilesystem()`, native temp-root policy, `Serial.begin`, boot log sink installation, and builtin LED setup.
- `src/util/Time.cpp`: shared runtime monotonic time still binds directly to Arduino `millis()`.
- `src/kernel/Tasks.cpp`: native builds mark tasks as started without a host scheduler actually invoking task bodies.
- `src/kernel/ConfigurationManager.h` and `src/kernel/ConfigurationManager.cpp`: persistence still depends on Arduino `FS` and `File` behavior.
- `src/render/OutputFactory.cpp`: native builds bypass RP2040 pin setup, but they do not replace device buses with a real desktop delegation sink.
- `src/observability/BootLog.cpp`: boot diagnostics still treat serial logging as the concrete sink shape.
- `src/modules/serial_control/SerialControlModule.*`: serial transport is firmware-bound and mostly compiled out for host-native builds.
- `src/msgbus/MessageBus.h`: the shared control runtime exists, but it is not yet the obvious host-app control root.
- `pio/env_native_app.ini`: the dedicated native-app build lane now exists, but it still lacks a dedicated runtime architecture, smoke lane, packaging story, and operator workflow.
- `web/` and the control docs already point toward richer control hosting, but no real desktop-native control host currently exists in `src/modules/`.

Already-useful seams worth preserving:

- `src/msgbus/` already provides a project-owned typed control runtime.
- `src/render/RenderPipeline.h` already keeps a narrow runtime entry surface.
- `src/kernel/Tasks.h` already centralizes task registration metadata instead of scattering task creation.
- `src/observability/Logger.h` already supports sink injection.
- `src/main_native.cpp` and the native PlatformIO environments already provide a usable host build lane.
- `native_render_simulator/` proves that substantial portions of the render stack already compile and run on host builds.

## Relationship To Other Backlogs

This backlog depends heavily on the Arduino-removal and runtime-boundary work in [999-arduino-removal-backlog.md](999-arduino-removal-backlog.md).

Detailed design and execution artifacts for this strategy now live in:

- [../plan/architecture/A11-native-app-host-runtime.md](../plan/architecture/A11-native-app-host-runtime.md)
- [002-native-app-host-runtime-backlog.md](002-native-app-host-runtime-backlog.md)

Practical rule:

- if a task is fundamentally about removing Arduino or Arduino-shaped types from shared runtime seams, do that work under `999-arduino-removal-backlog.md`,
- if a task is fundamentally about turning the extracted runtime into a real desktop-hosted centralized engine, track it here.

## Assumptions To Preserve

- Keep the ownership rules in [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md) as the source of truth for mutable state authority.
- Keep the control-surface parity goals in [../../vision-plan/08-control-interfaces.md](../../vision-plan/08-control-interfaces.md).
- Preserve the render/control ownership split from [../../vision-plan/11-freertos-tasks.md](../../vision-plan/11-freertos-tasks.md), even if the desktop-native implementation uses a different scheduler than FreeRTOS.
- Treat remote output adapters as replaceable sinks owned behind project seams, not as new authoritative sources of render state.
- Prefer the existing `src/msgbus/` runtime as the eventual host control core rather than inventing a parallel native-only command stack.

## Non-goals For This Backlog

- Do not design remote output protocol families, discovery flows, or security models here.
- Do not require the desktop-native app to host a new UI implementation; UI work can remain a client of the control surfaces.
- Do not replace the effect engine, palette model, or rendering pipeline with a different graphics stack.
- Do not treat this backlog as permission to bypass the single-writer ownership policy for render or configuration state.
- Do not redesign firmware goals out of existence; the native app is an additional runtime target, not a declaration that device firmware is obsolete.

## Phase A - Finish Shared Runtime Extraction

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAT-01 | todo | Complete the Arduino-removal seams that block a host-owned runtime root | ARD-01 through ARD-16 | Shared runtime startup, time, persistence, logging, and control headers no longer require Arduino core or Arduino-shaped types |
| NAT-02 | todo | Split `App` into runtime orchestration plus explicit platform bootstrap adapters | NAT-01 | Shared `App` construction no longer chooses Arduino vs native boot policy internally |
| NAT-03 | todo | Promote project-owned abstractions for time, persistence root, logging sink, and task runner into first-class runtime dependencies | NAT-01, NAT-02 | The host and firmware entrypoints both construct the same runtime graph through explicit adapters rather than hidden compile-time branches |

## Phase B - Create A Real Native Process Lifecycle

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAT-04 | todo | Replace the current native one-shot entrypoint with a long-lived host application lifecycle | NAT-02 | `src/main_native.cpp` or its replacement can start, run, and stop a persistent native app rather than only running the simulator or booting once |
| NAT-05 | todo | Add a host scheduler that can execute registered kernel tasks without FreeRTOS | NAT-03, NAT-04 | Native builds can run task-owned work loops, pacing, and orderly shutdown through a project-owned scheduler seam |
| NAT-06 | todo | Define native startup, shutdown, restart, and fatal-error policy for the desktop process | NAT-04, NAT-05 | The native app has explicit lifecycle states and can stop cleanly without relying on firmware-style infinite-loop assumptions |

## Phase C - Make Persistence And Runtime Assets Desktop-Grade

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAT-07 | todo | Define a desktop-native application data-root policy for config, presets, cache, and logs | NAT-03, NAT-04 | Native runs use an explicit host-owned data root rather than a temp-directory stand-in hidden inside `App.cpp` |
| NAT-08 | todo | Rework `ConfigurationManager` and dependent stores to operate cleanly under the project filesystem seam on desktop | NAT-07, ARD-08 through ARD-12 | Shared persistence code works the same way for host and firmware callers without leaking Arduino filesystem types |
| NAT-09 | todo | Separate shipped runtime assets from generated artifacts and local mutable host state | NAT-07, NAT-08 | Native packaging can distinguish built-in assets, user-edited config, cached projections, and transient outputs |

## Phase D - Turn Rendering Into A Delegation Engine

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAT-10 | todo | Define a project-owned render-output sink seam suitable for delegated remote outputs | NAT-03 | Render runtime code targets an abstract delegated-output sink contract instead of assuming a directly attached RP2040 bus |
| NAT-11 | todo | Teach output construction and adoption paths to build delegated host outputs instead of hardware-local buses | NAT-10 | Native runtime outputs are concrete delegated sinks with explicit connection and health state, not silent placeholder buses |
| NAT-12 | todo | Separate render calculation ownership from output transmission ownership | NAT-10, NAT-11 | The native host can remain the authoritative render calculator while remote output adapters remain downstream emitters only |
| NAT-13 | todo | Add output-session health, backpressure, and degradation policy for delegated outputs | NAT-11, NAT-12 | Render and control layers can observe unavailable, slow, or partially failed outputs without losing authoritative host state |

## Phase E - Promote Control Hosting For The Native Runtime

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAT-14 | todo | Make the shared message runtime the primary native control ingress root | NAT-03, NAT-04 | Host control entrypoints dispatch through `src/msgbus/` rather than through host-specific ad hoc control paths |
| NAT-15 | todo | Add desktop-native control hosting adapters over the shared runtime | NAT-14 | The native app exposes at least one real long-lived host control surface for commands, queries, and discovery |
| NAT-16 | todo | Replace firmware-shaped serial and boot diagnostics assumptions with host-capable observability surfaces | NAT-14, NAT-15 | Native logging, diagnostics, and operational control no longer depend on `Serial` or firmware-only boot patterns |
| NAT-17 | todo | Add host-side source tagging, auditability, and concurrency policy for multi-client control | NAT-14, NAT-15 | The native runtime can arbitrate concurrent control sources while preserving ownership and causality metadata |

## Phase F - Integrate Modules And Services For Host Execution

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAT-18 | todo | Audit built-in modules for firmware-only assumptions and classify them as host-capable, adapter-bound, or firmware-only | NAT-03, NAT-04 | Module enablement for native builds is driven by explicit capability policy rather than scattered `#ifdef NATIVE_BUILD` exclusions |
| NAT-19 | todo | Introduce host-capable service modules needed for centralized operation without embedding remote-output design here | NAT-15, NAT-18 | Native runtime has the module-hosted service set needed for control, configuration, orchestration, and delegated output coordination |
| NAT-20 | todo | Define module lifecycle rules for long-lived host services, reconnect loops, and degraded remote-output operation | NAT-18, NAT-19 | Host-native modules can remain healthy across reconnects, remote output churn, and process restarts without inventing new ownership exceptions |

## Phase G - Verification, Packaging, And Operations

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NAT-21 | todo | Add a dedicated native-app build and verification lane distinct from the simulator harness | NAT-04, NAT-11, NAT-15 | CI and local development can build and validate the long-lived native app without conflating it with the single-segment simulator |
| NAT-22 | todo | Add host-level integration tests for persistence, control ingress, scheduler behavior, and delegated-output failure handling | NAT-05, NAT-13, NAT-15 | Native verification covers real process behavior rather than only unit tests and simulator artifacts |
| NAT-23 | todo | Define packaging, configuration bootstrap, and operator-facing deployment expectations for desktop-native runs | NAT-07, NAT-21 | A developer or operator can install, launch, configure, and inspect the native app as a stable long-lived service |

## Recommended Execution Order

1. Finish the Arduino-removal and shared-runtime extraction work that currently blocks a genuine host-owned runtime root.
2. Replace the current native-app entrypoint with a real process lifecycle and host scheduler.
3. Move persistence and runtime assets onto explicit host policies instead of temp-directory defaults.
4. Convert output construction from device-local buses into delegated host-owned output sinks.
5. Promote `src/msgbus/` into the native control root and add real host control hosting.
6. Audit modules and verification so the native app is a supported runtime target rather than a side-effect of test infrastructure.

## Verification Gates

- `PIO Build native_simulator` remains green while shared runtime seams are extracted.
- `PIO Test native_simulator` remains green after each phase that changes shared runtime, scheduler, persistence, or control code.
- Firmware `PIO Build pico2w` remains green after every phase that changes shared runtime headers or startup ownership boundaries.
- Native-app work does not regress the existing render simulator lane under `native_render_simulator/`.
- The ownership rules in [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md) are kept current whenever host-native work changes who owns mutable state, queues, persistence, or lifecycle decisions.
- Once `NAT-20` is complete, native builds no longer rely on silent no-op task startup, temp-directory default persistence hidden in `App.cpp`, or hardware-local output placeholder behavior as substitutes for real runtime behavior.

## Exit Criteria

This backlog is complete when:

- PicoLED can run as a long-lived desktop-native process with explicit startup, steady-state operation, and clean shutdown.
- Shared runtime code no longer assumes firmware-only time, filesystem, task, logging, or output primitives.
- The host runtime is the authoritative owner of control, configuration, and render calculation.
- Delegated outputs are treated as downstream sinks with observable health and failure handling rather than as hidden native-build stubs.
- Control ingress, observability, and module hosting work through project-owned seams that are valid on both firmware and host builds.
- The native runtime is validated and packaged as a first-class target distinct from the render simulator and from Pico firmware builds.
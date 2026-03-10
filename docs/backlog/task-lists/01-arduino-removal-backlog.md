# PicoLED Arduino Removal Backlog

Purpose: remove direct Arduino core dependencies from shared runtime code and confine platform-specific behavior to adapter layers.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

Direct Arduino/platform dependencies currently remain in these areas:

- `src/main.cpp`: firmware entrypoint, `setup()/loop()`, `Serial.begin`, `millis()`, `pinMode`, `digitalWrite`, `LED_BUILTIN`, `LittleFS`
- `src/control/CommandBus.h`: default command timestamp path calls `millis()`
- `src/kernel/ConfigurationManager.h`: direct dependency on Arduino `FS` / `File`
- `src/kernel/ConfigurationManager.cpp`: file IO behavior still follows Arduino `File` API shape
- `src/observability/BootLog.cpp`: serial boot sink writes directly to `::Serial`
- `test/native/include/Arduino.h`: host shim exists because production code still expects Arduino APIs
- `test/native/include/FS.h`: host shim still exposes Arduino-shaped `FS` and `String` overloads

Non-goal for this backlog:

- Do not remove Arduino from the firmware build itself.
- Do not replace LumaWave or PlatformIO.
- Do not rewrite completed core modules that are already platform-neutral.

## Phase A - Isolate Time and Board IO

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-01 | todo | Introduce a clock interface for monotonic milliseconds | none | Shared code can obtain timestamps without including `Arduino.h` or calling `millis()` directly |
| ARD-02 | todo | Replace `CommandBus` default timestamp path with injected/project clock | ARD-01 | [src/control/CommandBus.h](src/control/CommandBus.h) no longer references `millis()` |
| ARD-03 | todo | Route `Logger` and boot/runtime timing through the same clock seam | ARD-01 | All shared runtime timestamps use one project-owned time provider |
| ARD-04 | todo | Introduce a board indicator abstraction for builtin LED control | none | LED setup/toggle behavior is expressed via a project-owned interface rather than `pinMode` / `digitalWrite` |
| ARD-05 | todo | Move status LED behavior out of the shared app runtime | ARD-04 | LED pin constants and digital writes are confined to the firmware adapter layer |

## Phase B - Extract Firmware Entry Adapter

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-06 | todo | Split `App` runtime from Arduino `setup()/loop()` entrypoint | ARD-01, ARD-04 | Shared app startup/loop code lives outside [src/main.cpp](src/main.cpp) and can be driven by non-Arduino adapters |
| ARD-07 | todo | Reduce [src/main.cpp](src/main.cpp) to a thin Arduino firmware adapter | ARD-06 | `main.cpp` owns only board startup glue, not general runtime policy |
| ARD-08 | todo | Remove direct `Serial.begin` responsibility from shared runtime startup | ARD-06 | Serial initialization is owned by the firmware adapter or a dedicated transport module |

## Phase C - Replace Arduino Filesystem Coupling

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-09 | todo | Define a project-owned filesystem interface for config persistence | none | Shared config code depends on a PicoLED filesystem abstraction rather than Arduino `FS` |
| ARD-10 | todo | Add an Arduino `FS` adapter implementing the project filesystem interface | ARD-09 | Firmware build still reads/writes config through `LittleFS`, but only through the adapter |
| ARD-11 | todo | Add a native host filesystem adapter implementing the same interface | ARD-09 | Native tests run through the project filesystem interface without exposing Arduino types to shared code |
| ARD-12 | todo | Migrate `ConfigurationManager` off Arduino `FS` / `File` | ARD-10, ARD-11 | [src/kernel/ConfigurationManager.h](src/kernel/ConfigurationManager.h) no longer includes `FS.h` |
| ARD-13 | todo | Remove Arduino-shaped read/write assumptions from `ConfigurationManager` | ARD-12 | [src/kernel/ConfigurationManager.cpp](src/kernel/ConfigurationManager.cpp) uses only project filesystem operations and plain byte/string buffers |

## Phase D - Isolate Serial Logging and Diagnostics Sinks

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-14 | todo | Define a project log sink abstraction for boot/runtime diagnostics | none | Boot logging can target serial, nil, or host sinks without direct global device references |
| ARD-15 | todo | Replace direct `::Serial` writes in `BootLog` with an adapter-backed sink | ARD-14 | [src/observability/BootLog.cpp](src/observability/BootLog.cpp) no longer references `::Serial` directly |
| ARD-16 | deferred | Unify boot log and future adapter diagnostics transports behind one sink model | ARD-15 | Serial/http/other diagnostics paths can share sink contracts without changing core logger behavior |

## Phase E - Shrink Native Arduino Shims

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-17 | todo | Remove shared-code dependence on native `Arduino.h` shim time helpers | ARD-02, ARD-06 | Native tests no longer need `millis()` from [test/native/include/Arduino.h](test/native/include/Arduino.h) for shared runtime code |
| ARD-18 | todo | Remove shared-code dependence on native `FS.h` shim adapter surface | ARD-11, ARD-13 | Native tests no longer include Arduino-shaped FS APIs except in adapter tests |
| ARD-19 | todo | Delete unused `String` overloads from host FS shim | ARD-18 | [test/native/include/FS.h](test/native/include/FS.h) keeps only compatibility needed by adapter-layer tests |
| ARD-20 | todo | Delete unused `String` helpers from host Arduino shim | ARD-17, ARD-19 | [test/native/include/Arduino.h](test/native/include/Arduino.h) is reduced to the minimum adapter-only compatibility surface |

## Recommended Execution Order

1. Land the clock seam first.
2. Split shared app runtime from Arduino entrypoint.
3. Replace Arduino filesystem coupling.
4. Move boot logging off direct `::Serial` usage.
5. Delete now-unnecessary host shim surface.

## Verification Gates

- Native remains green with `pio test -e native` after every phase.
- Firmware still builds with `pio run -e pico2w` after filesystem or entrypoint changes.
- No shared runtime header under `src/` includes `Arduino.h` or `FS.h` once `ARD-13` is complete, except the firmware adapter boundary.
- Native shims in `test/native/include/` are only required by adapter-boundary tests once `ARD-20` is complete.

## Exit Criteria

This backlog is complete when:

- Arduino is confined to the Pico firmware adapter layer.
- Shared runtime code is buildable against project-owned interfaces for clock, filesystem, and log sinks.
- Native tests do not require Arduino-shaped APIs outside adapter-focused compatibility coverage.
# PicoLED Arduino Removal Backlog

Purpose: remove Arduino core and Arduino-shaped type dependencies from shared runtime code and confine them to explicit firmware adapter boundaries.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

The current production seams are narrower than this backlog originally assumed, but they are in different files than the previous audit listed.

Direct Arduino or Arduino-shaped dependencies currently remain in these areas:

- `src/platform/arduino/ArduinoRuntimeBootstrap.cpp`: firmware bootstrap owns the Arduino millis binding, `LittleFS`, serial startup, boot-log sink installation, and board-indicator binding
- `src/platform/arduino/ArduinoBoardIndicator.cpp`: explicit firmware board-indicator adapter owns `LED_BUILTIN`, `pinMode`, and `digitalWrite`
- `src/platform/arduino/ArduinoFileSystemAdapter.h`: explicit firmware adapter still depends on Arduino `FS`
- `src/platform/arduino/ArduinoByteStreamAdapter.h`: explicit firmware byte-stream adapter still depends on Arduino `arduino::Stream`
- `src/platform/arduino/ArduinoSerialTransport.cpp`: firmware serial transport binding owns `Serial`
- `src/platform/arduino/ArduinoRuntimeBootstrap.cpp`: firmware boot diagnostics sink now owns the concrete serial log sink implementation
- `test/native/include/Arduino.h`: host shim is reduced to the minimal `Print` and `arduino::Stream` surface still required by Arduino adapter-boundary compilation
- `test/native/include/FS.h`: host shim is reduced to the minimal `FS` and `File` surface still required by Arduino filesystem adapter compilation

Required native-app blocker progress:

- `ARD-08` through `ARD-12` are complete; shared persistence now runs through `src/platform/IFileSystem.h` with explicit firmware and native adapters.
- `ARD-01` through `ARD-07` are complete once the shared time path and startup glue move behind the runtime bootstrap seam.
- `ARD-13` through `ARD-22` are also complete; follow-on serial transport cleanup now terminates at the shared `HttpServerAdvanced::IByteChannel` contract with `src/platform/IByteStream.h` retained only as a compatibility include.
- Remaining Arduino-shaped dependencies are confined to explicit firmware adapters and adapter-focused native compatibility shims rather than shared runtime code.

Already-isolated seams worth preserving:

- `src/main.cpp` is already close to the desired thin entry adapter shape
- `src/util/Time.h` already centralizes monotonic timestamp access behind `currentTimeMs()`
- `src/observability/Logger.h` already has a sink callback model and injectable timestamp provider
- `ConfigurationManager` already owns persistence centrally instead of scattering raw filesystem calls through modules

Filesystem migration target to preserve while doing this work:

- retire Arduino-shaped `FS` and `File` coupling from shared runtime code,
- prefer filesystem seams that can directly implement or be wrapped by `HttpServerAdvanced::IFileSystem`,
- keep one compatible filesystem model for shared persistence and HTTP file-backed serving rather than carrying separate Arduino and HTTP abstractions.

Serial transport migration target to preserve while doing this work:

- do not freeze the current PicoLED-local byte-stream seam as a second long-lived transport abstraction,
- redefine shared serial framing and transport ownership around `HttpServerAdvanced::IByteChannel`,
- keep Arduino `Serial` or `Serial1` or `Serial2` binding confined to firmware adapter code even after the byte-channel seam is realigned.

FreeRTOS task context to preserve while doing this work:

- This backlog documents Arduino-removal boundaries only; it does not retarget the task architecture defined in `docs/vision-plan/11-freertos-tasks.md`.
- Startup and adapter changes in `App`, `main.cpp`, boot logging, serial control, and persistence should continue to respect the ownership model in `docs/usage/app-state-ownership.md`.
- If a task-related change is needed to complete an Arduino-removal item, document the task impact here and keep the implementation scoped to preserving the existing task and core responsibilities rather than redesigning them.

Non-goals for this backlog:

- Do not remove Arduino from the `pico2w` PlatformIO environment.
- Do not replace PlatformIO, Earlephilhower, or LumaWave.
- Do not treat ArduinoJson replacement as part of this backlog; only remove Arduino core and Arduino-shaped runtime type coupling.
- Do not rewrite platform-neutral modules that already compile without Arduino headers.
- Do not use this backlog to introduce, remove, repartition, reprioritize, or otherwise redesign FreeRTOS tasks; track that work separately from Arduino-removal execution.

Native-app blocker note:

- For first-pass `native_app` bring-up, treat `ARD-01` through `ARD-12` as the minimum blocker set from this backlog.
- `ARD-13` through `ARD-22` are now complete follow-on cleanup work; the backlog remains as an audit trail and verification checklist for keeping Arduino confined to explicit adapter boundaries.

## Phase A - Finish the Time Boundary

Native-app blocker status: required for first-pass `native_app` bring-up.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-01 | done | Promote the existing `currentTimeMs()` seam into the only shared-runtime timestamp path | none | Shared runtime code obtains monotonic time only through project-owned time helpers or injected providers |
| ARD-02 | done | Remove direct Arduino implementation details from the shared time layer | ARD-01 | `src/util/Time.cpp` no longer includes `Arduino.h`; the Arduino `millis()` binding lives in a firmware-only adapter seam |
| ARD-03 | done | Keep msgbus and logger default timestamping on the same project time seam | ARD-01 | `src/msgbus/MessageBus.h` and `Logger` default timestamp flow no longer rely on hidden Arduino linkage in shared code |

## Phase B - Split App Runtime from Firmware Startup Glue

Native-app blocker status: required for first-pass `native_app` bring-up.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-04 | done | Separate shared `App` runtime startup from firmware-specific boot responsibilities | ARD-01 | Shared app startup no longer owns `Serial.begin`, builtin LED setup, or default filesystem singleton selection |
| ARD-05 | done | Remove Arduino `FS` from the `App` public surface | ARD-04, ARD-07 | `src/App.h` no longer includes `FS.h` or exposes `FS&` in the public constructor |
| ARD-06 | done | Reduce `src/App.cpp` to runtime orchestration only | ARD-04 | `src/App.cpp` no longer includes `Arduino.h` or `LittleFS.h`, and no longer owns board-specific boot policy |
| ARD-07 | done | Introduce an explicit firmware bootstrap adapter that owns `LittleFS`, serial init, and board indicator setup | ARD-04 | Arduino-specific boot glue is isolated to adapter files, while `src/main.cpp` remains a thin call-through entrypoint |

## Phase C - Replace Arduino Filesystem Types in Shared Code

Native-app blocker status: required for first-pass `native_app` bring-up.

Phase C migration note:

- The target is not to invent a second project-local filesystem model that then needs another bridge for HTTP.
- The target is to move shared code onto filesystem seams that are directly compatible with `HttpServerAdvanced::IFileSystem` while still allowing a firmware `LittleFS` adapter and a native host adapter.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-08 | done | Define a project-owned filesystem and file-iteration abstraction aligned with `HttpServerAdvanced::IFileSystem` | none | Shared code depends on PicoLED filesystem contracts that can directly implement or be wrapped by `HttpServerAdvanced::IFileSystem` rather than Arduino `FS` and `File` |
| ARD-09 | done | Add a LittleFS-backed firmware adapter for the project filesystem interface | ARD-08 | Firmware still persists through `LittleFS`, but only behind the project filesystem abstraction and any HTTP-facing file access can be satisfied without exposing Arduino types to shared code |
| ARD-10 | done | Add a native host filesystem adapter for the same interface | ARD-08 | Native builds and tests use the project filesystem abstraction without exposing Arduino types, with host adapters compatible with the HTTP library's host filesystem path |
| ARD-11 | done | Migrate `ConfigurationManager` off Arduino `FS` and `File` | ARD-09, ARD-10 | `src/kernel/ConfigurationManager.h` no longer includes `FS.h`, and its implementation uses only filesystem contracts compatible with the HTTP library abstraction |
| ARD-12 | done | Rewire `App` and dependent stores to consume the project filesystem seam | ARD-05, ARD-11 | `App`, `PresetValueStore`, `RenderingManager`, and related startup flow reach persistence only through the HTTP-library-compatible project filesystem seam |

## Phase D - Isolate Serial and Board-Specific IO Boundaries

Native-app blocker status: follow-on unless a host-runtime dependency proves otherwise.

Phase D migration note:

- `ARD-15` and `ARD-16` intentionally stopped at a PicoLED-local byte-channel seam to get shared framing off Arduino headers first.
- Follow-on work must collapse that temporary seam toward `HttpServerAdvanced::IByteChannel` rather than treat `src/platform/IByteStream.h` as a permanent parallel transport contract.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-13 | done | Move builtin LED handling behind a board-indicator adapter | ARD-07 | Shared runtime no longer references `LED_BUILTIN`, `pinMode`, or `digitalWrite` |
| ARD-14 | done | Replace direct `::Serial` boot logging with an adapter-provided sink | ARD-04 | `src/observability/BootLog.cpp` no longer references `::Serial` directly |
| ARD-15 | done | Remove `arduino::Stream` from the shared serial framing header | none | `src/modules/serial_control/SerialControlStreamFramer.h` depends on a project-owned stream or byte-source/write-sink contract instead of `Arduino.h` |
| ARD-16 | done | Shrink `SerialControlModule` to firmware binding and task glue only | ARD-15 | The serial control transport keeps Arduino `Serial` ownership in adapter code, while frame parsing and message dispatch stay platform-neutral |

## Phase E - Realign Serial Transport with HttpServerAdvanced

Native-app blocker status: follow-on cleanup and transport unification after the first Arduino-removal pass.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-20 | done | Redefine the shared serial byte-channel seam around `HttpServerAdvanced::IByteChannel` | ARD-16 | Shared serial framing and transport-facing module code depend on `HttpServerAdvanced::IByteChannel` or a narrow compatibility wrapper over it rather than on a second PicoLED-local byte-channel abstraction |
| ARD-21 | done | Migrate firmware serial transport adapters to the `HttpServerAdvanced::IByteChannel` seam | ARD-20 | Firmware serial binding still owns configured Arduino `Serial` or `Serial1` or `Serial2` selection in adapter code, but the adapter exported to shared serial-control code presents the `HttpServerAdvanced` byte-channel contract |
| ARD-22 | done | Remove temporary PicoLED-local byte-stream seams and align serial transport docs | ARD-20, ARD-21 | `src/platform/IByteStream.h` is deleted or reduced to a compatibility shim with a clear removal plan, native coverage no longer depends on the temporary PicoLED-local byte-channel API, and serial transport guidance is updated to describe `HttpServerAdvanced::IByteChannel` as the shared seam instead of direct Arduino `Stream` usage |

## Phase F - Shrink Native Arduino Compatibility Shims

Native-app blocker status: follow-on cleanup after host bring-up.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ARD-17 | done | Remove shared-code dependence on native `millis` and `Stream` compatibility helpers | ARD-02, ARD-15 | Shared runtime tests no longer need `millis()` or `arduino::Stream` from `test/native/include/Arduino.h` |
| ARD-18 | done | Remove shared-code dependence on native Arduino filesystem shims | ARD-10, ARD-11 | Shared runtime tests no longer include Arduino-shaped `FS` or `File` types except in adapter-focused coverage |
| ARD-19 | done | Delete unused shim helpers and overloads after adapter migration | ARD-17, ARD-18 | `test/native/include/Arduino.h` and `test/native/include/FS.h` keep only the minimum compatibility surface still required by adapter-boundary tests |

## Recommended Execution Order

1. Finish the time seam so timestamping no longer relies on hidden Arduino linkage.
2. Split `App` startup policy from firmware boot glue.
3. Replace Arduino filesystem types in shared headers and manager APIs.
4. Isolate serial boot logging and serial control transport boundaries.
5. Realign serial transport onto `HttpServerAdvanced::IByteChannel` instead of preserving a PicoLED-local byte-stream abstraction.
6. Delete the now-unnecessary native Arduino compatibility surface.

## Verification Gates

- Native simulator and host tests remain green with `pio run -e native_simulator` and `pio test -e native_simulator` after each phase that touches shared runtime code.
- Firmware still builds with `pio run -e pico2w` after every phase that changes startup, filesystem, or transport adapters.
- Changes that touch boot, control ingress, persistence, or serial transport continue to align with the documented FreeRTOS task and ownership model in `docs/vision-plan/11-freertos-tasks.md` and `docs/usage/app-state-ownership.md`.
- No shared runtime header under `src/` includes `Arduino.h` or `FS.h` once `ARD-16` is complete; remaining Arduino includes are limited to explicit firmware adapter files.
- Serial transport realignment work after `ARD-20` does not leave both PicoLED-local and `HttpServerAdvanced` byte-channel contracts active as peer long-lived abstractions for the same shared path.
- Shared runtime code no longer references `Serial`, `LED_BUILTIN`, `pinMode`, `digitalWrite`, `millis`, `FS`, `File`, or `arduino::Stream` directly once `ARD-19` is complete.
- Native shims under `test/native/include/` are only exercised by adapter-boundary coverage once `ARD-19` is complete.

## Exit Criteria

This backlog is complete when:

- Arduino is confined to explicit firmware adapter files for Pico boot, board IO, and transport binding.
- Shared runtime code is buildable against project-owned seams for time and filesystem access, and against `HttpServerAdvanced::IByteChannel` for the shared serial transport path.
- `App`, `ConfigurationManager`, and serial framing headers no longer expose Arduino core types.
- The resulting adapter boundaries still fit the existing documented FreeRTOS task split and state-ownership model, unless a separate task-architecture change explicitly supersedes those docs.
- Native tests do not require Arduino-shaped APIs outside adapter-focused compatibility coverage.
# Render Command Queue Platform Backlog

Purpose: sequence the platform-specific render-command-queue work so each runtime uses the queue implementation that matches its ownership model, with platform-bound queue code living under `src/platform/` instead of the shared render directory.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Design Intent

- Native host builds should share one locked in-memory queue implementation for both `native_tests` and `native_app`.
- The native queue implementation should live under `src/platform/native/` because its locking and threading assumptions are host-platform concerns rather than shared render-domain concerns.
- Arduino and FreeRTOS firmware should keep the FreeRTOS-backed queue implementation, but that implementation should move under `src/platform/arduino/` instead of remaining in the shared render header.
- Shared render-domain code should depend on `IRenderCommandQueue` and platform selection seams rather than on a monolithic header that contains every implementation.
- Queue selection should remain aligned with the ownership rules in `docs/usage/app-state-ownership.md`: one control-side writer plans batches, the render side drains them, and platform-local synchronization is added only in the platform implementations that need it.

## Scope

- Render command queue implementation layout under `src/platform/`
- Native host locking policy for render-command handoff
- Platform-specific build wiring for queue implementations
- Focused verification for queue ordering, ownership transfer, and cross-thread safety

## Non-Goals

- Reworking render command shapes or render batch semantics
- Changing configured-vs-applied render ownership boundaries
- Introducing a generic cross-platform concurrency abstraction beyond what the queue seam itself requires

## Phase A - Shared Queue Surface And File Split

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RCQ-01 | todo | Move platform-specific render-command queue implementations out of the shared render header and under `src/platform/` | A4, A11 | none | `src/render/RenderCommandQueue.h` exposes only the shared queue contract, while host queue implementations live under `src/platform/native/` and the FreeRTOS-backed implementation lives under `src/platform/arduino/` |
| RCQ-02 | todo | Define the canonical platform-selection seam for render-command queues across native and Arduino builds | A4, A11 | RCQ-01 | App/runtime composition can select the correct queue implementation per target without leaking unused platform dependencies into unrelated build lanes |
| RCQ-03 | todo | Document queue ownership and synchronization expectations for each platform target | A4, A11 | RCQ-02 | The backlog-adjacent runtime docs explain why native builds share a locked in-memory queue and Arduino remains FreeRTOS-backed |

## Phase B - Native Host Queue

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RCQ-04 | todo | Introduce a locked in-memory render-command queue under `src/platform/native/` for host runtime use | A11, A4 | RCQ-02 | Host-native builds can construct one queue implementation that preserves current in-memory semantics while serializing concurrent producer or consumer access |
| RCQ-05 | todo | Wire both `native_app` and `native_tests` to use the shared locked native queue implementation | A11, A9 | RCQ-04 | Native runtime and native test builds both select the `src/platform/native/` queue path rather than maintaining separate queue variants |
| RCQ-06 | todo | Add native coverage for locked queue ordering, capacity enforcement, ownership transfer, and concurrent safety | A11, A9 | RCQ-05 | Native tests prove ordering, rejection, clear behavior, exclusive batch ownership after dequeue, and race-safe concurrent access for the shared locked queue |

## Phase C - Arduino And FreeRTOS Queue

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RCQ-07 | todo | Keep Arduino builds on `FreeRTOSRenderCommandQueue` after moving the implementation under `src/platform/arduino/` | A4, A11 | RCQ-01, RCQ-02 | Firmware composition still binds the FreeRTOS queue implementation and preserves current queue semantics across task boundaries |
| RCQ-08 | todo | Add regression coverage for the split FreeRTOS queue implementation and its ownership-transfer semantics | A4, A9 | RCQ-07 | Firmware-safe or host-compiled coverage exercises enqueue, dequeue, clear, and destruction behavior for the FreeRTOS-backed queue without reintroducing shared-header platform coupling |

## Sequencing Notes

- Land the `src/platform/` move and selection seam before wiring platform runtimes so ownership stays explicit.
- Use one locked native queue implementation for both host runtime and host tests unless there is a measured reason to split them later.
- Treat host locking as a native-platform concern, not as justification to make the shared queue contract itself thread-aware.
- Preserve batch-atomic publication semantics across both native and Arduino targets.
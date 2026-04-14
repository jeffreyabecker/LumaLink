# LumaLink — FreeRTOS Task Architecture

## Overview

LumaLink uses FreeRTOS to isolate concerns into dedicated tasks, replacing WLED's single-loop model where all code runs sequentially on one core. The RP2350 (Pico 2 W) provides two Cortex-M33 cores; LumaLink pins time-critical rendering to Core 1 and shares Core 0 between networking and module logic.

Inter-task communication uses FreeRTOS queues and mutexes — never volatile flags, busy-wait loops, or bare shared globals.

Portability rule:

- This document defines LumaLink task roles, ownership, priorities, pacing, and handoff policy.
- Shared runtime code should depend on project-owned task and executor seams rather than directly on FreeRTOS APIs.
- Direct `xTaskCreate*`, `TaskHandle_t`, `vTaskDelay*`, queue, and mutex calls belong in firmware adapters or platform-runtime bindings that realize these roles on FreeRTOS.
- The current FreeRTOS task launcher and queue bindings live under `src/platform/arduino/`; the host-native task runtime lives under `src/platform/native/`.
- Native builds should realize the same logical roles through host executors or threads without changing ownership or handoff semantics.

---

## Task Map

```
     Core 0                                     Core 1
┌──────────────────────────────────┐   ┌───────────────────────────────────────────┐
│                                  │   │                                           │
│   ┌────────────────────────┐     │   │   ┌───────────────────────────────────┐   │
│   │     Network Task       │     │   │   │    Render Task                    │   │
│   │     Priority: 3        │     │   │   │    Priority: 5                    │   │
│   │                        │     │   │   │                                   │   │
│   │  • HTTP handleClient() │     │   │   │  • Drain RenderCommand queue      │   │
│   │  • WebSocket frames    │     │   │   │  • Iterate segments               │   │
│   │  • MQTT client loop    │     │   │   │  • Call EffectInstance::render()  │   │
│   │  • mDNS processing     │     │   │   │  • Apply transitions              │   │
│   └────────────────────────┘     │   │   │  • Module overlays                │   │
│                                  │   │   │  • Power limiting                 │   │
│   ┌────────────────────────┐     │   │   │  • OutputManager::show()          │   │
│   │    Module Loop Task    │     │   │   │  • FPS tracking                   │   │
│   │    Priority: 1         │     │   │   └───────────────────────────────────┘   │
│   │                        │     │   │                                           │
│   │  • drainEventQueue()   │     │   └───────────────────────────────────────────┘
│   │  • Module::loop() ×N   │     │
│   │  • Sensor polling      │     │
│   │  • Button debounce     │     │
│   └────────────────────────┘     │
│                                  │
└──────────────────────────────────┘
```

---

## Task Definitions

### Render Task

| Property         | Value            |
|------------------|------------------|
| **Core**         | 1                |
| **Priority**     | 5 (highest)      |
| **Stack**        | 4096 bytes       |
| **Entry point**  | `renderTaskFn()` |

The render task owns the entire rendering pipeline and runs exclusively on Core 1. This guarantees deterministic frame timing: no network stall or module logic can preempt a frame in progress.

**Responsibilities:**

1. Wake on the next scheduled tick boundary.
2. Drain the dedicated render command queue and apply any queued render deltas planned by `RenderingManager`.
3. Render only the segments whose next eligible update falls on the current tick slot.
4. Invoke overlay or frame-wide render policy passes.
5. Attempt `show()` on dirty outputs that report ready, without blocking on busy outputs.
6. Update frame telemetry and sleep until the next tick boundary.

**Timing:**

The task targets a configurable frame rate (default 60 FPS) and treats that tick schedule as the authoritative frame clock. Segment-local effect timing is quantized onto tick slots rather than being allowed to free-run from wall-clock `millis()` checks. If a slot overruns, the renderer records the miss, advances to the current scheduled slot, and continues from that tick anchor rather than sliding the schedule forward. Output readiness via `isReadyToUpdate()` only gates transmit for that output and must never stall the render task.

The detailed phase contract is documented in [../usage/render-loop-lifecycle.md](../usage/render-loop-lifecycle.md).

```cpp
#ifndef LUMALINK_RENDER_TASK_STACK_SIZE
#define LUMALINK_RENDER_TASK_STACK_SIZE (4096)
#endif
static constexpr uint32_t RenderTaskStackSize = LUMALINK_RENDER_TASK_STACK_SIZE;

#ifndef LUMALINK_RENDER_TASK_PRIORITY
#define LUMALINK_RENDER_TASK_PRIORITY (5)
#endif
static constexpr UBaseType_t RenderTaskPriority = LUMALINK_RENDER_TASK_PRIORITY;

#ifndef LUMALINK_TARGET_FPS
#define LUMALINK_TARGET_FPS (60)
#endif
static constexpr uint16_t TargetFps = LUMALINK_TARGET_FPS;

void renderTaskFn(void *param)
{
    auto *kernel = static_cast<Kernel *>(param);
    auto &pipeline = kernel->renderPipeline();

    TickType_t lastWake = xTaskGetTickCount();
    const TickType_t framePeriod = pdMS_TO_TICKS(1000 / TargetFps);

    for (;;)
    {
        pipeline.loop();

        vTaskDelayUntil(&lastWake, framePeriod);
    }
}
```

---

### Network Task

| Property         | Value             |
|------------------|-------------------|
| **Core**         | 0                 |
| **Priority**     | 3 (medium)        |
| **Stack**        | 8192 bytes        |
| **Entry point**  | `networkTaskFn()` |

The network task handles all IP-level I/O. It runs at medium priority on Core 0, yielding to the system idle task and the CYW43 WiFi driver task managed by the Pico SDK.

**Responsibilities:**

1. Call `httpServer.handleClient()` to accept and process HTTP requests.
2. Service WebSocket connections (ping/pong, frame dispatch).
3. Run the MQTT client loop (if the MQTT module is enabled).
4. Process mDNS queries (if the mDNS module is enabled).
5. Post events to other tasks via `ModuleManager::post()` when network-triggered state changes occur (e.g., a POST to `/api/state`).

**Thread safety rule:** Route handlers execute inside this task. Any handler that modifies rendering state (segments, effects, brightness) **must not** write directly to shared structures. Instead, it posts a `ModuleEvent` or enqueues a state change for the render task to pick up on its next iteration.

```cpp
#ifndef LUMALINK_NETWORK_TASK_STACK_SIZE
#define LUMALINK_NETWORK_TASK_STACK_SIZE (8192)
#endif
static constexpr uint32_t NetworkTaskStackSize = LUMALINK_NETWORK_TASK_STACK_SIZE;

#ifndef LUMALINK_NETWORK_TASK_PRIORITY
#define LUMALINK_NETWORK_TASK_PRIORITY (3)
#endif
static constexpr UBaseType_t NetworkTaskPriority = LUMALINK_NETWORK_TASK_PRIORITY;

void networkTaskFn(void *param)
{
    auto *kernel = static_cast<Kernel *>(param);

    for (;;)
    {
        kernel->http().handleClient();
        // MQTT, mDNS, WebSocket servicing delegated to their
        // respective modules' loop() calls on the Module Loop task,
        // or handled inline here if latency-sensitive.

        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
```

---

### Module Task

| Property         | Value               |
|------------------|----------------------|
| **Core**         | 0                    |
| **Priority**     | 1 (low)              |
| **Stack**        | 4096 bytes           |
| **Entry point**  | module-specific task entry points |

Modules own their recurring work by registering tasks during `start()`. The task system runs those module-owned tasks at the priorities and core affinities they declare, instead of funneling every module through one shared loop.

**Responsibilities:**

1. Call `ModuleManager::drainEventQueue()` to deliver cross-task events to module `onEvent()` handlers.
2. Let each module's registered task handle its own recurring work.
3. Typical module-owned recurring work includes:
   - Sensor reads (temperature, light, audio ADC).
   - Button debounce and press detection.
   - NTP time synchronization.
   - Preset cycling timers.
   - Configuration auto-save (dirty check + persist).

**Timing:**

Modules control their own pacing inside the task they register during `start()` (e.g., checking `millis()` deltas or using a platform-specific delay/yield primitive). The owning task should yield often enough to avoid starving lower-priority work.

```cpp
#ifndef LUMALINK_MODULE_TASK_STACK_SIZE
#define LUMALINK_MODULE_TASK_STACK_SIZE (4096)
#endif
static constexpr uint32_t ModuleTaskStackSize = LUMALINK_MODULE_TASK_STACK_SIZE;

#ifndef LUMALINK_MODULE_TASK_PRIORITY
#define LUMALINK_MODULE_TASK_PRIORITY (1)
#endif
static constexpr UBaseType_t ModuleTaskPriority = LUMALINK_MODULE_TASK_PRIORITY;

void moduleTaskFn(void *param)
{
    auto *kernel = static_cast<Kernel *>(param);

    for (;;)
    {
        kernel->modules().drainEventQueue(*kernel);
        // Module-owned recurring tasks run separately; this task remains only
        // as a placeholder for module-specific periodic work that a module
        // explicitly registers during start().

        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
```

---

## Task Creation

The code below is the firmware realization of the task architecture, not the shared-runtime contract. The shared runtime should register logical task roles and lifecycle requirements through LumaLink-owned seams; firmware startup is then free to map those roles onto FreeRTOS task creation.

All three tasks are created after the kernel boot sequence completes (services constructed, modules registered, configured, and set up). The `Kernel` or `main.cpp` owns the task handles for shutdown.

```cpp
void startTasks(Kernel &kernel)
{
    xTaskCreatePinnedToCore(
        renderTaskFn,
        "render",
        RenderTaskStackSize,
        &kernel,
        RenderTaskPriority,
        &kernel.renderTaskHandle_,
        1   // Core 1
    );

    xTaskCreatePinnedToCore(
        networkTaskFn,
        "network",
        NetworkTaskStackSize,
        &kernel,
        NetworkTaskPriority,
        &kernel.networkTaskHandle_,
        0   // Core 0
    );

    xTaskCreatePinnedToCore(
        moduleLoopTaskFn,
        "modules",
        ModuleTaskStackSize,
        &kernel,
        ModuleTaskPriority,
        &kernel.moduleTaskHandle_,
        0   // Core 0
    );
}
```

### Boot Sequence Integration

The full boot-to-running sequence with task creation:

```
Boot (runs on Core 0, Arduino setup())
  │
  ├─ 1. Kernel services constructed
    │     ConfigurationManager, PinManager, OutputManager,
  │     PaletteManager, ModuleManager, RenderPipeline
  │
  ├─ 2. registerModules(moduleManager, kernel)
  │
  ├─ 3. ConfigurationManager::begin()
  │
  ├─ 4. moduleManager.configure(kernel)
  │
  ├─ 5. moduleManager.setup(kernel)
  │
  ├─ 5b. httpServer.configureModuleRoutes(kernel)
  │
  ├─ 6. startTasks(kernel)            ← tasks begin executing
  │     ├─ Render task  → Core 1
  │     ├─ Network task → Core 0
  │     └─ Module task  → Core 0
  │
  └─ 7. Arduino loop() becomes idle
        (FreeRTOS scheduler owns execution from here)
```

After `startTasks()`, the Arduino `loop()` function effectively becomes idle. All meaningful work runs inside the three FreeRTOS tasks. The `loop()` function may optionally call `vTaskDelay()` to yield its time slice, or perform low-priority housekeeping like heap monitoring.

---

## Inter-Task Communication

### Event Queue (ModuleManager)

The primary cross-task communication channel. Any task can call `ModuleManager::post(event)` to enqueue a `ModuleEvent`. The Module Loop task drains the queue at the start of each iteration, delivering events to module `onEvent()` handlers.

```
Network Task ──post(event)──► [FreeRTOS Queue] ──drain──► Module Loop Task
                                                              │
                                                              └─ module.onEvent()
```

- **Queue depth**: 16 events (configurable via `LUMALINK_EVENT_QUEUE_DEPTH`).
- **Overflow policy**: If the queue is full, `post()` drops the event and logs a warning. Events are not critical-path — a dropped config-change notification is retriable.
- **ISR safety**: `postFromISR()` variant available for interrupt handlers (e.g., GPIO button ISR).

```cpp
#ifndef LUMALINK_EVENT_QUEUE_DEPTH
#define LUMALINK_EVENT_QUEUE_DEPTH (16)
#endif
static constexpr uint32_t EventQueueDepth = LUMALINK_EVENT_QUEUE_DEPTH;
```

### Render Command Queue

State changes that affect the rendering pipeline are handed off through a dedicated render command queue consumed only by the render task. This queue is distinct from the CQRS command bus: CQRS mutates committed control-side intent, while the render command queue carries the ordered render deltas needed to realize that intent on Core 1.

```
Network Task ──CQRS/manager call──► RenderingManager ──enqueue──► [Render Command Queue] ──drain──► Render Task
Module Task  ──CQRS/manager call──►                                │
                                                                                         └─ apply deltas to render-owned
                                                                                             outputs, mappings, effects
```

- **Queue depth**: 8 entries (configurable via `LUMALINK_RENDER_QUEUE_DEPTH`).
- **Payload**: A `RenderCommand` variant (enum tag + owned payload for one render delta step).
- **Implementation model**: use a queue abstraction with a FreeRTOS-backed implementation on device and a deterministic test/native implementation outside FreeRTOS.

```cpp
#ifndef LUMALINK_RENDER_QUEUE_DEPTH
#define LUMALINK_RENDER_QUEUE_DEPTH (8)
#endif
static constexpr uint32_t RenderQueueDepth = LUMALINK_RENDER_QUEUE_DEPTH;
```

### Render Task Ingress Queues (Explicit)

The Render task has **one direct cross-task ingress queue** for state mutations:

| Queue | Producer Tasks | Consumer | Payload | Purpose |
|------|-----------------|----------|---------|---------|
| **Render Command Queue** | `RenderingManager` on behalf of control-side callers | Render Task (`pipeline.drainCommandQueue()`) | `RenderCommand` | Apply ordered render deltas before frame render |

Render-task queue contract:

1. **Dedicated boundary:** this queue is the only direct mutable ingress into render-owned runtime state and is separate from the command bus/query bus.
2. **Single consumer:** only the Render task drains this queue.
3. **Manager-owned planning:** `RenderingManager` derives the ordered command sequence for a committed change and enqueues that sequence as producer-owned immutable entries.
4. **Ownership transfer:** ownership moves to the queue on enqueue and to the render task on dequeue; producers must not retain mutable references to command payloads after enqueue returns.
5. **Frame boundary apply:** commands are applied at the start of each render iteration before `EffectInstance::render()` calls.
6. **FIFO ordering:** commands are processed in enqueue order.
7. **Locking rule:** queue synchronization protects enqueue/dequeue only; the render task must not hold the queue lock while applying commands.
8. **Bounded delivery policy:** overflow handling must be explicit and logged, with command classes designed so lossy coalescing is only used where behavior remains correct.

The `ModuleManager` event queue is **not** a direct render-task queue; it feeds the Module Loop task (`drainEventQueue()`), and any module-driven render mutation must still be committed through `RenderingManager` before render commands are queued.

### Mutexes

Mutexes guard shared resources that cannot be communicated purely through queues:

| Mutex              | Protects                                     | Held by                  |
|--------------------|----------------------------------------------|--------------------------|
| **Config Mutex**   | `ConfigurationManager` read/write operations | Module Task, Network Task |
| **Output Mutex**   | `OutputManager` reconfiguration (add/remove output) | Render Task, Module Task |

Use the RAII `MutexGuard` from `util/FreeRTOS.h` — never call `xSemaphoreTake` / `xSemaphoreGive` directly:

```cpp
{
    MutexGuard lock(kernel.configMutex());
    auto cfg = kernel.config().read("device");
    // ... safe to read/write config
}   // mutex released automatically
```

**Rule:** Hold mutexes for the shortest possible duration. Never hold a mutex while calling `vTaskDelay()`, blocking on a queue, or performing I/O.

### Direct Broadcast (Same-Task)

`ModuleManager::broadcast(event)` dispatches synchronously to all module `onEvent()` handlers within the calling task. No queue involved — the caller blocks until all handlers return. Use this only when you know the event producer and consumers are on the same task.

---

## Thread Safety Rules

### Ownership Model

Each task has exclusive ownership of specific data structures. Other tasks interact only through queues or mutex-guarded accessors.

| Data                         | Owner Task   | Other Tasks Access Via        |
|------------------------------|--------------|-------------------------------|
| Segment pixel buffers        | Render       | Render Command Queue          |
| EffectInstance state         | Render       | Render Command Queue          |
| OutputManager pixel output   | Render       | Output Mutex (reconfigure only) |
| HTTP server state            | Network      | — (internal only)             |
| WebSocket connections        | Network      | — (internal only)             |
| Module runtime state         | Module Loop  | Event Queue / module methods  |
| ConfigurationManager storage | Shared       | Config Mutex                  |

### Guidelines

1. **Never read or write segment/effect data from the Network or Module tasks.** Commit render intent through `RenderingManager` and let it enqueue the resulting `RenderCommand` sequence.
2. **Never call `OutputManager::show()` from outside the Render task.** The render task is the sole caller.
3. **Route handlers (Network task) that change LED state** must post events or enqueue render commands — not modify data directly.
4. **Module `loop()` runs on the Module Loop task.** If a module needs to change rendering state, go through the rendering control surface, not directly through `RenderPipeline` internals.
5. **ISR handlers** must use the `FromISR` queue variants (`postFromISR`, `xQueueSendFromISR`) only for queues explicitly designed for ISR use. Never take a mutex from an ISR, and do not bypass `RenderingManager` by fabricating render commands in unrelated ISR code.
6. **Avoid priority inversion.** The Render task (priority 5) should never block on a mutex held by the Module Loop task (priority 1). If both tasks need a resource, prefer queue-based communication.

---

## Stack Sizing

Stack sizes are tuned for typical workloads. Use `uxTaskGetStackHighWaterMark()` to monitor actual usage and adjust.

| Task         | Default Stack | Rationale                                                                    |
|--------------|---------------|------------------------------------------------------------------------------|
| Render       | 4096 bytes    | Effect rendering with moderate locals; pixel buffers are heap-allocated       |
| Network      | 8192 bytes    | HTTP parsing, JSON serialization, TLS (if enabled) all need deep stacks      |
| Module Loop  | 4096 bytes    | Module `loop()` calls are typically lightweight; heavy work should use heap   |

### Monitoring

Add periodic stack watermark logging in development builds:

```cpp
#ifdef LUMALINK_DEBUG_STACK
void logStackWatermarks(const Kernel &kernel)
{
    Serial.printf("[stack] render:  %u words free\n",
        uxTaskGetStackHighWaterMark(kernel.renderTaskHandle_));
    Serial.printf("[stack] network: %u words free\n",
        uxTaskGetStackHighWaterMark(kernel.networkTaskHandle_));
    Serial.printf("[stack] modules: %u words free\n",
        uxTaskGetStackHighWaterMark(kernel.moduleTaskHandle_));
    Serial.printf("[heap]  free: %u bytes\n",
        xPortGetFreeHeapSize());
}
#endif
```

---

## FreeRTOS Configuration

The project's FreeRTOS configuration is set via target compile definitions in the active build configuration:

| Flag                         | Value   | Purpose                                                     |
|------------------------------|---------|-------------------------------------------------------------|
| `-DUSE_FREERTOS`             | —       | Enable FreeRTOS in the Earlephilhower Arduino core          |
| `-DFREE_RTOS`                | —       | Alternate define checked by some libraries                  |
| `-DconfigUSE_PREEMPTION=1`   | 1       | Preemptive scheduling — higher-priority tasks preempt lower |
| `-DconfigMAX_PRIORITIES=8`   | 8       | Priority levels 0–7 available                               |
| `-DconfigMINIMAL_STACK_SIZE` | 256     | Minimum stack in **words** (1024 bytes on 32-bit ARM)       |
| `-DconfigTOTAL_HEAP_SIZE`    | 196608  | 192KB FreeRTOS heap (from 520KB RP2350 SRAM)                |
| `-DCYW43_ARCH_FREERTOS`      | —       | WiFi driver uses FreeRTOS for background processing         |

### Priority Allocation

```
Priority 7 ─── (reserved / system)
Priority 6 ─── (reserved)
Priority 5 ─── Render Task
Priority 4 ─── (available for future high-priority work)
Priority 3 ─── Network Task
Priority 2 ─── (available for future medium-priority work)
Priority 1 ─── Module Loop Task
Priority 0 ─── FreeRTOS Idle Task (system)
```

Priorities 2, 4, 6, and 7 are intentionally left open for future tasks (e.g., an audio sampling task at priority 4, or a dedicated filesystem I/O task at priority 2).

---

## Phased Rollout

Per the [roadmap](10-roadmap.md), FreeRTOS tasks are introduced incrementally:

| Phase   | Tasks                   | Notes                                                        |
|---------|-------------------------|--------------------------------------------------------------|
| Phase 1 | Render + Combined       | A single "main" task handles networking while modules register their own recurring tasks during `start()`. HTTP service work and other recurring module behavior run from those tasks on Core 0. Render task runs on Core 1. |
| Phase 2 | Render + Combined       | Same two-task model. Render pipeline formalized with frame timing. |
| Phase 3 | Render + Network + Module | Split Core 0 into separate Network and module-owned recurring tasks when the module ecosystem is large enough to benefit from the separation. |
| Phase 4 | (no change)             | Profile and tune stack sizes, priorities. Add optional audio task if needed. |

### Phase 1 Combined Task

During Phase 1, a single task on Core 0 handles everything except rendering:

```cpp
void combinedTaskFn(void *param)
{
    auto *kernel = static_cast<Kernel *>(param);

    for (;;)
    {
        // Network I/O
        kernel->http().handleClient();

        // Module lifecycle
        kernel->modules().drainEventQueue(*kernel);
        kernel->modules().loop(*kernel);

        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
```

This simplifies early development while preserving the task-isolation architecture. Splitting into two tasks later requires no changes to module or HTTP handler code — only the task creation in `main.cpp`.

---

## RAII Wrappers

LumaLink provides RAII wrappers in `src/util/FreeRTOS.h` to prevent resource leaks and simplify FreeRTOS usage:

| Wrapper        | Wraps                         | Purpose                                            |
|----------------|-------------------------------|-----------------------------------------------------|
| `Mutex`        | `SemaphoreHandle_t` (mutex)   | Owning wrapper with move support, `lock()`/`unlock()` |
| `MutexGuard`   | `Mutex&` or raw handle        | Scoped RAII lock — releases on destruction           |
| `Queue<T>`     | `QueueHandle_t`               | Typed queue with `send()`, `receive()`, `peek()`     |

**Always use `MutexGuard` instead of manual `lock()`/`unlock()`.** This guarantees the mutex is released even if the guarded scope exits via early return.

```cpp
// Correct
{
    MutexGuard lock(configMutex_);
    auto cfg = config_.read("device");
    if (!cfg) return;       // mutex released automatically
    // ... use cfg
}   // mutex released automatically

// WRONG — do not do this
configMutex_.lock();
auto cfg = config_.read("device");
if (!cfg) return;           // LEAKED — mutex never unlocked
configMutex_.unlock();
```

---

## Summary Table

| Task         | Core | Priority | Stack  | Entry Function       | Primary Responsibility           |
|--------------|------|----------|--------|----------------------|----------------------------------|
| Render       | 1    | 5        | 4096 B | `renderTaskFn()`     | Effect rendering, strip/light output |
| Network      | 0    | 3        | 8192 B | `networkTaskFn()`    | HTTP, WebSocket, MQTT, mDNS     |
| Module Loop  | 0    | 1        | 4096 B | `moduleLoopTaskFn()` | Module `loop()`, event delivery  |

Communication channels:
- **Event Queue** — cross-task `ModuleEvent` delivery (any → Module Loop)
- **Render Command Queue** — ordered render deltas (`RenderingManager` → Render)
- **Config Mutex** — guarded `ConfigurationManager` access
- **Output Mutex** — guarded output reconfiguration
- **`broadcast()`** — same-task synchronous event dispatch


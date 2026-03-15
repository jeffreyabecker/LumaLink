# App State Ownership

## Purpose

This note defines the authoritative owner for each major state domain in PicoLED and the allowed access path to that state.

The goal is to keep the multitasking and multicore design coherent as the system grows. The codebase already has several long-lived services with mutable RAM state, persistent filesystem state, and immutable compile-time data. Without explicit ownership boundaries, adding more concurrent tasks will create races, duplicate sources of truth, and unclear responsibility for persistence.

This document is intentionally non-backlog and should describe both:

- the current implemented ownership model,
- the target ownership model once the task split from [11-freertos-tasks.md](../vision-plan/11-freertos-tasks.md) is fully active.

This document complements:

- [08-control-interfaces.md](../vision-plan/08-control-interfaces.md)
- [07-web-and-http.md](../vision-plan/07-web-and-http.md)
- [11-freertos-tasks.md](../vision-plan/11-freertos-tasks.md)
- [render-loop-lifecycle.md](./render-loop-lifecycle.md)
- [cqrs-contract-boundaries.md](./cqrs-contract-boundaries.md)
- [rendering-pipeline-state-inventory.md](./rendering-pipeline-state-inventory.md)
- [render-runtime-rewrite-boundary.md](./render-runtime-rewrite-boundary.md)

## Ownership Rules

### 1. Single writer per mutable state domain

Each mutable state domain must have exactly one authoritative writer at runtime.

- Other classes may read it directly only when they are in the same task/core ownership domain.
- Cross-task or cross-core mutation must go through a command, queue, or other explicit handoff.
- Read models are projections, not the mutable store.

### 2. Storage medium does not define ownership

State may live in:

- RAM,
- flash/program text,
- LittleFS or native test filesystem,
- PSRAM in the future.

The owning class is the runtime authority regardless of medium.

### 3. Immutable data may be shared freely

Compile-time constants, schemas, type ids, and static descriptors stored in program text are read-only and may be accessed from any core.

### 4. Filesystem access is serialized by policy

Persistent configuration lives on the filesystem, but callers should not treat the filesystem as shared mutable state they can manipulate directly. Runtime code should go through `ConfigurationManager` or through a higher-level owner such as `PaletteCatalogStore`.

### 5. PSRAM is not authoritative state

PSRAM is not implemented today. When added, it should be used for large caches, frame buffers, or bulk temporary data. It should not become the primary source of truth for configuration or control state.

## Current Root Ownership

The current object graph starts in `App`.

- `App` owns the long-lived manager and service roots in RAM.
- `Kernel` orchestrates those roots by reference and owns control-plane registries and handlers.
- Modules may own module-local state and may register tasks through `Kernel`.

Current concrete roots in code:

- `App`: `ConfigurationManager`, `HardwareManager`, `PaletteCatalogStore`, `RenderingManager`, `ModuleManager`, `Logger`, `Kernel`
- `Kernel`: `CommandBus`, `QueryBus`, `ControlCatalogProvider`, `ControlDispatcher`, baseline control services and handlers

## State Inventory

### Immutable program-text state

| State domain                                                       | Storage            | Authoritative owner                     | Accessors                                                           | Access path                                                     | Expected core ownership |
| ------------------------------------------------------------------ | ------------------ | --------------------------------------- | ------------------------------------------------------------------- | --------------------------------------------------------------- | ----------------------- |
| Compile-time constants, task defaults, busy-skip budgets, buffer limits | Flash/program text | Declaring class or translation unit     | Any class that includes the header or linked code                   | Direct read of `static constexpr`, macros, and static helper data | Any core, read-only     |
| Contract ids, schema metadata, module names, enum names            | Flash/program text | Contract headers and support helpers    | `CommandBus`, `QueryBus`, `ControlCatalogProvider`, adapters, tests | Direct read from contract/support code                          | Any core, read-only     |

Notes:

- This state is safe to share freely because it is immutable.
- A future multicore design should prefer this style for defaults and descriptors whenever practical.

### Persistent configuration and catalog state

| State domain                                                                                           | Storage                                              | Authoritative owner                                                                                     | Accessors                                            | Access path                                                                                  | Expected core ownership                                                          |
| ------------------------------------------------------------------                                     | -------------------------------------------------    | ------------------------------------------------------------------------------------------------------- | ---------------------------------------------------- | -------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------- |
| Module configuration documents such as `device`, `outputs`, `segments`, `palettes`, `default-palettes` | Filesystem (`LittleFS` on device, temp FS on native) | `ConfigurationManager` as persistence gateway; logical domain owner depends on the module or manager using the file | `App`, `PaletteCatalogStore`, `RenderingManager`, modules, tests | Typed `read<T>()` and `write<T>()` or raw `read()`/`write()` on `ConfigurationManager`      | Core 0 policy; do not mutate from multiple tasks concurrently                   |
| Active palette catalog                                                                                 | RAM plus persisted filesystem copy                   | `PaletteCatalogStore`                                                                                   | Palette control queries, rendering palette factory inputs, tests | `PaletteCatalogStore::palettes()`, boot-time catalog construction, and query-time read-model projection | Core 0 today; app-owned startup construction with render using immutable palette definitions at runtime |
| Default palette catalog seed                                                                           | Filesystem today via `default-palettes` config file  | `PaletteCatalogStore` consumes it; `ConfigurationManager` mediates storage                              | `PaletteCatalogStore` only in current code           | `ConfigurationManager::read("default-palettes")` during `PaletteCatalogStore::begin()`      | Core 0 startup                                                                   |
| Planned client preset key/value store                                                                  | Filesystem directory tree plus RAM metadata cache    | Planned `PresetStoreManager` as authoritative owner for opaque client-owned preset entries              | preset CQRS handlers, adapters, tests                | preset CQRS handlers backed by `PresetStoreManager`; clients fetch values and apply them via normal commands | Core 0 policy; persistence and versioning stay on Core 0                        |

Notes:

- `ConfigurationManager` currently contains a single mutable `JsonDocument doc_` scratch buffer. That makes raw `JsonObject` results ephemeral and unsuitable for retention across tasks or cores.
- Callers should materialize typed DTOs immediately and must not hold a `JsonObject` returned by `ConfigurationManager::read()` beyond that immediate use.
- The `ConfigurationManager.cpp` file already contains `//TODO: guard fs operations`; this is a real concurrency boundary, not a cosmetic note.
- The planned preset store is intentionally a client-owned opaque value domain: the device persists and returns string values, supports hierarchical `/`-separated keys, and clients still apply device state through the canonical CQRS command path.

### Runtime service and manager state in RAM

| State domain                                                                         | Storage | Authoritative owner                    | Accessors                                       | Access path                                                 | Expected core ownership                                                                                   |
| ------------------------------------------------------------------                   | ------- | -----------------------------------    | ----------------------------------------------- | ----------------------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Kernel lifecycle phase, startup issues, degraded/faulted flags, registered task list | RAM     | `Kernel`                               | `App`, modules, tests                           | `Kernel::phase()`, `startupIssues()`, `tasks()`, `registerTask()` | Core 0                                                                                                   |
| Hardware resource pools and allocation table                                         | RAM     | `HardwareManager`                      | Output builders, modules, diagnostics, tests    | `allocate()`, `release()`, `releaseAll()`, query methods   | Core 0                                                                                                   |
| Registered module list, enable flags, catalog generation                             | RAM     | `ModuleManager`                        | `Kernel`, modules, query handlers, tests        | `registerModule()`, `modules()`, `find()`, `disableModule()` | Core 0                                                                                                   |
| Registered effect catalog, stable effect ids, source-module ownership, and catalog version | RAM | `EffectManager` | `Kernel`, `EffectModule`-derived modules, render/effect queries, tests | `registerEffectFromModule()`, `registerEffect()`, `find()`, `registrations()`, `unregisterEffectsFromModule()` | Core 0; mutate only during boot-time kernel/module lifecycle or other explicitly controlled activation points |
| Command handler registry and validator registry                                      | RAM     | `CommandBus`                           | `Kernel`, modules, `ControlDispatcher`          | Startup registration plus `execute()` at runtime           | Registration on Core 0 startup; runtime execution may be invoked by ingress tasks but mutation should stop after startup |
| Query handler registry                                                               | RAM     | `QueryBus`                             | `Kernel`, modules, `ControlDispatcher`          | Startup registration plus `execute()` at runtime           | Registration on Core 0 startup; runtime execution may be invoked by ingress tasks but mutation should stop after startup |
| Control contract catalog and catalog generation counter                              | RAM     | `ControlCatalogProvider`               | `Kernel`, modules, adapters, discovery queries  | `register*Contract()`, `snapshot()`, `catalogGeneration()` | Core 0; mutate at startup or controlled module activation points only                                    |
| Control request dispatch registrations                                               | RAM     | `ControlDispatcher`                    | Adapters such as serial control                 | `registerCommand()`, `registerQuery()`, `dispatch()`       | Core 0; mutate at startup or controlled module activation points only                                    |
| System power/brightness/version state                                                | RAM     | `SystemControlService` in current code | Command/query handlers, control adapters through the buses | `apply()`, `snapshot()`                                    | Core 0 today; long-term this should hand off render-owned application state to Core 1 rather than becoming a second render source of truth |
| Log ring buffer, counters, dropped-event count, sink callback                        | RAM     | `Logger`                               | `App`, `Kernel`, boot log sink, tests           | `log()` and convenience level methods, `snapshot()`        | Core 0 today unless synchronized                                                                         |

Notes:

- `EffectManager`, `CommandBus`, `QueryBus`, `ControlCatalogProvider`, and `ControlDispatcher` use unsynchronized `std::vector` storage. They should be treated as startup-built registries that become read-mostly once `Kernel::begin()` completes.
- `Logger` is currently an in-memory ring buffer with no visible locking. That implies either single-task ownership or a future synchronization wrapper if multiple tasks will log concurrently.

### Output and rendering state

| State domain                                                                         | Storage                             | Authoritative owner                               | Accessors                  | Access path                                                           | Expected core ownership                                                             |
| ------------------------------------------------------------------                   | ----------------------------------- | ------------------------------------------------- | -------------------------- | --------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| Output and segment descriptor configuration (`outputs`, `segments`)                  | RAM plus persisted filesystem copy  | `RenderingManager`                                | `RenderingControlService`, boot/reconfigure code, tests | explicit rendering CQRS handlers backed by `RenderingManager` plus persistence through `ConfigurationManager` | Core 0 authoritative writer; Core 1 receives ordered topology/runtime adoption commands derived from descriptor changes |
| Built output descriptors, output runtime objects, segment resolver, output telemetry | RAM                                 | `RenderPipeline`                                  | Rendering code, diagnostics, tests | `RenderPipeline` runtime ownership of adopted outputs, show activity, and output telemetry | Target Core 1 render ownership                                                      |
| Output descriptor validation/build results                                           | RAM, derived from manager-owned descriptor config | rendering-owned `OutputFactory` during construction, then `RenderPipeline` after adoption | `RenderPipeline`, tests  | rendering build/adopt path from `RenderingManager`-owned descriptor config | Core 1 after startup handoff; build may start on Core 0 if initialization remains serialized |
| Segment-to-output mapping runtime resolver                                           | RAM                                 | `RenderPipeline`-owned mapping resolver           | Rendering code           | `RenderPipeline` segment/view lookup path using manager-owned segment descriptors | Target Core 1 render ownership                                                      |
| Runtime palette materialization from committed palette source payloads                | RAM, derived from committed `PaletteSourceConfig` values and palette definitions | rendering-owned palette runtime helpers           | Rendering code, tests    | render-owned embedded `PaletteSourceConfig` materialization plus `buildRuntimePaletteFromDefinition(...)` | Core 1 render ownership with control side publishing committed palette sources only |
| Configured render state (segment enabled flag, embedded `PaletteSourceConfig`, requested base effect assignment, optional overlay assignment, validated parameter values, and change metadata) | RAM plus persisted filesystem copy (`render-state`) | `RenderingManager` | Commands, queries, adapters, boot/reconfigure code | `RenderingManager` mutation API plus persisted `render-state` config, followed by ordered render-command planning into the render queue | Core 0 authoritative writer; Core 1 consumes ordered render commands only |
| Applied render state (live effect instances, resolved effect id/source module, fallback status, resolved palette handles, per-segment scheduling state, apply generations, and last applied change classification) | RAM | `RenderPipeline` | Render task, diagnostics, tests, passive read models | `RenderPipeline` loop/apply path plus read-only state snapshots/telemetry projection | Core 1 render ownership |

Notes:

- `RenderingManager` is now the kernel-owned owner of configured render state plus persisted output and segment descriptor configuration; runtime output ownership and render execution live in `RenderPipeline`.
- Output and segment descriptor mutations now cross the control boundary through explicit rendering CQRS contracts and `RenderingControlService`; the separate persisted `render-state` document carries per-segment render intent (`enabled`, embedded `PaletteSourceConfig`, requested base effect id, base effect parameters, optional overlay id, optional overlay parameters), and adapters should not mutate `RenderingManager` directly.
- `OutputFactory` now lives under the rendering domain rather than as a top-level sibling subsystem.
- `PaletteCatalogStore` remains the control-side owner of committed palette catalog/configuration state, while `PaletteGeneratorRegistry` owns immutable generator metadata and render-owned code materializes runtime palettes from committed definitions.
- Palette control adapters currently expose read-only palette queries; runtime palette catalog mutation is not part of the adapter-facing control surface.
- Whole-catalog replacement remains a narrow startup-owned seam for app/kernel composition work; fine-grained add/remove/reorder mutation is no longer part of the public runtime API.
- Modules may contribute additional palette definitions only during kernel initialization through the `PaletteModule` seam; once startup contributions are merged, the active catalog is treated as immutable to adapters.
- The current codebase separates configured render intent from applied render truth through manager-owned configured snapshots plus query-time projection from `RenderPipeline` runtime state; configured effect assignments are validated/canonicalized by `RenderingManager`, while the render pipeline tracks the resolved effect id, source module, fallback reason, and live instance separately from the requested assignment.
- `RenderPipeline` should be treated as the sole render-side applier: it drains ordered render commands at safe frame boundaries and never acts as the control-side mutation surface.
- `RenderingManager` is responsible for turning committed control-side changes into ordered render commands; the queue, not shared mutable render structures, is the cross-core handoff.
- The render queue contract is granular in command shape but batch-atomic in publication: output mutations use keyed add or delete commands, segment topology uses keyed add or delete commands, and configured render intent changes are handed off as explicit per-segment updates such as enabled, palette, effect selection, and effect-parameter changes, but each logical control-side commit should publish one ordered command batch so Core 1 never observes a half-published transition.
- `DeleteOutput` is the render-side cascade boundary for output removal: applying it must prune any mapped segments from render-owned topology state, while `AddSegment` must reject segment definitions that reference unknown outputs.
- Applied render state must remain publicly readable through passive snapshots/query projections so diagnostics and adapters can observe render truth without mutating it; configured palette/effect intent belongs on the configured render-state queries rather than being duplicated into the applied runtime read model.
- Queue ownership transfer must be explicit: once a render command batch is enqueued it becomes immutable producer output, and once dequeued the batch is owned exclusively by the render task until apply completes.
- The target end-state is an intentionally tiny `RenderPipeline` public surface centered on `loop()`; configuration, build, effect construction, and mapping orchestration should live outside that public API.
- Render apply work should classify changes explicitly: intrusive changes such as output configuration or segment-to-output mapping rebuilds versus trivial changes such as segment on/off, palette selection, effect selection, and effect parameter updates.

### Module-local adapter state

| State domain                                                          | Storage | Authoritative owner          | Accessors                                        | Access path                                | Expected core ownership                                      |
| ------------------------------------------------------------------    | ------- | ---------------------------- | ------------------------------------------------ | ------------------------------------------ | ------------------------------------------------------------ |
| Serial control adapter instance, buffered frame text, frame-drop flag | RAM     | `SerialControlModule::State` | `SerialControlModule` task entry point only      | Private `pollSerialIo()` and adapter calls | Core 0                                                       |
| Per-module task registrations and module-private runtime fields       | RAM     | Owning module                | Kernel for registration metadata; module code for behavior | Module methods plus `Kernel::registerTask()` | Usually Core 0 unless a module explicitly owns a Core 1 task |

Notes:

- Module-local state should remain private to the module and should not be reached through unrelated managers.
- Transport adapters should own transport buffers and framing state, not push those concerns into domain services.

## Access Modes

The allowed access modes for state should be narrow and explicit.

| Access mode                                       | Use for                                           | Examples                                                                              |
| -------------------------------------------       | -----------------------------------------         | ------------------------------------------------------------------------------------- |
| Direct immutable read                             | Shared constants and descriptors                  | Contract type ids, static limits, schema metadata                                     |
| Direct owner method call in same task/core domain | Normal synchronous service use                    | `PaletteCatalogStore::palettes()`, `RenderingManager::snapshot()`, `HardwareManager::allocate()` |
| Typed read/write through persistence gateway      | Filesystem-backed config                          | `ConfigurationManager::read<T>()`, `ConfigurationManager::write<T>()`                 |
| Command/query dispatch                            | Cross-interface control and read-model projection | `CommandBus::execute()`, `QueryBus::execute()`, `ControlDispatcher::dispatch()`       |
| Task registration plus private task loop          | Long-running ingress or background work           | `SerialControlModule::State::registerIoTask()`                                        |
| Queue or handoff to owner task                    | Cross-core mutable state transitions              | Target pattern for render-owned state                                                 |

The following access modes should be treated as invalid design unless a dedicated synchronization mechanism is introduced:

- retaining a raw `JsonObject` from `ConfigurationManager` across async boundaries,
- mutating `CommandBus`, `QueryBus`, `ControlCatalogProvider`, or `ControlDispatcher` from multiple tasks at runtime,
- writing render-owned output state directly from HTTP or serial ingress code,
- bypassing `PaletteCatalogStore` to manipulate persisted palette files directly.

## Core Ownership Model

### Current implemented baseline

Today, the codebase is only partially at the target task architecture.

- Boot, configuration, setup, and baseline registration are effectively Core 0 owned.
- `SerialControlModule` already registers an I/O task pinned to Core 0.
- `Kernel` tracks task registrations and start state in RAM.
- `App` owns `RenderingManager` and passes it into `Kernel`, which begins it during setup and exposes output/segment descriptor mutation through baseline rendering CQRS handlers.

### Target ownership model

The intended steady-state ownership should be:

| Core   | Owns                                                                                                                        | Does not directly mutate                                                            |
| ------ | --------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| Core 0 | Control ingress, configuration persistence, module coordination, hardware allocation tables, command/query registries, transport buffers, control services that arbitrate intent | Render frame buffers, live output pixel surfaces, output telemetry counters during frame execution |
| Core 1 | Rendering pipeline state, output runtime state, frame timing, live segment/pixel surfaces, output `show()` activity        | Filesystem config, transport framing buffers, control registry mutation             |

The key boundary is this:

- Core 0 owns intent and persistence.
- Core 1 owns frame production and output mutation.

For render state specifically:

- Core 0 commits configured segment render state and asks `RenderingManager` to derive the minimal ordered render-command batch needed to realize that change.
- Core 1 drains the dedicated render command queue at the top of the render loop, takes ownership of each dequeued batch, applies it to render-owned runtime state, and only then renders the next frame.
- Read-only render truth comes back across the boundary as passive applied-state snapshots or query projections, never by granting Core 0 direct mutation access to render-owned structures.

That implies a command from HTTP, serial, or DDP should not directly rewrite render-owned structures. It should be translated into a handoff that the render owner applies.

## State Placement Guidance

### RAM

Use RAM for:

- authoritative live runtime state,
- task-local buffers,
- registries built at startup,
- telemetry and counters.

RAM state must have one authoritative writer.

### Flash/program text

Use flash/program text for:

- compile-time defaults,
- immutable schemas and type keys,
- constant tuning values and feature limits.

Prefer this medium for read-only data that does not need runtime mutation or persistence.

### Filesystem

Use the filesystem for:

- user-editable configuration,
- persisted catalogs,
- default seed data shipped with the image.

Filesystem state must still have a runtime owner; the filesystem is a backing store, not the API.

### PSRAM

When PSRAM is added, use it for:

- large palette caches,
- frame buffers,
- bulk asset storage or decompression scratch.

Do not use PSRAM as the only copy of authoritative control or configuration state. If PSRAM is optional on some hardware targets, authoritative state must remain representable without it.

## Current Gaps To Preserve Against

These are the main places where concurrency work can go wrong if ownership is not enforced:

- `ConfigurationManager` has a shared mutable JSON scratch document and no filesystem guard yet.
- `SystemControlService` currently owns power and brightness in RAM, but render integration is still shallow; that state must not diverge from future render-owned application state.
- `Logger` is currently unsynchronized and should not silently become a cross-core shared mutable structure.
- Control registries are mutable vectors today and should be treated as startup-built state, not hot-reloaded shared state, until synchronization rules exist.
- `OutputManager` has a good ownership shape but is not yet the wired top-level authority in the live app graph.
- The remaining render command queue risks are around bounded-queue overflow policy and whether future batching or coalescing rules are allowed; ownership transfer and the current granular command vocabulary should remain explicit in code and docs.

## Review Checklist

When adding a new stateful class or field, review it with these questions:

- What exact state does this class own?
- What medium stores that state?
- Which class is the authoritative writer?
- Which classes may read it?
- How do they read or mutate it?
- Which core or task owns mutation rights?
- If the state is persistent, does it still have a runtime owner rather than direct filesystem callers?
- If the state is cross-core, where is the handoff boundary?

If those answers are not explicit, the design is not ready for concurrent access.
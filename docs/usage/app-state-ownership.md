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

Browser clients should follow the same rule for presets-backed UX data: they may project, cache, and stage edits locally, but they should treat the device-side presets store as the authoritative persisted owner for saved Scene and stopped-palette records.

### 5. PSRAM is not authoritative state

PSRAM is not implemented today. When added, it should be used for large caches, frame buffers, or bulk temporary data. It should not become the primary source of truth for configuration or control state.

## Current Root Ownership

The current shared runtime graph starts in `App`, with platform-specific bootstrap roots above it.

- `App` owns the shared runtime graph: logger, runtime service roots, module manager, render pipeline, and control-plane registries and handlers.
- `NativeRuntimeHost` owns the `native_app` process bootstrap contract, resolved host paths, host task runtime, stop policy, and the explicit `App` instance used by the desktop process.
- Modules may own module-local state and may register tasks through `Tasks` during module lifecycle dispatch.

Current concrete roots in code:

- `App`: `Logger`, `ConfigurationManager`, `HardwareManager`, `PaletteCatalogStore`, `ModuleManager`, `PresetValueStore`, `RenderingManager`, `EffectManager`, render queue, render pipeline, and task registry
- `NativeRuntimeHost`: native CLI options, host path bundle, host log sink binding, host task runtime, stop request state, and the explicit host-owned `App` instance

Control-plane reset note:

- Phase E removed the old `src/msgbus/` runtime and the built-in control catalog from the shipped repo state.
- `App` no longer owns or publishes a shared `MessageBus` service.
- Browser-facing API discovery now comes from checked-in HTTP API surface files rather than runtime catalog publication.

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
| Module configuration documents such as `outputs` and `segments` | Filesystem (`LittleFS` on device, temp FS in native tests today, explicit app data root for the future `native_app` target) | `ConfigurationManager` as persistence gateway; logical domain owner depends on the module or manager using the file | `RenderingManager`, modules, tests | `ConfigurationManager::readDocument()` and `writeDocument()` plus owner-side free JSON or MessagePack codec functions | Core 0 policy; do not mutate from multiple tasks concurrently                   |
| Active palette catalog                                                                                 | RAM only                                            | `PaletteCatalogStore`                                                                                   | Palette control queries, render palette resolution, tests | `PaletteCatalogStore::palettes()`, startup registration, and query-time read-model projection | Core 0 startup ownership; render consumes palette instances created from immutable startup catalog data |
| Client preset key/value store                                                                          | Filesystem directory tree plus RAM metadata cache    | `PresetValueStore` as authoritative owner for opaque client-owned preset entries                         | preset msgbus handlers, adapters, tests              | `PresetValueStore` direct filesystem reads, writes, deletes, and directory listing; clients fetch values and apply them via normal commands | Core 0 policy; persistence and versioning stay on Core 0                        |
| Saved Scene records and stopped-palette records used by browser management screens          | Device-side presets store, plus browser durable cache as an acceleration layer | `PresetValueStore` for persisted device truth; browser Scene/palette services for cache projection only | browser services, preset handlers, tests             | browser loads through presets queries, durably caches last-known records locally, and saves or deletes through presets commands rather than mutating local cache as truth | Core 0 owns persisted truth; browser cache is client-local and non-authoritative |

Notes:

- `ConfigurationManager` now returns owned byte payloads only, so decoded JSON or MessagePack state should stay local to the owning free codec function rather than being shared across tasks.
- Typed or trait-backed persistence helpers layered onto `ConfigurationManager` are deprecated and should not be used as an ownership shortcut; keep persistence as raw bytes plus domain-owned free codec functions.
- The `ConfigurationManager.cpp` file already contains `//TODO: guard fs operations`; this is a real concurrency boundary, not a cosmetic note.
- The preset store is intentionally a client-owned opaque value domain: the device persists and returns JSON-backed values, supports hierarchical `/`-separated keys, and clients still apply device state through the canonical CQRS command path.
- Scene and stopped-palette management screens should therefore treat the presets store as the authoritative saved-record surface and keep browser durable cache state strictly as a read-acceleration and offline-hydration layer.
- Curation metadata for which Scenes or palettes appear on the main screen should live alongside the corresponding presets-backed browser-managed record domain rather than being inferred from ad hoc UI-only state.

### Runtime service and manager state in RAM

| State domain                                                                         | Storage | Authoritative owner                    | Accessors                                       | Access path                                                 | Expected core ownership                                                                                   |
| ------------------------------------------------------------------                   | ------- | -----------------------------------    | ----------------------------------------------- | ----------------------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| App-owned runtime graph, module manager, and task list | RAM     | `App`                                  | modules, tests, platform entrypoint, `NativeRuntimeHost` | `registerModule()`, `modules()`, `findModule()`, `tasks()` | Core 0 control-domain owner on firmware; host control executor owner in `native_app`                     |
| Native host lifecycle, CLI options, resolved path policy, render-thread ownership, and stop coordination | RAM | `NativeRuntimeHost` | `main_native.cpp`, host lifecycle/reporting code, future host diagnostics | explicit `NativeRuntimeHost` methods and process-owned lifecycle state | Host-only control root above the shared `App` graph |
| Hardware resource pools and allocation table                                         | RAM     | `HardwareManager`                      | Output builders, modules, diagnostics, tests    | `allocate()`, `release()`, `releaseAll()`, query methods   | Core 0                                                                                                   |
| Registered effect catalog, stable effect ids, source-module ownership, and catalog version | RAM | `EffectManager` | `App`, effect-contributing modules, render/effect queries, tests | `registerEffect()`, `find()`, `registrations()`, `unregisterEffectsFromModule()` | Core 0; mutate only during boot-time app/module lifecycle or other explicitly controlled activation points |
| Command handler registry, dispatch metadata, and execution observation hooks        | RAM     | `CommandBus`                           | `Kernel`, modules, `ControlDispatcher`          | Startup registration plus `execute()` / `executeDetailed()` at runtime | Registration on Core 0 startup; runtime execution may be invoked by ingress tasks but mutation should stop after startup |
| Query handler registry                                                               | RAM     | `QueryBus`                             | `Kernel`, modules, `ControlDispatcher`          | Startup registration plus `execute()` at runtime           | Registration on Core 0 startup; runtime execution may be invoked by ingress tasks but mutation should stop after startup |
| Control request dispatch registrations                                               | RAM     | `ControlDispatcher`                    | Legacy control adapters                         | `registerCommand()`, `registerQuery()`, `dispatch()`       | Core 0; mutate at startup or controlled module activation points only                                    |
| Runtime-owned global light state plus future power/brightness UX state               | RAM     | `RenderingManager` for committed control-side ownership; `RenderPipeline` for ordered render-side application | Command/query handlers, control adapters through the buses | `RenderingManager` mutation methods and render-command publication, plus render-side command apply | Core 0 authoritative writer for committed intent; Core 1 applies the handed-off render state |
| Log ring buffer, counters, dropped-event count, sink callback                        | RAM     | `Logger`                               | `App`, boot log sink, tests                     | `log()` and convenience level methods, `snapshot()`        | Core 0 today unless synchronized                                                                         |

Notes:

- `EffectManager` uses unsynchronized `std::vector` storage. It should be treated as a startup-built registry that becomes read-mostly once `App::configure()` completes.
- `CommandBus` no longer owns a separate validator registry; command handlers own staged validation orchestration and return validation failures through the command execution seam.
- `ControlDispatcher` now uses the detailed command execution path so transport response envelopes can preserve the full validation-error vector while keeping the legacy top-level error code/message fields stable.
- `Logger` is currently an in-memory ring buffer with no visible locking. That implies either single-task ownership or a future synchronization wrapper if multiple tasks will log concurrently.
- The Phase A UX backend contract chooses one optional in-RAM render-edit draft owned by `RenderingManager` for apply-driven effect, palette, and Scene edits. That draft is not persisted, does not replace committed configured render state as the source of truth, and does not own global brightness.

### Output and rendering state

| State domain                                                                         | Storage                             | Authoritative owner                               | Accessors                  | Access path                                                           | Expected core ownership                                                             |
| ------------------------------------------------------------------                   | ----------------------------------- | ------------------------------------------------- | -------------------------- | --------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| Output and segment descriptor configuration (`outputs`, `segments`)                  | RAM plus persisted filesystem copy  | `RenderingManager`                                | rendering CQRS handlers registered by `RenderingManager`, boot/reconfigure code, tests | explicit rendering CQRS handlers backed by `RenderingManager` plus raw MessagePack document persistence through `ConfigurationManager` | Core 0 authoritative writer; Core 1 receives ordered topology/runtime adoption commands derived from descriptor changes |
| Built output descriptors, output runtime objects, segment resolver, output telemetry | RAM                                 | `RenderPipeline`                                  | Rendering code, diagnostics, tests | `RenderPipeline` runtime ownership of adopted outputs, show activity, and output telemetry | Target Core 1 render ownership                                                      |
| Output descriptor validation/build results                                           | RAM, derived from manager-owned descriptor config | rendering-owned `OutputFactory` during construction, then `RenderPipeline` after adoption | `RenderPipeline`, tests  | rendering build/adopt path from `RenderingManager`-owned descriptor config | Core 1 after startup handoff; build may start on Core 0 if initialization remains serialized |
| Segment-to-output mapping runtime resolver                                           | RAM                                 | `RenderPipeline`-owned mapping resolver           | Rendering code           | `RenderPipeline` segment/view lookup path using manager-owned segment descriptors | Target Core 1 render ownership                                                      |
| Runtime palette materialization from committed palette source strings and explicit palette parameter values | RAM, derived from committed configured render state | `PaletteCatalogStore` as the runtime palette resolver plus `RenderPipeline` as the palette-settings applier | Rendering code, tests    | `PaletteCatalogStore::createPalette(...)` from inline stops or registered catalog ids, followed by ordered render-command-driven `updateSettings(...)` application | Core 0 startup catalog ownership; Core 1 consumes runtime palette instances only |
| Configured render state (the active segment-state set: segment enabled state, segment render mode, palette source string, explicit palette parameters, requested effect stages, validated parameter values, and change metadata for currently active segments) | RAM plus persisted filesystem copy (`render-state`) | `RenderingManager` | Commands, queries, adapters, boot/reconfigure code | `RenderingManager` mutation API plus persisted `render-state.msgpack` document, followed by ordered render-command planning into the render queue | Core 0 authoritative writer; Core 1 consumes ordered render commands only |
| Applied render state (live effect instances, resolved effect id/source module, fallback status, resolved palette handles, per-segment scheduling state, apply generations, and last applied change classification) | RAM | `RenderPipeline` | Render task, diagnostics, tests, passive read models | `RenderPipeline` loop/apply path plus read-only state snapshots/telemetry projection | Core 1 render ownership |

Notes:

- `RenderingManager` is now the kernel-owned owner of configured render state plus persisted output and segment descriptor configuration; runtime output ownership and render execution live in `RenderPipeline`.
- Output and segment descriptor mutations now cross the control boundary through explicit rendering CQRS contracts registered directly by `RenderingManager`; the separate persisted rendering documents (`outputs.msgpack`, `segments.msgpack`, `render-state.msgpack`) carry descriptor state and per-segment render intent, and adapters should not mutate `RenderingManager` directly.
- Segment definitions are the catalog of possible segments; `render-state.msgpack` is the sparse active set. A missing configured segment-state entry means that segment is currently inactive rather than implicitly active with defaults.
- `rendering.segment-state.upsert` activates a catalog-backed segment by creating or replacing its configured state entry, while `rendering.segment-state.remove` deactivates it by removing that active-state entry without deleting the catalog definition.
- The default activation baseline for a newly activated catalog segment is the owner-defined default configured segment state: `enabled = true`, `renderMode = effect`, and runtime fallback palette or effect resolution until explicit pipeline choices are committed.
- `POST /api/rendering/outputs` is the explicit exception that bridges descriptor and active-state ownership automatically: it creates an output-key-matched segment definition plus a default configured segment-state entry with `enabled = false` so the new output is discoverable without becoming immediately active.
- Output definitions now carry a user-editable display `title` that remains separate from stable `outputKey` identity. When output creation auto-seeds its companion segment definition, the segment title should default from the output title when present and otherwise fall back to `outputKey`.
- `OutputFactory` now lives under the rendering domain rather than as a top-level sibling subsystem.
- `PaletteCatalogStore` now owns both the lightweight startup catalog surface and the runtime palette resolution seam used by render code.
- Palette control adapters currently expose read-only palette queries registered directly by `PaletteCatalogStore`; runtime palette catalog mutation is not part of the adapter-facing control surface.
- Modules may contribute additional palette registrations only during app startup through the module lifecycle seam; once startup contributions are merged, the active catalog is treated as immutable to adapters.
- The current codebase separates configured render intent from applied render truth through manager-owned configured snapshots plus query-time projection from `RenderPipeline` runtime state; configured effect assignments are validated/canonicalized by `RenderingManager`, while the render pipeline tracks the resolved effect id, source module, fallback reason, and live instance separately from the requested assignment.
- Apply-driven UX edits should preserve that split by mutating only a manager-owned RAM draft until explicit apply; committed configured render state remains the only persisted truth, and existing rendering read contracts continue to expose committed state rather than the staged working copy.
- `RenderPipeline` should be treated as the sole render-side applier: it drains ordered render commands at safe frame boundaries and never acts as the control-side mutation surface.
- `RenderingManager` is responsible for turning committed control-side changes into ordered render commands; the queue, not shared mutable render structures, is the cross-core handoff.
- Global power and global brightness are device-wide system-light controls owned on the control side by `RenderingManager` and handed off immediately to the render or output layer. They are not part of the buffered render-edit draft.
- The output-management settings page under `modules/web_frontend/web/settings/outputs/` is a browser-side projection only. It reads configured outputs, including user-facing output titles, from `/api/rendering/outputs`, descriptor metadata from `/api/rendering/output-capabilities`, and hardware pool state from `/api/system/hardware`, then writes through `POST /api/rendering/outputs` and `DELETE /api/rendering/outputs/{outputKey}`. The browser must not infer a separate output source of truth.
- On `native_app` host builds, render-owned output construction may bind console-backed LumaWave print transport or print-light-driver adapters, but those remain downstream render-emission sinks owned by the render domain rather than by modules or control adapters.
- The render queue contract is granular in command shape but batch-atomic in publication: output mutations use keyed add or delete commands, segment topology uses keyed add or delete commands, and configured render intent changes are handed off as explicit per-segment updates such as render mode changes, palette changes, and ordered effect-stage set or delete mutations, but each logical control-side commit should publish one ordered command batch so Core 1 never observes a half-published transition.
- `DeleteOutput` is the render-side cascade boundary for output removal: applying it must prune any mapped segments from render-owned topology state, while `AddSegment` must reject segment definitions that reference unknown outputs.
- Applied render state must remain publicly readable through passive snapshots/query projections so diagnostics and adapters can observe render truth without mutating it; configured palette/effect intent belongs on the configured render-state queries rather than being duplicated into the applied runtime read model.
- Queue ownership transfer must be explicit: once a render command batch is enqueued it becomes immutable producer output, and once dequeued the batch is owned exclusively by the render task until apply completes.
- The target end-state is an intentionally tiny `RenderPipeline` public surface centered on `loop()`; configuration, build, effect construction, and mapping orchestration should live outside that public API.
- Render apply work should classify changes explicitly: intrusive changes such as output configuration or segment-to-output mapping rebuilds versus trivial changes such as segment on/off, palette selection, effect selection, and effect parameter updates.

### Module-local adapter state

| State domain                                                    | Storage | Authoritative owner | Accessors                                        | Access path                                | Expected core ownership                                      |
| ------------------------------------------------------------------ | ------- | ------------------- | ------------------------------------------------ | ------------------------------------------ | ------------------------------------------------------------ |
| Per-module task registrations and module-private runtime fields | RAM     | Owning module       | `Tasks` for registration metadata; module code for behavior | Module methods plus `Tasks::registerTask()` | Usually Core 0 unless a module explicitly owns a Core 1 task |

Notes:

- Module-local state should remain private to the module and should not be reached through unrelated managers.
- Transport adapters should own transport buffers and framing state, not push those concerns into domain services.

### Browser-managed client cache and draft state

The browser now has a meaningful but still non-authoritative state layer for core management screens.

| State domain | Storage | Authoritative owner | Accessors | Access path | Expected ownership |
| ------------------------------------------------------------------ | ------- | ------------------- | --------- | ----------- | ------------------ |
| Durable browser cache of Scene records loaded from presets | Browser storage plus in-memory page cache | Browser Scene service as cache owner; persisted truth remains `PresetValueStore` | Scene manager pages, tests | browser service hydrates cache from presets queries, serves warm-start projections, then reconciles with live refresh | Browser-local only; never treated as authoritative saved truth |
| Durable browser cache of stopped-palette records and palette curation metadata loaded from presets | Browser storage plus in-memory page cache | Browser palette-management service as cache owner; persisted truth remains `PresetValueStore` for saved palettes | palette management pages, tests | browser service hydrates cache from presets queries, merges live refresh, and exposes one list model for saved plus built-in palette entries | Browser-local only; never treated as authoritative saved truth |
| Browser-only projection of baked animated palette inventory | Browser RAM, possibly bundled static asset payload | `web_frontend` browser code as projection owner over immutable built-in descriptors | palette management pages, tests | static import or query-time projection merged with service-managed stopped palette records | Browser-local projection over immutable program-text or API-exposed descriptors |
| Shared shell chrome, responsive frame mode, hydration status, and notification flow | Browser RAM | shared shell-local `StateManager` store rooted in `web/src/shell/store.js` | shell runtime, shell chrome effects, shell navigation helpers, tests | shared shell modules dispatch typed store actions and subscribe through typed action lifecycle events; shell API reads, cache refresh, polling, and global-light writes are owned by store actions, while shell DOM updates happen only through store listeners | Browser-local only; projection state for the current page shell, never a persisted source of truth |
| Shared management-page workflow state for selection, explicit empty-detail state, draft lifecycle, banner state, save/delete refresh, cache hydration status, and typed invalidation reaction | Browser RAM | page-local workflow store rooted in `modules/web_frontend/web/workflow.js`; device truth remains owned by the page service seam | outputs, segments, scenes, palettes pages and tests | management pages dispatch typed workflow actions through the shared workflow store, load through service-owned snapshot functions, read/write browser cache only through the shared snapshot-cache API, and react only to narrow typed invalidation events rather than a generic browser event bus | Browser-local only; per-page projection and draft state, never persisted truth and never a cross-page global store |
| In-progress Scene editor working copy, stage ordering, selected preview output, selected preview palette, and unsaved Scene spec edits | Browser RAM | Scene manager page/editor workflow | Scene builder UI only | page-local state plus shared browser service helpers for live apply | Browser-local draft only; save required before presets-store mutation |
| In-progress stopped-palette editor working copy and selected preview output | Browser RAM | Palette management page/editor workflow | palette editor UI only | page-local state plus shared browser service helpers for live apply | Browser-local draft only; save required before presets-store mutation |

Notes:

- Browser durable caches may survive reloads to accelerate page startup, but they must reconcile against the live presets store before claiming freshness.
- Browser-managed draft edit state must remain separate from both the durable browser cache and the device-side presets store.
- Unsaved browser drafts must never be mistaken for committed render-state truth or persisted preset truth.
- Built-in animated palettes are immutable inventory, not presets-store records; browser management flows may curate their visibility, but should not model them as editable saved palettes.
- The shared shell store is intentionally local to one browser page shell instance. It may coordinate chrome rendering, frame mode, refresh state, and shell-local notifications, but it must not become a cross-page application truth store for management-page data.
- The shared management workflow store is intentionally page-scoped. It standardizes redux-like action flow for selection, draft reset, save/delete reconciliation, cache hydration, and typed invalidation refresh, but it must not absorb page-specific persistence rules or replace the page service seam as the owner of device writes.
- Typed invalidation for management pages should stay narrow and semantic, such as `outputs saved`, `segment deleted`, `scene curated`, or `palette saved`; it should not degrade into an open-ended browser-global pub-sub channel.

### Management workflow store state machine

The shared management workflow store in `modules/web_frontend/web/workflow.js` owns one page-local state machine for Settings-style primary/detail editors. The compatibility factory in `web/src/management/workflowController.js` now delegates to that base store so existing page wrappers can keep their current imports. The state machine is best understood as one visible detail-mode machine plus several smaller status tracks that move alongside it.

Visible detail-mode machine:

- `empty`: no record is selected and no create flow is active. The detail pane should show an explicit empty state and no bound editor draft.
- `create`: the page is in a new-record flow. This maps to the UI guidance's `draft` state. `selectionKey` is empty and `draft` is created through the page's `createDraftForCreate(...)` hook.
- `edit`: a mutable existing record is selected. `selectionKey` resolves to a live entry in the current snapshot and `draft` is derived from that selected entry.
- `readonly`: an existing record is selected but the page has declared it non-editable through `deriveSelectionMode(...)`. `selectionKey` still resolves to a live entry, but the page should render an inspection surface rather than a normal edit form.

The store starts in `empty` with no snapshot loaded yet.

Primary transitions:

- `hydrateFromCache`: does not force selection by itself. It loads a cached snapshot when available, but unless the page explicitly opts into `selectFirstEntry`, the controller remains in `empty` after hydration.
- `loadSnapshot`: refreshes the live snapshot, then reconciles the visible mode against the refreshed entry set.
- `startCreate`: moves to `create`, clears `selectionKey`, and seeds a new draft.
- `selectEntry(selectionKey)`: if the key resolves in the current snapshot, moves to `edit` or `readonly` depending on `deriveSelectionMode(...)`, and replaces the draft from the selected entry.
- `patchDraft(...)` and `replaceDraft(...)`: stay within the current visible mode and only mutate the working draft.
- `resetDraft`: in `create`, regenerates the create draft; in `edit` or `readonly`, re-derives the draft from the currently selected entry; if the selection no longer exists, falls back to `empty`.
- `saveDraft`: calls the page save hook, reloads the live snapshot, then typically lands in `edit` on the saved record if a post-save selection key is available. If no selection key is resolved after save, the controller stays in `create`.
- `deleteSelection`: calls the page delete hook, clears selection and draft, reloads the live snapshot, and then lands in `empty` unless the page's snapshot reconciliation explicitly selects another record.
- `handleInvalidation`: records the invalidation event, optionally reloads the snapshot, and then re-runs the same snapshot reconciliation rules used by `loadSnapshot`.

Snapshot reconciliation rules:

- If the controller is already in `create` when a snapshot arrives, it stays in `create` and the draft may be rebased through `rebaseCreateDraft(...)`.
- Otherwise, if the current `selectionKey` still resolves, the controller stays on that record and derives `edit` or `readonly` from the live entry.
- Otherwise, if `selectFirstEntry === true` and the snapshot has entries, the first entry becomes selected.
- Otherwise, the controller falls back to `empty` with no draft.

This means snapshot refresh is not a separate visible mode. Loading and invalidation do not create a special "refreshing editor" state; they preserve or reconcile the visible mode around the latest snapshot.

Orthogonal status tracks carried with the visible mode:

- `snapshotStatus`: `idle` -> `loading` -> `ready` or `error`. This tracks live snapshot reads and is independent of whether the visible mode is `empty`, `create`, `edit`, or `readonly`.
- `mutation.saveStatus`: `idle`, `saving`, `saved`, or `error`.
- `mutation.deleteStatus`: `idle`, `deleting`, `deleted`, or `error`.
- `cache`: whether browser cache hydration has happened, whether the last source was `none`, `miss`, `cache`, `live`, or `invalidation`, and whether the latest live snapshot write updated browser cache.
- `invalidation`: monotonically increasing invalidation count plus the last typed invalidation event seen by this controller.
- `notice` and `error`: transient banner state cleared by most user-driven transitions that materially change selection or draft content.

In practice, each management page should treat the workflow store as the owner of browser-local workflow state only:

- visible detail mode,
- selected record identity,
- current draft,
- refresh and mutation status,
- transient banners,
- cache hydration metadata,
- typed invalidation reaction.

The workflow store does not own persisted truth. Page service seams still own live reads and writes, while page-specific hooks decide how entries are listed, how drafts are derived, and whether a selected record is editable or read-only.

## Access Modes

The allowed access modes for state should be narrow and explicit.

| Access mode                                       | Use for                                           | Examples                                                                              |
| -------------------------------------------       | -----------------------------------------         | ------------------------------------------------------------------------------------- |
| Direct immutable read                             | Shared constants and descriptors                  | Contract type ids, static limits, schema metadata                                     |
| Direct owner method call in same task/core domain | Normal synchronous service use                    | `PaletteCatalogStore::palettes()`, `RenderingManager::snapshot()`, `HardwareManager::allocate()` |
| Raw document persistence through gateway          | Filesystem-backed config                          | `ConfigurationManager::readDocument()`, `ConfigurationManager::writeDocument()` plus owner-side free codec functions |
| Command/query dispatch                            | Cross-interface control and read-model projection | `CommandBus::execute()`, `QueryBus::execute()`, `ControlDispatcher::dispatch()`       |
| Typed message dispatch / boundary JSON dispatch   | Unified control-runtime path and adapter-facing message transport | `MessageBus::dispatch()`, handler registration plus JSON binding setup, `IJsonDocumentDispatcher::dispatch()` |
| Task registration plus private task loop          | Long-running ingress or background work           | `Tasks::registerTask(..., std::function<void()>)` from a module lifecycle method        |
| Queue or handoff to owner task                    | Cross-core mutable state transitions              | Target pattern for render-owned state                                                 |

The following access modes should be treated as invalid design unless a dedicated synchronization mechanism is introduced:

- retaining parsed config state across async boundaries instead of keeping parsing local to the owning free codec function or store,
- mutating `CommandBus`, `QueryBus`, `ControlCatalogProvider`, or `ControlDispatcher` from multiple tasks at runtime,
- mutating any future shared control registration tables or adapter binding registries from multiple tasks at runtime,
- writing render-owned output state directly from HTTP or serial ingress code,
- treating browser durable cache entries for Scenes or palettes as authoritative persisted state,
- writing live-preview edits into presets-backed saved records without an explicit save boundary,
- bypassing `PaletteCatalogStore` to manipulate persisted palette files directly.

## Core Ownership Model

### Current implemented baseline

Today, the codebase is only partially at the target task architecture.

- Boot, configuration, and baseline registration are effectively Core 0 owned.
- `App` tracks task registrations and start state in RAM, including the dedicated render task registered with Core 1 affinity and highest render priority.
- `App` owns `RenderingManager`, begins it during startup, and exposes output or segment descriptor mutation through baseline rendering msgbus handlers.

### Target ownership model

The intended steady-state ownership should be:

| Core   | Owns                                                                                                                        | Does not directly mutate                                                            |
| ------ | --------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------- |
| Core 0 | Control ingress, configuration persistence, module coordination, hardware allocation tables, command/query registries, transport buffers, control services that arbitrate intent | Render frame buffers, live output pixel surfaces, output telemetry counters during frame execution |
| Core 1 | Rendering pipeline state, output runtime state, frame timing, live segment/pixel surfaces, output `show()` activity        | Filesystem config, transport framing buffers, control registry mutation             |

The key boundary is this:

- Core 0 owns intent and persistence.
- Core 1 owns frame production and output mutation.

Host-native planning note:

- For the future `native_app` target, "Core 0" and "Core 1" should be interpreted as logical control-domain and render-domain ownership executors rather than as literal RP2350 cores.
- The ownership rules stay the same even if the host implementation uses threads, executors, or another desktop scheduling model.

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
- Global light on or off is now committed through `RenderingManager` and handed off to `RenderPipeline` as an ordered render command, so adapters should not introduce a second mutable power owner outside the rendering domain.
- `Logger` is currently unsynchronized and should not silently become a cross-core shared mutable structure.
- Control registries are mutable vectors today and should be treated as startup-built state, not hot-reloaded shared state, until synchronization rules exist.
- Any future shared control-runtime registry should follow the same ownership expectation: registration and binding setup should happen during controlled startup or controlled module activation, not as ad hoc hot-reload mutation from arbitrary tasks.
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
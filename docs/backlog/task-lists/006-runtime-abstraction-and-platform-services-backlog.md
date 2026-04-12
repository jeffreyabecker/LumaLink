# Runtime Abstraction And Platform Services Backlog

Purpose: audit and reduce duplicated runtime and platform abstraction seams, define a reusable `ThreadSafeQueue<T>` with stable semantics, bring the `Tasks` system into the same thread-safety and ownership review, and move platform-owned service creation behind explicit runtime-owned factory surfaces instead of scattered module and bootstrap ownership.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Audit Summary

The current runtime graph already has partial dependency injection, but the abstraction boundary is inconsistent:

- `AppDependencies` injects filesystem, task runtime, runtime control, and listen-port configuration, but `App` still hardcodes a platform-specific render queue member.
- `Tasks` owns mutable task registrations and dispatches runtime start and stop operations, but it has no internal synchronization and no documented concurrency contract for registration, start, stop, join, or pending-task removal.
- `App` publishes a wide flat `ServiceRegistry` bag and also owns several services directly, while modules both consume and publish services back into the same bag.
- Native and Arduino task runtimes implement the same `ITaskRuntime` contract, but queue creation is separate and not modeled as part of the runtime platform surface.
- Transport factory creation is owned by `NetworkModule`, while HTTP server creation is owned by `http::Module`; both are platform-facing services but they are not rooted under one runtime service owner.
- Native startup currently has more than one bootstrap root in play: a global native `App` binding under the platform bootstrap seam and an explicit host-owned `App` inside `NativeRuntimeHost`.

The queue situation is the clearest example of abstraction drift:

- `IRenderCommandQueue` is domain-specific even though the behavior it needs is a general bounded thread-safe queue.
- Native uses `InMemoryRenderCommandQueue` plus `LockedRenderCommandQueue`, while Arduino uses an unrelated `FreeRTOSRenderCommandQueue` implementation.
- Queue capacity semantics already differ by platform today: native capacity is tracked by total commands in queued batches, while the FreeRTOS queue capacity is tracked by queued batch handles.
- `count()` therefore does not currently mean the same thing across platforms, which makes a shared contract audit a prerequisite for any cleanup.

The task-system situation is closely related to the same thread-safety problem:

- `Tasks::registerTask()`, `startAll()`, `requestStop()`, `join()`, and `unregisterPendingByOwner()` all mutate or iterate the same task-registration state with no locking.
- `Tasks` currently allows registration after startup and immediately calls `runtime_->start(...)`, which means the thread-safety story depends on undocumented caller discipline rather than an explicit owner or synchronization rule.
- `TaskContext::stopRequested_` is atomic, but the containing task registry and runtime handle bookkeeping are not, so stop signaling is only partially synchronized today.
- Any shared queue design should be reviewed together with task registration and runtime lifecycle rules so cross-thread handoff does not become safe while the task registry that owns the participating workers remains ambiguous.

## Goals

- Define one clear owner for runtime-provided services and factories.
- Replace duplicated queue implementations with a shared `ThreadSafeQueue<T>` design or a deliberately tiny family of queue adapters built around one common semantic contract.
- Define the concurrency and ownership contract for `Tasks`, including whether it is single-owner by policy or internally synchronized for multi-threaded registration and lifecycle operations.
- Remove platform-specific queue and runtime includes from shared roots such as `App`.
- Consolidate transport, task, queue, filesystem, clock, and runtime-control creation behind a runtime-owned service boundary where that ownership is truly platform-specific.
- Keep domain managers and modules dependent on narrow seams rather than platform types.

## Non-Goals

- Rewriting module lifecycle dispatch in this backlog.
- Converting every service in `ServiceRegistry` into a new interface solely for style reasons.
- Introducing a generic service locator or container beyond what is needed to clarify runtime-owned services.
- Changing render command publication semantics without first preserving batch ordering and ownership-transfer guarantees.

## Key Design Constraints

- Do not add a virtual template API. If runtimes expose queue creation, the public seam should use named factory methods for concrete queue families or a non-virtual templated helper layered over platform policies.
- Queue semantics must be identical across native and Arduino builds before replacing existing render queue types.
- The Arduino runtime integration is expected to be rewritten separately; queue-contract and runtime-factory cleanup in this backlog may therefore proceed native-first, with Arduino implementation work deferred until that rewrite exists.
- Cross-task ownership must remain explicit and consistent with [docs/usage/app-state-ownership.md](../../usage/app-state-ownership.md).
- The audit must decide whether `Tasks` is intentionally single-thread-owned or whether registration and lifecycle methods need synchronization; leaving that implicit is not acceptable.
- `App` should not include or own platform-specific queue or task implementation details directly once consolidation is complete.

## Proposed End State

The target shape is:

1. A runtime-owned platform service root publishes platform-only capabilities and factories.
2. `App` receives those capabilities through one dependency object rather than mixing injected seams with hardcoded platform members.
3. A shared `ThreadSafeQueue<T>` contract defines capacity, count, enqueue/dequeue, clear, and shutdown behavior once.
4. `Tasks` has an explicit concurrency model: either a documented single-owner policy with no cross-thread mutation, or internal synchronization plus tested lifecycle semantics.
5. Render command handoff uses a runtime-provided queue instance created from that shared queue contract rather than platform-specific queue classes owned in `App`.
6. Transport and other platform-created services move toward the same runtime-owned factory surface instead of module-local materialization when they are truly platform services.

---

## Phase 0 Findings

### RTA-00 Current Runtime Ownership Map

| Concern | Current concrete owner | Current consumers | Current notes |
|---|---|---|---|
| Task runtime | `NativeRuntimeHost` owns `taskRuntime_`; Arduino bootstrap owns global `DefaultTaskRuntime` | `App` owns `Tasks` and receives `ITaskRuntime*` through `AppDependencies`; runtime backends mutate `KernelTaskRegistration.started` and `nativeHandle` during `start(...)` | Task runtime is platform-owned today, but queue creation is not part of the same platform seam |
| Render queue | `App` owns the concrete render queue member and binds it directly into `RenderingManager` and later `RenderPipeline` | `RenderingManager` enqueues render command batches; `RenderPipeline` drains them on the render task | This is currently the most obvious abstraction leak: `App` hardcodes the queue instead of receiving it from a runtime-owned factory |
| Filesystem | `NativeRuntimeHost` owns `filesystem_`; Arduino bootstrap owns global `DefaultFileSystem` | `App` receives it through `AppDependencies`, then publishes it via `ServiceRegistry` and passes it into `ConfigurationManager` | Filesystem ownership is already platform-rooted, but access is still republished through the wide service bag |
| Runtime control surface | `NativeRuntimeHost` implements `IRuntimeControlSurface`; Arduino bootstrap passes `nullptr` | `App` stores the pointer, republishes it via `ServiceRegistry`, and passes it into `SceneApplicationService` and `SystemControlService` | Runtime control is optional today and native-only in practice |
| Transport factory | `NetworkModule` owns `transportFactory_` as a module-local `unique_ptr` | `NetworkModule` publishes it via `ServiceRegistry`; `http::Module` consumes it through `NetworkTransportFactoryServiceTag` | This is platform-facing service creation living in a module rather than a runtime-owned root |
| HTTP server creation | `http::Module` owns `server_`, `systemController_`, route registration, and server-task registration | `http::Module` consumes the transport factory, listen port, `Tasks`, and `SystemControlService`; it republishes server/config/OpenAPI accessors | HTTP server creation is currently module-owned over a module-owned transport factory |
| Bootstrap roots | Arduino runtime uses one global `lumalink::app`; native code has both global `lumalink::app` in `NativeRuntimeBootstrap.cpp` and host-owned `app_` in `NativeRuntimeHost` | Native process startup uses `NativeRuntimeHost::app_`; bootstrap seams still expose a separate global app symbol | Native currently has two apparent first-class runtime roots, even though only the host-owned instance is the real desktop process root |

Current ownership conclusion:

- Platform bootstraps already own filesystem and task-runtime construction.
- `App` still owns render-queue construction directly instead of consuming a runtime-owned queue/product.
- Transport and HTTP server creation are split across modules rather than rooted under one platform/runtime service owner.
- Native bootstrap ownership is ambiguous because both a global bootstrap `app` and a host-owned `App` exist.

### RTA-00A Current `Tasks` Ownership And Concurrency Model

Current implementation facts:

- `Tasks` stores mutable registration state in `std::vector<KernelTaskRegistration> registrations_`, plus mutable `runtime_` and `started_`, with no mutex or other internal synchronization.
- `TaskContext::stopRequested_` is atomic, but that only protects the stop flag inside each task context. It does not protect the task registry, iteration over registrations, or publication of runtime handles.
- `registerTask(...)` supports post-`startAll()` registration today. If `started_` is already true, it pushes into `registrations_` and immediately calls `runtime_->start(...)` on the newly appended task.
- `startAll()` iterates the same registrations vector and relies on each runtime backend to mark `task.started = true` and publish `task.nativeHandle`.
- `requestStop()` iterates every registration, sets each task context stop flag, then calls `runtime_->requestStop()`. Both current runtimes implement `requestStop()` as a no-op.
- `join()` delegates to `runtime_->join()` and does not serialize against concurrent registration or pending-task removal.
- `unregisterPendingByOwner()` erases not-started tasks from the same vector without synchronization. It currently has no call sites, so its policy surface exists even though the repo is not relying on it yet.

Current caller model:

- `App::ensureRenderTaskRegistered()` registers the render loop during `App::setUp()`.
- `http::Module::ensureServerTask()` registers the HTTP server task during module start.
- `RenderStreamModule::registerTasks()` registers its background broadcast task during module lifecycle work.
- Current call sites all appear to be control-thread or startup-path calls, not independent worker-thread mutation.

Current concurrency conclusion:

- The repo currently behaves as if `Tasks` is single-owner and controlled from the startup/control path.
- The implementation does not enforce that policy. It publicly exposes unsynchronized mutation, supports dynamic post-start registration, and relies on caller discipline rather than a documented contract.
- RTA-01A therefore needs to choose explicitly between documenting single-owner control-thread exclusivity or adding real synchronization around registry mutation and runtime-handle publication.

### RTA-01 Proposed `ThreadSafeQueue<T>` Semantic Contract

Proposed contract for the shared queue seam:

- `ThreadSafeQueue<T>` is an interface-based seam. Concrete queue instances are created by the active runtime services implementation rather than by direct template-policy construction in shared app code.
- `ThreadSafeQueue<T>` is a bounded FIFO queue of queue entries of type `T`.
- Capacity is measured in queued `T` entries, not in implementation-specific substructure such as `RenderCommandBatch::size()`.
- `count()` returns the current number of queued `T` entries, in the same unit as capacity.
- The queue API should use non-blocking semantics for this backlog: enqueue attempts either succeed immediately or fail immediately, and dequeue attempts either return one queued entry immediately or report no entry available.
- A successful enqueue transfers ownership of the queued `T` entry into the queue. The producer must treat the moved-from value as no longer owned by the producer for semantic purposes.
- A successful dequeue transfers ownership of that queued entry to the caller. Once dequeued, the queue retains no ownership of the value.
- FIFO ordering is defined at the queued-entry level. For `ThreadSafeQueue<RenderCommandBatch>`, batch order must be preserved, but the queue contract does not inspect or reinterpret the interior order of commands inside the batch.
- Enqueue failure due to a full queue or shutdown must leave the queue contents unchanged and report failure explicitly.
- `clear()` removes all currently queued entries and releases their ownership from the queue.
- `shutdown()` is idempotent. After shutdown, future enqueue attempts fail immediately. Dequeue may continue to drain already queued entries until the queue is empty; once empty, dequeue reports no entry available.
- The contract should not encode render-specific rules such as rejecting an empty `RenderCommandBatch`. If a specific queue user wants to reject semantically empty payloads, that validation belongs at the caller or adapter layer.

Why this contract is the recommended baseline:

- It resolves the current semantic drift where native capacity/count track the total number of commands across batches while FreeRTOS capacity/count track queued batch handles.
- It gives both native and Arduino backends one verifiable meaning for capacity, `count()`, and shutdown.
- It matches the actual cross-task handoff unit used by rendering today: one published `RenderCommandBatch` per logical control-side commit.

Implications for existing render queues:

- `InMemoryRenderCommandQueue` and `LockedRenderCommandQueue` do not match the proposed contract today because they measure capacity and `count()` by command count inside queued batches rather than by queued batch entries.
- `FreeRTOSRenderCommandQueue` is closer to the proposed entry-count contract because it queues one batch handle per slot, but it still lacks an explicit shutdown contract.
- Replacing the current render queue seam with `ThreadSafeQueue<RenderCommandBatch>` should therefore normalize on batch-entry capacity rather than preserving the native command-count interpretation.
- The runtime services seam should expose queue creation through a named factory method rather than leaving queue instantiation to callers.

### RTA-01A Options To Decide Next

1. Document `Tasks` as single-owner and control-thread only.
	This is the smallest change. Registration, `startAll()`, `requestStop()`, `join()`, `setRuntime()`, and any future unregister operation would be allowed only from the owning startup/control thread. Post-start registration can either stay allowed for that owner only or be banned entirely.

2. Keep single-owner mutation, but explicitly ban post-`startAll()` registration.
	This is stricter and easier to reason about than the current behavior. `Tasks` becomes a startup-built registry plus stop/join control surface, and runtime handles never need to be published while the registration vector is still mutating.

3. Make `Tasks` internally synchronized and support dynamic registration deliberately.
	This is the most flexible option, but it is materially more work. It requires locking or another publication strategy around `registrations_`, `started_`, `runtime_`, runtime-handle visibility, and the interaction between `registerTask()`, `startAll()`, `requestStop()`, `join()`, and any future unregister path.

Recommended default:

- Prefer option 2 unless there is a concrete near-term requirement for runtime task creation after startup.
- Option 1 still leaves a large footgun because the current API shape advertises a dynamic registry even if policy says “don’t do that from another thread.”
- Option 3 should be chosen only if there is a real runtime feature that needs cross-thread or late task creation, because otherwise it adds complexity to protect behavior the repo is not clearly using today.

### RTA-01A Selected `Tasks` Contract

Selected direction:

- `Tasks` is a single-owner control-path registry.
- `Tasks` does not support registration after `startAll()`.
- The owning control path is responsible for all mutation through `setRuntime()`, `registerTask()`, `startAll()`, `requestStop()`, `join()`, and any future unregister operation.

Selected contract details:

- Allowed callers are the startup/control owner only. Worker tasks and runtime callbacks must not mutate the task registry.
- `registerTask()` is valid only before `startAll()` succeeds. Any registration attempt after startup must fail immediately and leave registry state unchanged.
- `startAll()` is the one transition point from mutable registration-building to runtime execution.
- `startAll()` publishes runtime handles by starting each pre-registered task, after which the registry is treated as structurally stable.
- `requestStop()` and `join()` remain callable by the same control owner after startup, but they do not reopen the registry for structural mutation.
- `unregisterPendingByOwner()` is valid only before `startAll()`. If retained, it should fail or no-op after startup rather than mutating the live registry.
- `setRuntime()` is a pre-start wiring operation. Changing the runtime after `startAll()` is out of contract.

Rationale:

- This matches the actual caller pattern in the repo today.
- It removes the largest unsynchronized footgun in the current API without forcing a synchronized dynamic-task system.
- It makes runtime-handle publication easier to reason about because the registration vector stops changing once startup begins.

### RTA-02 Selected Runtime Factory Surface

Selected direction:

- Use named queue factory methods on the host-owned `ServiceRegistry` runtime root.

Decision notes:

- Named factory methods fit the project constraint against virtual template APIs.
- They keep queue creation explicit at the runtime seam, which matters because different queue families may need different backend policies.
- They avoid introducing a second generic dependency model when the repo already uses `ServiceRegistry` as its discovery seam.

Current intended shape:

- `NativeRuntimeHost` or the active platform bootstrap owns the initial `ServiceRegistry` instance and pre-populates only the minimal platform services.
- That host-populated registry should expose named products such as `createRenderCommandQueue()` rather than a generic templated or type-erased queue builder.
- `App` consumes the minimal host-provided platform entries from that registry, then enriches the same registry with kernel and domain services during setup.
- Additional named factories can be added only when a second concrete queue family exists and needs the same runtime-owned creation path.

### RTA-03 Selected Minimal Runtime-Owned Service Split

Selected direction:

- Keep the runtime/platform-owned surface minimal.
- The consolidated platform-owned seam should cover filesystem plus one runtime interface that owns task/runtime lifecycle services, runtime control, and queue creation.

Minimal ownership split:

- Runtime/platform-owned and host-populated into the initial `ServiceRegistry`: `IFileSystem`, listen-port configuration, and one runtime services interface that consolidates `ITaskRuntime`, `IRuntimeControlSurface`, and named queue factory methods.
- Domain or app-owned: `Tasks`, `ConfigurationManager`, `RenderingManager`, `SystemControlService`, `SceneApplicationService`, `OutputFactory`, `ModuleManager`, and other manager-level domain services.
- Module-owned unless a later decision proves otherwise: HTTP server composition over the runtime-provided transport or queue/runtime services it consumes.

Decision notes:

- The host-owned `ServiceRegistry` is the bootstrap root, but its initial contents must stay minimal and contractual rather than becoming an open-ended ambient dependency bag.
- `App` should enrich that same registry with richer services instead of constructing a separate parallel service container.
- `ITaskRuntime`, `IRuntimeControlSurface`, and named queue factory methods should not be published as three unrelated platform entries once consolidation lands; they should sit behind one runtime interface so the runtime-owned seam reads as one capability root rather than a grab bag.
- `Tasks` should align with runtime lifecycle policy, but it should not be collapsed into a giant platform-services bag just because it talks to `ITaskRuntime`.
- `SystemControlService` consumes `IRuntimeControlSurface`, but it remains a kernel/domain aggregation seam rather than a platform-owned service root.
- This keeps the new seam small enough to clarify true platform ownership without turning consolidation into a service-locator rewrite.

### RTA-04 Selected Native Bootstrap Policy

Selected direction:

- `NativeRuntimeHost` is the authoritative native runtime entry point and owner of the process `App` instance.

Policy:

- Native process startup should treat `NativeRuntimeHost` as the only first-class bootstrap root.
- The host-owned `app_` inside `NativeRuntimeHost` is the authoritative native `App` instance.
- The global native bootstrap `lumalink::app` path in `NativeRuntimeBootstrap.cpp` should be treated as legacy or test-only scaffolding until it is removed or narrowed to an explicitly non-production role.

Rationale:

- `NativeRuntimeHost` already owns CLI options, path resolution, filesystem binding, logger setup, task runtime, stop coordination, and the explicit `App` used by the desktop process.
- Treating the global native bootstrap `app` as equally authoritative keeps native ownership ambiguous for no real benefit.

### RTA-32 Selected HTTP Server Ownership

Selected direction:

- Keep HTTP server composition module-owned.

Policy:

- Runtime/bootstrap owns transport-factory publication, runtime services, filesystem access, and listen-port configuration.
- `http::Module` owns server construction, route registration, OpenAPI document publication, system-controller wiring, and HTTP task registration.
- Other modules should continue to depend on the published HTTP server or config accessors rather than constructing sibling server instances.

Rationale:

- The transport factory and listen port are true platform/bootstrap concerns, but HTTP routes, OpenAPI wiring, and controller composition are module concerns.
- Moving full HTTP server construction into the runtime layer would widen the bootstrap boundary without removing meaningful module coupling.
- Keeping the server module-owned preserves the existing module API composition model while still rooting the transport primitive under the runtime/bootstrap owner.

### RTA-33 To RTA-35 Consolidation Outcome

Observed and selected result:

- `ServiceRegistry` remains the module-facing discovery seam.
- Runtime/bootstrap owners bypass the registry for services they already own directly and only publish the minimal bootstrap set needed by module consumers.
- Bootstrap-published filesystem and transport-factory services must be stored under their interface types so module consumers can resolve them through the documented seams.
- Modules that depend on stable bootstrap or startup-owned services should capture those dependencies once and avoid repeatedly re-fetching them from `ServiceRegistry` during later lifecycle calls.
- Remaining task registrations stay on the pre-`Tasks::startAll()` control path: `App` registers the render loop during setup, while `http::Module` and `RenderStreamModule` register their tasks during module start before the runtime starts tasks.
- `RenderPipeline` is published into `ServiceRegistry` before module `start()` runs so start-time consumers can bind once instead of depending on a later refresh cycle.

---

## Phase 0 - Runtime Abstraction Audit And Decisions

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-00 | done | Capture the current runtime ownership map for task runtime, render queue, filesystem, runtime control, transport factory, HTTP server creation, and bootstrap roots | none | A short design note or updated backlog section names the concrete current owners and consumers in `App`, runtime hosts, bootstraps, and modules |
| RTA-00A | done | Capture the current `Tasks` ownership and concurrency model for registration, start, stop, join, and post-start dynamic task registration | none | The backlog or a supporting design note states whether the current code relies on single-threaded control ownership or accidentally exposes concurrent mutation |
| RTA-01 | done | Define the semantic contract for `ThreadSafeQueue<T>` including capacity unit, `count()` meaning, enqueue failure behavior, shutdown behavior, and ownership transfer | RTA-00 | The queue contract is explicit enough that native and Arduino implementations can be verified against the same expectations |
| RTA-01A | done | Define the semantic contract for `Tasks`, including allowed callers, whether registration after `startAll()` is supported, and how runtime handles are published and observed safely | RTA-00A | The task registry contract is explicit enough to decide whether policy-only ownership is sufficient or synchronization is required |
| RTA-02 | done | Decide the runtime factory surface shape: named queue factory methods on a runtime-owned services object versus a smaller provider object passed through `AppDependencies` | RTA-00 | One documented seam is selected and rejected alternatives are briefly noted, especially the virtual-template option |
| RTA-03 | done | Decide which services are truly runtime/platform-owned versus domain/module-owned so consolidation does not collapse everything into one giant `PlatformServices` bag | RTA-00, RTA-00A | The service split is documented for filesystem, task runtime, task registry policy, queue creation, runtime control, transport factory, HTTP server creation, logger clock source, and domain managers |
| RTA-04 | done | Decide the native bootstrap policy so `NativeRuntimeHost` and native bootstrap globals do not both appear to be first-class runtime roots | RTA-00 | The repo has one clear policy for native app bootstrap ownership and any retained test-only bootstrap path is explicit |

---

## Phase 1 - Shared Queue Contract

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-10 | done | Introduce a shared `ThreadSafeQueue<T>` contract in the minimal runtime-owned seam with semantics that are not render-specific and are created through named queue factory methods | RTA-01, RTA-02, RTA-03 | Shared code can depend on the queue contract without including native or FreeRTOS queue implementations, and runtime-owned queue creation is expressed as named factory products rather than generic queue builders |
| RTA-11 | done | Implement the native backend for `ThreadSafeQueue<T>` with bounded entry-count capacity and semantics matching the agreed contract | RTA-10 | Native queue tests cover enqueue, dequeue, clear, shutdown, empty/full behavior, and entry-count `count()` semantics |
| RTA-12 | deferred | Implement the Arduino backend for `ThreadSafeQueue<T>` or an adapter-backed equivalent with the same entry-count and shutdown semantics as native | RTA-10 | Deferred until the Arduino runtime integration rewrite is ready to consume the shared queue seam; do not preserve the current FreeRTOS queue shape by inertia |
| RTA-12A | done | Update `Tasks` to enforce the selected single-owner contract by rejecting registration and pending-task removal after `startAll()` and treating `setRuntime()` as pre-start-only wiring | RTA-01A | The implementation matches the documented contract: no post-start registration, no post-start pending-task removal, and no runtime rebinding after startup |
| RTA-13 | done | Replace `LockedRenderCommandQueue`, `InMemoryRenderCommandQueue`, and the shared app-path render-queue ownership with a render-command queue alias or adapter backed by `ThreadSafeQueue<RenderCommandBatch>` and created via the named runtime queue factory method | RTA-11, RTA-20 | Native `App`, `RenderingManager`, and `RenderPipeline` no longer depend on platform-specific render queue classes, and render queue creation flows through the selected runtime-owned factory surface |
| RTA-14 | done | Add focused tests that prove the shared queue semantics for batched render commands, including batch ordering and ownership transfer after enqueue/dequeue | RTA-13 | Native tests document and enforce the queue behavior that render handoff relies on |
| RTA-15 | done | Add focused tests for `Tasks` covering registration before start, rejection of registration after `startAll()`, duplicate names, stop signaling, and the selected single-owner policy | RTA-12A | The task system has tests that lock down its lifecycle semantics, including the new rejection path for post-start registration, instead of relying on incidental current behavior |

---

## Phase 2 - Runtime Factory Methods

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-20 | done | Replace the mixed `AppDependencies` model by making the host-owned `ServiceRegistry` the bootstrap root, pre-populated with only `IFileSystem`, listen-port configuration, and one runtime services interface that consolidates task runtime, runtime control, and named queue factory methods | RTA-02, RTA-03 | `App` no longer mixes injected runtime seams with hardcoded platform members; the runtime host owns the initial registry and `App` enriches that same registry with kernel and domain services |
| RTA-21 | done | Replace `App`'s concrete render queue ownership by acquiring the render-command queue from the consolidated runtime services interface published through `ServiceRegistry` | RTA-13, RTA-20 | `App` stores a platform-agnostic render-command queue dependency obtained from the runtime interface's named queue factory method, with no platform-specific queue include leakage |
| RTA-22 | done | Consolidate `ITaskRuntime`, `IRuntimeControlSurface`, and named queue factory methods onto one runtime services interface and update `App` and host code to consume that one capability root consistently | RTA-20 | Runtime lifecycle control, runtime-control requests, and queue creation are no longer exposed as competing platform seams |
| RTA-22A | done | Align `Tasks` construction and runtime binding with the consolidated runtime services interface so the task registry is not half runtime-owned and half app-owned | RTA-12A, RTA-20, RTA-22 | `Tasks` runtime association is obtained from the unified runtime interface and remains explicit and consistent across bootstraps |
| RTA-23 | done | Remove platform-specific queue includes from `App.h` and any other shared roots that should only depend on the abstract runtime surface | RTA-21 | Shared runtime roots compile without direct knowledge of `LockedRenderCommandQueue` or `FreeRTOSRenderCommandQueue` |
| RTA-24 | done | Clean up native bootstrap construction so runtime-created `App` instances follow one authoritative path | RTA-04, RTA-20 | Native runtime startup has one authoritative owner for queue/runtime factory construction |

---

## Phase 3 - Platform Services Consolidation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-30 | done | Introduce the selected runtime-owned platform services boundary for filesystem, clock-backed logging support, the consolidated runtime services interface, and transport factories where appropriate | RTA-03, RTA-20, RTA-22 | Platform-owned services have one explicit owner and acquisition path |
| RTA-31 | done | Stop creating platform transport factories inside `NetworkModule` if that service is confirmed to be runtime-owned; publish the runtime-owned factory through the platform services boundary instead | RTA-30 | Transport factory creation no longer lives in both module lifecycle code and runtime bootstrap assumptions |
| RTA-32 | done | Review HTTP server creation ownership and decide whether it should stay module-owned over a runtime-owned transport factory or also move behind the platform service layer | RTA-30 | The ownership split between transport factory and HTTP server creation is explicit and defensible |
| RTA-33 | done | Shrink `ServiceRegistry` publication to the services that genuinely need module discovery, and keep runtime-only services behind the runtime platform boundary where possible | RTA-30 | The service bag is flatter in responsibility even if the type remains string-tagged internally |
| RTA-34 | done | Audit modules that refresh dependencies repeatedly from `ServiceRegistry` and update them to consume the consolidated runtime/platform seams without re-materializing platform services | RTA-31, RTA-32, RTA-33 | Platform-facing modules consume shared runtime-owned services consistently |
| RTA-35 | done | Review task registration call sites in modules and app startup to ensure they obey the selected `Tasks` ownership and thread-safety model | RTA-15, RTA-22A, RTA-33 | No module or startup path relies on undocumented concurrent mutation of the task registry |

---

## Phase 4 - Documentation And Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-40 | done | Update [docs/usage/app-state-ownership.md](../../usage/app-state-ownership.md) to reflect the final owner of runtime queues, task registry semantics, and platform services | RTA-13, RTA-15, RTA-30 | Ownership docs match the implemented runtime handoff and factory model |
| RTA-41 | done | Update structure and coding docs if the platform/runtime seam moves or new shared queue/factory files are introduced, including the native-first deferral of Arduino runtime integration work | RTA-23, RTA-30 | High-signal docs no longer describe the old queue/bootstrap split or imply that Arduino queue adoption shipped in the same phase |
| RTA-42 | done | Add native tests for app startup using fake or test runtime providers so queue, task-registry behavior, and platform-service creation can be validated without platform-specific globals | RTA-20, RTA-21, RTA-22A | Native tests cover runtime-factory integration and reduce regression risk during consolidation |
| RTA-43 | done | Verify native configure, build, and targeted tests stay green after runtime abstraction cleanup | RTA-42 | Native build and test workflows remain stable after the consolidation |

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| DEC-RTA-1 | done | Should `ThreadSafeQueue<T>` be an interface plus per-platform implementation, or a shared template with platform-specific storage/wait policies underneath? | Selected: interface-based queue seam with per-platform implementations, created through a runtime-owned factory method on the task-runtime or consolidated runtime-services surface |
| DEC-RTA-2 | done | Should runtime queue factories expose named products such as `createRenderCommandQueue()` or only lower-level generic queue construction helpers? | Selected named factory methods on the runtime-owned services seam |
| DEC-RTA-2A | done | Is `Tasks` intentionally single-owner and unsynchronized, or should it become safe for concurrent registration and lifecycle calls? | Selected single-owner control-path ownership and no registration after `startAll()` |
| DEC-RTA-3 | done | Is transport factory creation fundamentally runtime-owned or intentionally module-owned? | Selected runtime-owned transport factory publication through the bootstrap platform-service root; `NetworkModule` no longer survives as a provider |
| DEC-RTA-4 | done | Should `ServiceRegistry` remain the module-facing discovery seam after platform services are consolidated, or should runtime services bypass it for platform-only consumers? | Selected: keep `ServiceRegistry` as the module-facing discovery seam, but let runtime/bootstrap owners use direct references for services they already own instead of routing those same accesses back through the registry |

## Source References

- `src/App.h`
- `src/App.cpp`
- `src/kernel/Tasks.h`
- `src/kernel/Tasks.cpp`
- `src/render/RenderCommandQueue.h`
- `src/platform/IRuntimeServices.h`
- `src/platform/RuntimeBootstrap.h`
- `src/platform/IRuntimeControlSurface.h`
- `src/platform/native/InMemoryRenderCommandQueue.h`
- `src/platform/native/LockedRenderCommandQueue.h`
- `src/platform/native/LockedRenderCommandQueue.cpp`
- `src/platform/arduino/FreeRTOSRenderCommandQueue.h`
- `src/module/ServiceRegistry.h`
- `modules/native_runtime/firmware/NativeTaskRuntime.h`
- `modules/native_runtime/firmware/NativeTaskRuntime.cpp`
- `modules/native_runtime/firmware/NativeRuntimeHost.h`
- `modules/native_runtime/firmware/NativeRuntimeHost.cpp`
- `modules/native_runtime/firmware/NativeRuntimeBootstrap.cpp`
- `modules/arduino_runtime/firmware/FreeRTOSTaskRuntime.h`
- `modules/arduino_runtime/firmware/FreeRTOSTaskRuntime.cpp`
- `modules/arduino_runtime/firmware/ArduinoRuntimeBootstrap.cpp`
- `modules/http/firmware/Module.cpp`
- `modules/render_stream/firmware/RenderStreamModule.cpp`
- `modules/effects_core/firmware/EffectsCoreModule.cpp`
- `test/test_native/test_a5_app_runtime_startup.cpp`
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

## Phase 0 - Runtime Abstraction Audit And Decisions

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-00 | todo | Capture the current runtime ownership map for task runtime, render queue, filesystem, runtime control, transport factory, HTTP server creation, and bootstrap roots | none | A short design note or updated backlog section names the concrete current owners and consumers in `App`, runtime hosts, bootstraps, and modules |
| RTA-00A | todo | Capture the current `Tasks` ownership and concurrency model for registration, start, stop, join, and post-start dynamic task registration | none | The backlog or a supporting design note states whether the current code relies on single-threaded control ownership or accidentally exposes concurrent mutation |
| RTA-01 | todo | Define the semantic contract for `ThreadSafeQueue<T>` including capacity unit, `count()` meaning, enqueue failure behavior, shutdown behavior, and ownership transfer | RTA-00 | The queue contract is explicit enough that native and Arduino implementations can be verified against the same expectations |
| RTA-01A | todo | Define the semantic contract for `Tasks`, including allowed callers, whether registration after `startAll()` is supported, and how runtime handles are published and observed safely | RTA-00A | The task registry contract is explicit enough to decide whether policy-only ownership is sufficient or synchronization is required |
| RTA-02 | todo | Decide the runtime factory surface shape: named queue factory methods on a runtime-owned services object versus a smaller provider object passed through `AppDependencies` | RTA-00 | One documented seam is selected and rejected alternatives are briefly noted, especially the virtual-template option |
| RTA-03 | todo | Decide which services are truly runtime/platform-owned versus domain/module-owned so consolidation does not collapse everything into one giant `PlatformServices` bag | RTA-00, RTA-00A | The service split is documented for filesystem, task runtime, task registry policy, queue creation, runtime control, transport factory, HTTP server creation, logger clock source, and domain managers |
| RTA-04 | todo | Decide the native bootstrap policy so `NativeRuntimeHost` and native bootstrap globals do not both appear to be first-class runtime roots | RTA-00 | The repo has one clear policy for native app bootstrap ownership and any retained test-only bootstrap path is explicit |

---

## Phase 1 - Shared Queue Contract

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-10 | todo | Introduce a shared `ThreadSafeQueue<T>` contract in a runtime/platform seam with semantics that are not render-specific | RTA-01, RTA-02 | Shared code can depend on the queue contract without including native or FreeRTOS queue implementations |
| RTA-11 | todo | Implement the native backend for `ThreadSafeQueue<T>` with bounded capacity and semantics matching the agreed contract | RTA-10 | Native queue tests cover enqueue, dequeue, clear, empty/full behavior, and count semantics |
| RTA-12 | todo | Implement the Arduino backend for `ThreadSafeQueue<T>` or an adapter-backed equivalent with the same semantics as native | RTA-10 | Arduino-side implementation matches the contract for capacity and count rather than retaining message-count drift |
| RTA-12A | todo | Decide whether `Tasks` remains intentionally unsynchronized under a documented single-owner rule or gains internal synchronization around registration and lifecycle mutation | RTA-01A | The implementation direction is explicit before queue and runtime factory work proceeds too far |
| RTA-13 | todo | Replace `LockedRenderCommandQueue`, `InMemoryRenderCommandQueue`, and `FreeRTOSRenderCommandQueue` ownership in the shared app path with a render-command queue alias or adapter backed by `ThreadSafeQueue<RenderCommandBatch>` | RTA-11, RTA-12 | `App`, `RenderingManager`, and `RenderPipeline` no longer depend on platform-specific render queue classes |
| RTA-14 | todo | Add focused tests that prove the shared queue semantics for batched render commands, including batch ordering and ownership transfer after enqueue/dequeue | RTA-13 | Native tests document and enforce the queue behavior that render handoff relies on |
| RTA-15 | todo | Add focused tests for `Tasks` covering registration before start, registration after start, duplicate names, stop signaling, and the selected thread-safety policy | RTA-12A | The task system has tests that lock down its lifecycle semantics instead of relying on incidental current behavior |

---

## Phase 2 - Runtime Factory Methods

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-20 | todo | Replace the mixed `AppDependencies` model with a runtime-owned provider or services object that can supply task runtime, task-registry policy, queue instances, runtime control, and other platform-owned seams in one place | RTA-02, RTA-03 | `App` no longer mixes injected runtime seams with hardcoded platform members |
| RTA-21 | todo | Move render queue creation out of `App` and into the selected runtime factory surface | RTA-13, RTA-20 | `App` stores a platform-agnostic queue dependency, ideally by reference or owning pointer, with no platform-specific include leakage |
| RTA-22 | todo | Review whether task runtime should remain a directly injected interface or also become a runtime-owned factory product; make it consistent with queue ownership | RTA-20 | Queue and task runtime ownership follow the same runtime-factory story rather than two competing patterns |
| RTA-22A | todo | Align `Tasks` construction and runtime binding with the selected runtime-factory model so the task registry is not half runtime-owned and half app-owned | RTA-12A, RTA-20 | `Tasks` ownership and runtime association are explicit and consistent across bootstraps |
| RTA-23 | todo | Remove platform-specific queue includes from `App.h` and any other shared roots that should only depend on the abstract runtime surface | RTA-21 | Shared runtime roots compile without direct knowledge of `LockedRenderCommandQueue` or `FreeRTOSRenderCommandQueue` |
| RTA-24 | todo | Clean up native bootstrap construction so runtime-created `App` instances follow one authoritative path | RTA-04, RTA-20 | Native runtime startup has one authoritative owner for queue/runtime factory construction |

---

## Phase 3 - Platform Services Consolidation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-30 | todo | Introduce the selected runtime-owned platform services boundary for filesystem, clock-backed logging support, runtime control, task runtime, task-registry policy, queue factories, and transport factories where appropriate | RTA-03, RTA-20 | Platform-owned services have one explicit owner and acquisition path |
| RTA-31 | todo | Stop creating platform transport factories inside `NetworkModule` if that service is confirmed to be runtime-owned; publish the runtime-owned factory through the platform services boundary instead | RTA-30 | Transport factory creation no longer lives in both module lifecycle code and runtime bootstrap assumptions |
| RTA-32 | todo | Review HTTP server creation ownership and decide whether it should stay module-owned over a runtime-owned transport factory or also move behind the platform service layer | RTA-30 | The ownership split between transport factory and HTTP server creation is explicit and defensible |
| RTA-33 | todo | Shrink `ServiceRegistry` publication to the services that genuinely need module discovery, and keep runtime-only services behind the runtime platform boundary where possible | RTA-30 | The service bag is flatter in responsibility even if the type remains string-tagged internally |
| RTA-34 | todo | Audit modules that refresh dependencies repeatedly from `ServiceRegistry` and update them to consume the consolidated runtime/platform seams without re-materializing platform services | RTA-31, RTA-32, RTA-33 | Platform-facing modules consume shared runtime-owned services consistently |
| RTA-35 | todo | Review task registration call sites in modules and app startup to ensure they obey the selected `Tasks` ownership and thread-safety model | RTA-15, RTA-22A, RTA-33 | No module or startup path relies on undocumented concurrent mutation of the task registry |

---

## Phase 4 - Documentation And Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RTA-40 | todo | Update [docs/usage/app-state-ownership.md](../../usage/app-state-ownership.md) to reflect the final owner of runtime queues, task registry semantics, and platform services | RTA-13, RTA-15, RTA-30 | Ownership docs match the implemented runtime handoff and factory model |
| RTA-41 | todo | Update structure and coding docs if the platform/runtime seam moves or new shared queue/factory files are introduced | RTA-23, RTA-30 | High-signal docs no longer describe the old queue/bootstrap split |
| RTA-42 | todo | Add native tests for app startup using fake or test runtime providers so queue, task-registry behavior, and platform-service creation can be validated without platform-specific globals | RTA-20, RTA-21, RTA-22A | Native tests cover runtime-factory integration and reduce regression risk during consolidation |
| RTA-43 | todo | Verify native configure, build, and targeted tests stay green after runtime abstraction cleanup | RTA-42 | Native build and test workflows remain stable after the consolidation |

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| DEC-RTA-1 | todo | Should `ThreadSafeQueue<T>` be an interface plus per-platform implementation, or a shared template with platform-specific storage/wait policies underneath? | The answer affects whether queue users depend on type erasure or policy composition |
| DEC-RTA-2 | todo | Should runtime queue factories expose named products such as `createRenderCommandQueue()` or only lower-level generic queue construction helpers? | Named factories are easier across interfaces; generic helpers are more reusable but harder to virtualize cleanly |
| DEC-RTA-2A | todo | Is `Tasks` intentionally single-owner and unsynchronized, or should it become safe for concurrent registration and lifecycle calls? | This decision should be made explicitly before adding more runtime factories or cross-thread producers |
| DEC-RTA-3 | todo | Is transport factory creation fundamentally runtime-owned or intentionally module-owned? | This determines whether `NetworkModule` should survive as a provider or become a pure registration consumer |
| DEC-RTA-4 | todo | Should `ServiceRegistry` remain the module-facing discovery seam after platform services are consolidated, or should runtime services bypass it for platform-only consumers? | Avoid turning cleanup into a service-locator rewrite unless there is clear value |

## Source References

- `src/App.h`
- `src/App.cpp`
- `src/kernel/Tasks.h`
- `src/kernel/Tasks.cpp`
- `src/render/RenderCommandQueue.h`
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
- `modules/network/firmware/NetworkModule.cpp`
- `modules/http/firmware/Module.cpp`
- `modules/effects_core/firmware/EffectsCoreModule.cpp`
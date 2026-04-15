# LumaLink Core Performance Counters Backlog

Purpose: design and implement a core-owned performance counter system that supports low-overhead lock-free counter updates, a startup-only registration phase, and read-only frontend observability.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/09-build-system.md`

## Problem Statement

LumaLink currently lacks a single, intentional performance-counter surface for core runtime telemetry.

We need a design that allows:

- very frequent counter increments from hot paths with minimal overhead,
- lock-free per-counter writes where transiently inconsistent reads are acceptable,
- a counter list that is assembled once during initialization and then frozen,
- display of both instantaneous and running-average values for performance metrics,
- stable read-model projection for frontend and diagnostics consumers without turning observability into a second mutable truth store.

## Design Sketch

### Ownership and lifecycle

- Introduce a core-owned `PerformanceCounterRegistry` that is the only mutable owner of counter definitions.
- Registration is allowed only during startup or controlled module initialization.
- After startup, call `freeze()` once; any post-freeze registration attempt fails deterministically.
- Runtime writers keep counter handles and update values directly without taking a global registry lock.

### Counter model

- Counter identity is stable and includes:
  - `counterId` (stable key, string)
  - `name` (human-readable label)
  - `unit` (for example `count`, `bytes`, `us`)
  - `kind` (for example `monotonic`, `gauge`)
  - `group` (subsystem grouping such as `render`, `http`, `control`, `io`)
- Counter value storage is `std::atomic<uint64_t>` (or another fixed-size atomic integer when explicitly justified).
- Write operations are lock-free atomic operations using relaxed ordering for low overhead.
- Reads may be momentarily stale or non-transactional across multiple counters; this is acceptable by design.
- For rate-like metrics, the read model should expose both:
  - an instantaneous value (for example current sample-window rate)
  - a running average value (for example uptime average or defined smoothing average)

### API sketch

- `registerCounter(definition) -> CounterHandle` during pre-freeze startup.
- `freeze()` once registration is complete.
- `CounterHandle::increment(delta = 1)` for hot-path monotonic updates.
- `CounterHandle::set(value)` for gauges where explicit overwrite is needed.
- `snapshot()` returns metadata plus current raw values for all frozen counters, including instantaneous and running-average fields for metrics that provide them.
- Optional reset policy is explicit and narrow (for example debug-only or uptime-window reset) rather than implicit.

### Memory and concurrency rules

- The registry owns a stable contiguous definition table and stable value slots after freeze.
- No post-freeze structural mutation of the counter table.
- Per-counter writes avoid mutexes and avoid dynamic allocation.
- Snapshot reads traverse frozen metadata and atomically load values.

### Frontend and control-plane projection

- Expose counter snapshots through a read-only control surface (HTTP query path and any parallel transport query model).
- Keep counter storage authoritative in core runtime; adapters only project snapshots.
- Include metadata, instantaneous value, and running-average value in one response so frontend does not need a second schema registry.
- Keep first-pass payload simple and bounded; pagination or filtering can be follow-on work.

### Initial first-pass scope

- Global process or runtime counters:
  - uptime ticks or milliseconds
  - loop iterations
  - dropped queue messages
  - failed command or query executions
- Render-related counters:
  - frames attempted
  - frames applied
  - render phase duration per frame (instantaneous and running average)
  - render core busy time ratio (instantaneous and running average)
  - render queue depth high-water mark
- HTTP or control ingress counters:
  - requests received
  - request failures by broad class

## Non-Goals

- Full distributed tracing or span correlation.
- High-cardinality dynamic labels on every counter sample.
- Histograms or percentiles in the first pass.
- Browser-owned persistence of counter history as authoritative truth.
- Replacing existing logger event flows; counters complement logs.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| PERF-DEC-1 | todo | Should counters be globally resettable at runtime, or only reset on process restart? | Default should prefer monotonic uptime semantics |
| PERF-DEC-2 | todo | Should the first API surface return all counters unfiltered, or support group filtering from day one? | Keep first pass simple unless payload size forces filtering |
| PERF-DEC-3 | todo | Should high-water marks be owned as dedicated counters or derived by readers? | Prefer write-side ownership if derivation is expensive or ambiguous |
| PERF-DEC-4 | todo | Should modules self-register counters directly, or only through a core bootstrap helper seam? | Ownership should remain explicit and startup-bounded |
| PERF-DEC-5 | todo | Which averaging model should first pass use for running average and instantaneous views? | Choose explicit semantics such as fixed window plus cumulative average or EWMA |
| PERF-DEC-6 | todo | Which clock source should define render-phase duration on embedded targets? | Prefer a monotonic source with stable cross-build behavior and documented resolution |
| PERF-DEC-7 | todo | How should per-core attribution be represented in counter identity? | Prefer stable ids such as `render.core0.phase_us` and `render.core1.phase_us` where applicable |

## Phase A - Architecture and Contract Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PERF-01 | todo | Define canonical performance-counter ownership and startup freeze lifecycle | none | Ownership and lifecycle rules are documented and cross-linked from state-ownership guidance |
| PERF-02 | todo | Define the counter metadata schema and stable identifier rules | PERF-01 | The system has one authoritative counter definition model used by runtime and read adapters |
| PERF-03 | todo | Define lock-free read and write semantics and accepted error model | PERF-01 | The design explicitly allows momentary read skew and documents ordering assumptions |
| PERF-04 | todo | Define first-pass transport query contract for counter snapshots | PERF-02 | A read-only query shape is documented for HTTP and parallel control transports |
| PERF-05 | todo | Define instantaneous and running-average semantics per metric kind | PERF-02, PERF-03 | The design fixes averaging model, sample-window meaning, and units for exposed values |

## Phase B - Core Runtime Implementation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PERF-10 | todo | Add core `PerformanceCounterRegistry` with startup registration and one-way freeze | PERF-01, PERF-02 | Registry supports registration before freeze, immutable table after freeze, and deterministic post-freeze behavior |
| PERF-11 | todo | Add lock-free per-counter value storage and handle operations | PERF-03, PERF-10 | Counter handles provide low-overhead atomic increment and set operations without global locks |
| PERF-12 | todo | Add snapshot projection from frozen definitions plus atomic values | PERF-10, PERF-11 | Runtime can generate a complete metadata plus values snapshot safely during active writes |
| PERF-13 | todo | Wire startup lifecycle so freeze is invoked once after module registration completes | PERF-10 | Freeze is called in one clear bootstrap stage and enforced in runtime flow |
| PERF-14 | todo | Add runtime aggregation support for instantaneous and running-average metric fields | PERF-05, PERF-11, PERF-12 | Snapshot model includes correctly computed instantaneous and running-average outputs for opted-in metrics |

## Phase C - Counter Adoption in Core Domains

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PERF-20 | todo | Add baseline runtime counters for loop, queue-drop, and control-failure domains | PERF-11, PERF-13 | Core runtime publishes a minimal useful baseline set of counters |
| PERF-21 | todo | Add render-pipeline counters for frame and queue health visibility | PERF-11, PERF-13 | Render domain emits counters useful for frame-flow diagnostics |
| PERF-22 | todo | Add HTTP or ingress counters for request volume and broad failure classes | PERF-11, PERF-13 | Ingress adapters update counters without changing transport ownership boundaries |
| PERF-23 | todo | Review counter names and grouping for stability and frontend readability | PERF-20, PERF-21, PERF-22 | Counter ids and groups follow a stable naming policy suitable for long-term dashboards |
| PERF-24 | todo | Add per-core render-phase duration metrics (instantaneous and running average) | PERF-14, PERF-21, PERF-DEC-6, PERF-DEC-7 | Snapshot exposes per-core render duration values in explicit time units suitable for core workload analysis |
| PERF-25 | todo | Add per-core render busy-ratio metrics derived from render-phase timing | PERF-24 | Snapshot exposes per-core busy percentage for the selected sample window and running average baseline |
| PERF-26 | todo | Add migration-readiness decision counters for render-core offload planning | PERF-24, PERF-25 | Counter set includes headroom indicators that can drive decisions about moving additional work onto the render core |

## Phase D - Read Models and Frontend Observability Surface

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PERF-30 | todo | Add runtime query endpoint or service method for performance-counter snapshots | PERF-12, PERF-14, PERF-04 | A read-only counter snapshot path is available from the control-plane boundary |
| PERF-31 | todo | Add HTTP route projection for performance counters | PERF-30 | Frontend can fetch live counter snapshots through a stable route contract |
| PERF-34 | todo | Add rendering-stream WebSocket projection for performance counters | PERF-30 | Rendering stream payloads include a bounded counter snapshot shape that can be consumed without creating a second ownership source |
| PERF-32 | todo | Add API schema or contract documentation for counter snapshot response | PERF-31, PERF-34 | Counter payload shape is documented for HTTP and rendering-stream WebSocket consumers, including instantaneous and running-average fields |
| PERF-33 | todo | Validate payload size and update cadence assumptions for polling and stream updates | PERF-31, PERF-34 | Documented polling and stream cadence guidance avoids overload while keeping frontend UX responsive |

## Phase E - Test and Validation Coverage

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PERF-40 | todo | Add unit tests for registration, freeze behavior, and post-freeze rejection | PERF-10 | Tests prove startup-only mutation and immutable post-freeze behavior |
| PERF-41 | todo | Add concurrency-focused tests for lock-free increments and snapshot reads | PERF-11, PERF-12 | Tests verify no crashes and acceptable read skew under concurrent writes |
| PERF-42 | todo | Add control-contract tests for snapshot route payload and metadata stability | PERF-30, PERF-31 | API-level tests validate response contract and stable metadata surfaces |
| PERF-43 | todo | Add performance sanity checks to confirm low-overhead counter updates | PERF-11 | Measured overhead remains acceptable for hot-path usage in native validation builds |
| PERF-44 | todo | Add correctness tests for instantaneous and running-average calculations | PERF-14, PERF-32 | Tests verify averaging semantics, units, and edge cases such as startup warmup and low sample counts |
| PERF-45 | todo | Add tests for per-core render-phase timing attribution accuracy | PERF-24, PERF-32 | Tests verify per-core attribution, monotonic duration behavior, and unit consistency on native and embedded-capable builds |
| PERF-46 | todo | Add threshold-based validation guidance for render-core offload decisions | PERF-25, PERF-45 | Documented thresholds define when render-core headroom is sufficient to trial additional workload migration |

## Phase F - Documentation and Rollout

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| PERF-50 | todo | Update ownership docs with authoritative counter owner and read-projection boundaries | PERF-01, PERF-30 | `app-state-ownership.md` captures counter ownership and adapter read model behavior |
| PERF-51 | todo | Update control-interface docs with performance-counter query contract | PERF-32 | Control-plane docs describe the new observability query surface |
| PERF-52 | todo | Add contributor guidance for adding new counters safely | PERF-40, PERF-41 | A short guidance note describes naming, registration timing, and hot-path update expectations |
| PERF-53 | todo | Define exit criteria for first-pass production readiness | PERF-42, PERF-43, PERF-52 | Backlog states concrete criteria for declaring the first counter system complete |

## Sequencing Notes

- Freeze lifecycle and lock-free semantics should be finalized before adopting counters broadly.
- Start with a small baseline counter set, then add domain-specific counters after registry behavior is stable.
- Keep first-pass API read-only and avoid introducing write or reset endpoints unless explicitly needed.
- Any implementation that changes state ownership or control boundaries must update corresponding usage docs.

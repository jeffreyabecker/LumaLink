# PicoLED Render Loop Lifecycle Backlog

Purpose: implement the fixed-cadence Core 1 render loop lifecycle defined in [../usage/render-loop-lifecycle.md](../usage/render-loop-lifecycle.md), so render start times stay anchored to the configured cadence while command application, segment scheduling, output readiness, and telemetry remain explicit and bounded.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Intent

This backlog is not a rendering-subsystem restart.

Keep these seams stable:

- `RenderingManager` remains the Core 0 owner of configured render intent and ordered render-command publication.
- `RenderCommand` batches remain the only cross-core mutation handoff.
- `RenderPipeline::loop(...)` remains the intentionally small public render seam.
- output adoption, topology binding, effect execution, and applied-state query projection remain renderer responsibilities.

Change these internals:

- wall-clock segment scheduling based on `nextFrameDueAtMs`,
- pipeline-level output-show dirtiness represented as one global flag,
- loop flow that couples cadence progression too tightly to command-apply duration and output readiness,
- insufficient telemetry for deadline misses and slot attribution.

## Target Outcome

The completed lifecycle should have these properties:

- one cadence clock drives frame-slot progression,
- per-segment effect timing is quantized onto cadence slots,
- command batches are applied only at frame boundaries,
- output readiness gates transmit per output without blocking the slot,
- overruns advance to the current scheduled slot rather than sliding the cadence anchor,
- diagnostics expose where slot budget is being spent.

## Scope Summary

In scope:

- cadence anchor and frame-slot state,
- per-segment eligibility scheduling,
- per-output dirty tracking,
- non-blocking output transmit policy,
- frame-phase telemetry and overrun accounting,
- native tests that lock the cadence contract.

Out of scope:

- adding new effect families,
- changing control-surface contracts unless required for telemetry exposure,
- redesigning the render command model,
- blocking until all outputs are simultaneously ready.

## Phase A - Lock The Scheduling Contract

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RLL-01 | todo | Add lifecycle contract coverage for cadence-slot scheduling | none | Native tests fail if render timing reverts to free-running wall-clock deadlines or if command application occurs outside frame boundaries |
| RLL-02 | todo | Define explicit cadence state in render runtime | RLL-01 | Render runtime has documented fields for cadence anchor, current frame index, and skipped-slot accounting |
| RLL-03 | todo | Define per-segment cadence eligibility state | RLL-01, RLL-02 | `RenderSegmentState` or equivalent runtime state documents `nextEligibleFrameIndex` semantics instead of wall-clock due-time semantics |
| RLL-04 | todo | Define per-output dirty-state contract | RLL-01, RLL-02 | Renderer design and tests assume dirty tracking is per output rather than one pipeline-wide pending-show flag |

Phase A notes:

- Treat [../usage/render-loop-lifecycle.md](../usage/render-loop-lifecycle.md) as the design authority for the slot phases.
- The point of this phase is to make regressions obvious before the runtime cutover starts.

## Phase B - Convert Runtime Scheduling To Cadence Slots

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RLL-05 | todo | Replace wall-clock segment due tracking with cadence-slot eligibility | RLL-02, RLL-03 | Runtime segment scheduling no longer depends on `nextFrameDueAtMs`; effects schedule the next eligible slot through cadence-quantized delays |
| RLL-06 | todo | Anchor render loop progression to scheduled slot boundaries | RLL-02, RLL-05 | Frame progression advances from a cadence anchor and frame index rather than from loop-completion time |
| RLL-07 | todo | Quantize effect-requested delays onto cadence slots | RLL-05, RLL-06 | Effect return delays are converted to frame-slot counts with stable minimum-step behavior and no free-running timer drift |
| RLL-08 | todo | Preserve correct off-mode and external-mode slot behavior under cadence scheduling | RLL-05 | Off-mode clear-once behavior and external-mode passthrough remain correct after the scheduler conversion |

Implementation note:

- Keep effect-instance rendering semantics unchanged where possible; the scheduler conversion should happen in the render runtime rather than by pushing timing policy down into effect implementations.

## Phase C - Decouple Output Transmit From Slot Progression

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RLL-09 | todo | Replace pipeline-level pending-show state with per-output dirty tracking | RLL-04, RLL-05 | Dirty outputs are tracked independently and only dirty outputs are considered for transmit |
| RLL-10 | todo | Enforce non-blocking output readiness policy per output | RLL-09 | `isReadyToUpdate()` busy results keep that output dirty and increment counters without stalling the slot |
| RLL-11 | todo | Preserve deterministic mixed-ready output behavior | RLL-09, RLL-10 | When one output is ready and another is busy in the same slot, the ready output shows and the busy output retries on later slots without corrupting frame ownership |
| RLL-12 | todo | Keep command application and topology changes frame-boundary only | RLL-06, RLL-10 | Runtime never mutates topology or segment bindings mid-frame as part of output retry behavior |

Implementation note:

- This phase should not reintroduce a global "show pending" shortcut under a different name. The whole point is to let busy outputs degrade independently.

## Phase D - Add Budget And Overrun Telemetry

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RLL-13 | todo | Measure render-slot phase durations | RLL-06, RLL-10 | Renderer records separate timing for command apply, segment render, output show, and slot total duration |
| RLL-14 | todo | Add deadline miss and skipped-slot accounting | RLL-06, RLL-13 | Telemetry exposes when the renderer missed a cadence deadline and how many scheduled slots were skipped |
| RLL-15 | todo | Add per-output busy and last-show telemetry | RLL-09, RLL-10, RLL-13 | Diagnostics expose per-output busy-skip counts and last successful show slot or equivalent timing metadata |
| RLL-16 | todo | Expose render lifecycle telemetry through read-model surfaces | RLL-13, RLL-14, RLL-15 | Queries or diagnostics surfaces publish the lifecycle metrics without widening renderer-owned mutable state unnecessarily |

Implementation note:

- Telemetry should help attribute budget pressure, not become another retained mirror of configured render state.

## Phase E - Hardening And Regression Coverage

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RLL-17 | todo | Add native tests for cadence-anchor stability under overruns | RLL-14 | Tests prove the scheduler advances to the current scheduled slot instead of sliding the cadence anchor after long frames |
| RLL-18 | todo | Add native tests for mixed segment rates on one cadence clock | RLL-07 | Tests prove fast and slow effects coexist with slot-quantized scheduling and stable frame counters |
| RLL-19 | todo | Add native tests for mixed-ready output retry behavior | RLL-11, RLL-15 | Tests prove one busy output does not block ready outputs and that dirty-state retry behavior is stable |
| RLL-20 | todo | Run post-cutover runtime-state audit against lifecycle goals | RLL-16, RLL-17, RLL-18, RLL-19 | Runtime state, scheduling fields, and telemetry match the lifecycle note and no obsolete wall-clock scheduling fields remain justified |

## Sequencing Notes

- Do not start by widening effect APIs. First fix the runtime scheduler.
- Do not hide overrun behavior by updating the cadence anchor to "now" every loop.
- Do not let busy output retry logic mutate topology or segment state outside the frame-boundary apply phase.
- Do not reintroduce renderer-side polling of Core 0 state to compensate for timing bugs; the command queue remains the handoff boundary.
- Prefer native render-pipeline tests for scheduler behavior before relying on device-only timing checks.

## Suggested Ticket Slices

### RLL-T1 Cadence Runtime State

- Story: introduce cadence anchor, frame-index progression, and per-segment eligibility scheduling in `RenderPipeline`.
- Depends on: RLL-01, RLL-02, RLL-03.
- DoD:
  - obsolete wall-clock due-state is removed or reduced to compatibility shims,
  - segment scheduling is expressed in cadence slots,
  - render-loop unit tests cover first-frame and delayed-effect behavior.

### RLL-T2 Output Dirty Tracking And Retry

- Story: replace the pipeline-wide pending-show path with per-output dirty-state and non-blocking retry.
- Depends on: RLL-04, RLL-09, RLL-10.
- DoD:
  - ready outputs can show while other outputs remain busy,
  - dirty outputs retry on later slots without blocking,
  - output telemetry reflects busy-skip behavior.

### RLL-T3 Slot Telemetry And Diagnostics

- Story: expose enough render lifecycle telemetry to diagnose deadline misses and slot budget pressure.
- Depends on: RLL-13, RLL-14, RLL-15.
- DoD:
  - slot phase durations are queryable,
  - skipped-slot and deadline-miss counters are visible,
  - telemetry does not require a second renderer-owned configured-state mirror.

## Completion Gate

This backlog is complete when all of the following are true:

- render start times are anchored to a fixed cadence clock,
- per-segment effect timing is expressed in cadence slots rather than free-running wall-clock deadlines,
- command batches are applied only at frame boundaries,
- output readiness never blocks the render task,
- busy outputs degrade independently through per-output dirty retry,
- render lifecycle telemetry makes deadline misses and busy pressure observable,
- the public `RenderPipeline` surface remains small and render-owned.
# Render Loop Lifecycle

## Purpose

This note defines the target lifecycle for the Core 1 render loop.

The immediate goal is to keep render start times locked to a fixed tick schedule while still allowing:

- queued render-command application,
- per-segment effects that run at lower rates than the global frame tick schedule,
- mixed output readiness across multiple buses,
- telemetry and diagnostics about deadline misses and busy outputs.

This note complements:

- [app-state-ownership.md](./app-state-ownership.md)
- [render-runtime-rewrite-boundary.md](./render-runtime-rewrite-boundary.md)
- [rendering-pipeline-state-inventory.md](./rendering-pipeline-state-inventory.md)
- [../vision-plan/06-rendering-and-effects.md](../vision-plan/06-rendering-and-effects.md)
- [../vision-plan/11-freertos-tasks.md](../vision-plan/11-freertos-tasks.md)

## Problem Statement

The render loop currently has the right ownership boundary but not yet the right time model.

Historically, the pipeline used wall-clock due-time checks such as advancing `nextFrameDueAtMs` from the current time plus a requested delay, drained commands at loop entry, and performed `show()` when outputs reported ready. That shape was workable, but it made three separate clocks bleed into each other:

- the global render tick schedule,
- per-segment effect update timing,
- per-output transport readiness.

If those concerns are not separated, frame start times drift with loop jitter, command-apply cost, and output busy behavior.

## Design Goals

1. One fixed tick clock drives the render task.
2. Per-segment animation rates are quantized onto that tick schedule rather than free-running from `millis()`.
3. Output readiness must never block the hot loop.
4. Render-command application happens at explicit frame boundaries, not mid-frame.
5. Overruns are observable and classified, not hidden by schedule drift.

## Non-Goals

- Guaranteeing that arbitrarily expensive render work can complete inside any chosen tick schedule.
- Blocking until every output is ready before a frame can advance.
- Giving effects their own unsynchronized timers.

The contract is a fixed tick schedule with bounded degradation, not magical infinite throughput.

## Time Model

The render task owns three related but distinct timing domains.

### 1. Tick Clock

This is the global frame schedule.

- `TickPeriodMs = ceil(1000 / targetFps)`.
- `frameIndex` is a monotonic render-slot counter.
- `frameStartAtMs = baseStartAtMs + frameIndex * TickPeriodMs`.

The important rule is that `frameIndex` advances by schedule, not by "whenever the last loop finished".

### 2. Segment Eligibility Clock

Each segment stores the next tick slot in which it is eligible to render:

- `nextEligibleFrameIndex`
- `renderedFrames`

Effects return a preferred schedule hint in ticks, and the scheduler clamps that hint when computing the next eligible slot:

```text
requestedDelayTicks = effect.computeScheduleHint(...)
nextEligibleFrameIndex = frameIndex + max(1, requestedDelayTicks)
```

This keeps lower-rate effects cheap without letting them create an independent wall-clock timer.

### 3. Output Readiness Clock

Each output has its own transport readiness via `isReadyToUpdate()`.

That readiness gates only transmission for that output. It must not stall:

- command draining,
- segment rendering,
- frame-boundary progression.

If an output is busy, the frame stays dirty for that output and the next tick slot retries transmission.

## Frame Lifecycle

Each tick slot is partitioned into explicit phases.

### Phase 0: Wait For Boundary

The render task wakes on the next scheduled tick boundary.

- It does not sleep "for TickPeriodMs after work completed".
- It sleeps until the precomputed next slot boundary.

This is the root requirement for a fixed tick schedule.

### Phase 1: Ingress And Apply

Drain queued `RenderCommand` batches and apply them before any frame work starts.

Rules:

- queue synchronization covers dequeue only,
- command application runs with no queue lock held,
- command application is frame-boundary work, not mid-frame work,
- intrusive topology changes are applied before segment eligibility is evaluated for the slot.

If command application alone exhausts the slot budget, record a command-overrun and move to the next tick slot without attempting additional optional work.

### Phase 2: Frame Setup

Establish the immutable context for the slot:

- `frameIndex`,
- `frameStartAtMs`,
- slot deadline,
- current runtime topology,
- any committed dirty-output flags from prior slots.

No control-side mutation enters after this phase.

### Phase 3: Segment Eligibility Scan

For each runtime segment, classify one of:

- `off`: one-time clear if needed, then no effect render,
- `external`: no effect render, but keep output dirty state if display content changed,
- `effect due`: eligible for render this slot,
- `effect deferred`: not due until a future `frameIndex`.

This phase should be a cheap scan over `RenderSegmentState` and must not do output I/O.

### Phase 4: Segment Render

Render only the segments due in this tick slot.

Rules:

- effects write only into render-owned pixel views,
- effects consume frame context and palette handles already resolved by runtime state,
- effects do not call `millis()` for scheduling decisions,
- the return value from `render()` is translated into `nextEligibleFrameIndex`, not stored as another wall-clock deadline.

If a segment cannot render because required runtime resources are missing, schedule a retry on the next slot and record the reason in telemetry.

### Phase 5: Post-Render Policies

Apply slot-scoped render policies after all due segments have written pixels.

This includes:

- overlay passes,
- frame-wide blend or composition policies,
- output-domain policies that conceptually belong to the rendered frame before transmit.

This phase must remain pure render-domain work. Filesystem access, control dispatch, and queue mutation are out of bounds here.

### Phase 6: Output Transmit

Attempt transmission for each dirty output.

For each output:

1. If it is not dirty, skip it.
2. If `isReadyToUpdate()` is false, increment busy-skip telemetry and keep it dirty.
3. If ready, call `show()`, clear the dirty flag for that output, and update output telemetry.

Key rule: never block waiting for readiness.

The tick-schedule contract is preserved by retrying on later slots rather than stretching the current one.

### Phase 7: Telemetry And Sleep

Publish per-slot telemetry and sleep until the next slot boundary.

Useful telemetry includes:

- `lastFrameIndex`,
- `lastFrameStartAtMs`,
- `lastFrameDurationMs`,
- `commandApplyDurationMs`,
- `renderDurationMs`,
- `showDurationMs`,
- `deadlineMissCount`,
- `skippedTickSlots`,
- `busySkipCount` per output,
- `queueDepthHighWatermark`.

## Budget Partitioning

The render slot should be treated as a budget with named slices rather than one undifferentiated hot loop.

Recommended budgeting model:

- command apply budget,
- segment render budget,
- output transmit budget,
- telemetry/bookkeeping budget.

This does not mean the implementation must hard-stop each phase with a complex scheduler. It means the design and telemetry should make it obvious which phase consumed the slot.

At minimum, the renderer should measure phase durations separately so deadline misses can be attributed.

## Overrun Policy

The tick anchor must not slide just because a slot ran long.

If the render task wakes up late or finishes late:

1. compute the scheduled slot from the original tick anchor,
2. advance `frameIndex` to the current slot,
3. record how many tick slots were missed,
4. continue from the current boundary.

This prevents cumulative drift.

The overrun response should prefer dropping optional work over stretching the tick schedule:

- do not block for output readiness,
- do not perform control-side reads in the hot loop,
- do not re-run reconciliation inside the same slot,
- if a rare intrusive command batch consumes the slot, allow a renderless apply slot and record it explicitly.

## State And Ownership Impact

The lifecycle reinforces existing ownership rules.

- Core 0 owns configured intent and persistence.
- Core 1 owns tick-schedule state, runtime segment state, output dirty state, and frame telemetry.
- Cross-core mutation still enters only through immutable `RenderCommand` batches.

Additional runtime state that fits this lifecycle cleanly:

- global `frameIndex`,
- global tick anchor timestamp,
- per-segment `nextEligibleFrameIndex`,
- per-output dirty flag,
- per-output last-show frame index,
- slot phase timing telemetry.

## Implementation Guidance

The current `RenderPipeline::loop(nowMs)` seam is close to the right public surface and should stay small. The main change is internal scheduling semantics.

The implementation should move from:

- `nextFrameDueAtMs`

to something closer to:

- `nextEligibleFrameIndex`

and from:

- one pipeline-level `pendingOutputShow_`

to:

- per-output dirty tracking.

That change addresses the real root problem: tick scheduling, segment timing, and output readiness are currently coupled more tightly than they should be.

## Acceptance Criteria

The lifecycle should be considered correctly implemented only if these statements are true:

1. Render start times are anchored to a fixed tick clock.
2. Per-segment effect timing is expressed in tick slots, not independent wall-clock deadlines.
3. `isReadyToUpdate()` never blocks the render task.
4. Command batches are applied only at frame boundaries.
5. Deadline misses and skipped slots are observable through telemetry.
6. The public render loop surface remains small and render-owned.
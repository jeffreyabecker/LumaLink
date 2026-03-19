# Single-Segment Render Timing Contract

## Purpose

This note defines the Phase A timing contract for the single-segment render pipeline.

It is intentionally narrower than the broader render loop lifecycle work. The goal here is to pin down what the current runtime means when it talks about cadence, scheduling, render count, and legacy timing controls so follow-on `_rate` migration work has one concrete starting point.

This note complements:

- [render-loop-lifecycle.md](./render-loop-lifecycle.md)
- [render-runtime-rewrite-boundary.md](./render-runtime-rewrite-boundary.md)
- [rendering-pipeline-state-inventory.md](./rendering-pipeline-state-inventory.md)
- [../backlog/task-lists/002-single-segment-render-timing-backlog.md](../backlog/task-lists/002-single-segment-render-timing-backlog.md)

## Current Implemented Boundary

The current implementation has crossed the first scheduling seam, but not the full timing redesign.

Implemented now:

- `RenderSegmentState` uses `nextEligibleFrameIndex` rather than `nextFrameDueAtMs`.
- segment scheduling is expressed as eligibility in an index domain instead of a wall-clock due timestamp.
- render-pipeline tests assert that effect-returned delays advance `nextEligibleFrameIndex` deterministically.

Not implemented yet:

- `RenderPipeline` does not yet own a structured cadence index separate from the caller-supplied loop value.
- effects still receive `frameNumber` as a render-count-oriented input rather than a richer timing context.
- legacy `*_time_ms` parameter names still exist even though the system is moving toward `_rate` semantics.

## Timing Domains

Phase A treats the following timing domains as distinct, even when the current code still conflates some of them.

### 1. Cadence Index

This is the scheduler-owned render eligibility domain.

- it decides when a segment is eligible to render,
- it should eventually be owned explicitly by `RenderPipeline`,
- it is currently approximated by the numeric value passed into `RenderPipeline::loop(...)`.

### 2. Segment Render Count

This is the per-segment counter of completed renders.

- it currently drives the `frameNumber` passed into effect instances,
- it is valid for deterministic sequencing and diagnostics,
- it must not be documented or presented as wall-clock time.

### 3. Legacy Timing Control Span

Current public parameters such as `phase_time_ms`, `travel_time_ms`, `cycle_time_ms`, and `spawn_time_ms` do not reliably mean elapsed milliseconds.

In the current runtime they behave as relative progression spans interpreted against render-domain counters and helper math.

That means:

- doubling the configured value generally doubles the number of render-domain steps needed for equivalent progress,
- equivalent relative positions across differently scaled parameter values should produce equivalent output,
- the `ms` suffix is legacy naming, not a trustworthy wall-clock contract.

### 4. Delay Hint

The value returned by `BaseEffect::render(...)` is a scheduler hint.

- it is used to determine the next eligible render point,
- it is not an independent effect-owned clock,
- it still uses the legacy delay seam today and will be migrated later.

## Phase A Naming Contract

Until the public parameter migration lands, the contract is:

- legacy `*_time_ms` names remain supported,
- those names are treated as legacy labels over relative progression spans,
- `_rate` is the preferred replacement naming direction for public timing controls,
- new documentation should describe the current runtime behavior in relative terms rather than promising wall-clock milliseconds.

## Legacy Timing Inventory And Planned `_rate` Direction

| Current parameter id | Current title | Current runtime meaning | Preferred `_rate` direction | Primary users |
| --- | --- | --- | --- | --- |
| `phase_time_ms` | Phase Time | relative phase span used by palette or waveform phase helpers | `phase_rate` | `FillEffect`, `ColorLoopEffect`, `IntensityInSpaceOverlay`, `computePalettePhaseIndex(...)`, `computeCyclePhaseU16(...)` |
| `travel_time_ms` | Travel Time | relative travel span used by seam or motion helpers | `travel_rate` | `WipeTravelEffect`, `computeTravelBlendState(...)` |
| `cycle_time_ms` | Cycle Time | relative cycle span used by waveform and envelope helpers | `cycle_rate` | `IntensityInTimeOverlay`, `FlickerOverlay`, `WaveformEngine::computeLevelU16(...)` |
| `spawn_time_ms` | Spawn Time | relative event spacing span used by spawn bucketing or event cadence logic | `spawn_rate` | `SparkleOverlay` |

## Helper Inventory Requiring Migration

The following helpers or seams still encode the legacy time model and are the primary migration targets after Phase A.

- `EffectsHelper::computeCyclePhaseU16(...)`
- `EffectsHelper::computePalettePhaseIndex(...)`
- `EffectsHelper::computeTravelBlendState(...)`
- `WaveformEngine::computeLevelU16(...)`
- `EffectsHelper::fillSettingsFromParameters(...)` timing-parameter parsing branches
- effect descriptor creation in `EffectsCoreModule.cpp` that still advertises `ms` units and legacy titles

## First-Party Effect Inventory Requiring Migration

- `FillEffect`
- `ColorLoopEffect`
- `WipeTravelEffect`
- `IntensityInSpaceOverlay`
- `IntensityInTimeOverlay`
- `SparkleOverlay`
- `FlickerOverlay`

Migration priority guidance:

1. `FillEffect`, `ColorLoopEffect`, and `WipeTravelEffect`
2. `IntensityInTimeOverlay` and `IntensityInSpaceOverlay`
3. `SparkleOverlay`
4. `FlickerOverlay`

## Phase A Coverage Expectations

Phase A coverage should prove two things.

### Cadence Eligibility Coverage

The render pipeline must prove that scheduler state is expressed in eligibility indexes, not wall-clock due timestamps.

### Relative Progress Coverage

Legacy timing controls must be treated as relative progression spans.

Equivalent relative positions across scaled values should render equivalently for:

- phase-driven effects,
- cycle-driven effects,
- travel-driven effects.

That coverage does not bless legacy `ms` naming. It exists to expose the current semantics explicitly so the `_rate` migration can replace the names without changing the underlying relative behavior by accident.

## Open Gaps After Phase A

- introduce a renderer-owned structured cadence index,
- add an explicit effect timing context,
- replace or alias legacy `*_time_ms` parameters with `_rate` controls,
- align helper names, parameter ids, and UI titles to the final `_rate` contract.
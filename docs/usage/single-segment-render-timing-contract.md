# Single-Segment Render Timing Contract

## Purpose

This note defines the current timing contract for the single-segment render pipeline.

It is intentionally narrower than the broader render loop lifecycle work. The goal here is to document the implemented meanings of cadence, scheduling, render count, elapsed progression, and user-facing timing controls so follow-on effect work has one concrete reference.

This note complements:

- [render-loop-lifecycle.md](./render-loop-lifecycle.md)
- [render-runtime-rewrite-boundary.md](./render-runtime-rewrite-boundary.md)
- [rendering-pipeline-state-inventory.md](./rendering-pipeline-state-inventory.md)
- [../backlog/task-lists/002-single-segment-render-timing-backlog.md](../backlog/task-lists/002-single-segment-render-timing-backlog.md)

## Current Implemented Boundary

The current implementation now uses a cadence-owned timing model for single-segment rendering.

Implemented now:

- `RenderPipeline` owns cadence indexing and passes one shared timing basis into all stages rendered for a segment.
- `RenderSegmentState` uses `nextEligibleFrameIndex` rather than `nextFrameDueAtMs`.
- effects receive `EffectTimingContext`, which now exposes only render count, fixed-quantum tick index, and tick delta.
- one tick now means one pipeline invocation; the effect-facing contract no longer carries or names any millisecond quantum.
- shared timing helpers derive relative progression from tick position rather than silently treating render count as time.
- first-party timing-sensitive effects and overlays use `_rate` ids as the preferred public timing controls, with legacy aliases retained only as compatibility shims where still needed.
- native render coverage asserts cadence-invariant behavior across different cadence quanta and shared-clock behavior across mixed stage pipelines.
- rendering and scheduling are split explicitly: `renderEffect(...)` writes pixels only, and `computeScheduleHint(...)` is queried separately after the stage render pass.

## Timing Domains

The fixed-quantum contract treats the following timing domains as distinct.

### 1. Cadence Index

This is the scheduler-owned render eligibility domain.

- it decides when a segment is eligible to render,
- it is owned explicitly by `RenderPipeline`,
- it is the authoritative scheduler basis for segment eligibility.

### 2. Segment Render Count

This is the per-segment counter of completed renders.

- it is exposed through `EffectTimingContext::renderSequence`,
- it is valid for deterministic sequencing, hashing, and diagnostics,
- it must not be treated as elapsed time.

### 3. Relative Progression And Tick Position

Cadence-owned tick position is the timing basis for relative progression helpers.

In the current runtime this is represented by the effect-facing tick fields carried in `EffectTimingContext`:

- `tickIndex`
- `tickDelta`

That means:

- helper math should derive phase, cycle, travel, and comparable progress from cadence-owned tick position,
- equivalent relative tick positions should produce equivalent output even when cadence quantum differs,
- skipped renders preserve relative motion because scheduler eligibility and effect progression share the same cadence-owned basis.

### 4. Render Delta

`tickDelta` is the per-render elapsed amount made explicit for effects that need stepwise advancement.

- it is the preferred input for stateful step progression,
- it replaces hidden dependence on effect-local frame-delay assumptions as an effect-owned time source,
- it does not redefine scheduling ownership, which remains pipeline-owned.

### 5. User-Facing Timing Units

Public timing controls now prefer `_rate` naming such as `scroll_rate`, `drift_rate`, `travel_rate`, `cycle_rate`, and `churn_rate`.

These controls are documented as phase or state increments per tick against the cadence-owned render model, not as wall-clock millisecond promises.

Legacy `*_time_ms` aliases may still appear in compatibility paths or older simulator specs, but they should be treated as legacy labels over the same relative progression semantics.

### 6. Delay Hint

`BaseEffect::computeScheduleHint(...)` is the scheduler hint path.

- `BaseEffect::render(...)` and `renderEffect(...)` write pixels only and do not return a schedule value,
- `RenderSegmentState` queries `computeScheduleHint(...)` after all stages render and uses the minimum returned value to advance `nextEligibleFrameIndex`,
- the base implementation returns `1`, which means render again on the next cadence tick,
- skip-safe effects whose pixels are a pure function of `tickIndex` may override the hint with a rate-derived value,
- stateful effects that advance from `tickDelta` should keep the base default and therefore render every tick,
- the scheduler clamps invalid or zero-valued hints to one tick when computing cadence eligibility.

## Naming Contract

The current contract is:

- `_rate` is the preferred public naming direction for timing controls,
- new documentation should describe the current runtime behavior in relative terms rather than promising wall-clock milliseconds.

## Timing Control Inventory

| Parameter id | Current runtime meaning | Primary users |
| --- | --- | --- |
| `scroll_rate` | relative tick span used by palette-scroll phase helpers | `FillEffect`, `ColorLoopEffect`, `computeTickPalettePhaseIndex(...)` |
| `drift_rate` | relative tick span used by waveform-drift phase helpers | `IntensityInSpaceOverlay`, `computeTickCyclePhaseU16(...)` |
| `travel_rate` | relative tick span used by seam or motion helpers | `WipeTravelEffect`, `computeTickTravelBlendState(...)` |
| `cycle_rate` | relative tick span used by waveform and envelope helpers | `IntensityInTimeOverlay`, `FlickerOverlay`, `WaveformEngine::computeLevelU16(...)` |
| `churn_rate` | relative tick spacing span used by sparkle bucket advancement; `0` disables sparkle generation | `SparkleOverlay` |

## Allowed Timing Meanings In Code

Use these rules when choosing a timing value in effect or helper code:

- use cadence-owned tick position for relative phase, cycle, travel, and spawn progression,
- use `tickDelta` for stateful step advancement that must respect scheduler cadence,
- use `renderSequence` only for deterministic sequencing or diagnostics where counter semantics are explicit,
- document family-specific zero-value behavior when a `_rate` control uses `0` as disabled or static behavior,
- do not use render count as a silent substitute for elapsed time,
- do not document `_rate` controls as wall-clock milliseconds.

## Helper Inventory Anchored To The Contract

The following helpers define the shared timing contract and must stay aligned with it.

- `EffectsHelper::computeTickCyclePhaseU16(...)`
- `EffectsHelper::computeTickPalettePhaseIndex(...)`
- `EffectsHelper::computeTickTravelBlendState(...)`
- `EffectsHelper::computeRateBasedScheduleHint(...)`
- `WaveformEngine::computeLevelU16(...)`
- `EffectsHelper::applySettingsFromParameters(...)` timing-parameter parsing branches
- effect descriptor creation in `EffectsCoreModule.cpp` for public timing parameter ids and titles

## First-Party Effects Covered By This Contract

- `FillEffect`
- `ColorLoopEffect`
- `WipeTravelEffect`
- `IntensityInSpaceOverlay`
- `IntensityInTimeOverlay`
- `SparkleOverlay`
- `FlickerOverlay`

## Coverage Expectations

Native coverage should prove these timing properties.

### Cadence Eligibility Coverage

The render pipeline must prove that scheduler state is expressed in eligibility indexes, not wall-clock due timestamps.

### Relative Progress Coverage

Timing controls must be treated as relative progression spans.

Equivalent relative positions across scaled values should render equivalently for:

- phase-driven effects,
- cycle-driven effects,
- travel-driven effects.

That coverage exists to lock in cadence-owned relative behavior so future effect changes do not regress back to render-count-as-time assumptions.

### Shared Clock Coverage

Multiple stages on one segment must share one timing context even when they request different scheduling hints.

### Schedule-Hint Coverage

Native coverage should prove both scheduling classes explicitly.

- skip-safe effects must render identical pixels when called every tick or only at their computed hint stride for the same `tickIndex` values,
- stateful effects must ignore schedule-hint widening and continue treating `tickDelta` as their advancement source.

## Remaining Follow-On Work

- continue removing stale docs and examples that still present legacy `*_time_ms` names as the primary API,
- keep future effect additions aligned with `_rate` naming and cadence-owned timing context,
- carry the same timing vocabulary into broader render-loop lifecycle documentation as that work progresses,
- continue auditing adjacent simulator and usage docs so any remaining references to old ms-period language are either removed or marked as historical context only.
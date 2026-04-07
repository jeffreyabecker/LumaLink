# Single-Segment Render Timing Contract

## Purpose

This note defines the current timing contract for the single-segment render pipeline.

It is intentionally narrower than the broader render loop lifecycle work. The goal here is to document the implemented meanings of tick scheduling, render count, elapsed progression, and user-facing timing controls so follow-on effect work has one concrete reference.

This note complements:

- [render-loop-lifecycle.md](./render-loop-lifecycle.md)
- [render-runtime-rewrite-boundary.md](./render-runtime-rewrite-boundary.md)
- [rendering-pipeline-state-inventory.md](./rendering-pipeline-state-inventory.md)
- [../backlog/task-lists/002-single-segment-render-timing-backlog.md](../backlog/task-lists/002-single-segment-render-timing-backlog.md)

## Current Implemented Boundary

The current implementation now uses a tick-owned timing model for single-segment rendering.

Implemented now:

- `RenderPipeline` owns tick indexing and passes one shared timing basis into all stages rendered for a segment.
- `RenderSegmentState` uses `nextEligibleFrameIndex` rather than `nextFrameDueAtMs`.
- effects receive `EffectTimingContext`, which now exposes only render count, fixed-quantum tick index, and tick delta.
- one tick now means one pipeline invocation; the effect-facing contract no longer carries or names any millisecond quantum.
- shared timing helpers derive relative progression from tick position rather than silently treating render count as time.
- first-party timing-sensitive effects and overlays keep stable `_rate` ids, but those values now represent seconds-per-cycle input rather than raw internal rate magnitudes.
- native render coverage asserts tick-invariant behavior across different tick quanta and shared-clock behavior across mixed stage pipelines.
- rendering and scheduling are split explicitly: `renderEffect(...)` writes pixels only, and `computeScheduleHint(...)` is queried separately after the stage render pass.

## Timing Domains

The fixed-quantum contract treats the following timing domains as distinct.

### 1. Tick Index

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

Tick-owned position is the timing basis for relative progression helpers.

In the current runtime this is represented by the effect-facing tick fields carried in `EffectTimingContext`:

- `tickIndex`
- `tickDelta`

That means:

- helper math should derive phase, cycle, travel, and comparable progress from tick-owned position,
- equivalent relative tick positions should produce equivalent output even when tick quantum differs,
- skipped renders preserve relative motion because scheduler eligibility and effect progression share the same tick-owned basis.

### 4. Render Delta

`tickDelta` is the per-render elapsed amount made explicit for effects that need stepwise advancement.

- it is the preferred input for stateful step progression,
- it replaces hidden dependence on effect-local frame-delay assumptions as an effect-owned time source,
- it does not redefine scheduling ownership, which remains pipeline-owned.

### 5. User-Facing Timing Units

Public timing controls keep `_rate` ids such as `scroll_rate`, `drift_rate`, `travel_rate`, `cycle_rate`, and `churn_rate` for wire stability.

Their values are now user-facing cycle durations in seconds, accepted as `int32_t` or `float` and converted through `readCycleDurationValue(...)` into the internal Q10 fixed-point rate.

Zero or non-positive values freeze the corresponding animation path. The runtime still derives motion against the tick-owned render model, but callers configure those behaviors in seconds-per-cycle rather than raw internal rate units.

### 6. Delay Hint

`BaseEffect::computeScheduleHint(...)` is the scheduler hint path.

- `BaseEffect::render(...)` and `renderEffect(...)` write pixels only and do not return a schedule value,
- `RenderSegmentState` queries `computeScheduleHint(...)` after all stages render and uses the minimum returned value to advance `nextEligibleFrameIndex`,
- the base implementation returns `1`, which means render again on the next tick,
- skip-safe effects whose pixels are a pure function of `tickIndex` may override the hint with a cycle-length-derived value,
- stateful effects that advance from `tickDelta` should keep the base default and therefore render every tick,
- the scheduler clamps invalid or zero-valued hints to one tick when computing tick eligibility.

## Naming Contract

The current contract is:

- `_rate` is the preferred public naming direction for timing controls,
- new documentation should describe the current runtime behavior as duration-configured, tick-owned progression rather than raw-rate or wall-clock-ms control.

## Timing Control Inventory

| Parameter id | Current runtime meaning | Primary users |
| --- | --- | --- |
| `scroll_rate` | seconds per full palette-scroll cycle | `FillEffect`, `ColorLoopEffect`, `computeTickPalettePhaseIndex(...)` |
| `drift_rate` | seconds per full spatial waveform drift cycle | `IntensityInSpaceOverlay`, `computeTickCyclePhaseU16(...)` |
| `travel_rate` | seconds per full travel or seam cycle | `WipeTravelEffect`, `computeTickTravelBlendState(...)` |
| `cycle_rate` | seconds per full waveform or envelope cycle | `IntensityInTimeOverlay`, `FlickerOverlay`, `WaveformEngine::computeLevelU16(...)` |
| `churn_rate` | seconds per full sparkle bucket turnover cycle; `0` disables sparkle generation | `SparkleOverlay` |

## Allowed Timing Meanings In Code

Use these rules when choosing a timing value in effect or helper code:

- use tick-owned position for relative phase, cycle, travel, and spawn progression,
- use `tickDelta` for stateful step advancement that must respect scheduler tick timing,
- use `renderSequence` only for deterministic sequencing or diagnostics where counter semantics are explicit,
- document family-specific zero-value behavior when a `_rate` control uses `0` as disabled or frozen behavior,
- do not use render count as a silent substitute for elapsed time,
- do not document `_rate` controls as raw internal rate units or wall-clock milliseconds.

## Helper Inventory Anchored To The Contract

The following helpers define the shared timing contract and must stay aligned with it.

- `effects_helper::computeTickCyclePhaseU16(...)`
- `effects_helper::computeTickPalettePhaseIndex(...)`
- `effects_helper::computeTickTravelBlendState(...)`
- `effects_helper::computeRateBasedScheduleHint(...)`
- `WaveformEngine::computeLevelU16(...)`
- `effects_helper::applySettingsFromParameters(...)` timing-parameter parsing branches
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

### Tick Eligibility Coverage

The render pipeline must prove that scheduler state is expressed in eligibility indexes, not wall-clock due timestamps.

### Relative Progress Coverage

Timing controls must be treated as relative progression spans.

Equivalent relative positions across scaled values should render equivalently for:

- phase-driven effects,
- cycle-driven effects,
- travel-driven effects.

That coverage exists to lock in tick-owned relative behavior so future effect changes do not regress back to render-count-as-time assumptions.

### Shared Clock Coverage

Multiple stages on one segment must share one timing context even when they request different scheduling hints.

### Schedule-Hint Coverage

Native coverage should prove both scheduling classes explicitly.

- skip-safe effects must render identical pixels when called every tick or only at their computed hint stride for the same `tickIndex` values,
- stateful effects must ignore schedule-hint widening and continue treating `tickDelta` as their advancement source.

## Remaining Follow-On Work

- keep future effect additions aligned with stable `_rate` ids and duration-based input,
- carry the same timing vocabulary into broader render-loop lifecycle documentation as that work progresses,
- continue auditing adjacent simulator and usage docs so any remaining references to raw-rate input or old ms-period language are removed.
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
- effects receive `EffectTimingContext`, which distinguishes render count, cadence position, cadence quantum, render delta, and accumulated elapsed time.
- shared timing helpers derive relative progression from cadence-owned elapsed position rather than silently treating render count as time.
- first-party timing-sensitive effects and overlays use `_rate` ids as the preferred public timing controls, with legacy aliases retained only as compatibility shims where still needed.
- native render coverage asserts cadence-invariant behavior across different cadence quanta and shared-clock behavior across mixed stage pipelines.

## Timing Domains

Phase A treats the following timing domains as distinct, even when the current code still conflates some of them.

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

### 3. Relative Progression And Elapsed Position

Cadence-owned elapsed position is the timing basis for relative progression helpers.

In the current runtime this is represented by the cadence fields carried in `EffectTimingContext`, especially:

- `cadenceIndex`
- `cadenceQuantumMs`
- `elapsedMs`
- `cadenceDelta`

That means:

- helper math should derive phase, cycle, travel, and comparable progress from cadence-owned elapsed position,
- equivalent elapsed positions should produce equivalent output even when cadence quantum differs,
- skipped renders preserve relative motion because scheduler eligibility and effect progression share the same cadence-owned basis.

### 4. Render Delta

`cadenceDelta` is the per-render elapsed amount made explicit for effects that need stepwise advancement.

- it is the preferred input for stateful step progression,
- it replaces hidden dependence on effect-local frame-delay assumptions as an effect-owned time source,
- it does not redefine scheduling ownership, which remains pipeline-owned.

### 5. User-Facing Timing Units

Public timing controls now prefer `_rate` naming such as `phase_rate`, `travel_rate`, `cycle_rate`, and `spawn_rate`.

These controls are documented as relative timing spans against the cadence-owned render model, not as wall-clock millisecond promises.

Legacy `*_time_ms` aliases may still appear in compatibility paths or older simulator specs, but they should be treated as legacy labels over the same relative progression semantics.

### 6. Delay Hint

The value returned by `BaseEffect::render(...)` is a scheduler hint.

- it is used to determine the next eligible render point,
- it is not an independent effect-owned clock,
- it is quantized by the scheduler into cadence eligibility.

## Naming Contract

The current contract is:

- `_rate` is the preferred public naming direction for timing controls,
- legacy `*_time_ms` names remain compatibility aliases where they still exist,
- those names are treated as legacy labels over relative progression spans,
- new documentation should describe the current runtime behavior in relative terms rather than promising wall-clock milliseconds.

## Timing Control Inventory

| Preferred parameter id | Legacy alias | Current runtime meaning | Primary users |
| --- | --- | --- | --- |
| `phase_rate` | `phase_time_ms` | relative phase span used by palette or waveform phase helpers | `FillEffect`, `ColorLoopEffect`, `IntensityInSpaceOverlay`, `computePalettePhaseIndex(...)`, `computeCyclePhaseU16(...)` |
| `travel_rate` | `travel_time_ms` | relative travel span used by seam or motion helpers | `WipeTravelEffect`, `computeTravelBlendState(...)` |
| `cycle_rate` | `cycle_time_ms` | relative cycle span used by waveform and envelope helpers | `IntensityInTimeOverlay`, `FlickerOverlay`, `WaveformEngine::computeLevelU16(...)` |
| `spawn_rate` | `spawn_time_ms` | relative event spacing span used by spawn bucketing or event cadence logic; `0` may be a family-specific disabled signal | `SparkleOverlay` |

## Allowed Timing Meanings In Code

Use these rules when choosing a timing value in effect or helper code:

- use cadence-owned elapsed position for relative phase, cycle, travel, and spawn progression,
- use `cadenceDelta` for stateful step advancement that must respect scheduler cadence,
- use `renderSequence` only for deterministic sequencing or diagnostics where counter semantics are explicit,
- document family-specific zero-value behavior when a `_rate` control uses `0` as disabled or static behavior,
- do not use render count as a silent substitute for elapsed time,
- do not document `_rate` controls as wall-clock milliseconds.

## Helper Inventory Anchored To The Contract

The following helpers define the shared timing contract and must stay aligned with it.

- `EffectsHelper::computeCyclePhaseU16(...)`
- `EffectsHelper::computePalettePhaseIndex(...)`
- `EffectsHelper::computeTravelBlendState(...)`
- `WaveformEngine::computeLevelU16(...)`
- `EffectsHelper::fillSettingsFromParameters(...)` timing-parameter parsing branches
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

## Remaining Follow-On Work

- continue removing stale docs and examples that still present legacy `*_time_ms` names as the primary API,
- keep future effect additions aligned with `_rate` naming and cadence-owned timing context,
- carry the same timing vocabulary into broader render-loop lifecycle documentation as that work progresses.
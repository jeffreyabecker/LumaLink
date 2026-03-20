# PicoLED Single-Segment Render Timing Backlog

Purpose: make render cadence the authoritative scheduler for a single-segment effect pipeline, while moving effect timing controls away from wall-clock and absolute elapsed-time wording and into clearly named, documented relative cadence-tick units with `_rate` as the preferred user-facing naming pattern.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Intent

This backlog is intentionally narrower than the broader render-loop lifecycle work in [997-render-loop-lifecycle-backlog.md](./997-render-loop-lifecycle-backlog.md).

Keep this backlog focused on one problem:

- a single segment with an ordered effect-stage pipeline,
- one authoritative render cadence owned by the pipeline,
- a future-facing assumption of one tick per pipeline invocation, with no wall-clock quantum divisor,
- effect timing controls that should no longer promise wall-clock or absolute elapsed-millisecond behavior,
- migration to relative timing semantics without reopening the full Core 1 lifecycle redesign,
- a lighter `EffectTimingContext` that carries only the relative cadence data effects actually need,
- a structured rendering pipeline that can describe `_rate` controls clearly in the UI.

This backlog does not replace the larger lifecycle backlog. It establishes the smaller timing contract that should be true before the wider lifecycle work expands around it.

## Current Audit Summary

The current render timing model mixes scheduler ownership and animation ownership in ways that are acceptable for a minimal prototype but incorrect for a staged renderer:

- the historical runtime used wall-clock `nextFrameDueAtMs` scheduling; the first cutover slice has now replaced that field with `nextEligibleFrameIndex`, but the pipeline still needs a structured cadence index rather than reusing the caller-supplied loop value directly.
- `BaseEffect` historically exposed a default per-effect frame-delay constant and returned a next-frame delay that was treated as the segment's real scheduler clock.
- time-based helpers such as `computeCyclePhaseU16(...)`, `computePalettePhaseIndex(...)`, and `computeTravelBlendState(...)` accept a value named `frameNumber`, but in practice they are often being fed a render count without a clearly documented relative-unit contract.
- `RenderSegmentState` currently derives helper progression from `renderedFrames`, which means effect settings such as `phase_rate`, `cycle_rate`, and `travel_rate` still need an explicit cadence-tick contract instead of implicitly reusing a raw render count.
- stateful effects such as `FlickerOverlay` also historically derived internal step sizing and residual-time progression from the base scheduling hint seam, so their internal animation model was coupled to per-effect frame-delay assumptions.
- `EffectTimingContext` has grown to carry both cadence-owned counters and absolute-time-shaped fields, even though the longer-term direction is to assume one fixed global renderer quantum and describe effect progression in ticks.
- several docs and parameter names still describe timing in milliseconds or elapsed-time terms, even where the intended contract is relative progression per cadence tick.
- render-pipeline coverage now includes direct assertions for eligibility-index scheduling, but the next redesign slice needs to prove that fixed-quantum tick semantics are sufficient without carrying heavier per-render timing state.

## Current Progress Snapshot

The first runtime slice has landed:

- `RenderSegmentState` now tracks `nextEligibleFrameIndex` instead of `nextFrameDueAtMs`.
- `RenderPipeline` reset and render-pipeline tests now use the eligibility-index model.
- the native render simulator has been updated to the renamed scheduler field.
- the Phase A contract note now lives in [../../usage/single-segment-render-timing-contract.md](../../usage/single-segment-render-timing-contract.md).
- native render coverage now proves equivalent relative phase, cycle, and travel progress across scaled legacy timing values.

What remained unresolved after the first runtime slice has now been closed in follow-on phases:

- the pipeline now owns cadence indexing rather than treating the caller-supplied loop input as the timing contract,
- effect timing helpers and first-party timing-sensitive effects now consume cadence-owned timing context rather than pseudo-time render counters,
- public timing controls now prefer `_rate` ids while legacy aliases remain documented as migration shims,
- native render coverage now includes cadence-invariant regression cases and shared-clock multi-stage assertions.

The fixed-quantum simplification slice has now landed before the final regression and cleanup pass:

- `EffectTimingContext` now exposes only tick-relative effect-facing fields,
- shared timing helpers and first-party timing-sensitive effects now use tick terminology where the contract is tick-based,
- implementation-facing timing docs now describe `_rate` controls as relative tick spans rather than absolute elapsed time,
- stricter runtime enforcement of one global renderer `CadenceQuantumMs` remains a named follow-on scope after this redesign pass.

## Target Outcome

The completed timing model should have these properties:

- the pipeline owns one authoritative cadence for segment rendering,
- the renderer timing contract assumes one fixed global `CadenceQuantumMs`, even if stricter runtime enforcement lands later,
- effect-returned delays remain scheduling hints rather than independent clocks,
- effect timing controls use clearly named relative tick units rather than wall-clock or elapsed-millisecond promises, with `_rate` as the preferred public naming pattern,
- skipped segment renders preserve the intended relative animation progression for the configured cadence model,
- multiple effect stages on one segment share the same cadence-owned relative time basis,
- `EffectTimingContext` carries only the cadence-relative sequencing and delta data effects need under the fixed-quantum model,
- deterministic integer counters may still exist for seeding or diagnostics, but they are no longer confused with either wall-clock time, absolute elapsed milliseconds, or undocumented relative timing.

## Scope Summary

In scope:

- single-segment cadence ownership,
- segment-local eligibility scheduling based on cadence quanta,
- redesign of effect timing context around a fixed global renderer quantum,
- effect timing context for cadence-relative progression and render delta in ticks,
- migration of render helpers away from pseudo-time frame counters and ambiguous millisecond naming,
- updates to first-party effects whose timing currently depends on render count or the legacy base scheduling hint seam,
- parameter naming and documentation for relative timing controls, especially `_rate` fields and titles,
- replacement of absolute-time wording in timing docs with tick-relative contract language,
- native tests that lock in the new time contract.

Out of scope:

- full Core 1 slot telemetry and overrun policy,
- per-output dirty tracking redesign,
- multicore scheduling orchestration,
- new UI or adapter control surfaces,
- new effect families,
- the later rendering-pipeline enforcement pass that makes global `CadenceQuantumMs` invariants impossible to violate at runtime.

## Design Direction

- `RenderPipeline` owns cadence.
- `RenderSegmentState` owns only segment-local eligibility and cadence-relative progression state.
- effect instances do not own wall-clock scheduling.
- effect-returned delays are translated into cadence quanta by the scheduler.
- the effect timing contract should assume one fixed global renderer `CadenceQuantumMs`.
- `EffectTimingContext` should trend toward tick-relative counters and deltas, not duplicated absolute-time fields.
- effect timing controls should prefer clearly named `_rate` parameters or explicitly documented legacy names during migration.
- effect logic should consume documented relative tick inputs rather than silently interpreting render count as milliseconds, elapsed milliseconds, or an unnamed phase domain.
- tick-relative semantics are authoritative for this backlog even if older docs or compatibility aliases still mention milliseconds.
- render count remains valid for deterministic sequencing, hashing, or diagnostics only when those uses are explicit.

## Non-Goals

- Do not give each effect its own independent timer.
- Do not preserve the current behavior where `frameNumber` silently stands in for milliseconds or any other undocumented relative time domain.
- Do not combine this work with the full render-loop lifecycle cutover.
- Do not add user-facing framerate configuration until the internal timing contract is coherent.
- Do not widen control-plane contracts unless test or diagnostics coverage strictly requires it.
- Do not keep expanding `EffectTimingContext` with fields that only restate fixed-quantum timing in absolute-time form.

## Phase A - Lock The Timing Contract

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-01 | done | Write a timing contract note for single-segment cadence ownership and relative timing semantics | none | The repo has one design note or implementation-facing contract that defines cadence ownership, scheduling-hint semantics, and the distinction between render count and documented relative timing units |
| SRT-02 | done | Add failing native coverage for relative-unit effect semantics | SRT-01 | Tests fail if relative timing controls continue to behave as undocumented render-count aliases |
| SRT-03 | done | Add failing native coverage for cadence-quantized segment eligibility | SRT-01 | Tests fail if segment scheduling remains wall-clock `nextFrameDueAtMs` driven instead of cadence-slot driven |
| SRT-04 | done | Inventory the first-party effects and helpers that currently assume frame count equals time | SRT-01 | The backlog or note names the concrete helpers, effects, and parameter names that need migration in priority order, including proposed `_rate` replacements |

Phase A notes:

- The point of this phase is to make the intended contract explicit before implementation churn starts.
- Tests should target semantics, not exact internal field names.

## Phase B - Move Scheduling Ownership To The Pipeline

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-05 | done | Replace segment wall-clock due tracking with cadence-slot eligibility state | SRT-02, SRT-03 | `RenderSegmentState` no longer uses `nextFrameDueAtMs` as its authoritative scheduler field |
| SRT-06 | done | Quantize effect-requested delays into cadence quanta for the single-segment scheduler | SRT-05 | An effect-returned delay in milliseconds is translated into the next eligible cadence slot rather than treated as its own free-running timer |
| SRT-07 | done | Preserve correct off-mode, external-mode, and missing-resource retry behavior under cadence scheduling | SRT-05, SRT-06 | The existing render-mode behaviors remain correct after the scheduler conversion |
| SRT-08 | done | Keep one shared timing basis across all effect stages on the segment | SRT-05, SRT-06 | Multi-stage segment rendering uses one cadence-owned relative time context rather than stage-local clocks |

Implementation note:

- This phase is about ownership, not about solving every broader render-loop concern.
- The scheduler ownership cutover is now complete: the pipeline owns cadence indexing, segment eligibility is cadence-slot based, and effect delay hints are quantized into cadence quanta.
- `RenderFrameRenderer` is now the preferred surface for due-frame timing refactors; keep `RenderPipeline::loop(...)` focused on orchestration (cadence derivation, queue drain, and stage dispatch).

## Phase C - Introduce An Explicit Effect Timing Context

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-09 | done | Define an internal effect timing context that carries cadence-relative progression and render delta | SRT-05, SRT-08 | Render code has one explicit timing context for effect execution rather than implicit timing through `frameNumber` alone |
| SRT-10 | done | Update shared timing helpers to consume documented relative units explicitly | SRT-09 | Helpers used by phase, cycle, travel, spawn, and comparable timing controls no longer rely on render count masquerading as time |
| SRT-11 | done | Retain deterministic render counters only for explicit sequencing and diagnostics use cases | SRT-09 | Any remaining frame counter inputs are named and used as counters rather than undocumented time surrogates |
| SRT-12 | done | Document the allowed meanings of render count, relative progression, render delta, and user-facing timing units in code-facing docs | SRT-09, SRT-10, SRT-11 | Future effect work has one documented contract for which timing value to use for which purpose and why `_rate` is the preferred naming pattern for public timing controls |

Implementation note:

- Prefer the smallest effect API expansion that makes relative timing semantics explicit.

## Phase D - Migrate First-Party Effects To The New Time Model

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-13 | done | Migrate stateless or mostly stateless palette-phase effects to documented relative timing semantics | SRT-10 | Effects such as fill, color loop, wipe, and comparable palette-phase or travel-based implementations use the new `_rate` timing controls and titles consistently |
| SRT-14 | done | Migrate waveform-driven overlays to documented relative timing semantics | SRT-10 | Waveform overlays use the shared relative timing model and expose clearly named `_rate` controls |
| SRT-15 | done | Migrate stateful effects that currently derive internal steps from the legacy base scheduling hint seam | SRT-10 | Effects such as `FlickerOverlay` advance internal state from explicit cadence-relative delta rather than assumed per-effect frame delay |
| SRT-16 | done | Remove obsolete helper logic and parameter naming that preserve the old pseudo-time behavior | SRT-13, SRT-14, SRT-15 | The new timing path no longer keeps compatibility shims that silently reinterpret frame count as milliseconds or retain misleading `*_time_ms` naming without documentation |

Implementation note:

- Do the low-risk effects first so the timing context stabilizes before stateful effect migration.

## Phase E - Simplify Timing Context Around A Fixed Global Quantum

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-17 | done | Redesign the effect timing contract around one fixed global renderer `CadenceQuantumMs` | SRT-12, SRT-16 | The backlog and implementation-facing docs define a lighter timing contract whose effect-facing fields assume one fixed renderer quantum instead of carrying redundant absolute-time state |
| SRT-18 | done | Convert remaining timing parameters and helper contracts to relative cadence-tick semantics | SRT-17 | Public timing controls and helper APIs are defined in relative ticks or tick-relative rates, and millisecond wording remains only where explicitly marked as legacy migration language |
| SRT-19 | done | Update runtime and helper terminology to use tick or ticks where that is the intended contract | SRT-17, SRT-18 | Effect timing context fields, helper names, local variables, comments, and related implementation seams no longer describe tick-relative behavior with cadence-interval wording where tick or ticks is the intended term |
| SRT-20 | done | Remove absolute elapsed-time wording from the timing docs and replace it with tick-relative contract language | SRT-17, SRT-18, SRT-19 | The relevant docs no longer describe effect timing behavior as absolute elapsed time unless the text is explicitly called out as historical or compatibility context |
| SRT-21 | done | Plan the follow-on renderer work needed to enforce the fixed global quantum more strictly | SRT-17 | The backlog names the concrete future pipeline changes needed to make the fixed-quantum assumption structurally enforced without blocking this redesign slice |

Phase E note:

- This phase deliberately reopens the contract before the final cleanup pass because the current `EffectTimingContext` is heavier than the desired end state.
- The design target is a lighter effect-facing timing model built around relative cadence ticks.
- The fixed global `CadenceQuantumMs` assumption is authoritative for this slice even though stricter pipeline enforcement is deferred.
- Any doc text that still frames timing controls in absolute elapsed milliseconds should be treated as migration debt to be removed in this phase.
- It is explicitly our goal to make all time-related settings relative to the global cadence so settings like `phase_rate` become the multiplier applied to phase advancement per tick.
- This phase also includes code-facing terminology cleanup so helpers, context fields, and comments use tick or ticks when they are describing the fixed-quantum contract.
- The concrete follow-on enforcement work is now identified as: centralizing delay quantization in the renderer seam, removing the per-call quantum argument from `RenderSegmentState::renderDueFrame(...)`, and treating non-default cadence quantum values as a renderer-level configuration invariant rather than an effect-facing concern.

## Phase F - Separate Scheduling From Rendering

### Design Rationale

The current contract has `renderEffect(...)` return `uint32_t nextScheduleHintTicks`. This conflates two separate responsibilities in one call:

- **rendering** — write pixels given the current timing context, no other side effects
- **scheduling** — tell the pipeline when this effect is worth calling again

Because the hint travels through the return value, every effect must answer both questions on every render. That coupling produced the old `DefaultScheduleHintTicks = 33` problem: a single magic constant tried to be both a "reasonable frame rate" and a scheduling optimization, and it was neither.

The correct design separates the two concerns so they can evolve independently:

- `renderEffect(...)` returns `void`. It writes pixels. It has no opinion about scheduling.
- `BaseEffect` adds a separate `virtual uint32_t computeScheduleHint(const EffectTimingContext&) const` that defaults to `1` (wake every tick). The pipeline calls this after rendering all stages on the segment to compute `nextEligibleFrameIndex`.
- `EffectsHelper` provides `computeRateBasedScheduleHint(rate, densityDivisor)` as a free helper for overrides that want to derive a coarser wake interval from a `_rate` parameter.

This design has better properties than patching the default:

- The render path is pure: pixels in, pixels out, timing context in, nothing else.
- Skip-safe effects declare their skip policy once in `computeScheduleHint`, not mixed through conditionals in `renderEffect`.
- Stateful effects that cannot skip simply do not override `computeScheduleHint`, and the default of `1` applies automatically.
- Adding or changing a hint policy for an effect never touches its render logic.
- Testing pixel output and testing scheduling behavior become independent.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-26 | done | Change `renderEffect(...)` to return `void` in `BaseEffect` and update `BaseEffect::render(...)` to remove the return-value forwarding path | SRT-19, SRT-21 | `renderEffect` has a `void` return; `BaseEffect::render(...)` no longer returns a hint; all first-party effects compile with the new signature |
| SRT-27 | done | Add `virtual uint32_t computeScheduleHint(const EffectTimingContext&) const` to `BaseEffect` defaulting to `1` | SRT-26 | `BaseEffect` exposes the new virtual; the default implementation returns `1`; `RenderSegmentState` calls `computeScheduleHint` on each stage after the render loop to compute the minimum hint and advance `nextEligibleFrameIndex` |
| SRT-28 | done | Remove `defaultScheduleHintTicks_`, `DefaultScheduleHintTicks`, and the related constructor parameter from `BaseEffect` | SRT-27 | The field, constant, and constructor parameter no longer exist; `syncTo` no longer copies a hint field |
| SRT-29 | done | Add `EffectsHelper::computeRateBasedScheduleHint(uint32_t rate, uint32_t densityDivisor)` | SRT-27 | A free function returns `max(1u, rate / densityDivisor)`; a named constant `EffectsHelper::DefaultScheduleHintDensity` provides the standard divisor; the helper is the only place this formula lives |
| SRT-30 | done | Override `computeScheduleHint` in skip-safe effects to return a rate-derived hint | SRT-29 | Effects whose output is a pure function of `tickIndex` (such as `FillEffect`, `ColorLoopEffect`, `IntensityInTimeOverlay`, `IntensityInSpaceOverlay`, `WipeTravelEffect`) override `computeScheduleHint` using `computeRateBasedScheduleHint` from their dominant `_rate` parameter |
| SRT-31 | done | Add native tests that verify pixel output is identical for a skip-safe effect called every tick versus called at its rate-derived hint stride | SRT-30 | Tests render a skip-safe effect at two different call frequencies against the same `tickIndex` values and assert identical pixel output, proving `computeScheduleHint` is an efficiency hint not a phase clock |
| SRT-32 | done | Update the timing contract doc to describe the split render/hint API as the finalized scheduling model | SRT-27, SRT-30, SRT-31 | The timing contract doc states: `renderEffect` writes pixels only; `computeScheduleHint` is queried separately after all stages render; the base default is `1`; skip-safe effects override with rate-derived values; stateful effects that require every-tick calls do not override |

Phase F notes:

- The old `renderEffect` return value was a scheduling hint that leaked into the rendering contract. Separating it means effects no longer need to know or care about scheduling to write correct pixels.
- `computeScheduleHint` receiving the `EffectTimingContext` matters: a future effect could vary its wake interval based on animation state (e.g., return `1` during a fast transition, larger during a slow hold) without touching render logic.
- Effects that are stateful and advance from `tickDelta` (such as `FlickerOverlay`, `SparkleOverlay`) do not override `computeScheduleHint`. The base default of `1` applies and is correct. No explicit "must return 1" comment is needed because no override means no opinion.
- The `densityDivisor` in `computeRateBasedScheduleHint` should be a named constant, not a per-call magic number. A value around `32`–`64` means the effect wakes roughly 32–64 times per animation cycle, which is sufficient for smooth visual output.
- SRT-28 should land in the same commit as SRT-26 so no intermediate state carries dead fields.
- `computeScheduleHint` must not have side effects. If an effect wants to communicate state to the scheduler beyond a tick count, that is out of scope for this backlog.

## Sequencing Notes — Phase F Addendum

- The signature change to `renderEffect` (SRT-26) must land before any other Phase F work, since everything else depends on it compiling.
- The default of `1` is not a configuration choice; it is the mathematically safe value. Do not make it overridable at construction time — that is the pattern being removed.
- `computeScheduleHint` is called by `RenderSegmentState` after all stages have rendered, using the same `EffectTimingContext` that was passed to `renderEffect`. The minimum across all stages sets `nextEligibleFrameIndex`, same as today but through the new channel.
- Do not add a `setScheduleHint(...)` setter or any other in-render side channel. The separation only works if rendering and hint computation are genuinely independent paths.
- The `EffectsHelper::DefaultScheduleHintDensity` constant should be introduced in the same commit as `computeRateBasedScheduleHint` so no override ever inlines a bare integer divisor.

## Sequencing Notes

- Fix the timing contract before adding new effect parameters or user-facing framerate controls.
- Move scheduling ownership before migrating effect internals, otherwise the intermediate behavior stays ambiguous.
- Simplify the effect timing contract around fixed-quantum tick semantics before declaring the documentation cleanup complete.
- Do not let helper signatures continue to imply milliseconds or elapsed milliseconds while consuming render count or unnamed relative timing.
- Prefer native tests that compare behavior across multiple cadences over tests that only assert one hard-coded frame count.
- Treat the historical base frame-delay seam as a legacy scheduling hint to be demoted, not as the long-term time authority.
- Prefer `_rate` parameter ids and UI titles for public timing controls, even if a transitional alias layer is needed during migration.

Recommended naming direction for this backlog:

- use `_rate` for public timing controls such as cycle, phase, travel, spawn, and comparable progression knobs,
- define each `_rate` control against the structured cadence-owned tick model rather than against wall-clock or elapsed milliseconds,
- keep helper and runtime names aligned with that public contract so the UI description and engine behavior stay coherent.

## Suggested Ticket Slices

### SRT-T1 Scheduler Ownership Cutover

- Story: convert the single-segment runtime from wall-clock due tracking to cadence-slot eligibility and scheduling hints.
- Depends on: SRT-02, SRT-03, SRT-05, SRT-06.
- DoD:
  - cadence-slot eligibility replaces wall-clock due tracking,
  - off, external, and missing-resource paths still behave correctly,
  - one segment with multiple stages shares one cadence-owned schedule.

### SRT-T2 Effect Time Context Introduction

- Story: introduce an explicit effect timing context and migrate shared timing helpers to documented relative units.
- Depends on: SRT-09, SRT-10, SRT-11.
- DoD:
  - effect code can read cadence-relative progression and render delta explicitly,
  - helper APIs stop relying on pseudo-time frame counters,
  - render count remains available only where its meaning is explicit,
  - the effect timing context is sufficient to explain `_rate` behavior consistently in the UI.

### SRT-T3 First-Party Effect Migration

- Story: move first-party effects from pseudo-time frame counters to documented relative timing semantics, starting with low-risk effects and ending with stateful overlays.
- Depends on: SRT-13, SRT-14, SRT-15.
- DoD:
  - palette-phase and travel effects honor the documented `_rate` timing contract,
  - waveform overlays preserve consistent behavior across cadence changes,
  - stateful overlays no longer derive internal timing from the legacy base frame-delay seam.

### SRT-T4 Fixed-Quantum Contract Simplification

- Story: reduce the effect-facing timing contract to the data needed under one fixed global renderer quantum and replace absolute-time wording with tick semantics.
- Depends on: SRT-17, SRT-18, SRT-19, SRT-20, SRT-21.
- DoD:
  - `EffectTimingContext` has a clearly documented lighter target shape,
  - public timing controls are described in relative ticks or tick-relative rates,
  - code-facing terminology uses tick or ticks consistently where that is the intended contract,
  - timing docs no longer describe the intended contract in absolute elapsed-time terms,
  - the follow-on renderer-enforcement slice is called out explicitly rather than mixed into this redesign.

### SRT-T5 Render/Schedule Separation

- Story: restructure `BaseEffect` so that rendering pixels and declaring a wake hint are separate virtual operations, removing the return-value coupling that produced the implicit 33-tick frame rate.
- Depends on: SRT-26, SRT-27, SRT-28, SRT-29, SRT-30, SRT-31.
- DoD:
  - `renderEffect(...)` returns `void` for all first-party effects,
  - `computeScheduleHint(...)` is the sole channel for schedule hints and defaults to `1`,
  - `defaultScheduleHintTicks_` and `DefaultScheduleHintTicks` no longer exist in `BaseEffect`,
  - `RenderSegmentState` queries `computeScheduleHint` on each stage after the pixel-write loop to compute the minimum hint,
  - skip-safe effects override `computeScheduleHint` to return a `computeRateBasedScheduleHint` value,
  - stateful effects have no `computeScheduleHint` override and receive the default of `1`,
  - native tests confirm that skip-safe effects produce identical pixel output when called every tick or at their hint stride.

### SRT-T6 Tick Model Completion And Documentation Closure

- Story: remove `CadenceQuantumMs`, introduce the unified rate-increment interpretation, migrate helpers and defaults, then lock in regression coverage and updated docs.
- Depends on: SRT-33, SRT-34, SRT-35, SRT-36, SRT-37, SRT-38, SRT-39, SRT-22, SRT-23, SRT-24, SRT-25.
- DoD:
  - `loop()` takes no timing argument; `pipelineCadenceIndex_++` is the only tick advance,
  - `CadenceQuantumMs` and `PICOLED_CADENCE_QUANTUM_MS` do not exist anywhere in the tree,
  - `computeRateIncrement(tickDelta, rate)` is the canonical rate interpretation function in `EffectsHelper`,
  - all phase helpers use the increment-per-tick model internally,
  - all `Default*Rate` constants carry calibration comments for 30-FPS cadence,
  - native regression tests cover rate-increment semantics and mixed-stage hint independence,
  - timing docs describe the implemented model with no period-model or ms-period wording.

## Phase G — Tick Model Completion, Rate Semantics Unification, And Documentation Closure

### Design Rationale

Phase E established the fixed-quantum mental model and Phase F separates rendering from scheduling. Phase G completes the work by making the tick model structurally enforced rather than assumed, and by giving all `_rate` parameters a single, unambiguous mathematical interpretation.

**Removing `CadenceQuantumMs`**

`CadenceQuantumMs = 1` currently means the pipeline divides `millis()` by 1, so `tickIndex ≈ millis()`. That is an accidental identity. The real intent is that one tick equals one pipeline invocation. The FreeRTOS render task fires at a fixed interval (≈ 30 FPS, 33.33 ms); the pipeline does not need to know that interval in milliseconds — it just needs to count calls.

Removing `CadenceQuantumMs` and the `nowMs` parameter from `loop()` makes this structural:

- `pipelineCadenceIndex_` increments by 1 on each `loop()` call.
- The FreeRTOS task owns the wall-clock period; the pipeline owns only the counter.
- Test code and the native simulator work in raw tick counts rather than in milliseconds divided by a quantum constant.

**Unified rate interpretation: increment per tick**

The existing helpers use a *period* model: `rate` is the number of ticks per full animation cycle, and phase is `(tickIndex % rate)`. This is natural for "how long should one cycle take?" thinking, but it creates an implicit inverse relationship between the numeric value and perceived speed (higher rate = slower animation), and it means phase arithmetic always bottoms out in a modulo operation.

The new model uses an *increment* interpretation: `rate` is the number of phase units advanced per single tick, and the canonical function is:

```cpp
[[nodiscard]] inline uint32_t computeRateIncrement(uint32_t tickDelta, uint32_t rate)
{
    return tickDelta * rate;
}
```

Phase position at any tick then becomes `tickIndex * rate`, exploiting natural unsigned integer wrap. The key properties:

- **Skip-safe by construction**: `tickIndex` already accounts for any skipped invocations; no residual or accumulator is needed.
- **Consistent**: every `_rate` parameter across all effects and helpers obeys the same formula.
- **Intuitive direction**: higher rate = faster animation, matching the UX expectation of a "rate" or "speed" knob.
- **Calibration**: for a U16 phase domain (0–65535), one full cycle takes `65536 / rate` ticks. At 30 FPS: `rate ≈ 2185` gives a 1-second cycle; `rate ≈ 218` gives a 10-second cycle.

**Phase helper migration**

`computeTickCyclePhaseU16`, `computeTickPalettePhaseIndex`, and `computeTickTravelBlendState` are updated to accept a `rate` (increment per tick) rather than a period. The internal computation changes from `(tickIndex % period) / period` to `(tickIndex * rate) % domain`, maintaining skip-safety and removing the modulo-before-scale pattern.

`FireHeatFieldPalette::computePhaseAdvance` already advances an accumulator by `tickDelta * phaseRate / 255`. It is brought into alignment by routing through `computeRateIncrement` and removing the bespoke scaling formula.

**Default value calibration**

All `Default*Rate` constants are updated to values calibrated for a 30-FPS tick cadence using the increment-per-tick interpretation. Old defaults that encoded millisecond cycle periods are replaced. The authoritative calibration reference is the FreeRTOS render task target period.

| Field | Owner | Old default (ms-period model) | New default (increment/tick, 30 FPS) | Notes |
|---|---|---|---|---|
| `FillEffect::DefaultPhaseRate` | `FillEffect::Settings::phaseRate` | 8415 | 218 | ≈ 10-second palette cycle |
| `ColorLoopEffect::DefaultPhaseRate` | `ColorLoopEffect::Settings::phaseRate` | 8415 | 218 | same |
| `IntensityInSpaceOverlay::DefaultPhaseRate` | `IntensityInSpaceOverlay::Settings::phaseRate` | 8415 | 218 | same |
| `IntensityInTimeOverlay::DefaultCycleRate` | `IntensityInTimeOverlay::Settings::cycleRate` | 8415 | 218 | same |
| `FlickerOverlay::DefaultCycleRate` | `FlickerOverlay::Settings::cycleRate` | 900 | 2185 | ≈ 1-second flicker cycle |
| `WaveformEngine::Settings::cycleRate` | inline struct default | 1000 | 2185 | ≈ 1-second waveform cycle |
| `SparkleOverlay::DefaultSpawnRate` | `SparkleOverlay::Settings::spawnRate` | 120 | 7 | ≈ 7 spawns per tick (~210/sec at 30 FPS) |
| `WipeTravelEffect::Settings::travelRate` | no constant | 1000 | 2185 | ≈ 1-second travel duration |

`Fire::DefaultPhaseRate` (uint8_t, `FireHeatFieldPalette`) keeps its existing domain but its advance formula is unified through `computeRateIncrement`.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-33 | done | Remove `PICOLED_CADENCE_QUANTUM_MS` macro, `CadenceQuantumMs` constant, and `nowMs` parameter from `RenderPipeline::loop()` | SRT-21, SRT-32 | `loop()` takes no timing argument; `pipelineCadenceIndex_` increments by 1 per call; macro and constant are removed from `RenderPipeline.h`; `.cpp` no longer contains any division by a quantum |
| SRT-34 | done | Update the FreeRTOS render task and all `loop()` call sites to not pass `millis()` or any wall-clock value | SRT-33 | `Tasks.cpp` render task calls `pipeline.loop()` with no argument; all other call sites (native entry points, tests) updated accordingly |
| SRT-35 | done | Update `NativeRenderSimulator` to drive the pipeline with tick counts instead of wall-clock milliseconds | SRT-33, SRT-34 | Simulator accepts `durationTicks` (or derives a tick count from a `fps + durationMs` pair for human-readable test configs); no `cadenceQuantumMs` division or multiplication remains in the simulate loop |
| SRT-36 | done | Add `EffectsHelper::computeRateIncrement(uint32_t tickDelta, uint32_t rate)` as the canonical rate interpretation function | SRT-33 | A free function in `EffectsHelper` returns `tickDelta * rate`; code comment states the contract: rate = phase units advanced per single tick; this is the only place the formula lives |
| SRT-37 | done | Migrate `computeTickCyclePhaseU16`, `computeTickPalettePhaseIndex`, and `computeTickTravelBlendState` to the increment-per-tick semantics | SRT-36 | Helpers compute position as `(tickIndex * rate) % domain` rather than `(tickIndex % period) / period`; callers that passed a period now pass a rate; period-based overloads are removed or marked deprecated |
| SRT-38 | done | Migrate `FireHeatFieldPalette::computePhaseAdvance` to use `computeRateIncrement` | SRT-36 | The bespoke `1U + (updateTicks * phaseRate / 255U)` formula is replaced by a call through `computeRateIncrement`; the uint8 phaseRate domain is preserved |
| SRT-39 | done | Update all `Default*Rate` constants and inline defaults to values calibrated for the 30-FPS increment-per-tick model | SRT-37, SRT-38 | Every `DefaultPhaseRate`, `DefaultCycleRate`, `DefaultSpawnRate`, and inline rate default carries a comment stating the target cycle duration in ticks and wall-clock equivalent at 30 FPS; old ms-period values are gone |
| SRT-22 | done | Add native tests proving relative timing controls behave consistently under the tick-increment model after the helpers are migrated | SRT-37, SRT-38, SRT-39 | Tests verify that equivalent `_rate` settings produce the intended phase progression in ticks without relying on ms-period semantics or `CadenceQuantumMs` |
| SRT-23 | todo | Add native tests for mixed stage schedule hints sharing one animation clock | SRT-27, SRT-37 | A slower stage and a faster stage coexist without diverging their shared cadence-tick time base; hint-stride independence is verified against the new rate-increment helpers |
| SRT-24 | done | Update render timing docs and `single-segment-render-timing-contract.md` to describe the tick-increment rate model and the absence of `CadenceQuantumMs` | SRT-33, SRT-39, SRT-22, SRT-23 | The contract doc and relevant usage docs describe: one tick = one pipeline invocation; rate = phase units per tick; calibration table is present; no ms-period or `CadenceQuantumMs` wording survives |
| SRT-25 | done | Re-audit remaining render tests, helpers, and code comments for hidden ms-period or render-count-as-time assumptions | SRT-22, SRT-23, SRT-37, SRT-38 | No in-tree tests, helpers, code comments, or timing docs still rely on period-model semantics, `CadenceQuantumMs`-based arithmetic, or pseudo-time contracts unless explicitly marked as deferred |

Phase G notes:

- SRT-33 through SRT-35 (pipeline and simulator changes) must land as a set — stranded intermediate states where `loop()` has no `nowMs` but the simulator still divides by `CadenceQuantumMs` are not valid build states.
- SRT-36 introduces the formula; SRT-37 and SRT-38 are the only two consumers of `computeRateIncrement` at this stage. Do not generalise `computeRateIncrement` further than `tickDelta * rate` without a concrete caller driving it.
- SRT-39 (default recalibration) should be a dedicated commit so the default value changes are reviewable in isolation from the helper math changes.
- The `NativeRenderSimulator` `durationTicks` vs. `durationMs + fps` question (SRT-35) should be resolved before merging SRT-35: prefer whichever form makes existing `.json` test fixtures easiest to reason about.
- Regression tests (SRT-22, SRT-23) are intentionally after SRT-37–39 so they are written against the final rate-increment API, not the period-based helpers.
- Test files that currently use `100U / RenderPipeline::CadenceQuantumMs` or similar arithmetic must be updated as part of SRT-34/SRT-35 so they remain semantically correct in raw tick terms.

## Completion Gate

This backlog is complete when all of the following are true:

- the single-segment pipeline has one authoritative cadence owner,
- `loop()` takes no timing argument and `pipelineCadenceIndex_` is incremented by 1 on each call — one tick equals one pipeline invocation,
- `CadenceQuantumMs` and `PICOLED_CADENCE_QUANTUM_MS` do not exist anywhere in the tree,
- effect-returned delays act only as scheduling hints,
- `computeRateIncrement(tickDelta, rate)` is the canonical interpretation of all `_rate` values — rate means phase units advanced per single tick,
- all phase, cycle, travel, and spawn helpers use the increment-per-tick model internally,
- all `Default*Rate` constants carry calibration comments stating the target cycle duration and wall-clock equivalent at 30 FPS,
- effect timing controls use clearly named and documented tick-relative `_rate` units,
- skipping renders for efficiency does not distort the configured relative animation behavior,
- multiple stages on one segment share one time basis,
- `EffectTimingContext` no longer carries redundant absolute-time fields for the effect-facing contract,
- no first-party effect or timing doc still depends on the old render-count-as-time, ms-period, or absolute-elapsed-time contract,
- `renderEffect(...)` returns `void` and carries no scheduling responsibility,
- schedule hints are communicated through a dedicated `computeScheduleHint(...)` virtual that defaults to `1`,
- skip-safe effects override `computeScheduleHint` with a rate-derived value,
- stateful effects that require every-tick rendering carry no `computeScheduleHint` override.
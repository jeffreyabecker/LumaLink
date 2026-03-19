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
- a future-facing assumption of one fixed global renderer `CadenceQuantumMs`,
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

## Phase F - Regression Coverage And Documentation Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-22 | todo | Add native tests proving relative timing controls behave consistently under the fixed-quantum tick contract | SRT-13, SRT-14, SRT-15, SRT-18 | Equivalent relative timing settings produce the intended tick-relative behavior without relying on absolute elapsed-time semantics |
| SRT-23 | todo | Add native tests for mixed stage update hints on one shared animation clock | SRT-08, SRT-13, SRT-15, SRT-17 | A slower stage and a faster stage can coexist without diverging their shared cadence-tick time base |
| SRT-24 | todo | Update render timing docs to describe the implemented single-segment timing model after the fixed-quantum redesign | SRT-20, SRT-22, SRT-23 | The relevant usage docs describe cadence ownership and tick-relative timing semantics as actually implemented |
| SRT-25 | todo | Re-audit remaining render tests, helpers, and code comments for hidden absolute-time or render-count-as-time assumptions | SRT-16, SRT-18, SRT-19, SRT-22, SRT-23 | No in-tree tests, helpers, code comments, or timing docs still rely on absolute-time or pseudo-time contracts unless they are explicitly marked as deferred follow-on work |

Phase F note:

- Earlier follow-on work already landed useful cadence-invariant and shared-clock coverage, but this phase should revalidate that coverage against the lighter fixed-quantum contract.
- Documentation cleanup is intentionally last so the docs reflect the post-redesign timing model instead of the heavier intermediate one.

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

### SRT-T5 Regression And Documentation Closure

- Story: revalidate tests and docs after the fixed-quantum redesign so the final backlog state reflects the lighter contract rather than the intermediate one.
- Depends on: SRT-22, SRT-23, SRT-24, SRT-25.
- DoD:
  - cadence-invariant and mixed-stage coverage match the tick-relative contract,
  - docs describe the implemented model in the same units used by helpers and parameters,
  - remaining absolute-time or cadence-interval wording is either removed or explicitly marked as historical.

## Completion Gate

This backlog is complete when all of the following are true:

- the single-segment pipeline has one authoritative cadence owner,
- the effect timing contract assumes one fixed global renderer `CadenceQuantumMs`,
- effect-returned delays act only as scheduling hints,
- effect timing controls use clearly named and documented tick-relative `_rate` units,
- skipping renders for efficiency does not distort the configured relative animation behavior,
- multiple stages on one segment share one time basis,
- `EffectTimingContext` no longer carries redundant absolute-time fields for the effect-facing contract,
- no first-party effect or timing doc still depends on the old render-count-as-time or absolute-elapsed-time contract.
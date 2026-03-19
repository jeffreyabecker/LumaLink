# PicoLED Single-Segment Render Timing Backlog

Purpose: make render cadence the authoritative scheduler for a single-segment effect pipeline, while moving effect timing controls away from external wall-clock requirements and into clearly named, documented relative timing units with `_rate` as the preferred user-facing naming pattern.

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
- effect timing controls that should no longer promise wall-clock millisecond behavior,
- migration to relative timing semantics without reopening the full Core 1 lifecycle redesign,
- a structured rendering pipeline that can describe `_rate` controls clearly in the UI.

This backlog does not replace the larger lifecycle backlog. It establishes the smaller timing contract that should be true before the wider lifecycle work expands around it.

## Current Audit Summary

The current render timing model mixes scheduler ownership and animation ownership in ways that are acceptable for a minimal prototype but incorrect for a staged renderer:

- the historical runtime used wall-clock `nextFrameDueAtMs` scheduling; the first cutover slice has now replaced that field with `nextEligibleFrameIndex`, but the pipeline still needs a structured cadence index rather than reusing the caller-supplied loop value directly.
- `BaseEffect` exposes `defaultFrameDelayMs` and returns a next-frame delay that is currently treated as the segment's real scheduler clock.
- time-based helpers such as `computeCyclePhaseU16(...)`, `computePalettePhaseIndex(...)`, and `computeTravelBlendState(...)` accept a value named `frameNumber`, but in practice they are often being fed a render count without a clearly documented relative-unit contract.
- `RenderSegmentState` currently derives `frameNumber` from `renderedFrames`, which means effect settings such as `phaseTimeMs`, `cycleTimeMs`, and `travelTimeMs` neither correspond to real elapsed time nor to a clearly named relative timing model.
- stateful effects such as `FlickerOverlay` also derive internal step sizing and residual-time progression from `defaultFrameDelayMs`, so their internal animation model is coupled to per-effect frame-delay assumptions.
- render-pipeline coverage now includes direct assertions for eligibility-index scheduling, but effect and helper coverage still largely reflects the older render-count timing model.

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

## Target Outcome

The completed timing model should have these properties:

- the pipeline owns one authoritative cadence for segment rendering,
- effect-returned delays remain scheduling hints rather than independent clocks,
- effect timing controls use clearly named relative units rather than external millisecond promises, with `_rate` as the preferred public naming pattern,
- skipped segment renders preserve the intended relative animation progression for the configured cadence model,
- multiple effect stages on one segment share the same cadence-owned relative time basis,
- deterministic integer counters may still exist for seeding or diagnostics, but they are no longer confused with either wall-clock time or undocumented relative timing.

## Scope Summary

In scope:

- single-segment cadence ownership,
- segment-local eligibility scheduling based on cadence quanta,
- effect timing context for cadence-relative progression and render delta,
- migration of render helpers away from pseudo-time frame counters and ambiguous millisecond naming,
- updates to first-party effects whose timing currently depends on render count or `defaultFrameDelayMs`,
- parameter naming and documentation for relative timing controls, especially `_rate` fields and titles,
- native tests that lock in the new time contract.

Out of scope:

- full Core 1 slot telemetry and overrun policy,
- per-output dirty tracking redesign,
- multicore scheduling orchestration,
- new UI or adapter control surfaces,
- new effect families.

## Design Direction

- `RenderPipeline` owns cadence.
- `RenderSegmentState` owns only segment-local eligibility and cadence-relative progression state.
- effect instances do not own wall-clock scheduling.
- effect-returned delays are translated into cadence quanta by the scheduler.
- effect timing controls should prefer clearly named `_rate` parameters or explicitly documented legacy names during migration.
- effect logic should consume documented relative timing inputs rather than silently interpreting render count as either milliseconds or an unnamed phase domain.
- render count remains valid for deterministic sequencing, hashing, or diagnostics only when those uses are explicit.

## Non-Goals

- Do not give each effect its own independent timer.
- Do not preserve the current behavior where `frameNumber` silently stands in for milliseconds or any other undocumented relative time domain.
- Do not combine this work with the full render-loop lifecycle cutover.
- Do not add user-facing framerate configuration until the internal timing contract is coherent.
- Do not widen control-plane contracts unless test or diagnostics coverage strictly requires it.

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
| SRT-15 | done | Migrate stateful effects that currently derive internal steps from `defaultFrameDelayMs` | SRT-10 | Effects such as `FlickerOverlay` advance internal state from explicit cadence-relative delta rather than assumed per-effect frame delay |
| SRT-16 | done | Remove obsolete helper logic and parameter naming that preserve the old pseudo-time behavior | SRT-13, SRT-14, SRT-15 | The new timing path no longer keeps compatibility shims that silently reinterpret frame count as milliseconds or retain misleading `*_time_ms` naming without documentation |

Implementation note:

- Do the low-risk effects first so the timing context stabilizes before stateful effect migration.

## Phase E - Regression Coverage And Documentation Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRT-17 | done | Add native tests proving relative timing controls behave consistently across different cadences | SRT-13, SRT-14, SRT-15 | Equivalent relative timing settings produce the intended cadence-relative behavior at different pipeline cadences |
| SRT-18 | done | Add native tests for mixed stage update hints on one shared animation clock | SRT-08, SRT-13, SRT-15 | A slower stage and a faster stage can coexist without diverging their time base |
| SRT-19 | done | Update render timing docs to describe the implemented single-segment timing model | SRT-12, SRT-17, SRT-18 | The relevant usage docs describe cadence ownership and elapsed-time semantics as actually implemented |
| SRT-20 | done | Audit remaining render tests and helpers for hidden render-count-as-time assumptions | SRT-16, SRT-17, SRT-18 | No in-tree tests still rely on the old pseudo-time contract unless they are explicitly marked as deferred follow-on work |

Phase E note:

- Native render coverage now includes cadence-invariant checks for phase, cycle, travel, spawn, and stateful envelope timing.
- Mixed-stage render tests now assert that all stages on one segment share a single cadence-owned timing context.
- Shared helper timing and remaining first-party effects were audited to remove hidden render-count-as-time behavior.
- `SparkleOverlay` now treats `spawn_rate == 0` as an explicit disabled signal instead of a render-sequence timing path.

## Sequencing Notes

- Fix the timing contract before adding new effect parameters or user-facing framerate controls.
- Move scheduling ownership before migrating effect internals, otherwise the intermediate behavior stays ambiguous.
- Do not let helper signatures continue to imply milliseconds while consuming render count or unnamed relative timing.
- Prefer native tests that compare behavior across multiple cadences over tests that only assert one hard-coded frame count.
- Treat `defaultFrameDelayMs` as a legacy scheduling hint seam to be demoted, not as the long-term time authority.
- Prefer `_rate` parameter ids and UI titles for public timing controls, even if a transitional alias layer is needed during migration.

Recommended naming direction for this backlog:

- use `_rate` for public timing controls such as cycle, phase, travel, spawn, and comparable progression knobs,
- define each `_rate` control against the structured cadence-owned render model rather than against wall-clock milliseconds,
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
  - stateful overlays no longer derive internal timing from `defaultFrameDelayMs`.

## Completion Gate

This backlog is complete when all of the following are true:

- the single-segment pipeline has one authoritative cadence owner,
- effect-returned delays act only as scheduling hints,
- effect timing controls use clearly named and documented `_rate` units,
- skipping renders for efficiency does not distort the configured relative animation behavior,
- multiple stages on one segment share one time basis,
- no first-party effect still depends on the old render-count-as-time contract.
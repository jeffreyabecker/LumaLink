# Fixed-Point Rate Model Backlog

Purpose: define and sequence the work needed to add fixed-point rate math for shared render timing controls so sub-1 nonzero rates are representable, while preserving the existing 16-bit phase domain, keeping configured state backward-compatible, and avoiding ad hoc per-effect timing hacks.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: fully implemented and tested (phases 1–5 done; phase 6 deferred).

The repo now has the core seams needed to implement this cleanly:

- shared rate-driven timing helpers already exist in `src/render/EffectsHelper.h`
- time-varying effects already route `scroll_rate`, `drift_rate`, `cycle_rate`, `travel_rate`, `churn_rate`, and related controls through those shared helpers rather than each effect inventing its own clock math
- effect parameter transport and persistence already support both integer and float values through the shared `EffectParameterValue` variant
- fixed-point phase output is already effectively bounded to the existing 16-bit cycle domain used by waveform, palette-phase, and travel-phase helpers
- current public rate descriptors in `effects.core` still expose integer-only controls, so there is no canonical way to express a sub-1 nonzero rate today

What is not implemented yet:

- no shared fixed-point rate representation exists for render timing
- no canonical parsing or normalization rule exists for legacy integer rates versus future fractional rates
- schedule-hint math still assumes whole-unit rates
- docs still describe the current rate interpretation without a sanctioned fractional extension

## Design Intent

This backlog captures the intended implementation direction for rate controls:

- keep the animation phase domain in the existing 16-bit wrap space
- add fixed-point precision to the rate input, not a second timing model
- centralize the change in shared helper math so effect families remain behaviorally aligned
- preserve the current configured-state and contract seams by treating fixed-point as an internal representation detail where possible
- allow sub-1 nonzero motion without forcing every effect to invent local divisors or custom low-end heuristics

The target model is:

- effects continue to expose canonical parameters such as `scroll_rate`, `drift_rate`, `cycle_rate`, `travel_rate`, and `churn_rate`
- shared parsing converts those values into one canonical fixed-point rate representation
- shared timing helpers consume that fixed-point representation when computing phase advance and schedule hints
- legacy integer values continue to map to the same effective whole-number rates they represent today

## Scope

- Shared render timing helpers for rate parsing and phase advance
- Canonical representation of fractional rates for time-varying effect controls
- Metadata and control-surface adjustments needed to express sub-1 rates
- Backward-compatibility rules for persisted render state and control payloads
- Native tests proving deterministic behavior at fractional and integer rates
- Documentation updates that explain the new rate interpretation clearly

## Non-Goals

- Do not redesign the render loop around wall-clock timers as part of this backlog
- Do not move effect families onto per-effect bespoke timing math
- Do not use per-effect fudge factors or hidden low-end divisors as the primary solution
- Do not break existing persisted integer rate values
- Do not introduce a new public parameter vocabulary when the existing canonical rate ids already fit

## Architectural Rules

- Treat fixed-point rate precision as a shared render-domain concern owned by `EffectsHelper`, not by individual effects.
- Keep the final phase domain in the current 16-bit wrap model used by palette and waveform helpers.
- Prefer wider storage for fixed-point rate values if needed; do not force the full public range into a too-small literal 16-bit fixed-point format if that would sacrifice either top-end range or useful fractional precision.
- Parse legacy integer inputs and newer fractional inputs through one canonical normalization path.
- Update schedule-hint computation together with phase-advance math so fractional rates do not wake effects unnecessarily often.
- Keep configured render state and effect parameter transport backward-compatible; migration should be interpretive rather than destructive.

## Work Phases

## Phase 1 - Canonical Rate Representation

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RATE-01 | done | Define the canonical fixed-point rate representation used by shared timing helpers | A1, A2 | none | The backlog and supporting docs state the chosen fixed-point storage shape, fractional precision, valid range, and why it is preferred over a literal 16-bit-only encoding |
| RATE-02 | done | Define normalization rules for integer, float, zero, and sub-1 rate inputs | A1, A2 | RATE-01 | Shared rules exist for how control values map into canonical fixed-point rates, including exact handling of `0`, `1`, legacy integers, and fractional values |
| RATE-03 | done | Define whether all canonical rate ids share one representation or whether `churn_rate` needs explicit exception rules | A1, A4 | RATE-01, RATE-02 | The design clearly states which rate families use the shared model unchanged and any justified exclusions are documented |

## Phase 2 - Shared Helper Refactor

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RATE-04 | done | Add shared fixed-point rate helpers to `EffectsHelper` for parsing, scaling, and phase advance | A4 | RATE-01, RATE-02 | `EffectsHelper` owns the canonical conversion and fixed-point arithmetic utilities needed by palette, waveform, and travel timing helpers |
| RATE-05 | done | Update palette-phase, cycle-phase, and travel-phase helpers to consume canonical fixed-point rates | A4 | RATE-04 | Existing phase-driven helpers can produce deterministic motion for integer and fractional rates without per-effect special cases |
| RATE-06 | done | Update schedule-hint computation to use the fixed-point rate interpretation | A4, A5 | RATE-04 | Skip-safe effects schedule sensibly at fractional rates and shared hint math remains deterministic |

## Phase 3 - Parameter And Contract Surface

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RATE-07 | done | Audit public effect parameter descriptors that currently expose integer-only rate controls | A2, A6 | RATE-02 | The backlog identifies every shipped rate parameter whose metadata must change or remain intentionally integer-only |
| RATE-08 | done | Define the canonical public control shape for fractional-capable rate parameters | A2, A6 | RATE-07 | The design states whether those controls become float-valued metadata, what min or max values apply, and how UI clients should interpret them |
| RATE-09 | done | Preserve backward-compatible parsing for persisted render-state and control payloads that still send integer rates | A2, A6 | RATE-02, RATE-08 | Existing integer payloads remain valid while new fractional payloads are accepted under the same parameter ids |

## Phase 4 - Effect Adoption

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RATE-10 | done | Refactor baseline phase-driven source effects to use the canonical fixed-point rate path | A4 | RATE-05, RATE-08 | `FillEffect`, `ColorLoopEffect`, and other palette-phase effects consume the shared fixed-point rate math only through helper seams |
| RATE-11 | done | Refactor waveform and travel overlays to use the same canonical fixed-point rate path | A4 | RATE-05, RATE-08 | Time and travel overlays use the same shared representation as source effects and preserve deterministic phase behavior |
| RATE-12 | done | Audit non-phase timing users such as sparkle or fire-local helpers for compatibility with the shared model | A4 | RATE-03, RATE-05 | Any remaining rate-driven helpers either adopt the shared fixed-point path or document a justified separate interpretation |

## Phase 5 - Tests And Validation

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RATE-13 | done | Add native tests covering sub-1 phase progression for fill and color-loop behavior | A9 | RATE-10 | Native tests prove that fractional `scroll_rate` values advance visibly slower than `1` while remaining nonzero and deterministic |
| RATE-14 | done | Add native tests covering schedule-hint behavior for fractional cycle and travel rates | A5, A9 | RATE-06, RATE-11 | The scheduler does not render every cadence slot when fractional rates would make repeated frames identical |
| RATE-15 | done | Add parsing and persistence tests for mixed integer and float rate payloads | A2, A9 | RATE-09 | Persisted and transported render-state values round-trip correctly for both legacy integer and new fractional rate inputs |

## Phase 6 - Documentation And Follow-On Timing Work

| ID | Status | Task | Source | Depends On | Definition of Done |
|---|---|---|---|---|---|
| RATE-16 | deferred | Update rate semantics in effect and render-loop documentation to describe the fixed-point extension clearly | A5, A6 | RATE-13, RATE-14 | The canonical docs explain the 16-bit phase domain, the fixed-point rate representation, and the user-visible meaning of fractional rates |
| RATE-17 | deferred | Document remaining limits caused by tying rate advance to cadence ticks rather than true wall-clock duration | A5 | RATE-16 | The docs call out that fixed-point rates improve low-end precision but do not by themselves solve cadence-coupling concerns |
| RATE-18 | deferred | Define exit criteria for any future follow-on backlog that decouples logical cadence from raw loop iteration | A5 | RATE-17 | This backlog ends with explicit handoff criteria instead of silently implying that fixed-point rates solve the entire time model |

## Sequencing Notes

- Start by freezing the canonical representation and normalization rules before editing any effect metadata.
- Change schedule-hint math in the same implementation window as phase-advance math so fractional-rate support does not create accidental hot-loop churn.
- Keep the public parameter ids stable; any migration should happen in value interpretation, not naming.
- Prefer small, shared helper changes over wide per-effect edits wherever the existing helpers already own the behavior.
- Treat render-loop cadence coupling as a documented follow-on concern, not as a reason to block the fixed-point rate improvement.

## Source References

- [../../usage/render-loop-lifecycle.md](../../usage/render-loop-lifecycle.md)
- [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md)
- [../../vision-plan/06-rendering-and-effects.md](../../vision-plan/06-rendering-and-effects.md)
- [003-effects-implementation-backlog.md](003-effects-implementation-backlog.md)
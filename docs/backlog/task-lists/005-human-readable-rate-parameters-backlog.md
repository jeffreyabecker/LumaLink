# Human-Readable Rate Parameters And Fixed-Point Precision Upgrade Backlog

Purpose: migrate user-facing rate controls from raw internal values to seconds-per-cycle inputs, complete the Q10 timing-precision transition, and finish the follow-through in effect applicators, descriptors, tests, and docs.

Status legend:
- `todo`: not started
- `doing`: active or partially landed
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Implementation Status

Current status: Phases A through C are complete. Remaining work is now concentrated in runtime validation, compatibility decisions, and cleanup documentation.

Implemented baseline:

- `rendering_rate_t` is now a wrapped `FixedQ` type rather than a bare integer alias.
- Shared timing helpers run at Q10 precision through the generic `rateFromRawValue(...)`, `rateFromWholeUnits(...)`, `rateFromFloatUnits(...)`, and `rateMagnitude(...)` API in `src/render/effects/FixedPoint.h`.
- Duration-based parsing and applicator seams are in place through `readCycleDurationValue(...)` and `addCycleDurationValue(...)`.
- The migrated effects and overlays now consume duration-based inputs and ship duration-oriented descriptor defaults and ranges.
- `pio test -e native_tests` currently passes with the legacy consolidated rate-math suite still disabled.

Remaining gaps:

- `src/render/effects/ApplySettings.h` still exposes `readRateValue(...)`, and `src/render/effects/DynamicSettingsApplicator.h` still exposes `addRateValue(...)`, so the raw-rate compatibility seam still exists.
- `test/test_native/test_a4_rate_fixed_point.cpp` and its disabled registration in `test/test_native/test_main.cpp` still represent the pre-migration test model and need a full rewrite rather than incremental patching.
- The repo still lacks an explicit decision on whether raw-rate callers remain supported for persisted configs and external control surfaces, or whether they should be rejected and migrated.
- The remaining timing-doc cleanup should describe the current Q10 plus duration model as canonical rather than preserving the migration narrative.

## Target Behavior

- User-facing rate parameters accept seconds per cycle as `float` values.
- Internal timing remains fixed-point, but the shared helper precision is Q10.
- Wire ids such as `scroll_rate`, `cycle_rate`, and `travel_rate` remain stable to avoid unnecessary control-surface churn.
- Effect descriptors expose duration-oriented labels, defaults, ranges, and units.
- The old raw-rate helper surface is removed once no callers remain.

### Core Conversion

The intended conversion remains:

```text
ticks_per_second = 1000 / context.millisecondsPerTick
rate = 65536 / (desired_seconds * ticks_per_second)
rateQ = round(rate * QScale)
```

Zero or non-positive duration means a frozen animation.

### Target Parameter Ranges

| Parameter | Effect(s) | Default (sec) | Min (sec) | Max (sec) | Notes |
|---|---|---|---|---|---|
| `scroll_rate` | FillEffect | 10.0 | 0.5 | 120.0 | Ambient palette scroll |
| `scroll_rate` | ColorLoopEffect | 6.0 | 0.5 | 60.0 | Full-field hue rotation |
| `travel_rate` | WipeTravelEffect | 2.0 | 0.25 | 30.0 | Seam sweep across segment |
| `cycle_rate` | IntensityInTimeOverlay | 4.0 | 0.25 | 60.0 | Breathing / pulse |
| `drift_rate` | IntensityInSpaceOverlay | 8.0 | 0.5 | 120.0 | Spatial waveform drift |
| `cycle_rate` | FlickerOverlay | 1.0 | 0.1 | 10.0 | Flicker envelope cycle |
| `churn_rate` | SparkleOverlay | 0.15 | 0.02 | 5.0 | Sparkle bucket turnover |

## Scope

- Duration-based parsing and parameter application for effect and overlay rate controls
- Q10 precision follow-through across shared timing helpers
- Descriptor naming, defaults, and ranges for migrated rate parameters
- Native test updates required to validate the migrated model
- Documentation cleanup for the new timing model and removal of stale Q5 references

## Non-Goals

- Do not change the fixed global tick system.
- Do not change the `uint16_t` phase output domain.
- Do not rename stable wire ids such as `scroll_rate` or `cycle_rate` unless a separate compatibility plan is approved.
- Do not fold fire-module timing work into this backlog unless those controls are explicitly migrated to the shared duration model.
- Do not treat temporary test disablement as completion of the test migration.

## Remaining Work Snapshot

- Compatibility seam: the only remaining production entry points for raw-rate input are `readRateValue(...)` and `addRateValue(...)`. Everything else in the shared helper layer has already moved to the generic fixed-point API.
- Validation seam: the disabled `test_a4_rate_fixed_point` suite should be treated as a rewrite task, not a re-enable task. Its current assertions encode the old model too deeply to salvage as-is.
- Test coverage seam: the adjacent helper and effect tests now compile against the new fixed-point API, so the next test pass should focus on restoring missing coverage rather than continuing broad mechanical renames.
- Documentation seam: follow-on docs should explain the current model directly: duration-based user input, Q10 internal storage, generic helper API, and explicit compatibility behavior.

## Recommended Execution Order

1. Decide the compatibility story for raw-rate callers and persistence.
2. Rewrite `test_a4_rate_fixed_point.cpp` to assert the chosen compatibility contract and current helper math.
3. Re-enable the consolidated suite in `test/test_native/test_main.cpp`.
4. Update code-facing docs so they describe the chosen contract as implemented behavior rather than transition context.

## Backlog Phases

## Phase A - Core Timing Representation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HRR-01 | done | Introduce a real `FixedQ` value type for `rendering_rate_t` | none | `rendering_rate_t` is no longer a bare `int32_t`, construction and decomposition are type-safe, and the shared helper API no longer depends on ad hoc raw-value conventions |
| HRR-02 | done | Upgrade shared timing precision from Q5 to Q10 | none | `src/render/effects/FixedPoint.h` uses 10 fractional bits and all shared helper math runs at the higher precision |
| HRR-03 | done | Remove or replace the old Q5-named helper surface after migration | HRR-01, HRR-06 | `FixedPoint.h` no longer exposes `rateToQ5`, `floatToRateQ5`, `rateQ5Magnitude`, `RateQ5Scale`, or `RateQ5FractionalBits` as the primary public API, and lingering runtime call sites such as `WaveformEngine.h` and `FlickerOverlay.h` no longer depend on those names |

## Phase B - Duration-Based Parsing And Applicator Seams

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HRR-04 | done | Add `readCycleDurationValue` to parse seconds-per-cycle input | HRR-02 | `ApplySettings.h` can convert `int32_t` or `float` duration input into the internal fixed-point rate and treats non-positive values as frozen |
| HRR-05 | done | Add `addCycleDurationValue` to `ParameterApplicatorBuilder` | HRR-04 | The dynamic settings applicator has a builder entry point that wires duration parsing the same way `addRateValue` wires raw-rate parsing |
| HRR-06 | done | Switch effect and overlay implementations from `addRateValue` to `addCycleDurationValue` | HRR-04, HRR-05 | Fill, ColorLoop, WipeTravel, IntensityInTime, IntensityInSpace, Flicker, and Sparkle all consume duration-based values through `addCycleDurationValue` rather than the legacy raw-rate parser |

## Phase C - Descriptor And Default Migration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HRR-07 | done | Update descriptor labels, units, and initial values to reflect seconds-per-cycle input | HRR-06 | Effects-core descriptors present duration-oriented labels and units, and the defaults reflect seconds rather than legacy raw-rate numbers |
| HRR-08 | done | Tighten descriptor min/max ranges to the intended perceptual bands | HRR-07 | The descriptor ranges in `EffectsCoreModule.cpp` match the backlog's target duration table rather than broad legacy numeric ranges |
| HRR-09 | done | Replace legacy raw-rate default constants in effect settings with duration-oriented defaults and migrated application flow | HRR-06 | Effect settings no longer initialize rates with `Default*Rate * RateQ5Scale`, and the runtime defaults clearly represent duration intent |

## Phase D - Schedule Hint And Runtime Validation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HRR-10 | todo | Re-derive and validate `DefaultScheduleHintDensity` under the new duration/Q10 model | HRR-06, HRR-09 | Schedule hints remain sensible for the intended default durations, and the density constant plus helper comments are updated to the new timing model |
| HRR-11 | todo | Rewrite the legacy rate-math suite for the current fixed-point and duration contract, then re-enable it | HRR-02, HRR-04, HRR-06 | `test/test_native/test_a4_rate_fixed_point.cpp` asserts the current helper API and chosen compatibility behavior, the temporary suite-disable in `test/test_native/test_main.cpp` is removed, and `pio test -e native_tests` passes with the suite re-enabled |
| HRR-12 | done | Update adjacent native tests that still construct or assert raw-rate values directly | HRR-06 | Fill, overlay, palette-sampling, render-pipeline, and waveform tests use the migrated timing model consistently, and no non-legacy suite depends on direct `rateToQ5(...)` setup helpers |

## Phase E - Documentation And Compatibility Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HRR-13 | todo | Update timing-related docs and code comments so they describe the implemented model directly | HRR-02, HRR-06 | `12-effects-implementation-reference.md`, `single-segment-render-timing-contract.md`, and related comments describe Q10 fixed-point storage, duration-based user input, and the generic helper API without migration-era Q5 wording |
| HRR-14 | todo | Document or implement the compatibility path for persisted configs and external callers that still send raw rate values | HRR-06, HRR-07 | The repo has one explicit compatibility story for stored presets and callers that previously treated these parameters as raw internal rate numbers, including whether `readRateValue(...)` and `addRateValue(...)` remain as compatibility shims or are fully retired |

## Verified Progress

- `src/render/effects/FixedPoint.h` has already switched the shared timing precision to 10 fractional bits.
- `src/render/effects/FixedQ.h` now provides the wrapped fixed-point representation used by `rendering_rate_t`.
- `src/render/effects/ApplySettings.h` contains `readCycleDurationValue`.
- `src/render/effects/DynamicSettingsApplicator.h` contains `addCycleDurationValue`.
- `src/modules/effects_core/EffectsCoreModule.cpp` now exposes duration-oriented labels, defaults, and target ranges for the migrated descriptors.
- `test/test_native/test_main.cpp` currently disables the legacy consolidated `test_a4_rate_fixed_point` suite so `native_tests` can pass while the suite rewrite remains open.
- The adjacent helper, waveform, fill, overlay, and render-pipeline tests have already been updated to the new fixed-point API.
- `pio test -e native_tests` currently passes with the legacy `rate_fixed_point` suite disabled.

## Exit Criteria

This backlog is complete when:

- all rate-bearing effects and overlays use duration-based parameter application
- the raw-rate compatibility seam is either explicitly retained and documented or fully retired
- descriptors use the intended duration defaults and perceptual ranges
- the legacy `rate_fixed_point` suite is replaced with migrated coverage and re-enabled
- timing docs and comments describe the implemented Q10 plus duration model as canonical

# Header Implementation Extraction Backlog

Purpose: reduce avoidable header parse cost and keep public header surfaces focused on declarations by moving non-template, non-`constexpr`, non-trivial in-header implementations into `.cpp` files where that separation improves build hygiene without fighting the design.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on another change
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/01-project-structure.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/vision-plan/09-build-system.md`
- `docs/usage/app-state-ownership.md`

## Scope Rules

- Prefer moving implementation out of headers when the code is non-trivial, not performance-critical by design, and does not require template or `constexpr` header visibility.
- Do not move template-heavy seams, `requires`-based utilities, or compile-time lookup-table generation into `.cpp` files unless the design is first changed to reduce template exposure.
- Do not churn tiny obvious accessors or one-line delegating wrappers just for stylistic consistency.
- When extracting implementation, also narrow header includes where practical and move heavyweight dependency includes into the new `.cpp` file.
- Keep public behavior unchanged; this backlog is about code placement and compile-surface cleanup, not feature work.

## Sweep Summary

### High-confidence extraction candidates

These headers currently carry enough runtime logic that the separation win is clear.

- `modules/fire/firmware/FireHeatFieldPalette.h`
  - Contains the full heat-field palette algorithm inline: settings parsing, phase advancement, cooling passes, convection and drift passes, hotspot color generation, and stop rebuilding.
  - This is the strongest extraction candidate in the repo because it is large, stateful, non-template logic in a public header.

- `modules/effects_core/firmware/effects/FlickerOverlay.h`
  - Contains a substantial render implementation plus envelope-state allocation, retargeting, stepping, interpolation, and blend helpers.
  - The stateful runtime logic is large enough to justify a `.cpp`, even if some tiny math helpers remain inline.

- `modules/outputs/firmware/platform/arduino/OneWireOutput.h`
  - Carries color-order normalization and validation plus descriptor `decode()` and `encode()` implementations inline.
  - The output-building overrides can likely remain in the header for now, but codec and normalization logic should move out first.

### Review-first candidates

These are plausible move-to-`.cpp` targets, but the benefit is smaller and some are render-hot-path overrides that may deserve a light profiling pass before churn.

- `modules/effects_core/firmware/effects/BackgroundColorSampler.h`
  - Contains fixed-color resolution, extreme-stop selection, average-stop computation, and color inversion.
  - Good candidate if header-surface reduction is the goal, but it also sits close to per-render sampling paths.

- `modules/effects_core/firmware/effects/ComplementOverlay.h`
  - Inline `renderEffect()` plus complement and blend helpers.

- `modules/effects_core/firmware/effects/IntensityInTimeOverlay.h`
  - Inline `renderEffect()` and waveform-settings construction.

- `modules/effects_core/firmware/effects/SparkleOverlay.h`
  - Inline `renderEffect()` plus sparkle activation and color-scaling helpers.

- `modules/effects_core/firmware/effects/FillEffect.h`
  - Inline `renderEffect()` for palette scrolling.

- `modules/effects_core/firmware/effects/ColorLoopEffect.h`
  - Inline `renderEffect()` and palette sampling helper.

- `modules/fire/firmware/FireBrightnessOverlay.h`
  - Inline `renderEffect()` plus per-pixel brightness scaling helper.

### Keep header-only unless design changes

These headers were part of the sweep, but moving them to `.cpp` is not recommended under the current design.

- `modules/effects_core/firmware/effects/DynamicSettingsApplicator.h`
  - Template and `requires`-driven applicator framework; header visibility is part of the design.

- `modules/effects_core/firmware/effects/ApplySettings.h`
  - Parsing helpers are tied to generic utility and template-heavy use sites.

- `modules/arduino_runtime/firmware/FreeRTOSThreadSafeQueue.h`
  - Template queue implementation; only worth changing if a non-template base seam is introduced first.

- `modules/native_runtime/firmware/NativeThreadSafeQueue.h`
  - Same constraint as the FreeRTOS queue variant.

- `modules/http/firmware/OpenApiBuilder.h`
  - Thin fluent wrapper with trivial delegating bodies; extraction would add file count without meaningful payoff.

## Candidate Inventory

| ID | Status | File | Current inline scope | Recommendation | Notes |
|---|---|---|---|---|---|
| HIE-01 | todo | `modules/fire/firmware/FireHeatFieldPalette.h` | Full algorithmic palette implementation | Move core implementation to `.cpp` | Highest-value target |
| HIE-02 | todo | `modules/effects_core/firmware/effects/FlickerOverlay.h` | Render path plus envelope-state runtime helpers | Move main implementation to `.cpp` | Keep only simple declarations in header |
| HIE-03 | todo | `modules/outputs/firmware/platform/arduino/OneWireOutput.h` | Color-order helpers plus descriptor codec overrides | Move normalization and codec implementation first | Reassess output-builder placement afterward |
| HIE-04 | todo | `modules/effects_core/firmware/effects/BackgroundColorSampler.h` | Background color resolution helpers | Review for move to `.cpp` | Weigh include-surface reduction against render-path locality |
| HIE-05 | todo | `modules/effects_core/firmware/effects/ComplementOverlay.h` | Overlay render implementation | Profile or justify before move | Small-to-medium payoff |
| HIE-06 | todo | `modules/effects_core/firmware/effects/IntensityInTimeOverlay.h` | Overlay render implementation | Profile or justify before move | Render-hot-path adjacency |
| HIE-07 | todo | `modules/effects_core/firmware/effects/SparkleOverlay.h` | Overlay render implementation | Profile or justify before move | Render-hot-path adjacency |
| HIE-08 | todo | `modules/effects_core/firmware/effects/FillEffect.h` | Effect render implementation | Profile or justify before move | Small extraction |
| HIE-09 | todo | `modules/effects_core/firmware/effects/ColorLoopEffect.h` | Effect render implementation | Profile or justify before move | Small extraction |
| HIE-10 | todo | `modules/fire/firmware/FireBrightnessOverlay.h` | Overlay render implementation | Batch with other small effect moves if chosen | Fire-specific but modest size |

## Work Plan

### Phase 0 - Extraction Rules And Build Impact Baseline

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HIE-00 | todo | Confirm the extraction rule set for this repo: move large non-template runtime logic, leave templates and compile-time seams header-only | none | The implementation pass uses the same decision rules recorded in this backlog |
| HIE-00a | todo | Capture a lightweight native build baseline before the first extraction so include-surface wins can be checked rather than assumed | HIE-00 | A short note or task comment records baseline configure or build timing for the native app or tests |

### Phase 1 - High-confidence header cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HIE-11 | todo | Extract `FireHeatFieldPalette` runtime logic into `FireHeatFieldPalette.cpp` and leave only declarations plus minimal inline constants in the header | HIE-00 | The header is declaration-focused and the new `.cpp` owns rebuild, simulation, parsing, and color-generation logic |
| HIE-12 | todo | Extract `FlickerOverlay` runtime helpers and `renderEffect()` into `FlickerOverlay.cpp` | HIE-11 | Envelope-state logic and rendering helpers are no longer defined inline in the header |
| HIE-13 | todo | Extract `OneWireOutput` normalization helpers and descriptor codec methods into a `.cpp` | HIE-11 | `normalizeOneWireColorOrder()`, `isValidOneWireColorOrder()`, `decode()`, and `encode()` are implemented outside the header |
| HIE-14 | todo | Revisit header includes after Phase 1 and move dependency-heavy includes from headers into the new `.cpp` files where possible | HIE-11, HIE-12, HIE-13 | The affected headers expose only the includes required by their public declarations |

### Phase 2 - Review-first effect extraction

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HIE-20 | todo | Decide whether `BackgroundColorSampler` should move to `.cpp` or remain header-local for render-path locality | HIE-14 | A documented keep-or-move decision exists with a brief rationale |
| HIE-21 | todo | Evaluate small effect and overlay headers as a batch: `ComplementOverlay`, `IntensityInTimeOverlay`, `SparkleOverlay`, `FillEffect`, `ColorLoopEffect`, and `FireBrightnessOverlay` | HIE-14 | Each file is marked keep or move based on size, include drag, and runtime sensitivity |
| HIE-22 | todo | If the batch decision is to move some of the smaller effect headers, extract them in one consistent pass rather than piecemeal | HIE-21 | Selected effect headers have matching `.cpp` files and reduced header bodies |

### Phase 3 - Template-adjacent follow-up only if warranted

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| HIE-30 | deferred | Explore whether the native and FreeRTOS thread-safe queue implementations need a shared non-template base or helper seam to reduce duplicated header logic | HIE-21 | A concrete design exists before any template extraction attempt |
| HIE-31 | deferred | Reassess `ApplySettings` and related helper surfaces only if later refactors reduce their template and generic constraints | HIE-21 | A design note exists; no speculative churn lands without a clearer seam |

## Implementation Notes

- Prefer one new `.cpp` per existing header rather than grouping unrelated extracted logic into a shared miscellaneous implementation file.
- Keep `static constexpr` declarations and tiny obvious methods in the header when that preserves a clean API and avoids needless out-of-line boilerplate.
- If an extracted class currently relies on nested private helper types, keep those helpers as private declarations in the header only when required by the type layout; otherwise move anonymous or file-local helpers into the `.cpp`.
- When moving codec or parsing helpers, prefer unnamed-namespace free functions in the `.cpp` over adding new generic helper utilities.

## Explicit Non-Goals

- Do not convert header-only template utilities into linker-sensitive explicit-instantiation schemes as part of this backlog unless a separate design task justifies it.
- Do not use this backlog as a reason to rename classes, redesign APIs, or refactor unrelated render logic.
- Do not chase every inline function in the repo; focus on meaningful compile-surface reduction and clearer separation of declaration versus implementation.

## Sweep Outcome

The current codebase does have a real set of in-header implementations worth revisiting, but the sweep does not support a blanket “move everything with braces out of headers” policy. The strongest wins are concentrated in a small number of large, non-template runtime headers, with a second tier of smaller effect headers that should be evaluated together rather than churned individually.
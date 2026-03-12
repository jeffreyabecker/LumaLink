# PicoLED Effects Implementation Backlog

Purpose: build the effect subsystem from the current single-effect render seam into a kernel-owned, registry-backed `EffectManager` that integrates with the module system and ships its baseline effect catalog through a default-built `effects.core` module, using effect-registration tags for UI organization.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

The current codebase now has the minimal render seams plus the completed kernel-owned registration-layer foundation needed to continue effect work:

- `BaseEffect` exists and already owns per-instance runtime state (`renderedFrames`, resize hooks, frame interval).
- `RenderPipeline` can bind one effect instance per registered segment and already falls back to `DefaultEffect` when none is supplied.
- Palette integration is already present through `PaletteManager` and `RuntimePaletteInterface`, so effect work should build on stable palette ids rather than inventing a second color source path.
- Shared effect registration DTOs and typed parameter descriptor DTOs now exist as the starting point for the catalog/model work.
- A kernel-owned `EffectManager` now exists with ready-state guards, registration lookup, factory-based instance creation, source-module ownership tracking, catalog version tracking, kernel lifecycle integration, and native unit coverage.
- A shared `EffectModule` and `EffectRegistrar` contract now exists so `effects.*` modules can contribute their catalog slice during `configure` or `setup` while the kernel stamps stable source-module ownership.
- A baseline effect metadata query/read-model path now exists through `query.effect.catalog`, but active assignment/detail projection is still pending follow-on work.
- The current runtime model is still compiled-in and boot-registered: effect modules contribute their full catalog at boot, and individual effect definitions are not designed for runtime unload.
- A default-built first-party `effects.core` module now registers the shipped fallback/default effect, and the earlier `effects.motion`/`effects.sparkle`/`effects.atmosphere` split has been collapsed into tag-driven organization within `effects.core`.
- Configured render state now stores requested effect assignments separately from applied render state, and the render pipeline records resolved effect identity, source-module metadata, and fallback status for each live segment binding.
- `/api/effects` and adapter discovery metadata are still unimplemented, so effect selection is not yet a contract-backed control surface.

Module direction for this backlog:

- `EffectManager` should be a kernel-owned service, not a per-module registry.
- Effect definitions should be contributed through `effects.*` modules using one shared registration contract.
- The default firmware should ship one baseline `effects.core` module before any optional extension packs exist.
- UI organization for first-party effect families should come from effect-registration tags, not from splitting the baseline catalog across multiple built-in modules.
- The default-built effect module should be treated as a first-party runtime extension, not as a special non-module path that later has to be migrated.

Clone source for this backlog:

- Use WLED `FX.cpp` as an implementation reference and effect source inventory, not as an API or metadata model to copy verbatim.
- Prefer the 1D non-audio effect catalog first.
- Defer audio-reactive, 2D, GIF/image, and particle-system-heavy effects until the 1D registry and metadata contracts are stable.

Non-goals for this backlog:

- Do not replicate WLED's PROGMEM metadata strings or fixed speed/intensity/custom slider model.
- Do not block first-wave 1D effects on future 2D matrix support.
- Do not embed WLED segment-global mutable state patterns into PicoLED effect classes.
- Do not introduce effect-specific palette side effects when switching effects.
- Do not build a one-off built-in registration path that bypasses the module system for first-party effect packs.
- Do not design effect packs around runtime unload or reload semantics.

## Phase A - Kernel EffectManager and Registration Contracts

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-01 | done | Introduce core effect registration types (`EffectId`, registration DTO, factory seam) | none | Shared types can describe an effect independently from a live instance and without transport-specific JSON code |
| FX-02 | done | Define typed effect parameter descriptors and value schema DTOs | FX-01 | Effects can declare arbitrary typed parameters with ids, defaults, ranges, enum options, and palette interaction metadata |
| FX-03 | doing | Make palette participation mandatory in effect registrations and assignment models | FX-01, FX-02 | Runtime and future UI can assume every effect is palette-backed while still exposing explicit blend/tint behavior where effects combine sampled palette colors with other params |
| FX-04 | done | Implement kernel-owned `EffectManager` with registration lookup, instance factory lifecycle, and catalog versioning | FX-01, FX-02, FX-03 | Kernel/runtime can enumerate effect registrations, instantiate effects by stable id, and track catalog changes caused by modules |
| FX-05 | done | Integrate `EffectManager` into kernel composition and startup ordering before module setup | FX-04 | Modules can register effect definitions during their configure/setup lifecycle through a ready kernel-owned service |
| FX-06 | done | Add native tests for registration identity, duplicate rejection, factory creation, palette metadata, and catalog version bumps | FX-04, FX-05 | Native tests fail on duplicate ids, broken instance creation, or missing version/census updates |

## Phase B - Module Contribution Path and Default-Built Effect Packs

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-07 | done | Define the `effects.*` module contribution contract for boot-time registration and stable source-module ownership | FX-04, FX-05 | Effect modules register their catalog slice through one shared `EffectManager` API during boot without bypassing module lifecycle rules |
| FX-08 | done | Scaffold the default-built first-party `effects.core` module under `src/modules/` for the baseline effect catalog | FX-07 | The repo contains a first-party `effects.core` module that is compiled by default and clearly owns the shipped baseline catalog slice |
| FX-09 | done | Add effect-registration tags and collapse the planned first-party effect families into `effects.core` | FX-08 | The shipped first-party catalog lives in `effects.core`, and effect registrations expose comma-separated tags that the UI can use to organize motion, sparkle, atmosphere, and related families without extra built-in modules |
| FX-10 | todo | Add module-manager integration tests covering effect registration during configure/setup and stable module ordering | FX-05, FX-07, FX-09 | Default-built effect modules register predictably and produce one merged effect catalog at boot |

## Phase C - Render Integration and Assignment Model

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-11 | done | Refactor `RenderPipeline` to resolve effects by registration identity rather than only by injected pointer | FX-04 | Segments can bind an effect by stable id while still allowing direct test injection where needed |
| FX-12 | done | Add runtime effect assignment DTOs that separate registration id, parameter values, live instance state, and source module identity | FX-02, FX-11 | Effect selection and parameter updates can be represented without exposing concrete C++ types |
| FX-13 | done | Implement safe fallback/rebind behavior for missing or invalid effect ids | FX-09, FX-11, FX-12 | Runtime always falls back to a stable default-built effect instead of leaving a segment unrendered |
| FX-14 | done | Add parameter application and validation flow for per-segment effect instances | FX-02, FX-12 | Invalid parameter payloads fail cleanly and valid payloads produce deterministic live instance updates |
| FX-15 | done | Add native tests for effect assignment, parameter validation, fallback, and instance reset-on-switch behavior | FX-11, FX-13, FX-14 | Tests cover switching between effects, resizing, invalid ids, and fallback when configured effect ids are unavailable |

## Phase D - Default-Built Core Effect Module

Goal: land the smallest credible first-party effect module that proves the registry, parameter model, palette contract, and module-owned catalog contribution path.

Target first-wave effects to clone from WLED:

- `Solid`
- `Blink`
- `Breathe`
- `Fade`
- `Wipe`
- `Sweep`
- `Colorloop`
- `Rainbow`
- `Gradient`
- `Palette`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-16 | done | Create the default-built `effects.core` module and move the current fallback/default effect into its catalog shape | FX-09, FX-13 | The fallback effect is contributed by a real first-party effect module instead of a special render-only path |
| FX-17 | todo | Implement `Solid`, `Blink`, and `Breathe` in `effects.core` | FX-14, FX-16 | These effects register cleanly through the module path, expose typed params, and pass deterministic native render tests |
| FX-18 | todo | Implement `Fade`, `Wipe`, and `Sweep` with consistent motion math and palette handling | FX-17 | Core transition effects share reusable timing/color interpolation seams where appropriate |
| FX-19 | todo | Implement `Colorloop`, `Rainbow`, `Gradient`, and `Palette` as baseline palette-driven effects | FX-18 | At least one effect each exercises palette cycling, hue motion, direct gradient fill, and palette-sampled rendering |
| FX-20 | todo | Add native golden tests for core-module frame evolution, resize behavior, and catalog registration | FX-17, FX-18, FX-19 | Frame-to-frame output for the core module is deterministic and boot registration is test-covered |

## Phase E - Core Module Motion and Sparkle Families

Goal: cover the common WLED-style moving and twinkle effects that users expect first on strips.

Target clone set:

- `Scan`
- `Scan Dual`
- `Theater`
- `Theater Rainbow`
- `Running`
- `Chase`
- `Chase Random`
- `Chase Rainbow`
- `Scanner`
- `Scanner Dual`
- `Lighthouse`
- `Sinelon`
- `Sinelon Dual`
- `Juggle`
- `Twinkle`
- `Sparkle`
- `Sparkle Dark`
- `Sparkle+`
- `Glitter`
- `Solid Glitter`
- `Fairytwinkle`
- `Twinklefox`
- `Twinklecat`
- `Colortwinkles`
- `Twinkleup`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-21 | todo | Implement reusable motion primitives for dot travel, bidirectional bounce, and trail decay | FX-19 | Scanner/chase/sinelon-style effects share common math instead of reimplementing position logic repeatedly |
| FX-22 | todo | Define registration-tag conventions inside `effects.core` for scan/chase/scanner/sinelon-style families | FX-09, FX-21 | Motion-oriented effects in `effects.core` share stable UI tags and helper seams instead of being split into a separate built-in module |
| FX-23 | todo | Implement the motion-focused clone set (`Scan` through `Juggle`) in `effects.core` | FX-22 | The moving-dot and chase family register with stable ids, typed params, documented palette interaction behavior, and consistent family tags |
| FX-24 | todo | Define registration-tag conventions inside `effects.core` for sparkle, twinkle, glitter, and overlay-style families | FX-09, FX-21 | Twinkle/sparkle effects expose stable family tags inside `effects.core` rather than relying on a dedicated built-in module boundary |
| FX-25 | todo | Implement the sparkle/twinkle clone set (`Twinkle` through `Twinkleup`) in `effects.core` | FX-24 | Randomized sparkle family uses per-instance RNG/state, deterministic test seeds, and consistent family tags |
| FX-26 | todo | Add native tests for motion-path correctness, twinkle density, seeded randomness, trail decay, and tag-based catalog census | FX-23, FX-25 | Motion and sparkle effects are validated without depending on visual/manual inspection |

## Phase F - Core Module Atmosphere and Showcase Families

Goal: add the more recognizable WLED-style signature effects that exercise richer state, palette sampling, and simulation-lite behavior.

Target clone set:

- `Fire Flicker`
- `Fire 2012`
- `Candle`
- `Candle Multi`
- `Aurora`
- `Pacifica`
- `Lake`
- `Colorwaves`
- `Plasma`
- `Noise 1`
- `Noise 2`
- `Noise 3`
- `Noise 4`
- `Noise Pal`
- `Meteor`
- `Meteor Smooth`
- `Ripple`
- `Ripple Rainbow`
- `Fireworks`
- `Fireworks 1D`
- `Bouncing Balls`
- `Rolling Balls`
- `Two Dots`
- `Halloween Eyes`
- `Lightning`
- `Percent`
- `Sunrise`
- `TV Simulator`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-27 | todo | Implement reusable simulation helpers for heat maps, ripple waves, ballistic dots, and seeded noise | FX-21 | Stateful atmospheric effects build on shared helpers rather than custom per-effect containers only |
| FX-28 | todo | Define registration-tag conventions inside `effects.core` for fire, noise, water, and atmospheric families | FX-09, FX-27 | Atmospheric effects in `effects.core` share documented tags and shared simulation helpers instead of a separate built-in module boundary |
| FX-29 | todo | Implement the atmosphere set (`Fire Flicker` through `Noise Pal`) in `effects.core` | FX-28 | Heat/noise/ocean-style effects run with per-instance state, documented parameter schemas, and consistent family tags |
| FX-30 | todo | Implement the showcase/simulation-lite set (`Meteor` through `TV Simulator`) in `effects.core` | FX-27, FX-29 | Recognizable WLED-style effects are available with PicoLED-native parameter descriptors, fallback behavior, and consistent family tags |
| FX-31 | todo | Add native tests for seeded simulation effects, palette sampling invariants, long-run state stability, and tag-based registration counts | FX-29, FX-30 | Tests catch state corruption, unbounded growth, and non-deterministic output regressions |

## Phase G - Control Contracts and Discovery Surfaces

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-32 | todo | Define CQRS read models for effect catalog listing, effect detail, active segment effect state, and source module metadata | FX-04, FX-12 | Runtime can project effect metadata, active assignment state, and owning module identity without exposing internal class details |
| FX-33 | todo | Implement metadata serialization contract for `/api/effects` parity | FX-02, FX-32 | Effect ids, display names, parameter descriptors, palette interaction metadata, owning module, and versioned schema fields serialize consistently |
| FX-34 | todo | Add serial-first control commands/queries for effect assignment and parameter updates | FX-14, FX-32 | Serial adapter can list effects, assign one by id, and update params using the shared CQRS contracts |

REST/web effect follow-on items `FX-35` and `FX-36` now live in [01-network-http-web-backlog.md](01-network-http-web-backlog.md).

## Phase H - Missing-Effect Recovery and Completion Gates

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| FX-37 | todo | Implement fallback behavior for missing or unavailable module-provided effects | FX-13, FX-07 | If a configured effect id is absent from the boot-registered catalog, runtime rebinds the segment to a stable fallback without crashes |
| FX-38 | todo | Add diagnostics/log events for effect registration failures, invalid assignments, module registration deltas, and runtime render faults | FX-04, FX-14, FX-37 | Effect subsystem failures and module-driven catalog changes are observable with stable event shapes and actionable reasons |
| FX-39 | todo | Add native and smoke coverage for boot registration, catalog listing, effect switching, unavailable-effect fallback, and end-to-end render/show flows | FX-33, FX-34, FX-38 | Tests cover boot-to-render scenarios using the default-built `effects.core` catalog and fallback cases |
| FX-40 | todo | Complete execution-backlog item `P2-08` with this subsystem | FX-20, FX-33, FX-34 | Runtime exposes a stable effect catalog and parameter schema contract with parity to actual effect bindings |
| FX-41 | todo | Complete execution-backlog item `P2-09` for effects once missing-effect fallback behavior exists | FX-37, FX-40 | Configured module-provided effect ids that are unavailable in the active firmware image resolve safely without leaving invalid live bindings |
| FX-42 | todo | Feed the baseline module wave item `P5-03` with the shipped `effects.core` catalog from this backlog | FX-22, FX-24, FX-28, FX-40 | The baseline module wave includes a healthy default-built effect module and tag-organized catalog instead of a one-off built-in effect registry |

## Recommended Execution Order

1. Land the kernel-owned `EffectManager` and module contribution contract before implementing more concrete effects.
2. Scaffold the default-built `effects.core` module early so the shipped first-party catalog uses the same lifecycle as future extension modules.
3. Use `effects.core` to prove the catalog, parameter model, and tag taxonomy with simple effects first.
4. Add shared motion and simulation helpers before cloning the larger WLED families.
5. Do not start the extracted HTTP/web effect work until runtime registration ids, source-module metadata, and parameter schemas are stable.
6. Keep audio-reactive, 2D, image, and particle-heavy effects deferred until the 1D default-built module wave is complete and well-tested.

## Deferred Scope

The following effect families are intentionally deferred out of this backlog's initial execution path:

- WLED 1D audio-reactive effects (`Pixels`, `Freqwave`, `Waterfall`, and related FFT-driven modes)
- WLED 2D effects (`Matrix`, `Game Of Life`, `Polar Lights`, and related matrix-only modes)
- WLED particle-system families (`PS Volcano`, `PS Fireworks`, `PS GEQ`, and related variants)
- Image/GIF-style or asset-backed effects
- Transition systems between two live effects at once

These can become follow-on backlogs once the 1D non-audio effect catalog and metadata contracts are complete.

## Dependencies on Existing Backlog

- `P2-08` is the execution slice that this backlog expands in detail and should be treated as complete only when `FX-32` through `FX-40` are done.
- `P2-09` depends on `FX-37` because unavailable-effect fallback behavior must use the same safety rules as palette fallback.
- `P5-03` should consume the results of `FX-22`, `FX-24`, `FX-28`, and `FX-42` for the shipped `effects.core` catalog wave rather than introducing a second registration model.
- `PAL-20` and `PAL-21` are already the palette-side prerequisites for palette-aware effects and should be reused rather than bypassed.
- Effect web/UI follow-on items now live in [01-network-http-web-backlog.md](01-network-http-web-backlog.md).

## Exit Criteria

This backlog is complete when:

- The runtime has a real kernel-owned `EffectManager` with stable registration ids, instance factories, and module-aware catalog versioning.
- First-party default-built effects are contributed through `effects.core` and any future optional `effects.*` extension modules, not ad hoc hard-coded bootstrap paths.
- The first-wave and second-wave 1D non-audio WLED clone set is available through default-built effect modules with PicoLED-native parameter descriptors.
- Render assignment, fallback, and palette interaction behavior are deterministic and covered by native tests.
- Serial-first control surfaces can enumerate effects and assign/update them through shared contracts.
- Configured effect ids that are unavailable in the active firmware image resolve safely to a stable fallback.
- `/api/effects` metadata parity is ready for the later web/UI track.
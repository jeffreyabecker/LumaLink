# PicoLED Output Factory Registration Backlog

Purpose: replace compile-time platform branching inside output construction with a registry-driven output factory seam where modules register concrete output builders by output `type`.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Scope And Intent

This backlog covers:

- Introducing an output-builder registry in `OutputFactory` keyed by `OutputDescriptor.type`.
- Adding an explicit initialization phase where modules register output builders.
- Adding a module-registered post-render callback seam that can observe full render pipeline state after successful output presentation.
- Moving platform-specific output builder registration to platform-capable modules.
- Standardizing native host output type to `tp: "print"`.

This backlog does not cover:

- Redesigning rendering ownership boundaries.
- Transport protocol redesign beyond registration wiring.
- Preset/catalog UX work.

## Current Snapshot

- `OutputFactory` is now instance-owned and registry-driven for output builder dispatch.
- Platform registration moved to platform modules (`platform.arduino`, `platform.native`) under `src/modules/platform/`.
- Native output registration uses `tp: "print"`, and native config artifacts have been migrated to `print` as the default output type.
- Platform-specific module source files are now selected at build level through `build_src_filter` so platform module implementations stay platform-pure without broad in-file platform branching.
- Native test coverage now exercises module-registered `print` output builder lookup through instance-owned `OutputFactory` flows, including unsupported-stock and success-path validation.
- `native_tests` currently passes with the refactored instance-owned `RenderPipeline`/`OutputFactory` constructor wiring and updated native output registration assumptions.
- Post-render callback registration exists and is gated on passes where at least one output `show()` occurred; callback fault policy remains to be finalized.

## Design Constraints

- Keep render-domain ownership in place: `RenderingManager` and `RenderPipeline` remain the authoritative output adopters.
- Keep module participation focused on registration and lifecycle, not on render-state mutation.
- Avoid large `#if PICOLED_ENTRY_NATIVE_APP` branches in `OutputFactory` implementation logic.
- Keep fallback behavior explicit and observable when a requested output `type` has no registered builder.
- Post-render callbacks must be read-only observers over render state; they must not become a second render-state mutation path.
- Post-render callbacks run only when at least one output `show()` call was executed in that render pass.
- Keep `docs/usage/app-state-ownership.md` current when ownership or lifecycle boundaries are adjusted.

## Proposed Runtime Shape

- `OutputFactory` is an instance-owned service, not a static utility.
- `OutputFactory` owns a registry map:
  - key: `std::string` output `type`
  - value: `std::function<std::unique_ptr<lw::IPixelBus<Color>>(const OutputDescriptor&)>`
- `OutputFactory` receives `Logger&` (or `Logger*` by policy) through constructor injection.
- `OutputFactory` exposes instance methods:
  - registration API (`registerBuilder`, optional `unregisterBuilder`/`clear` for tests)
  - initialization/finalization guard (`begin` or equivalent) to lock registry after startup if desired
  - `buildBus(...)` as an instance member that resolves by `descriptor.type`
- Modules register builders during module lifecycle (`configure` or `setup`) through a narrow render/output registration seam.
- Render pipeline exposes a module-facing post-render callback registration seam:
  - callback signature receives a reference to current render pipeline state (read-only view by contract)
  - callbacks execute after a render pass where at least one output `show()` occurred
  - callback execution order and failure policy are deterministic and documented

## Phase A - Registry Foundation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFR-01 | done | Convert `OutputFactory` from static utility to instance-owned service | none | `OutputFactory` has constructor-injected dependencies and no static/global-only build-dispatch surface |
| OFR-02 | done | Inject logger into `OutputFactory` constructor and route build/registration diagnostics through that instance | OFR-01 | `OutputFactory` no longer receives logger through per-call parameters, and diagnostics come from constructor-owned logger dependency |
| OFR-03 | done | Add `OutputFactory` builder-registry map keyed by output `type` | OFR-01 | `OutputFactory` can register and resolve builders by `descriptor.type` through `std::function<std::unique_ptr<lw::IPixelBus<Color>>(const OutputDescriptor&)>` |
| OFR-04 | done | Add lifecycle/initialization controls for output-builder registration | OFR-03 | There is a clear startup phase where builders are registered before runtime output adoption begins |
| OFR-05 | done | Add deterministic duplicate-key and unknown-type behavior | OFR-03 | Duplicate registration policy is explicit, unknown builder failures are deterministic and logged |

## Phase B - Migrate Built-in Builders

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFR-06 | done | Convert `buildBus(...)` to an `OutputFactory` instance member and remove static call sites | OFR-01, OFR-03 | Render-domain callers use an owned `OutputFactory` instance rather than static `OutputFactory::buildBus(...)` calls |
| OFR-07 | done | Extract built-in strip/light builder functions from `OutputFactory` into registration-ready callables owned by platform modules | OFR-03 | Existing builders are callable through registry registration without platform `#if` branching in build-dispatch paths |
| OFR-08 | done | Replace `buildStripOutput`/`buildLightOutput` switch tree with registry lookup by `descriptor.type` | OFR-05, OFR-07 | `OutputFactory::buildBus(...)` dispatches via registry lookup and no longer hardcodes full type switch trees |
| OFR-09 | done | Preserve and port current output validation and diagnostics for unsupported types | OFR-08 | Behavior remains stable for invalid/unsupported `type` and is surfaced via logs/dispatch errors |

## Phase C - Module-Driven Registration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFR-10 | done | Add module-facing output-builder registration seam/service | OFR-04 | Modules can register output builders without directly mutating global/shared static state |
| OFR-11 | done | Introduce Arduino-capable output registration module(s) for strip/light hardware builders | OFR-10 | Firmware startup registers hardware output types through modules and existing behavior remains functionally equivalent |
| OFR-12 | done | Introduce native host output registration module for print output builder with `tp: "print"` | OFR-10 | Native startup registers `print` output type through module lifecycle and host output runs via print transport path |
| OFR-13 | done | Remove platform-specific output builder branching from `OutputFactory` | OFR-11, OFR-12 | `OutputFactory` no longer contains broad `PICOLED_ENTRY_NATIVE_APP` dispatch branches |

## Phase D - Post-Render Callback Seam

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFR-14 | done | Add module-facing post-render callback registration API on render pipeline services | OFR-10 | Modules can register post-render callbacks during lifecycle setup through a project-owned service seam |
| OFR-15 | doing | Define callback contract using render pipeline state reference plus read-only/mutation guard rules | OFR-14 | Callback contract clearly specifies state reference shape, read-only expectations, and forbidden mutation paths |
| OFR-16 | done | Invoke registered callbacks after each render pass where at least one output `show()` was called | OFR-15 | Callback invocation occurs only on passes with output presentation activity and is skipped on idle/no-show passes |
| OFR-17 | doing | Define deterministic callback ordering and fault isolation policy | OFR-16 | Callback execution order is deterministic and callback failures are observable without crashing render loop ownership |

## Phase E - Native Config And Migration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFR-18 | done | Update native sample/test config artifacts to use `tp: "print"` | OFR-12 | Native config docs and test fixtures consistently use `print` output `type` |
| OFR-19 | done | Add compatibility/migration note for prior native output types used in experiments | OFR-18 | Any legacy native output `type` values are documented with migration guidance |

Compatibility note:

- Legacy native experiments sometimes used strip hardware-oriented `tp` values such as `Ws2812x`.
- The native host registration path now supports `tp: "print"` as the canonical output `type`.
- Migration guidance: update native fixtures and local configs from legacy native `tp` values to `print`.
- Expected behavior after migration: render outputs resolve through the native print builder, and missing-builder warnings for legacy native `tp` values are eliminated.

## Phase F - Verification And Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OFR-20 | doing | Add unit tests for builder registration lifecycle and lookup behavior | OFR-05, OFR-08 | Tests now cover unknown-type and build success/failure paths; duplicate registration assertion coverage remains to be completed |
| OFR-21 | todo | Add unit/integration tests for post-render callback invocation gating and ordering | OFR-16, OFR-17 | Tests verify callbacks run only after show-active passes, preserve deterministic ordering, and isolate callback faults |
| OFR-22 | doing | Add native integration validation for `tp: "print"` output frames | OFR-12, OFR-18 | Native app run produces expected `native-output-frame` envelopes for registered print outputs with a repeatable assertion path |
| OFR-23 | doing | Update architecture and ownership docs for module-registered output builders, instance-owned `OutputFactory`, and post-render observer hooks | OFR-13, OFR-17 | `app-state-ownership.md` and relevant backlog docs document registration roles, render ownership role, and post-render observer boundaries |

## Suggested Execution Order

1. Convert `OutputFactory` to an instance service with constructor-injected logger (OFR-01 through OFR-02).
2. Complete registry foundation and instance `buildBus` migration (OFR-03 through OFR-06).
3. Migrate existing builders to registry dispatch (OFR-07 through OFR-09).
4. Add module-owned registration seams and platform modules (OFR-10 through OFR-13).
5. Add post-render callback registration and invocation policy (OFR-14 through OFR-17).
6. Move native configs to `tp: "print"` and document migration (OFR-18 through OFR-19).
7. Land tests/docs and close verification (OFR-20 through OFR-23).

## Exit Criteria

This backlog is complete when:

- Output dispatch in `OutputFactory` is registry-driven by `descriptor.type`.
- `OutputFactory` is instance-owned, and `buildBus(...)` is an instance member.
- `OutputFactory` logger dependency is constructor-injected rather than passed per build call.
- Modules register platform-relevant output builders during startup lifecycle.
- Modules can register post-render callbacks that observe full render pipeline state via documented read-only observer contracts.
- Post-render callbacks run only after render passes where at least one output `show()` call occurred.
- Native host output uses `tp: "print"` through module registration.
- `OutputFactory` no longer relies on broad native-vs-firmware compile-time dispatch branching for output-type selection.
- Verification and documentation demonstrate stable ownership boundaries and expected runtime behavior.

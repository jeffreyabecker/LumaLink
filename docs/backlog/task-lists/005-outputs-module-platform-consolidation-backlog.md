# PicoLED Outputs Module Platform Consolidation Backlog

Purpose: consolidate `platform_arduino` and `platform_native` output-type registration into one dedicated `outputs` module that owns built-in output descriptor registration and uses platform compile guards to include only the output types supported by the active build target.

Overall status: `done`

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/05-output-management.md`
- `docs/vision-plan/01-project-structure.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/usage/app-state-ownership.md`
- `docs/backlog/task-lists/996-hardware-manager-integration-backlog.md`
- `modules.json`
- `modules/outputs/module.json`
- `modules/outputs/firmware/OutputsModule.cpp`
- `modules/outputs/firmware/OutputsModule.h`
- `modules/outputs/firmware/registration/OutputsRegistration.h`
- `modules/outputs/firmware/registration/OutputDescriptorVector.h`
- `modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptors.h`
- `modules/outputs/firmware/platform/native/NativeOutputTypeDescriptors.h`
- `src/render/OutputFactory.h`
- `src/render/OutputFactory.cpp`
- `src/platform/arduino/ArduinoRuntimeBootstrap.cpp`
- `src/platform/native/NativeRuntimeBootstrap.cpp`

Historical implementation context:

- `modules/platform_arduino/` and `modules/platform_native/` were the retired pre-consolidation module owners for built-in output registration.

## Intent

This backlog is not about changing the public output model.

It is about simplifying ownership of built-in output registration so the repo stops treating platform selection as a pair of nearly empty modules whose only job is to push platform-specific `OutputTypeDescriptor` instances into `OutputFactory`.

The target end state is:

- one `outputs` module owns registration of built-in output types,
- platform-specific output support is selected with compile-time platform guards such as `PICOLED_PLATFORM_ARDUINO` and `PICOLED_PLATFORM_NATIVE`,
- `platform_arduino` and `platform_native` stop existing as output-registration modules,
- platform-specific runtime bootstrap and adapter code under `src/platform/` remains platform-specific,
- output descriptor code is split into small, locally understandable files rather than allowed to grow into another giant platform header.

## Problem Statement

The current repo uses `platform_arduino` and `platform_native` modules to do work that is narrower than full platform ownership:

- each module only looks up `OutputFactory`,
- each module creates a descriptor list,
- each module registers those descriptors,
- neither module currently publishes broader platform services or owns meaningful platform lifecycle beyond that registration step.

That shape creates a few problems:

- platform selection for output types is spread across module selection plus descriptor files instead of owned by one output-registration seam,
- module names imply broader platform responsibility than they actually carry,
- output registration logic is harder to discover because the responsibility is split between two thin modules and several very large descriptor headers,
- the current large descriptor files are already difficult to navigate and should not become the template for future work.

## Scope

This backlog owns:

- creating a dedicated `outputs` module under `modules/outputs/`,
- moving built-in output-type registration from `platform_arduino` and `platform_native` into that module,
- selecting platform-specific descriptor contributions with platform define guards in implementation files,
- retiring `platform_arduino` and `platform_native` from `modules.json` once the consolidated module is proven,
- keeping output descriptor and helper code organized into small files grouped by concern,
- updating tests and docs that still describe the old platform-module registration model.

This backlog does not own:

- changing the public output configuration model unless a consolidation task explicitly identifies a blocker,
- redesigning `OutputFactory` into a different abstraction unless needed to support the new ownership seam,
- moving general runtime bootstrap responsibilities out of `src/platform/arduino/` or `src/platform/native/`,
- reworking unrelated `HardwareManager` policy beyond the integration touch points already tracked elsewhere,
- adding new default output presets or output capabilities that do not already exist.

## Architectural Rules

- The `outputs` module should be the single module-owned registration point for built-in output types.
- Platform selection for built-in output descriptors should happen in implementation code through platform defines, not through separate platform modules in `modules.json`.
- Platform-specific runtime adapters and bootstrap code should remain under `src/platform/` as described by the coding guidelines.
- Platform-specific output builder details may live in platform-scoped files, but the top-level ownership of descriptor registration should remain inside `modules/outputs/`.
- Keep the `OutputFactory` public seam stable unless a specific task proves a change is required.
- Prefer focused files by output family or responsibility such as `one_wire`, `clocked`, `light`, `native_console`, shared parsing helpers, and registration assembly.
- Do not allow the new module to collapse into one giant `OutputsModule.cpp` or one giant `OutputTypeDescriptors.h` file.
- When a file starts mixing multiple unrelated output families, split it before it becomes the new bottleneck.
- Favor small helper headers and `.cpp` files with one clear purpose over monolithic header-only descriptor implementations.
- Keep platform guards near the platform-specific contribution seams so shared output logic stays readable.

## File Size And Readability Guidance

This backlog should treat file size discipline as a first-class requirement.

The current platform descriptor files are already large enough to be confusing, so the consolidation must not simply copy both modules into one even larger set of files.

Required discipline:

- keep registration assembly separate from descriptor implementation details,
- split platform-specific descriptor families into focused files,
- extract shared parsing or validation helpers only when they are genuinely shared and still easy to name,
- prefer a small directory tree with clear ownership over a single oversized header,
- if a reviewer would need to scroll through multiple unrelated output families to understand one change, the file boundary is already wrong.

## Target Architecture

Target ownership:

- `modules/outputs/firmware/OutputsModule.cpp` or an equivalent successor owns built-in output registration.
- The module gathers descriptor contributions from focused helper seams under `modules/outputs/firmware/`.
- Platform-specific contributions are conditionally compiled using platform defines already established by the build.
- `modules.json` selects one `outputs` module instead of selecting separate `platform_arduino` or `platform_native` registration modules.
- `src/platform/arduino/` and `src/platform/native/` continue to own platform runtime bootstrap and adapter concerns that are not output descriptor registration.

Recommended layout direction:

- `modules/outputs/firmware/OutputsModule.*`
- `modules/outputs/firmware/registration/OutputsRegistration.*`
- `modules/outputs/firmware/shared/*`
- `modules/outputs/firmware/platform/arduino/*`
- `modules/outputs/firmware/platform/native/*`

The exact tree may change, but the ownership rule should remain: shared registration entrypoint, small platform-scoped contributor files, and no giant mixed-responsibility descriptor headers.

## Landed Result Summary

- `modules/outputs/` now owns built-in output registration directly.
- `modules.json` selects the consolidated `outputs` module and no longer includes `platform_arduino` or `platform_native`.
- `src/module/ModuleRegistry.h` now registers `PicoLED::OutputsModule`.
- Arduino and native descriptor contributions are split under `modules/outputs/firmware/platform/arduino/` and `modules/outputs/firmware/platform/native/`.
- Registration assembly is centralized in `modules/outputs/firmware/registration/OutputsRegistration.h` instead of being spread across thin platform modules.
- The retired `modules/platform_arduino/` and `modules/platform_native/` registration modules were removed.
- Platform runtime bootstrap remains under `src/platform/arduino/` and `src/platform/native/`, so the consolidation did not blur ownership between output registration and platform runtime wiring.
- Native coverage and target build validation passed after the consolidation, confirming that built-in registration still works through the existing `OutputFactory` seam.

## Phase A - Ownership Lock And Module Skeleton

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OUT-01 | done | Lock the ownership decision that built-in output registration belongs to a dedicated `outputs` module | none | This backlog and related docs treat `modules/outputs/` as the long-term owner of built-in output descriptor registration instead of the current platform modules |
| OUT-02 | done | Add an `outputs` module skeleton with no behavior change beyond hosting the new ownership seam | OUT-01 | A new `modules/outputs/` module exists with only the minimum structure needed to own output registration and future split files |
| OUT-03 | done | Define the target internal file layout with explicit small-file boundaries before moving descriptor code | OUT-01 | The backlog or module-local design notes identify the intended split between shared helpers, registration assembly, and platform-specific contributor files so the migration does not collapse into a giant file |

### Phase A Notes

- Start by establishing ownership and file boundaries before moving logic.
- Do not copy current platform descriptor headers into one larger combined file as a temporary step unless that step is immediately split in the same change.
- Keep the new module small and boring at first; the point is to give the migration a clean landing zone.

Phase A completion notes:

- `modules/outputs/` was added as the dedicated owner for built-in output registration.
- The landed layout follows the intended split between module entrypoint, registration assembly, and platform-scoped descriptor files.

## Phase B - Registration Consolidation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OUT-04 | done | Move Arduino built-in descriptor registration behind `PICOLED_PLATFORM_ARDUINO` contribution seams owned by the new `outputs` module | OUT-02, OUT-03 | Arduino output types are registered through `modules/outputs/` and no longer require `platform_arduino` to perform registration |
| OUT-05 | done | Move native built-in descriptor registration behind `PICOLED_PLATFORM_NATIVE` contribution seams owned by the new `outputs` module | OUT-02, OUT-03 | Native output types are registered through `modules/outputs/` and no longer require `platform_native` to perform registration |
| OUT-06 | done | Keep shared parsing, validation, and metadata helpers narrowly scoped while migrating descriptor families | OUT-04, OUT-05 | Shared helpers are extracted only where justified and platform-specific logic remains easy to locate without creating a generic catch-all utility layer |
| OUT-07 | done | Add compile-time guarded registration assembly that selects only the descriptor families supported by the active platform build | OUT-04, OUT-05 | One registration entrypoint builds the active descriptor list using platform define guards without runtime platform branching or duplicate module selection |

### Phase B Notes

- Compile-time guards should be used to choose contributions, not to hide unrelated control flow in one giant source file.
- The Arduino and native paths should remain easy to inspect independently.
- Prefer explicit contributor functions over generic registration magic.

Phase B completion notes:

- Arduino descriptor families were split into focused files for one-wire, clocked, and light outputs.
- Native descriptor logic was moved into small native-scoped files, including a narrow print-output descriptor seam.
- `OutputsRegistration.h` now owns the compile-time selection of active platform contributions.

## Phase C - Module Retirement And Build Graph Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OUT-08 | done | Switch `modules.json` from platform registration modules to the consolidated `outputs` module | OUT-07 | `modules.json` enables `outputs` and no longer relies on `platform_arduino` or `platform_native` for output registration |
| OUT-09 | done | Remove the retired platform registration modules once their responsibilities are fully replaced | OUT-08 | `modules/platform_arduino/` and `modules/platform_native/` are deleted or reduced only if they still own some clearly documented non-output responsibility |
| OUT-10 | done | Update generated module metadata and any registration tests affected by the module graph change | OUT-08, OUT-09 | Module discovery, generated registries, and tests all reflect the new ownership model cleanly |

### Phase C Notes

- If either platform module still has a real non-output responsibility by the time retirement happens, document that explicitly and rename or reshape it rather than leaving a misleading module in place.
- Do not leave dormant registration code behind in the retired modules.

Phase C completion notes:

- `modules.json` now enables `outputs` directly.
- The retired platform registration modules were removed instead of being left behind as misleading wrappers.
- Generated module registration and native tests were updated to construct `OutputsModule`.

## Phase D - Validation, Documentation, And Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| OUT-11 | done | Add native and target-appropriate coverage proving the consolidated module registers the expected output types per platform | OUT-07, OUT-08 | Tests prove the active build exposes the right built-in descriptors and does not leak descriptors from the wrong platform |
| OUT-12 | done | Update architecture docs to describe `outputs` as the built-in output registration owner | OUT-08 | Relevant docs no longer describe `platform_arduino` or `platform_native` as the module-owned registration point for output types |
| OUT-13 | done | Document the file-size and split expectations inside the new module so future output work preserves readability | OUT-03, OUT-12 | The repo has durable guidance stating that output descriptor work should remain split by concern and should not regress into giant mixed-responsibility files |
| OUT-14 | done | Verify that hardware-claim and output-capability flows still align with the `HardwareManager` integration backlog after consolidation | OUT-11 | The consolidation does not sever the assumptions already captured in `996-hardware-manager-integration-backlog.md`, and any follow-on dependency is documented rather than silently changed |

### Phase D Notes

- Native validation passed after the consolidation, including the output-related native test coverage.
- The `pico2w` target build passed with the consolidated module in place.
- The consolidation preserved the existing `OutputFactory` seam, so hardware-claim and output-capability flows continue to pass through the same rendering/runtime ownership path tracked by the `HardwareManager` backlog.

Validation snapshot:

- `PIO Test native_tests`: passed with `170` test cases succeeded.
- `PIO Build pico2w`: passed.

## Success Criteria

- Built-in output registration is owned by one `outputs` module.
- Platform-specific output contributions are selected by compile-time platform guards rather than by separate platform registration modules.
- `platform_arduino` and `platform_native` no longer exist as thin output-registration wrappers.
- Platform runtime bootstrap and adapter code remains under `src/platform/` rather than getting pulled into the output module.
- The new output module is organized into small, focused files that are easy to navigate.
- Tests prove that each build target registers only the output types appropriate for that platform.
- Architecture docs describe the new ownership clearly enough that future work does not recreate the old split.

## Primary Risks

- A superficial consolidation could simply merge the current large headers into an even larger and less understandable file.
- Shared-helper extraction could become a vague generic utility layer that hides platform-specific behavior instead of clarifying it.
- Module retirement could leave stale module metadata or generated registration code behind.
- Output registration ownership could become ambiguous again if platform bootstrap code starts reabsorbing descriptor selection logic.
- Consolidation work could accidentally disturb `HardwareManager` or output-capability assumptions if those seams are not validated after the move.

## Suggested Execution Order

1. Create the `outputs` module skeleton and lock the ownership decision.
2. Define the intended file boundaries before moving descriptor logic.
3. Move Arduino descriptor contributions into small platform-scoped contributor files under `modules/outputs/`.
4. Move native descriptor contributions into small platform-scoped contributor files under `modules/outputs/`.
5. Add one compile-time guarded registration assembly seam for the consolidated module.
6. Switch `modules.json` to the new module and retire the old platform registration modules.
7. Update tests, generated module metadata, and docs together so the ownership model changes cleanly.
8. Confirm the consolidated module still aligns with the hardware-manager and output-capability backlogs.

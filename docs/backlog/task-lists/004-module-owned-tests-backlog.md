# PicoLED Module-Owned Tests Backlog

Purpose: make unit tests a first-class part of the module system so module-owned code is covered by module-owned tests, native test selection follows module selection, and the centralized native test lane becomes a thin harness rather than the long-term home for module-specific suites.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/03-module-system.md`
- `docs/vision-plan/09-build-system.md`
- `docs/usage/selected-module-manifest-contract.md`
- `test/README.md`
- `modules/README.md`

## Problem Statement

The repo already treats modules as the first-class build-time unit for firmware and web code, but not for tests.

Today, module enablement is resolved through `modules/<name>/Module.cmake`, generated manifests, and target-specific enabled-module lists in the root `CMakeLists.txt`. Native unit tests bypass that structure. The native test target currently globs `test/test_native/*.cpp`, and `test/test_native/test_main.cpp` manually enumerates the suite entrypoints. That means the tests that cover a module are owned by a centralized root test lane rather than by the module that owns the production code, and test inclusion does not follow the generated module-list workflow already used for the main app.

That split creates several problems:

- Module ownership is incomplete because the owning module does not carry the unit tests that define its expected behavior.
- Adding or moving module behavior often requires editing unrelated centralized test files and the consolidated suite registry.
- The `native_tests` module selection list controls compiled runtime code, but it does not explicitly describe which module tests should participate.
- There is no standard co-located path for module test sources, fixtures, or test-only helpers.
- The current test tree mixes module coverage, app-level coverage, and cross-module coverage into one flat lane that does not communicate ownership.

## Audit Summary

### Current module build model

- Production module sources are declared through `lumalink_declare_module(...)` in `modules/<name>/Module.cmake`.
- Selected production module sources and include directories are emitted into the selected-module manifest at configure time.
- `native_app`, `native_tests`, and `pico2w` each use a target-specific enabled-module list in the root `CMakeLists.txt`.

### Current native test model

- `lumalink_native_tests` and `lumalink_native_tests_no_openapi` now combine root-owned suites from `test/test_native/` with selected module-owned suites declared through `TEST_SOURCE_ROOTS`.
- `test/test_native/test_main.cpp` now consumes a generated suite registry header instead of a hand-maintained entrypoint list.
- Shared native test support currently lives under `test/native/include` and `test/support/include`.
- Root-owned suites are now explicitly split between `test/test_native/app/` and `test/test_native/integration/`.
- Co-located module-native test roots now exist under `modules/effects_core/tests/native/`, `modules/fire/tests/native/`, and `modules/presets/tests/native/`; migration is still in progress.

### Current ownership mismatch

- `modules/http`, `modules/outputs`, `modules/frontend_render_stream`, and `modules/frontend_core` still participate in module selection without declaring module-owned native tests through the same seam.
- Some remaining module-specific tests still live in the root integration lane as temporary holdouts.
- Some native tests cover app-owned or kernel-owned code under `src/`; those should not be forced into arbitrary modules just to satisfy a layout preference.

### Ownership audit snapshot

- `effects_core` owned: `test_a4_colorloop_effect`, `test_a4_complement_overlay`, `test_a4_fill_effect`, `test_a4_flicker_overlay`, `test_a4_intensity_in_space_overlay`, `test_a4_intensity_in_time_overlay`, `test_a4_sparkle_overlay`, `test_a4_sweep_effect`, `test_a4_waveform_engine`, `test_a4_fixedq`, `test_a4_rate_fixed_point`, `test_a4_palette_config_phase_a`, `test_a4_effect_manager`, `test_a5_scene_expression`, `test_a5_palette_manager`, `test_a5_scene_manager`
- `fire` owned: `test_a4_fire_chroma_palette`
- `presets` owned: `test_a2_preset_value_store`
- App-owned under `src/`: `test_a1_hardware_manager_resources`, `test_a2_configuration_manager_defaults`, `test_a2_configuration_manager_roundtrip`, `test_a3_output_factory`, `test_a4_tasks`, `test_a4_render_command_queue`, `test_a8_logger`
- Cross-module integration: `test_a3_phase1_json_specs`, `test_a3_phase2_json_specs`, `test_a3_phase3_json_specs`, `test_a3_phase4_scene_json_specs`, `test_a3_phase5_rendering_json_specs`, `test_a3_phase6a_stream_json_specs`, `test_a4_palette_sampling`, `test_a4_render_pipeline`, `test_a5_scene_application`, `test_a5_app_runtime_startup`
- HTTP backlog holdouts: `test_a9_http_rendering`, `test_a9_http_non_rendering`

### Migration snapshot

- Migrated to module-local native test roots under `modules/effects_core/tests/native/`: `test_a4_colorloop_effect`, `test_a4_complement_overlay`, `test_a4_fill_effect`, `test_a4_flicker_overlay`, `test_a4_intensity_in_space_overlay`, `test_a4_intensity_in_time_overlay`, `test_a4_sparkle_overlay`, `test_a4_sweep_effect`, `test_a4_fixedq`, `test_a4_rate_fixed_point`, `test_a4_palette_config_phase_a`, `test_a4_effect_manager`, `test_a4_waveform_engine`, `test_a4_wipe_effect`, `test_a5_scene_expression`, `test_a5_palette_manager`, `test_a5_scene_manager`
- Migrated to module-local native test roots under `modules/fire/tests/native/`: `test_a4_fire_chroma_palette`
- Migrated to module-local native test roots under `modules/presets/tests/native/`: `test_a2_preset_value_store`
- Root-owned app tests now live under `test/test_native/app/`.
- Root-owned integration tests and temporary holdouts now live under `test/test_native/integration/`.
- Current lightweight audit result for the `native_tests` selection manifest: `effects_core`, `fire`, and `presets` declare module-owned native test roots; `outputs`, `http`, `frontend_render_stream`, and `frontend_core` still do not.
- The standalone `lumalink_native_tests_no_openapi` build and ctest run pass with the same generated suite registry and selected module-owned suite layout.

## Goals

- Make module-owned unit tests live with the module that owns the covered production code.
- Make native test participation follow module selection instead of a blind root test glob.
- Keep a shared native harness, test support, and common fixtures where centralization is actually useful.
- Distinguish clearly between module-owned unit tests, app-owned unit tests, and cross-module integration tests.
- Update module authoring guidance so new modules define ownership for production code and unit tests together.

## Non-Goals

- Replacing Unity or redesigning the native test framework in the same change.
- Forcing every existing test into a module when the covered code is app-owned under `src/`.
- Converting device smoke tests or other non-native lanes into the same structure immediately.
- Turning build-time module selection into runtime module discovery or loadable plugins.

## Key Design Constraints

- Root `CMakeLists.txt` remains the source of truth for active module selection per build target.
- Test ownership should reuse the module declaration seam rather than inventing a parallel ad hoc registry.
- Module test inclusion should be driven by generated build artifacts derived from the selected-module set, in the same way the main app uses generated module-list inputs rather than hand-maintained source inclusion.
- A disabled module for the `native_tests` profile must not silently contribute test sources to the native test binary.
- The native test harness may remain consolidated as one executable if that stays the most pragmatic build shape; first-class ownership does not require one binary per module.
- The repo still needs one clear home for tests that cover app-owned `src/` code or multi-module integration behavior.
- Any module-test metadata added to manifests or schemas should stay minimal and justified by a live consumer.

## Recommended End State

The target shape is:

1. Each module can declare native unit test roots as part of its module declaration, alongside its production source roots.
2. Module-owned native unit tests live under a consistent co-located path such as `modules/<name>/tests/native/`.
3. The native test build collects module-owned test sources from the selected modules for the `native_tests` target through a generated module-test list or equivalent generated registry, instead of globbing the flat root test lane.
4. The centralized native test harness remains responsible only for shared support, common setup or teardown plumbing, and consuming generated suite-registration glue.
5. Tests that cover app-owned `src/` code remain outside module directories in a clearly named root-owned test area.
6. Cross-module integration tests live in an explicit integration-oriented root test area rather than being arbitrarily assigned to one module.
7. Module creation guidance treats unit tests as part of the normal module authoring contract rather than an optional afterthought.

## Recommended Starting Assumptions

- Prefer adding test ownership to `Module.cmake` first because build-time selection authority already lives there.
- Prefer a generated module-test list or generated suite-registration artifact over filesystem inference or hand-maintained central test source lists.
- Do not require test metadata in `module.json` unless a non-CMake tool proves it needs that data.
- Keep `test/native/include` and `test/support/include` as shared harness or support roots rather than duplicating helpers into every module.
- Treat `test/test_native/` as a temporary migration bucket that should shrink toward harness-only responsibilities.

### MOT-03 Selected Inclusion Strategy

Selected direction:

- Module-owned native test inclusion should follow the same generated-list pattern used for production module inclusion.
- The build should derive the participating module-test sources from the selected module set for `native_tests`, then generate the inclusion or registration artifact consumed by the native test target.
- Avoid root-level globs and avoid a long hand-maintained suite list in `test_main.cpp`.

Rationale:

- This keeps module test participation aligned with the same build-time authority that already decides which modules are active.
- It prevents the native test lane from drifting away from selected-module reality.
- It preserves a consolidated native test executable without preserving a centralized ownership model.

---

## Phase 0 - Test Ownership Audit And Contracts

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MOT-00 | done | Capture the current mapping from native test files to the production owners they actually cover | none | The backlog or a supporting note identifies which existing tests belong to modules, which belong to app-owned `src/` code, and which are integration tests |
| MOT-01 | done | Define the canonical module-local native test path and naming convention | MOT-00 | One documented path and naming rule exists for module-owned native test sources and optional test-only helpers |
| MOT-02 | done | Define what remains outside modules: app-owned tests, integration tests, harness code, and shared support | MOT-00 | The repo has an explicit ownership rule for root-owned tests so co-location does not become cargo culting |
| MOT-03 | done | Decide how the native runner discovers suites after migration: generated registry, self-registration, or another low-friction mechanism | MOT-00 | Selected: use generated inclusion or registration derived from the selected module set instead of a hand-maintained `test_main.cpp` extern list |
| MOT-04 | done | Decide whether test metadata lives only in `Module.cmake` or also in generated manifests or `module.json` | MOT-01 | Selected: native test roots live only in `Module.cmake` for now; the selected-module manifest remains production-focused and CMake keeps test collection as an internal build detail |

---

## Phase 1 - Module Test Declaration And Build Plumbing

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MOT-10 | done | Extend `lumalink_declare_module(...)` so a module can declare native test source roots and test include roots without special-case root CMake edits per module | MOT-01, MOT-04 | Module declarations can express module-owned native tests through the same module seam that already owns production sources |
| MOT-11 | done | Update `cmake/ModuleMetadata.cmake` collection logic so selected module tests can be gathered for the `native_tests` target in dependency-safe module order and emitted as generated build inputs | MOT-10 | CMake can produce a dependency-ordered generated module-test list or equivalent generated artifact for the selected test profile |
| MOT-12 | done | Update the native test targets so `lumalink_native_tests` and `lumalink_native_tests_no_openapi` consume generated selected-module test inputs instead of only `test/test_native/*.cpp` | MOT-11 | The native test executables are built from shared harness sources plus generated selected module-owned test sources |
| MOT-13 | done | Replace the current consolidated suite registration flow with generated suite inclusion or registration so adding a module-owned test does not require hand-editing a long central list | MOT-03, MOT-12 | A contributor can add a module-owned test without touching a fragile manual suite registry |
| MOT-14 | done | Keep root-owned test support narrow by separating harness glue from actual module-specific suite bodies | MOT-12, MOT-13 | The root test tree no longer acts as the default home for module behavior tests |

---

## Phase 2 - Ownership-Based Test Migration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MOT-20 | done | Create module-local native test folders for the currently selected modules that already have clear unit-test coverage in the consolidated lane | MOT-01, MOT-12 | The repo has canonical co-located test directories under the relevant module roots |
| MOT-21 | doing | Migrate existing module-specific native tests out of `test/test_native/` and into their owning modules without changing behavior | MOT-20 | Module-owned tests live beside module-owned production code and still run under the consolidated native test executable |
| MOT-22 | done | Move app-owned and kernel-owned tests into an explicit root-owned area so `test/test_native/` no longer pretends to own everything | MOT-02, MOT-21 | Remaining root-owned tests are clearly about app or kernel code rather than module-local behavior |
| MOT-23 | done | Create an explicit home for cross-module integration tests that should not be assigned to one module | MOT-02, MOT-21 | Integration coverage has a named location and policy distinct from module-owned unit tests |
| MOT-24 | todo | Review module-specific fixtures and test helpers to keep only genuinely shared helpers in the root support tree | MOT-21 | Module-specific test scaffolding lives with the module unless it is reused broadly enough to justify centralization |

---

## Phase 3 - Documentation And Authoring Rules

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MOT-30 | done | Update `modules/README.md` so creating a module includes creating or intentionally deferring module-owned native tests | MOT-20 | Module authoring guidance treats tests as part of normal module ownership |
| MOT-31 | done | Update `test/README.md` to explain the split between module-owned tests, app-owned tests, integration tests, and shared support | MOT-22, MOT-23 | The test layout doc matches the implemented ownership model |
| MOT-32 | done | Update build docs if native test source selection or generated manifests gain module-test responsibilities | MOT-12 | `docs/vision-plan/09-build-system.md` and related docs no longer describe the old root-glob-only test model |
| MOT-33 | done | Update module system docs if module declarations gain test roots or other first-class test metadata | MOT-10 | `docs/vision-plan/03-module-system.md` reflects the new test ownership seam |

---

## Phase 4 - Verification And Enforcement

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| MOT-40 | done | Add focused native build and test verification for the new module-owned test collection path | MOT-21 | Native configure, build, and test flows stay green after module-owned test migration |
| MOT-41 | done | Add a lightweight audit or CI check that reports selected modules with production code but no declared native unit tests, once the migration baseline is stable | MOT-30, MOT-40 | Missing module-owned native test coverage becomes visible without blocking early migration work unnecessarily |
| MOT-42 | done | Confirm that the no-OpenAPI test variant still exercises the same selected module-owned suites under its compile-definition differences | MOT-12, MOT-40 | Both native test executables stay aligned on suite ownership and discovery |

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| DEC-MOT-1 | done | Should module-owned native tests be declared through `TEST_SOURCE_ROOTS` style arguments on `Module.cmake`, or should they be inferred by convention from the filesystem alone? | Selected: declare module-owned native tests explicitly through the module declaration seam so generated test inclusion uses the same ownership model as production sources |
| DEC-MOT-2 | done | Should the selected-module manifest carry module-test roots, or should CMake keep that as an internal build detail? | Selected: keep native test roots as an internal CMake detail for now. `Module.cmake` declares them, `cmake/ModuleMetadata.cmake` collects them, and the selected-module manifest remains production-focused until a real downstream consumer needs test metadata. |
| DEC-MOT-3 | done | What is the lowest-friction replacement for the manual suite list in `test_main.cpp`? | Selected: generated suite inclusion or registration derived from the selected module-test inputs, mirroring the generated module-list approach used by the main app |
| DEC-MOT-4 | done | Should module-owned frontend tests eventually follow the same co-location model, or should this backlog stay native-firmware only? | Done: frontend web tests are now co-located with their owning modules (`frontend_outputs`, `frontend_palettes_manager`, `frontend_scenes_manager`, `frontend_render_stream`). Tests in external modules resolve shared packages via `resolve.dedupe` in the `frontend_core` Vite config. This backlog remains scoped to native firmware unit tests. |

## Source References

- `CMakeLists.txt`
- `cmake/ModuleMetadata.cmake`
- `tools/gen_module_list.py`
- `modules/README.md`
- `test/README.md`
- `test/test_native/test_main.cpp`
- `docs/vision-plan/03-module-system.md`
- `docs/vision-plan/09-build-system.md`
- `docs/usage/selected-module-manifest-contract.md`
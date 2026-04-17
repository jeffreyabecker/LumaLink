# Native Test Scope Rationalization Backlog

Purpose: define and sequence the work needed to shrink over-broad native-host suites, keep spec-based serialization coverage confined to focused codec/spec tests, and establish a maintainable suite inventory with one clear seam per test file.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `test/README.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/cqrs-contract-boundaries.md`
- `docs/vision-plan/16-effect-settings-spec-and-scene-resolution.md`
- `docs/backlog/task-lists/003-effect-parameter-schema-migration-backlog.md`

## Problem Statement

The native test lane is currently split between:

- focused module-owned behavior tests that usually exercise one narrow seam
- older root-owned integration and contract buckets that often test multiple related concerns at once

The over-broad cases create several recurring problems:

- failures are harder to localize because one suite wires together multiple owners and boundaries
- test setup often boots managers, catalogs, filesystems, or whole app surfaces to verify a small helper or codec behavior
- spec-based serialization checks are duplicated outside the focused spec suites that should own that coverage
- some legacy suites still preserve descriptor-era assumptions that are already on the removal path

The immediate policy correction is explicit:

- do not test spec-based serialization or schema generation outside focused codec/spec suites that own a custom codec or published contract surface

That rule means manager and service tests should not perform generic parse and serialize round-trip assertions just because the owner type happens to be serializable.

Under that rule, `modules/effects_core/tests/native/test_a5_scene_manager.cpp` is not an acceptable manager-suite shape and should be dropped rather than preserved as a mixed manager-plus-spec bucket.

This review also locks three broader cleanup decisions:

- remove the full root-owned `test_a3_phaseX_json_specs` family rather than preserving a permanent phase-bucket contract lane
- move scene-application coverage out of root-owned integration and into the effects module alongside the owning scene service
- delete the disabled HTTP placeholder suites instead of carrying them forward as active inventory

## Canonical Test Scope Rules

### 1. One suite, one seam

Each test file should have one primary reason to fail.

Allowed primary seams include:

- pure behavioral unit logic
- owner-local persistence behavior
- focused custom codec or schema contract behavior
- justified cross-module integration behavior

Avoid mixing those seams in one file.

### 2. Spec-based serialization coverage stays focused

Spec-based serialization, deserialization, schema generation, and MsgPack round-trip checks are allowed only in focused codec/spec suites that directly own or validate a custom codec or published contract.

Examples of acceptable homes:

- focused module-owned custom codec suites such as `SampleOptionsSpec`
- narrow contract tests for transport envelopes or published DTOs

Examples of unacceptable homes:

- root-owned phase-bucket contract families such as `test_a3_phaseX_json_specs`
- manager tests
- service tests
- effect behavior tests
- integration tests whose real concern is runtime behavior rather than codec publication

### 3. Manager and service tests must not be proxy codec tests

If a manager test needs serialized input, prefer:

- constructing owner records directly in memory
- using already-focused contract tests to validate codec correctness elsewhere

Do not add round-trip parse and serialize assertions to manager suites unless the manager itself owns a custom codec seam that is not already covered by a focused codec suite.

### 4. Integration tests need a concrete cross-owner justification

Root-owned integration tests are appropriate only when the behavior under test genuinely spans owners or boundaries, such as:

- app bootstrap wiring
- render command publication crossing from configured state into render runtime
- end-to-end pipeline behavior that cannot be proven at lower seams

Integration tests should not be used as the default place to test helpers, codecs, descriptors, or single-owner behavior.

### 5. Module-local behavior belongs in module-owned suites

Behavior that is owned by one module should live under `modules/<name>/tests/native/` whenever possible.

Root-owned `test/test_native/integration/` should remain a small inventory of true cross-module or app-owned flows.

### 6. Disabled placeholder suites are not valid steady-state inventory

Disabled placeholder suites may be temporarily useful during rewrites, but they should be treated as backlog items to delete or replace rather than as stable coverage.

## Classification Labels

- `focused-unit`: narrow behavior or helper logic with one primary owner
- `focused-contract`: narrow codec, schema, or published DTO contract coverage
- `focused-persistence`: narrow owner-local storage and reload behavior
- `justified-integration`: cross-owner or app bootstrap flow that merits an integration harness
- `over-broad`: mixes multiple seams or boots significantly more system than the assertion requires
- `disabled-placeholder`: intentionally disabled and not real coverage
- `legacy-removal-candidate`: tied to descriptor-era or transitional contracts that should be reduced or deleted

## Current Native Test Matrix

### Root-Owned App Suites

| Suite | Current Classification | Primary Seam | Recommendation |
|---|---|---|---|
| `test/test_native/app/test_a1_hardware_manager_resources.cpp` | `focused-unit` | hardware allocation rules | keep |
| `test/test_native/app/test_a2_configuration_manager_roundtrip.cpp` | `focused-persistence` | typed config storage and format switching | keep for now; revisit if typed config helpers are retired |
| `test/test_native/app/test_a3_output_factory.cpp` | `focused-unit` | output factory registration and build smoke | keep |
| `test/test_native/app/test_a4_render_command_queue.cpp` | `focused-unit` | queue ownership and concurrency | keep |
| `test/test_native/app/test_a4_tasks.cpp` | `focused-unit` | task registry lifecycle | keep |
| `test/test_native/app/test_a8_logger.cpp` | `focused-unit` | nil sink behavior | keep |

### Root-Owned Integration And Contract Suites

| Suite | Current Classification | Primary Seam | Recommendation |
|---|---|---|---|
| `test/test_native/integration/test_a3_phase1_json_specs.cpp` | `legacy-removal-candidate` | root-owned foundational phase bucket | delete and re-home only still-needed owner-local codec coverage |
| `test/test_native/integration/test_a3_phase2_json_specs.cpp` | `legacy-removal-candidate` | root-owned output-definition phase bucket | delete with descriptor-era coverage rather than preserve the phase bucket |
| `test/test_native/integration/test_a3_phase3_json_specs.cpp` | `legacy-removal-candidate` | root-owned mixed phase bucket | delete and re-home only still-needed owner-local codec coverage |
| `test/test_native/integration/test_a3_phase4_scene_json_specs.cpp` | `legacy-removal-candidate` | root-owned scene phase bucket | delete after preserving only still-needed scene codec coverage in owner-local focused suites |
| `test/test_native/integration/test_a3_phase5_rendering_json_specs.cpp` | `legacy-removal-candidate` | root-owned rendering phase bucket | delete and re-home only still-needed custom codec or factory checks |
| `test/test_native/integration/test_a3_phase6a_stream_json_specs.cpp` | `legacy-removal-candidate` | root-owned stream phase bucket | delete and move envelope coverage to a focused owner-local suite only if still justified |
| `test/test_native/integration/test_a4_palette_sampling.cpp` | `over-broad` | palette selection assertions through full rendering stack | reduce to one thin end-to-end smoke or delete after lower-seam coverage is sufficient |
| `test/test_native/integration/test_a4_render_pipeline.cpp` | `over-broad` | mixed pipeline scheduling, manager command emission, helper timing, and diff behavior | split into smaller seam-specific suites |
| `test/test_native/integration/test_a5_app_runtime_startup.cpp` | `justified-integration` | app bootstrap and task/service wiring | keep |
| `test/test_native/integration/test_a5_scene_application.cpp` | `over-broad` | scene application behavior through full app bootstrap | move into the effects module beside the scene service and keep only owner-local behavior there |
| `test/test_native/integration/test_a9_http_non_rendering.cpp` | `disabled-placeholder` | none | delete |
| `test/test_native/integration/test_a9_http_rendering.cpp` | `disabled-placeholder` | none | delete |

### Module-Owned Suites

| Suite | Current Classification | Primary Seam | Recommendation |
|---|---|---|---|
| `modules/presets/tests/native/test_a2_preset_value_store.cpp` | `focused-persistence` | preset key and payload storage | keep |
| `modules/fire/tests/native/test_a4_fire_chroma_palette.cpp` | `focused-unit` | fire palette and overlay behavior | keep |
| `modules/effects_core/tests/native/test_a4_complement_overlay.cpp` | `focused-unit` | overlay behavior | keep |
| `modules/effects_core/tests/native/test_a4_colorloop_effect.cpp` | `focused-unit` | effect behavior | keep |
| `modules/effects_core/tests/native/test_a4_effect_manager.cpp` | `focused-unit` | effect registration ownership | keep |
| `modules/effects_core/tests/native/test_a4_fill_effect.cpp` | `focused-unit` | effect behavior | keep |
| `modules/effects_core/tests/native/test_a4_flicker_overlay.cpp` | `focused-unit` | overlay behavior | keep |
| `modules/effects_core/tests/native/test_a4_fixedq.cpp` | `focused-unit` | fixed-point helper behavior | keep |
| `modules/effects_core/tests/native/test_a4_intensity_in_space_overlay.cpp` | `focused-unit` | overlay behavior | keep |
| `modules/effects_core/tests/native/test_a4_intensity_in_time_overlay.cpp` | `focused-unit` | overlay behavior | keep |
| `modules/effects_core/tests/native/test_a4_palette_config_phase_a.cpp` | `focused-contract` | palette configuration contract seam | keep if still needed after schema cutover |
| `modules/effects_core/tests/native/test_a4_rate_fixed_point.cpp` | `focused-unit` | rate math helpers | keep |
| `modules/effects_core/tests/native/test_a4_sparkle_overlay.cpp` | `focused-unit` | overlay behavior | keep |
| `modules/effects_core/tests/native/test_a4_sweep_effect.cpp` | `focused-unit` | effect behavior | keep |
| `modules/effects_core/tests/native/test_a4_waveform_engine.cpp` | `focused-unit` | waveform engine math | keep |
| `modules/effects_core/tests/native/test_a4_wipe_effect.cpp` | `focused-unit` | effect behavior | keep |
| `modules/effects_core/tests/native/test_a5_effect_settings_normalization.cpp` | `focused-contract` | public-settings decode and normalization | keep |
| `modules/effects_core/tests/native/test_a5_palette_manager.cpp` | `focused-persistence` | palette manager lookup and persistence | keep, but do not expand codec assertions here |
| `modules/effects_core/tests/native/test_a5_sample_options_spec.cpp` | `focused-contract` | sample-options custom codec and schema | keep |
| `modules/effects_core/tests/native/test_a5_scene_expression.cpp` | `focused-unit` | scene expression parsing and evaluation | keep |
| `modules/effects_core/tests/native/test_a5_scene_manager.cpp` | `over-broad` | scene manager persistence plus spec-based parse/serialize round-trips | drop entire suite under the focused-codec-only rule; reintroduce only narrow non-codec manager tests if still needed |

## Immediate Policy Implications

### `modules/effects_core/tests/native/test_a5_scene_manager.cpp`

This file currently combines:

- scene-manager persistence and lookup behavior
- direct parse helpers for `SceneDefinitionDocumentSpec`
- direct serialize helpers for `SceneDefinitionDocumentSpec`
- full scene document and record round-trip assertions

That shape violates the focused-codec-only rule for spec-based serialization.

Decision:

- drop the entire suite rather than trying to preserve it as a mixed manager-plus-contract file

Replacement strategy:

- keep only owner-local scene codec coverage that is still genuinely needed after the phase-bucket cleanup
- keep scene-expression behavior in `modules/effects_core/tests/native/test_a5_scene_expression.cpp`
- add back only narrow scene-manager persistence or lookup tests if there is manager-owned behavior not already covered elsewhere

### `test/test_native/integration/test_a3_phaseX_json_specs.cpp`

These files preserve a phase-bucket organization that is no longer a valid long-term ownership model.

They currently combine root-owned contract inventory with one or more of:

- descriptor-era assumptions on removal paths
- owner-local codec checks that should live beside the owner if they survive at all
- schema generation checks that are duplicated elsewhere

Decision:

- delete the full `test_a3_phaseX_json_specs` family rather than splitting and preserving the phase buckets

Replacement strategy:

- keep only owner-local custom codec tests that still prove behavior not covered elsewhere
- prefer focused module-owned contract suites over root-owned phase aggregations
- delete descriptor-era coverage instead of migrating it forward

### `test/test_native/integration/test_a3_phase5_rendering_json_specs.cpp`

This file currently mixes:

- config document round trips
- custom output-type decode and encode behavior
- output-factory registration and runtime bus construction

Decision:

- do not preserve the file as a root phase bucket; only re-home any still-needed custom codec or factory checks into focused owner-local suites

### `test/test_native/integration/test_a5_scene_application.cpp`

This file currently verifies scene-application behavior through a full app bootstrap harness.

Decision:

- move the surviving coverage into the effects module alongside the scene service and related scene ownership seams

Replacement strategy:

- keep root-owned integration focused on app bootstrap only
- move scene-application behavior checks to `modules/effects_core/tests/native/`
- avoid reintroducing spec round-trip coverage in the moved suite

### `test/test_native/integration/test_a4_render_pipeline.cpp`

This file currently mixes:

- render pipeline schedule and output timing
- rendering-manager command publication
- base-effect lifecycle timing
- helper math and diff ordering behavior

Decision:

- split by seam and keep only true integration behavior in the pipeline suite

### `test/test_native/integration/test_a9_http_non_rendering.cpp` and `test/test_native/integration/test_a9_http_rendering.cpp`

These files are disabled placeholders and do not provide live coverage.

Decision:

- delete both files instead of carrying them forward as active inventory

## Exit Criteria

The rationalization effort is complete when:

- every surviving native suite has one clear primary seam
- spec-based serialization tests live only in focused codec/spec suites
- manager and service suites do not contain generic spec round-trip assertions
- root-owned integration coverage is limited to justified cross-owner flows
- disabled placeholder suites are either removed or replaced by real coverage
- the suite inventory in this document matches the actual current tree

## Phase A - Policy Lock And Inventory Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NTS-01 | todo | Lock the native-test scope rules in docs and backlog guidance | none | The focused-codec-only rule and one-seam-per-suite rule are documented and reviewable |
| NTS-02 | todo | Review all root-owned native suites against the classification labels in this backlog | NTS-01 | Each root-owned suite has an explicit keep, split, delete, or migrate decision |
| NTS-03 | todo | Review all module-owned native suites against the same policy | NTS-01 | Each module-owned suite has an explicit keep, split, delete, or migrate decision |
| NTS-04 | todo | Remove stale references to nonexistent restoration backlog docs from disabled placeholder suites | NTS-02 | Disabled placeholders no longer reference missing task-list files |

## Phase B - Remove Mixed Codec Coverage From Non-Codec Owners

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NTS-10 | todo | Delete `modules/effects_core/tests/native/test_a5_scene_manager.cpp` as a mixed manager-plus-spec suite | NTS-03 | The suite is removed from the tree and registry |
| NTS-11 | todo | Confirm `test/test_native/integration/test_a3_phase4_scene_json_specs.cpp` fully owns required scene spec coverage after scene-manager suite deletion | NTS-10 | Scene document and request contract coverage remains focused and sufficient |
| NTS-12 | todo | Reintroduce only narrow scene-manager behavior tests if uncovered manager-owned persistence or lookup logic remains | NTS-10, NTS-11 | Any replacement scene-manager suite contains no generic spec round-trip helpers |
| NTS-13 | todo | Audit remaining manager and service suites for hidden parse or serialize round-trip assertions | NTS-02, NTS-03 | No manager or service suite violates the focused-codec-only rule |

## Phase C - Remove Legacy Root-Owned Phase Buckets

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NTS-20 | todo | Delete `test/test_native/integration/test_a3_phase1_json_specs.cpp` and preserve only still-needed owner-local codec coverage elsewhere | NTS-02 | The foundational phase bucket is gone and no duplicate root-owned contract bucket remains |
| NTS-21 | todo | Delete `test/test_native/integration/test_a3_phase2_json_specs.cpp` with the descriptor-era output-definition path | NTS-02 | Root-owned phase coverage is removed instead of migrated forward |
| NTS-22 | todo | Delete `test/test_native/integration/test_a3_phase3_json_specs.cpp` and re-home only still-needed owner-local codec tests | NTS-02 | Mixed phase-bucket coverage no longer exists |
| NTS-23 | todo | Delete `test/test_native/integration/test_a3_phase4_scene_json_specs.cpp` after preserving only still-needed owner-local scene codec coverage | NTS-02, NTS-10, NTS-11 | Scene contract coverage is no longer owned by a root phase bucket |
| NTS-24 | todo | Delete `test/test_native/integration/test_a3_phase5_rendering_json_specs.cpp` and re-home only still-needed custom codec or factory checks | NTS-02 | Rendering contract coverage is no longer preserved as a phase bucket |
| NTS-25 | todo | Delete `test/test_native/integration/test_a3_phase6a_stream_json_specs.cpp` and re-home envelope coverage to a focused owner-local contract suite only if still justified | NTS-02 | Stream contract coverage is no longer preserved as a root phase bucket |
| NTS-26 | todo | Remove descriptor-era contract coverage that becomes obsolete under schema cutover | NTS-20, NTS-21, NTS-22, NTS-24 | Legacy descriptor tests no longer survive without a live owner |

## Phase D - Shrink Over-Broad Integration Harnesses

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NTS-30 | todo | Split `test_a4_render_pipeline.cpp` into smaller seam-specific suites | NTS-02 | Pipeline integration, command emission, helper timing, and diff behavior no longer share one file |
| NTS-31 | todo | Reduce `test_a4_palette_sampling.cpp` to one justified end-to-end smoke or delete it if lower-seam coverage makes it redundant | NTS-30 | Palette behavior is not primarily tested through full pipeline wiring |
| NTS-32 | todo | Move `test_a5_scene_application.cpp` into `modules/effects_core/tests/native/` and keep only owner-local scene-service behavior there | NTS-10, NTS-12 | Scene-application coverage lives with the owning module and no longer boots the full app by default |
| NTS-33 | todo | Keep `test_a5_app_runtime_startup.cpp` as the explicit bootstrap wiring integration suite and resist unrelated additions | NTS-02 | App-start integration coverage remains narrow and justified |

## Phase E - Disabled And Transitional Suite Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| NTS-40 | todo | Delete `test_a9_http_rendering.cpp` and `test_a9_http_non_rendering.cpp` immediately | NTS-02 | The disabled HTTP placeholders are removed from the active tree |
| NTS-41 | todo | Revisit ignored-suite handling in `test/test_native/test_main.cpp` after palette-sampling suite cleanup | NTS-31 | Consolidated runner ignore list reflects only intentional active decisions |
| NTS-42 | todo | Reconcile suite names and ownership after each deletion or move so the matrix stays current | NTS-20, NTS-21, NTS-22, NTS-23, NTS-24, NTS-25, NTS-30, NTS-32, NTS-40 | This backlog remains an accurate inventory rather than a stale snapshot |

## Sequencing Notes

- Apply the focused-codec-only rule before splitting the largest integration files so the replacement boundaries stay clear.
- Delete mixed manager-plus-spec suites rather than preserving them out of convenience.
- When in doubt, keep the focused module-owned test and delete the broader root-owned duplicate.
- If a suite cannot be described in one sentence without the word "and" appearing more than once, it is probably over-broad.
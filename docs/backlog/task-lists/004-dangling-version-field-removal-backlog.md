# Dangling Version Field Removal Backlog

Purpose: capture the audit results for object-level integer version fields and sequence the work required to remove the ones that are currently dangling rather than live state-tracking or schema-contract fields.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Scope

Audit scope covered object fields and closely related members in `src/` and `modules/` with version-style names such as `schemaVersion`, `version`, `stateVersion`, `libraryVersion`, and `runtimeStateVersion`.

Excluded from scope:

- package and tool metadata such as `package.json`, `package-lock.json`, and `CMakePresets.json`
- generated artifacts that only mirror the current firmware contracts
- speculative architecture notes under `docs/backlog/plan/architecture/`

## Audit Result

Only one object-level integer version field currently looks dangling enough to remove:

| Field | Classification | Evidence | Notes |
|---|---|---|---|
| `SceneDefinitionRecord::version` | dangling/removable | Declared in `modules/effects_core/firmware/scenes/SceneManager.h`; required by `SceneDefinitionDocumentSpec` in `modules/effects_core/firmware/scenes/SceneJsonSpecs.h`; only validated as `!= 0` in `modules/effects_core/firmware/scenes/SceneManager.cpp` | No production code increments or compares it for concurrency, caching, or migration. It behaves as a required placeholder, not a live revision field. |

The remaining version-style fields audited in code are currently live and should not be removed as part of this backlog without a separate design change:

| Field | Why It Stays |
|---|---|
| `SceneDefinitionRecord::schemaVersion` | Guards persisted scene document shape during decode. |
| `HomepageSceneCurationDocument::schemaVersion` | Guards homepage scene curation document shape. |
| `HomepagePaletteCurationDocument::schemaVersion` | Guards homepage palette curation document shape. |
| `RuntimeControlSnapshot::schemaVersion` | Part of the runtime control surface contract. |
| `RuntimeControlSnapshot::stateVersion` | Exposes lifecycle-change sequencing from `NativeRuntimeHost`. |
| `ConfiguredRenderStateStore::stateVersion_` | Incremented on render-state mutations and returned by `RenderingManager`. |
| `RenderingManager::globalLightStateVersion_` | Incremented on light power and brightness mutations. |
| `SceneManager::libraryVersion_` | Incremented on scene library mutations. |
| `PresetValueStore::stateVersion_` | Incremented on preset set/remove mutations. |
| `NativeRuntimeHost::runtimeStateVersion_` | Incremented across native runtime lifecycle transitions. |
| `SystemControlMutationResult::{stateVersion, previousStateVersion}` | Returned by mutation APIs for conflict/change reporting. |
| `RenderingLookupResult::stateVersion` | Returned with rendering lookups so clients can correlate reads. |
| `RenderingOutputsView::stateVersion` | Returned with output list views. |
| `RenderingSegmentDefinitionsView::stateVersion` | Returned with segment-definition list views. |
| `RenderingMutationResult::{stateVersion, previousStateVersion}` | Returned by rendering mutations for conflict/change reporting. |
| `SceneApplyMutationResult::{stateVersion, previousStateVersion}` | Returned by scene application APIs for conflict/change reporting. |

## Removal Goals

- Remove `SceneDefinitionRecord::version` from the in-memory DTO, persisted scene document contract, and API schema.
- Preserve scene load behavior for existing stored documents, either through backward-compatible parsing or an explicit migration path.
- Update tests and documentation so scenes no longer require an inert `version` field.

## Non-Goals

- Do not remove `schemaVersion` fields that still guard persisted document shape.
- Do not remove `stateVersion` fields that power mutation results, client conflict detection, or runtime lifecycle snapshots.
- Do not remove `libraryVersion_` or other manager/member counters that are actively incremented in production code.

## Phase 0 - Decision And Compatibility Strategy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-00 | todo | Confirm the contract decision that scene definitions do not carry a per-object integer revision field and that `SceneDefinitionRecord::version` will be removed rather than activated | none | Decision is documented in the implementing PR or design note and this backlog remains the source of truth for scope |
| VFIELD-01 | todo | Choose the compatibility path for existing stored scenes: tolerate legacy input with `version`, run a one-time migration, or require manual cleanup in native test data only | VFIELD-00 | There is a single approved compatibility story before code removal begins |

## Phase 1 - Scene DTO And Codec Removal

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-10 | todo | Remove `version` from `SceneDefinitionRecord` and from the scene JSON spec in `modules/effects_core/firmware/scenes/SceneManager.h` and `modules/effects_core/firmware/scenes/SceneJsonSpecs.h` | VFIELD-01 | The scene DTO and serialized contract no longer define a `version` field |
| VFIELD-11 | todo | Remove the `record.version != 0` validation gate and any normalization or helper behavior that exists only to support the removed field | VFIELD-10 | Scene validation no longer depends on an inert integer version |
| VFIELD-12 | todo | If backward compatibility is required, implement the chosen legacy-read path so stored scene documents with `version` still load during the transition window | VFIELD-10 | Legacy documents are handled according to the Phase 0 decision and covered by tests |

## Phase 2 - Contract Surface Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-20 | todo | Update scene-related HTTP/OpenAPI contract generation so scene schemas no longer advertise `version` | VFIELD-10 | Generated OpenAPI and any contract snapshots stop exposing `version` on scene definitions |
| VFIELD-21 | todo | Update native tests and scene fixtures that currently set or assert scene `version` values | VFIELD-10 | All affected scene tests pass without using a `version` field |

## Phase 3 - Documentation Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-30 | todo | Update scene-storage and contract docs so examples and prose no longer require `version` on scene definitions | VFIELD-20 | Docs consistently describe scene definitions without a dangling per-object version field |
| VFIELD-31 | todo | Update any audit notes or backlog references that still describe scene `version` as required state | VFIELD-30 | No active planning docs contradict the new scene contract |

## Sequencing Notes

- Phase 0 must land first. Removing the field before choosing a compatibility path risks breaking persisted scene documents.
- Phase 1 is the code change that actually removes the dangling field.
- Phase 2 should land in the same change or immediately after Phase 1 so generated contracts and tests do not drift.
- Phase 3 is documentation follow-through and should not block the code removal once the implementation and tests are green.

## Source References

- `modules/effects_core/firmware/scenes/SceneManager.h`
- `modules/effects_core/firmware/scenes/SceneManager.cpp`
- `modules/effects_core/firmware/scenes/SceneJsonSpecs.h`
- `modules/effects_core/firmware/scenes/SceneApplicationService.h`
- `modules/effects_core/firmware/api/RenderingService.h`
- `src/kernel/SystemControlService.h`
- `src/platform/IRuntimeControlSurface.h`
- `src/kernel/ConfiguredRenderStateStore.h`
- `src/kernel/RenderingManager.h`
- `modules/native_runtime/firmware/NativeRuntimeHost.h`
- `modules/presets/firmware/PresetValueStore.h`
- `modules/effects_core/firmware/PaletteCatalogStore.h`
- `docs/vision-plan/15-scene-library-and-storage.md`
- `test/test_native/test_a3_phase4_scene_json_specs.cpp`
- `test/test_native/test_a5_scene_application.cpp`
- `test/test_native/test_a5_scene_manager.cpp`
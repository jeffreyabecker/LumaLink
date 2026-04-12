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

The audit no longer supports the earlier assumption that any of these version-style fields are carrying their weight. Current code shows a weaker pattern:

- version fields are incremented, copied into DTOs, or echoed through API results, but are not used to reject stale writes, guard reads, or enforce sequencing contracts
- schema-version fields are present in document contracts, but the codebase still needs an explicit justification for why hard-coded in-band version integers are preferable to other compatibility strategies
- internal manager counters and `previousStateVersion` reporting fields currently look observational only; they add noise unless a real compare-and-enforce contract is introduced

### Cleanup Candidates

These fields currently look dangling, observational, or otherwise removable unless a future change gives them real enforcement semantics or a stronger compatibility rationale:

| Field | Current Evidence | Notes |
|---|---|---|
| `SceneDefinitionRecord::schemaVersion` | Used as an in-band document field, but not as part of any richer migration or negotiation strategy | Candidate for replacement with codec-level compatibility handling. |
| `HomepageSceneCurationDocument::schemaVersion` | Present in the persisted shape, but still just a static integer field in the payload | Candidate for removal if document compatibility can be handled structurally. |
| `HomepagePaletteCurationDocument::schemaVersion` | Present in the persisted shape, but not obviously justified beyond convention | Candidate for removal if document compatibility can be handled structurally. |
| `RuntimeControlSnapshot::schemaVersion` | Present in the snapshot contract, but not part of an active negotiation or enforcement flow | Candidate for removal if the snapshot shape is already self-describing enough. |
| `SceneDefinitionRecord::version` | Required in the scene document contract and validated as non-zero, but not incremented or compared | Placeholder field. |
| `RuntimeControlSnapshot::stateVersion` | Populated from `NativeRuntimeHost`, but not used to gate any caller behavior in the audited code | Status token without enforcement. |
| `RenderingManager::configuredSegmentVersion_` | Incremented and returned through service APIs, but not checked by later mutations or reads | Internal counter noise unless optimistic concurrency is added. |
| `RenderingManager::outputVersion_` | Incremented and surfaced in output views/mutation results, but not used for guarding | Observational only. |
| `RenderingManager::segmentDefinitionVersion_` | Incremented and surfaced in definition views/mutation results, but not used for guarding | Observational only. |
| `RenderingManager::globalLightStateVersion_` | Returned by system-control mutations, but not used for any stale-write prevention | Observational only. |
| `SceneManager::libraryVersion_` | Incremented on library changes, but only exposed as a number rather than enforced | Internal manager counter noise. |
| `PresetValueStore::stateVersion_` | Incremented on mutation, but not used for any contract enforcement in the audited code | Internal manager counter noise. |
| `NativeRuntimeHost::runtimeStateVersion_` | Tracks lifecycle transitions and is copied into `RuntimeControlSnapshot`, but audited callers do not enforce against it | Observational lifecycle marker. |
| `SystemControlMutationResult::{stateVersion, previousStateVersion}` | Returned by mutation APIs, but audited callers do not supply expected versions or branch on returned versions | Reporting noise unless an optimistic concurrency contract is introduced. |
| `RenderingLookupResult::stateVersion` | Returned with lookups, but not used to guard later operations in the audited code | Reporting noise. |
| `RenderingOutputsView::stateVersion` | Returned with list views, but not used to validate clients against later writes | Reporting noise. |
| `RenderingSegmentDefinitionsView::stateVersion` | Returned with list views, but not used to validate clients against later writes | Reporting noise. |
| `RenderingMutationResult::{stateVersion, previousStateVersion}` | Returned by rendering mutations, but not paired with request-side compare semantics | Reporting noise unless a true conflict contract is introduced. |
| `SceneApplyMutationResult::{stateVersion, previousStateVersion}` | Returned by scene application, but not used to do any stale-write prevention | Reporting noise. |

## Removal Goals

- Remove version fields that do not participate in actual guarding or enforcement.
- Start with `SceneDefinitionRecord::version`, then include internal manager counters, result/view `stateVersion` fields, and in-band `schemaVersion` fields whose compatibility value is not clearly justified.
- Prefer stronger compatibility strategies over inert in-band version integers when document evolution really matters.
- Update tests and documentation so contracts stop advertising inert `version`, `stateVersion`, and `previousStateVersion` fields unless they gain real semantics.

## Non-Goals

- Do not invent optimistic concurrency semantics just to justify keeping existing version fields.
- Do not keep schema-version fields by default just because they are conventional; they need their own technical justification.
- Do not preserve internal counters solely because they are currently incremented; increment-only bookkeeping is part of the problem this backlog is meant to clean up.

## Phase 0 - Decision And Contract Simplification Strategy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-00 | todo | Confirm the simplifying contract decision that version fields should be removed unless they enforce a real request/response contract or have a clearly justified compatibility role | none | Decision is documented in the implementing PR or design note and this backlog remains the source of truth for scope |
| VFIELD-01 | todo | Choose the compatibility path for legacy stored documents that still carry `version` or `schemaVersion` fields | VFIELD-00 | There is a single approved compatibility story before code removal begins |
| VFIELD-02 | todo | Decide whether any result/view `stateVersion` fields are being retained for a near-term planned enforcement contract; otherwise mark them for deletion | VFIELD-00 | The backlog clearly separates truly deferred enforcement work from noise removal |
| VFIELD-03 | todo | Decide whether any retained `schemaVersion` field has a concrete advantage over structural/codec-based compatibility handling; otherwise mark it for deletion | VFIELD-00 | The backlog clearly separates truly justified schema versioning from habitual payload noise |

## Phase 1 - Scene Version Removal

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-10 | todo | Remove `version` from `SceneDefinitionRecord` and from the scene JSON spec in `modules/effects_core/firmware/scenes/SceneManager.h` and `modules/effects_core/firmware/scenes/SceneJsonSpecs.h` | VFIELD-01 | The scene DTO and serialized contract no longer define a `version` field |
| VFIELD-11 | todo | Remove the `record.version != 0` validation gate and any normalization or helper behavior that exists only to support the removed field | VFIELD-10 | Scene validation no longer depends on an inert integer version |
| VFIELD-12 | todo | If backward compatibility is required, implement the chosen legacy-read path so stored scene documents with `version` still load during the transition window | VFIELD-10 | Legacy documents are handled according to the Phase 0 decision and covered by tests |

## Phase 2 - Schema Version Removal Or Justification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-20 | todo | Audit each remaining in-band `schemaVersion` field and either remove it or document the specific compatibility behavior that actually depends on it | VFIELD-03 | No schema-version field remains in limbo as a convention-only integer |
| VFIELD-21 | todo | Remove schema-version fields from DTOs/specs/contracts where structural or codec-based compatibility handling is sufficient | VFIELD-20 | Contracts no longer advertise unjustified schema-version integers |

## Phase 3 - Internal Counter Removal

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-30 | todo | Remove internal manager/member counters that are only incremented and surfaced, starting with rendering, scene-library, preset, and runtime lifecycle counters | VFIELD-02 | Manager internals no longer carry version fields that do not enforce anything |
| VFIELD-31 | todo | Collapse helper/result plumbing that exists only to pass along inert state-version numbers | VFIELD-30 | Service code is simpler and no longer threads state-version values through every success/conflict path |

## Phase 4 - Contract Surface Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-40 | todo | Update scene-related HTTP/OpenAPI contract generation so scene schemas no longer advertise removed `version` or `schemaVersion` fields and result/view schemas stop advertising inert `stateVersion` fields | VFIELD-10, VFIELD-21, VFIELD-31 | Generated contracts stop exposing removed version noise |
| VFIELD-41 | todo | Update native tests and fixtures that currently set, assert, or snapshot version/stateVersion/schemaVersion fields | VFIELD-10, VFIELD-21, VFIELD-31 | Affected tests pass without relying on inert version numbers |

## Phase 5 - Documentation Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VFIELD-50 | todo | Update scene-storage and contract docs so examples and prose no longer require `version` or `schemaVersion` fields or present `stateVersion` as meaningful unless it actually is | VFIELD-40 | Docs consistently describe simplified contracts without dangling version noise |
| VFIELD-51 | todo | Update audit notes and backlog references that still describe internal counters, echoed result versions, or in-band schema versions as live state enforcement | VFIELD-50 | No active planning docs contradict the new cleanup direction |

## Sequencing Notes

- Phase 0 must land first. If any version field is truly meant to enforce something, that contract should be made explicit before cleanup.
- Phase 1 removes the clearly inert scene object version field.
- Phase 2 removes or justifies in-band schema-version fields rather than treating them as automatically protected.
- Phase 3 removes internal counters and helper plumbing that no longer justify their existence.
- Phase 4 should land in the same change or immediately after the code cleanup so generated contracts and tests do not drift.
- Phase 5 is documentation follow-through and should not block the cleanup once implementation and tests are green.

## Source References

- `modules/effects_core/firmware/scenes/SceneManager.h`
- `modules/effects_core/firmware/scenes/SceneManager.cpp`
- `modules/effects_core/firmware/scenes/SceneJsonSpecs.h`
- `modules/effects_core/firmware/scenes/SceneApplicationService.h`
- `modules/effects_core/firmware/api/RenderingService.h`
- `modules/effects_core/firmware/api/RenderingService.cpp`
- `src/kernel/SystemControlService.h`
- `src/kernel/SystemControlService.cpp`
- `src/platform/IRuntimeControlSurface.h`
- `src/kernel/RenderingManager.h`
- `src/kernel/RenderingManager.cpp`
- `modules/native_runtime/firmware/NativeRuntimeHost.h`
- `modules/native_runtime/firmware/NativeRuntimeHost.cpp`
- `modules/presets/firmware/PresetValueStore.h`
- `modules/presets/firmware/PresetValueStore.cpp`
- `modules/effects_core/firmware/PaletteCatalogStore.h`
- `docs/vision-plan/15-scene-library-and-storage.md`
- `test/test_native/test_a3_phase4_scene_json_specs.cpp`
- `test/test_native/test_a5_scene_application.cpp`
- `test/test_native/test_a5_scene_manager.cpp`
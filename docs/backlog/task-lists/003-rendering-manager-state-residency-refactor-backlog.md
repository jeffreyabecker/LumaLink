# RenderingManager State Residency Refactor Backlog

Purpose: break the RenderingManager RAM-residency refactor into concrete, sequenced implementation work that reduces long-lived in-memory rendering state while preserving current control-side ownership and render-command behavior.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/backlog/plan/rendering-manager-state-residency-refactor.md`
- `src/RenderingManager.h`
- `src/RenderingManager.cpp`
- `src/RenderingConfigs.h`
- `modules/http/firmware/RenderingService.h`
- `modules/http/firmware/RenderingService.cpp`
- `modules/effects_core/firmware/scenes/SceneApplicationService.h`
- `modules/effects_core/firmware/scenes/SceneApplicationService.cpp`
- `src/render/RenderCommand.h`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/02-coding-guidelines.md`

## Problem Statement

`RenderingManager` currently keeps three full persisted rendering documents resident in RAM for the life of the process:

- `OutputsConfig outputsConfig_`
- `SegmentConfig segmentConfig_`
- `std::vector<ConfiguredRenderSegmentState> configuredSegments_`

That shape is too expensive for a memory-limited target because:

- resident memory grows with configured segment count and authored effect complexity instead of the minimum topology needed for control correctness
- per-segment mutation paths clone whole vectors and documents when changing one record
- HTTP and scene-application reads currently depend on direct access to those private in-memory containers
- `JsonDocument`-heavy configured segment payloads remain resident even when only a small subset is actively queried or changed

The refactor needs to preserve `RenderingManager` as the authoritative control-side owner while shifting steady-state memory toward compact indexes and on-demand configured-segment loads.

An important constraint from the current implementation is that `ConfigurationManager::readDocumentModel(...)` performs a full-file read plus full document decode for each call. That means a direct replacement of every current `outputsConfig_`, `segmentConfig_`, or `configuredSegments_` usage with an ad hoc load would trade resident RAM for repeated whole-document parse and allocation churn. The target design is therefore operation-scoped loading and mutation over local snapshots, not naive per-access re-reads sprinkled through existing methods.

## Recommended End State

The target shape is:

1. `RenderingManager` keeps compact resident indexes for outputs, segment definitions, and active configured segment identity rather than full payload mirrors.
2. Full configured segment payloads are loaded on demand for targeted reads, scene application, normalization, and command planning.
3. HTTP and scene-application code consume explicit manager query seams instead of direct access to raw private cache containers.
4. Per-segment mutation paths use targeted read-modify-write flows instead of cloning whole configured-segment vectors.
5. Startup normalization and full-state publication continue to work, but hydrate only compact indexes after persisted documents are normalized.
6. Render-command publication remains batch-atomic and externally unchanged.
7. The first pass preserves the current persisted document boundaries and does not require a document-per-segment storage split.
8. Individual manager operations load each required persisted document at most once per operation and then work against that local snapshot for the rest of the call.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| RMR-DEC-1 | done | Should phase one keep `rendering/render-state.msgpack` monolithic or split configured segment persistence into one record per segment? | Selected: keep the monolithic document in phase one and refactor query or mutation seams first |
| RMR-DEC-2 | done | What is the minimum configured-segment summary data required for current rendering read APIs without loading full `JsonDocument` payloads? | Selected: phase one should keep only a compact active-segment identity index, centered on segment key presence rather than resident configured payload fields; full configured-segment payloads load on demand for single-segment reads, scene application, normalization, and command planning |
| RMR-DEC-3 | done | Is a compact resident output summary sufficient for all output-validation paths, or do some writes still require full output definitions in RAM? | Selected: yes for phase one. A compact resident output summary is sufficient for validation and topology control paths, while full `OutputDefinition` payloads can be loaded operation-scoped for read responses and any mutation path that truly needs descriptor-backed variant detail |
| RMR-DEC-4 | done | Should phase one preserve exact rendering read response shapes even if the internal manager model changes to summary-plus-detail seams? | Selected: preserve current rendering read response shapes in phase one and change backend internals only as needed |
| RMR-DEC-5 | done | Does any native-app diagnostics path still require direct access to a full resident configured-segment vector? | Selected: no current native-app diagnostics path requires the full resident configured-segment vector; remaining callers should migrate to explicit manager query seams or operation-scoped loads before compatibility accessors are removed |
| RMR-DEC-6 | done | Should phase one eliminate resident `outputsConfig_` and `segmentConfig_` together, or should configured-segment residency be reduced first while topology caches remain temporarily resident? | Selected: use a staged rollout. Reduce `configuredSegments_` first and keep topology caches temporarily resident while query seams and topology mutation paths stabilize; mark those fields in code as active removal targets |

## Phase 1 - Ownership And Resident Model Design

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RMR-01 | done | Update the ownership notes to describe the phase-one resident model: compact output and segment-definition indexes plus an active configured-segment identity index | none | `docs/usage/app-state-ownership.md` describes phase one as keeping topology summaries and active segment identity resident while loading full configured-segment payloads on demand rather than implying that full output, segment-definition, and configured-segment payload collections stay resident in RAM |
| RMR-02 | done | Remove stale preset-store references while updating the ownership inventory | RMR-01 | Preset-store references that no longer reflect the repo state are removed or replaced in the touched docs |
| RMR-03 | done | Define the phase-one compact resident rendering data model for output summaries, segment-definition summaries, and active configured-segment identity | RMR-DEC-2, RMR-DEC-3 | The plan and code-facing types clearly separate lightweight resident summaries from full configured-segment payloads, define the active-segment index around segment key identity rather than configured payload mirrors, define the compact output summary needed for validation and topology control, and explicitly preserve existing `JsonDocument`-bearing payload fields where they are semantically required while keeping those payload shapes out of the compact resident summaries |
| RMR-04 | done | Document the phase-one persisted render-state and staged-rollout boundary | RMR-DEC-1, RMR-DEC-6 | The backlog and design notes explicitly state that phase one keeps `render-state.msgpack` monolithic, reduces `configuredSegments_` residency first, and treats `outputsConfig_` and `segmentConfig_` as temporary topology caches until later cleanup |
| RMR-05 | done | Define the operation-scoped snapshot pattern for RenderingManager reads and writes | RMR-03, RMR-04 | The refactor design explicitly states which manager operations load which documents once per call, which operations may satisfy work from compact resident summaries alone, when full `OutputDefinition` or configured-segment payloads are loaded on demand, and forbids repeated ad hoc document reloads inside the same logical operation |

## Phase 2 - Query Seam Introduction

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RMR-10 | done | Add explicit additive query methods on `RenderingManager` for output summaries and single-output lookup | RMR-03, RMR-05 | Callers can query outputs through manager-owned methods without reading `outputsConfig()` directly and each query operation defines a single local snapshot boundary |
| RMR-11 | done | Add explicit additive query methods on `RenderingManager` for segment-definition summaries and lookup | RMR-03, RMR-05 | Callers can query segment definitions without reading `segmentConfig()` directly and the query implementation does not repeat ad hoc document reads within one call |
| RMR-12 | done | Add explicit additive query methods on `RenderingManager` for configured-segment lookup and active-segment summaries | RMR-03, RMR-05, RMR-DEC-2 | A caller can load one configured segment and list active segment summaries without requiring a public `configuredSegments()` span |
| RMR-13 | done | Keep temporary compatibility accessors only as a migration seam while new queries land | RMR-10, RMR-11, RMR-12 | New manager query seams exist and compatibility accessors are clearly treated as transitional rather than the target public API |

## Phase 3 - Downstream Consumer Migration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RMR-20 | todo | Refactor `RenderingService` to use manager query seams instead of direct access to `outputsConfig()`, `segmentConfig()`, and `configuredSegments()` | RMR-10, RMR-11, RMR-12 | HTTP rendering reads and validation paths work through explicit manager queries without changing intended API behavior |
| RMR-21 | todo | Refactor `SceneApplicationService` to use manager query seams for segment legality and current configured state | RMR-10, RMR-11, RMR-12 | Scene application no longer scans resident private cache containers directly and still preserves current scene-apply behavior |
| RMR-22 | todo | Confirm there are no remaining required callers that depend on raw config-container access | RMR-20, RMR-21, RMR-DEC-5 | Remaining direct access sites are either removed or intentionally documented as transitional |

## Phase 4 - Configured Segment Residency Reduction

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RMR-30 | todo | Replace the resident `configuredSegments_` payload vector with a compact active-segment index | RMR-12, RMR-22, RMR-DEC-6 | `RenderingManager` no longer retains a full resident vector of `ConfiguredRenderSegmentState` entries as its steady-state model |
| RMR-31 | todo | Add targeted configured-segment load helpers backed by persisted render-state storage | RMR-30, RMR-04 | One configured segment can be loaded on demand for reads, scene application, normalization, and command planning |
| RMR-32 | todo | Refactor `upsertSegment()` and `removeSegment()` to use targeted read-modify-write paths instead of whole-vector cloning | RMR-30, RMR-31 | Per-segment writes no longer copy the full configured-segment collection as the default update strategy |
| RMR-33 | todo | Preserve command-planning and render-command publication behavior while using the new configured-segment load path | RMR-32 | Segment update and delete command batches remain correct and batch-atomic |

## Phase 5 - Topology Mutation And Startup Hydration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RMR-40 | todo | Audit and reduce unnecessary full-document working copies in output and segment-definition mutation paths | RMR-03, RMR-05 | `addOutput()`, `removeOutput()`, `addSegmentDefinition()`, and `removeSegmentDefinition()` avoid redundant long-lived duplication where a smaller working set is sufficient and each mutation uses one operation-scoped snapshot boundary |
| RMR-41 | todo | Refactor `begin()` so it normalizes persisted state and hydrates only compact resident indexes | RMR-30, RMR-31, RMR-04 | Startup no longer ends with three full payload mirrors resident in RAM, while normalization and persisted-state cleanup still work |
| RMR-42 | todo | Rework full-state publication helpers to operate without a resident full configured-segment vector | RMR-41 | Startup publication still emits outputs, global light state, global brightness, and curated or runtime segments with the correct configured payloads |
| RMR-43 | todo | Verify output-removal cascade behavior still removes dependent segment definitions and configured segment records correctly | RMR-40, RMR-42 | Output deletion semantics remain correct across topology, persistence, and render-command publication |

## Phase 6 - Cleanup, Tests, And API Finalization

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RMR-50 | todo | Add focused tests for startup index hydration, configured-segment lookup, and targeted mutation behavior | RMR-32, RMR-41, RMR-42 | Tests cover the new resident model and verify behavior without relying on RAM-size approximations |
| RMR-51 | todo | Add focused tests for HTTP and scene-application behavior after query-seam migration | RMR-20, RMR-21, RMR-50 | Existing consumer behavior remains correct over the new manager-owned query surfaces |
| RMR-52 | todo | Remove or deprecate `outputsConfig()`, `segmentConfig()`, and `configuredSegments()` once downstream migration is complete | RMR-22, RMR-50, RMR-51 | The public `RenderingManager` API is centered on explicit queries and mutations rather than raw config-container access |
| RMR-53 | todo | Update the remaining rendering-residency documentation to match the landed implementation | RMR-52 | The backlog plan, ownership notes, and relevant rendering docs describe the actual resident-state model and no longer overstate steady-state RAM usage |

## Sequencing Notes

- Start by locking the ownership and resident-model decisions before changing consumer code.
- Keep the first query-seam pass additive so HTTP and scene consumers can migrate before the private resident model changes underneath them.
- Treat configured-segment residency reduction as the primary memory win; output and segment-definition topology copies matter, but they are second-order compared with `JsonDocument`-heavy configured segment state.
- Do not replace current cache reads with repeated `ConfigurationManager::readDocumentModel(...)` calls at each use site. Each logical manager operation should establish one local snapshot of the documents it needs and reuse that local snapshot for the rest of the call.
- Use the staged rollout selected in `RMR-DEC-6`: `configuredSegments_` is the first residency target, while `outputsConfig_` and `segmentConfig_` may remain temporarily resident until query seams and topology mutation paths are fully stabilized.
- Preserve current rendering read response shapes in phase one as selected in `RMR-DEC-4`; internal refactors should not force avoidable API response churn.
- Preserve the current persisted document boundaries in phase one unless the refactor proves that the monolithic render-state document blocks progress.
- Only remove compatibility accessors after downstream callers and tests no longer rely on them.
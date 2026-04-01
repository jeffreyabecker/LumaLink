# PicoLED Render Stage-List Cleanup Backlog

Purpose: remove stale effect-plus-overlay compatibility seams now that the canonical render-state contract is the ordered `effectStages[]` pipeline.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/backlog/plan/architecture/A4-segment-scene-stage-composition.md`
- `docs/backlog/plan/architecture/A4-scene-definition.md`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/06-rendering-and-effects.md`
- `docs/vision-plan/08-control-interfaces.md`

## Current Audit Summary

The canonical render-state model is already an ordered `effectStages[]` list, and the canonical msgbus contracts already expose index-addressed stage mutation and whole-pipeline replacement.

- `SegmentRenderStateConfig` already stores `effectStages[]` as the authoritative configured shape.
- The canonical msgbus contracts already expose `rendering.segment-state.effect-stage.set`, `rendering.segment-state.effect-stage.remove`, and `rendering.segment-state.effect-stages.set`.
- The render pipeline already builds and executes a dynamic stage vector rather than a fixed base-plus-overlay pair.
- `RenderingJsonSupport.h` still contains a fallback branch that maps old `eid` and `oid` payload fields into stage 0 and stage 1 when `stg` is absent.
- `ConfiguredRenderStateStore.h` still exposes helper methods such as `setSegmentEffect(...)` and `setSegmentOverlay(...)` that encode stage 0 and stage 1 as special cases.
- Some change-mask and terminology seams still refer to overlay-specific mutation even though the real model is stage-list based.
- The repo is not treating the old effect-plus-overlay payload shape as a stable public API and should not preserve that shape as ongoing compatibility debt.

## Scope

This backlog owns:

- removal of old `eid` or `ep` and `oid` or `op` fallback parsing for segment render-state payloads,
- removal of store or manager helper APIs that encode special stage 0 and stage 1 semantics,
- cleanup of overlay-specific diff or change-mask seams that no longer represent the real render-state model,
- test updates needed to lock the canonical stage-list contract,
- architecture and usage doc updates needed to describe the implemented cleanup.

This backlog does not own:

- redesign of Scene authoring rules such as source-stage versus filter-stage validation,
- addition of new effect families,
- shell or page UX work,
- unrelated rendering or output-management refactors.

## Implementation Rules

- Treat `effectStages[]` as the only canonical configured render-state pipeline shape.
- Do not preserve old effect-plus-overlay payload fields as a supported compatibility contract.
- Keep the cleanup focused on stale compatibility seams; do not expand this backlog into new rendering features.
- Preserve the current index-addressed stage mutation contracts and whole-pipeline write contract as the control-surface source of truth.
- Keep Scene-definition logical constraints separate from render-state transport shape cleanup.
- Update docs when a removed seam had previously been described as active or supported.

## Phase A - Audit And Contract Boundary Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSC-01 | todo | Audit every remaining effect-plus-overlay compatibility seam in control, config, and docs | none | The repo has one explicit inventory of old `effect` or `overlay` special cases, including JSON parsing, helper setters, change masks, tests, and docs |
| RSC-02 | todo | Freeze `effectStages[]` as the only canonical configured render-state payload shape | RSC-01 | The backlog and docs state clearly that `stg` or equivalent stage-list payloads are canonical and old `eid` or `oid` fields are not supported contracts |

## Phase B - Backend Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSC-03 | todo | Remove old `eid` and `oid` fallback parsing from `RenderingJsonSupport.h` | RSC-02 | Segment render-state JSON decode requires the canonical stage-list shape and no longer auto-maps effect or overlay payload fields into stage indexes |
| RSC-04 | todo | Remove special-case effect and overlay setter helpers from `ConfiguredRenderStateStore` and dependent code paths | RSC-01, RSC-02 | Store mutation helpers no longer expose separate effect or overlay write seams, and callers use stage-list mutation or replacement instead |
| RSC-05 | todo | Remove overlay-specific configured-state diff or change-mask assumptions | RSC-04 | Change classification and state-diff code no longer model overlay mutation as a first-class special case distinct from general stage-list mutation |
| RSC-06 | todo | Delete any remaining backend write paths that imply stage 0 or stage 1 are privileged transport slots | RSC-03, RSC-04, RSC-05 | Control-side backend code treats stage indexes as generic ordered positions, with no transport-level privilege assigned to the first two slots |

## Phase C - Test And Discovery Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSC-07 | todo | Update native and contract tests to reject old effect-plus-overlay payload shapes | RSC-03, RSC-06 | Tests fail if old `eid` or `oid` segment-state payloads are accepted where the canonical stage-list contract should be required |
| RSC-08 | todo | Verify generated discovery and web client bindings continue to expose only stage-list mutation seams | RSC-06, RSC-07 | Generated client or catalog surfaces remain aligned with `effect-stage` and `effect-stages` contracts and do not advertise old compatibility fields |

## Phase D - Documentation Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSC-09 | todo | Update architecture docs to describe the old effect-plus-overlay paths as removed rather than current | RSC-03, RSC-06 | `A4-segment-scene-stage-composition.md` and related docs describe the cleanup accurately and no longer imply that the backend still supports a fixed two-slot transport shape |
| RSC-10 | todo | Update implementation backlogs and usage docs to stop referring to temporary compatibility support unless it still exists | RSC-09 | Backlog and usage docs reflect the stage-list-only boundary and do not preserve stale language about temporary effect or overlay fallback support |

## Suggested Execution Order

1. Audit and document the exact stale seams before deleting any of them.
2. Freeze the canonical contract language first so removal work has a clear target boundary.
3. Remove JSON fallback parsing before removing helper setters so transport and store cleanup converge on the same model.
4. Remove special effect or overlay helper methods and diff assumptions together so no new caller reintroduces the deleted shape.
5. Finish with tests and docs so the stage-list-only boundary is locked in.

## Backlog Cross-References

- Effects implementation backbone: `docs/backlog/task-lists/003-effects-implementation-backlog.md`
- Backend UX contract work: `docs/backlog/task-lists/004-backend-ux-support-backlog.md`
- Client-side Scene work: `docs/backlog/task-lists/998-network-http-web-backlog.md`
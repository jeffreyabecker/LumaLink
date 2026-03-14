# PicoLED Render State Rebuild Backlog

Purpose: replace the renderer's internal mirror-and-reconcile model with a smaller direct-command runtime core, while keeping the existing manager-owned configured truth, render-command boundary, and output/topology seams intact.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Rewrite Intent

This is not a full subsystem restart. It is a controlled internal rewrite behind the existing render boundary.

Keep these seams stable during the rewrite:

- `RenderingManager` remains the owner of configured render truth and persistence.
- ordered `RenderCommand` batches remain the cross-core handoff.
- output and topology adoption remain explicit renderer responsibilities.
- control/query contracts stay stable until the new runtime core is ready to replace the old mirror model.

Replace these internals:

- render-side `ConfiguredRenderStateStore` shadow state,
- reconcile-time configured-vs-applied diffing,
- renderer-side fingerprint caches used for local re-diffing,
- `AppliedRenderSegmentState` as the long-lived runtime object,
- `AppliedRenderStateSnapshot` as a retained mirror,
- retained external display payload buffers.

## Target Runtime Shape

Target renderer-owned steady-state data:

- `map<outputKey, OutputHandle>` or equivalent runtime output container
- `map<segmentKey, RenderSegmentState>` or equivalent runtime segment container
- `globalFrameCounter`
- compact telemetry and queue state

Target `RenderSegmentState`:

- `segmentKey`
- `renderMode`
- `PixelView<Color>` or equivalent cached topology-derived binding
- `RuntimePaletteHandle`
- `RuntimeEffectHandle`
- `renderedFrames`
- `nextFrameDueAtMs`

Allowed additions to that state require explicit justification:

- required to render the next frame,
- required to safely apply topology changes,
- required to expose applied truth that cannot be derived cheaply from runtime handles.

## Keep vs Replace Cut Line

Keep:

- manager-side configured state and diff publication,
- command batching and ordering semantics,
- output construction and resolver/mapping responsibilities,
- effect execution model,
- external control semantics.

Replace:

- renderer-owned configured shadow state,
- renderer-owned applied snapshot mirror,
- local diff classification during command application,
- delayed external-frame buffering,
- any runtime copies of requested palette/effect config that are only present to support the old mirror model.

## Current Rewrite Priorities

The highest-value work is:

- define the new runtime core before deleting anything,
- make every render command directly executable against runtime state,
- cut the render loop over to the new runtime containers,
- delete the old mirror-and-reconcile structures only after parity is proven.

## Phase A - Define the Rewrite Boundary

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSM-01 | done | Define explicit keep-vs-replace boundary for the renderer rewrite | none | A design note or code-level target shape states exactly which render seams remain stable and which internal storage/reconcile pieces are being replaced |
| RSM-02 | done | Define explicit runtime container around `RenderSegmentState` | RSM-01 | `RenderSegmentState` is documented as the canonical per-segment runtime object and clearly separated from read-model projection data |
| RSM-03 | done | Define command sufficiency contract for direct renderer mutation | RSM-01, RSM-02 | Each `RenderCommand` type is documented as carrying the full payload needed for direct Core 1 mutation without consulting a render-side configured snapshot |
| RSM-04 | done | Define applied read-model projection boundary | RSM-02 | The code/design boundary states that applied CQRS/read-model DTOs are projections over runtime state rather than the runtime storage type itself |
| RSM-05 | done | Add tests that lock the rewrite boundary and no-local-rediff direction | RSM-03, RSM-04 | Native tests or design assertions exist that fail if new renderer-side reconciliation or configured-shadow dependencies are introduced |

Phase A completion artifacts:

- `docs/usage/render-runtime-rewrite-boundary.md`
- `docs/usage/rendering-pipeline-state-inventory.md`
- `test/test_a4_render_pipeline/test_main.cpp`

## Phase B - Build the New Runtime Core Beside the Old One

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSM-06 | done | Introduce new runtime segment/output containers beside legacy renderer state | RSM-02, RSM-03 | `RenderPipeline` can host the new runtime containers without yet deleting the old configured/applied mirrors |
| RSM-07 | done | Implement direct command application for topology and output mutations | RSM-03, RSM-06 | `AddOutput`, `DeleteOutput`, `AddSegment`, and `DeleteSegment` mutate the new runtime containers directly and refresh topology-derived bindings there |
| RSM-08 | done | Implement direct command application for segment render state mutations | RSM-03, RSM-06 | `SetSegmentRenderMode`, `SetSegmentPalette`, `SetSegmentEffect`, and `SetSegmentEffectParameters` mutate runtime segment state directly without consulting `configuredState_` |
| RSM-09 | done | Implement direct external display mutation during queue drain | RSM-07, RSM-08 | `SetSegmentDisplay` writes directly into the segment `PixelView` for external-mode segments and does not require a retained deferred display buffer |

## Phase C - Cut the Render Loop Over to the New Core

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSM-10 | done | Drive scheduling and effect execution from `RenderSegmentState` | RSM-08, RSM-09 | Frame scheduling and effect execution use the new runtime segment objects as the source of truth |
| RSM-11 | done | Move topology binding refresh and invalidation fully into command handlers | RSM-07, RSM-10 | `PixelView` refresh/invalidation happens through topology-changing command application rather than via later reconcile passes |
| RSM-12 | deferred | Prove parity of the new runtime path before mirror deletion | RSM-09, RSM-10, RSM-11 | Tests and targeted runtime checks show the new runtime path preserves expected rendering, topology, and external-mode behavior |

Phase C implementation note:

- Runtime frame scheduling and effect execution now run from `RenderSegmentState` in `RenderPipeline`.
- Cached runtime `PixelView` bindings are refreshed from topology-changing command handling rather than from the old steady-state render mirror.
- Full parity proof is intentionally deferred; the focused native render-pipeline suite still has a remaining runtime crash in the external-display path after the new runtime-segment tests pass.

## Phase D - Delete the Old Mirror Model

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSM-13 | done | Remove `pendingChangeMask` and `lastChangedStateVersion` from configured segment state if unused | RSM-12 | No renderer or manager behavior depends on these fields and they are deleted from configured render state types and stores |
| RSM-14 | done | Remove renderer-side fingerprint-based re-diffing | RSM-12 | `appliedConfigFingerprint`, `appliedEffectSelectionFingerprint`, and `appliedEffectParametersFingerprint` are deleted or reduced to a proven minimum, and Core 1 no longer relies on local diff hashes to decide what changed |
| RSM-15 | done | Remove renderer-side change classification based on local reconciliation | RSM-14 | Core 1 no longer computes local configured-vs-applied diff classifications as part of steady-state mutation; any remaining applied metadata is produced from command application outcomes instead |
| RSM-16 | done | Delete render-side `ConfiguredRenderStateStore` shadow state | RSM-08, RSM-12, RSM-15 | `RenderPipeline` no longer keeps a long-lived configured-state mirror and still handles add, update, delete, and topology changes correctly |
| RSM-17 | done | Replace `AppliedRenderSegmentState` with `RenderSegmentState` as the only long-lived per-segment runtime object | RSM-10, RSM-12, RSM-16 | The renderer's long-lived per-segment state is `RenderSegmentState` and no legacy applied runtime segment object remains |
| RSM-18 | done | Delete `AppliedRenderStateSnapshot` as a retained renderer-owned mirror | RSM-16, RSM-17 | `RenderPipeline` no longer stores `AppliedRenderStateSnapshot`; long-lived render state is limited to runtime segment/output state plus telemetry |

Phase D implementation note:

- `RenderPipeline` no longer keeps a long-lived render-side `ConfiguredRenderStateStore` or retained `AppliedRenderStateSnapshot` member.
- Direct command application updates runtime segment metadata and versioning without local fingerprint re-diffing.
- The applied query is now projected in `RenderingControlService` directly from runtime segments, configured-state version, and renderer telemetry; `RenderPipeline` no longer exposes an `AppliedRenderStateSnapshot` helper.

## Phase E - Rebuild Query Projection on Top of the New Core

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSM-19 | done | Build any remaining applied-state query response directly from runtime state and telemetry | RSM-17, RSM-18 | If `query.rendering.applied` remains, it is materialized on demand from runtime state and does not depend on a retained applied snapshot mirror |
| RSM-20 | done | Remove duplicate requested palette/effect copies that only existed for the old mirror/query model | RSM-19 | Requested palette/effect configuration is no longer stored in runtime state unless a remaining query or runtime behavior explicitly requires it |
| RSM-21 | done | Update rendering CQRS/read-model contracts to reflect the rewritten runtime model | RSM-19, RSM-20 | Control contracts and JSON codecs expose only intentionally retained runtime-facing data and do not preserve removed resolved-effect, fallback, or mirror-only metadata |

Phase E implementation note:

- `RenderSegmentState` no longer stores configured palette selection or requested effect configuration solely to feed the applied query path.
- `query.rendering.applied` now reports runtime-facing segment fields only; configured palette/effect intent stays on the configured-state query surfaces.
- Rendering control tests now assert the published applied-query schema no longer exposes `selectedPaletteSource` or `requestedEffectId`.

## Phase F - Validation and Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RSM-22 | todo | Add native tests for direct command-driven runtime mutation | RSM-12, RSM-16, RSM-17 | Tests prove that add/update/delete/topology commands fully drive render runtime mutation without any render-side configured snapshot |
| RSM-23 | todo | Add regression tests for command batch atomicity under the rewritten runtime core | RSM-22 | Batch-ordered command application preserves correct runtime behavior for mixed topology and segment-state changes |
| RSM-24 | todo | Run post-rewrite memory/state audit | RSM-18, RSM-21, RSM-23 | The renderer state inventory shows only the intended runtime objects, and the duplicate configured/applied mirrors are gone or explicitly justified |

## Sequencing Notes

- Do not delete the whole rendering pipeline. Keep the outer command and topology seams stable while replacing the renderer core inside them.
- Do not optimize query DTO shape first. First make command application and the render loop run on the new runtime containers.
- Do not optimize external display handling in isolation. Implement it as part of the direct-command runtime path.
- Treat command sufficiency as a hard prerequisite. If a command does not carry enough data to mutate runtime state directly, fix the command contract rather than preserving the old mirror model.
- Delete the old mirror structures only after the new runtime path has parity coverage.

## Completion Gate

This backlog is complete when all of the following are true:

- `RenderingManager` still owns configured truth and publishes ordered render-command batches.
- `RenderPipeline` no longer keeps a long-lived render-side `ConfiguredRenderStateStore` or `AppliedRenderStateSnapshot` mirror.
- command handlers mutate runtime segment/output state directly.
- the renderer's long-lived per-segment state is `RenderSegmentState` plus justified runtime handles and scheduling fields.
- any remaining applied render-state DTOs are generated on demand from runtime state and telemetry.
- the rewritten runtime core has parity coverage for topology changes, effect execution, external-mode updates, and command batch ordering.
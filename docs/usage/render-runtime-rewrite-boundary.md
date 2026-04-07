# Render Runtime Rewrite Boundary

## Purpose

This note defines the Phase A boundary for the render-runtime rewrite.

The goal is to make the rewrite executable without turning it into a full rendering-subsystem restart. The renderer does need a substantial internal replacement, but the surrounding control and topology seams are already useful and should remain stable while the runtime core is rebuilt.

This note is the Phase A companion to:

- [app-state-ownership.md](./app-state-ownership.md)
- [rendering-pipeline-state-inventory.md](./rendering-pipeline-state-inventory.md)
- [../backlog/task-lists/04-render-state-reconciliation-backlog.md](../backlog/task-lists/04-render-state-reconciliation-backlog.md)

## Rewrite Boundary

The rewrite is intentionally scoped to the renderer's internal storage and mutation model.

### Stable seams

These seams stay stable during the rewrite:

- `RenderingManager` remains the owner of configured render truth and persistence.
- ordered `RenderCommand` batches remain the only cross-core mutation handoff into Core 1.
- output adoption, output construction, and segment-to-output mapping remain renderer responsibilities.
- control/query contracts stay stable until the new runtime core can replace the old mirror model.
- effect execution remains driven by runtime handles and per-frame scheduling inside the renderer.

### Replaceable internals

These internals are explicitly in scope to replace:

- manager-side `ConfiguredRenderStateStore` shadow state,
- reconcile-time configured-vs-applied diffing,
- renderer-side fingerprint caches used for local re-diffing,
- `AppliedRenderSegmentState` as the long-lived runtime object,
- `AppliedRenderStateSnapshot` as a retained mirror,
- retained external display buffers.

## Canonical Runtime Container

The target runtime shape is intentionally small.

Renderer-owned steady-state data should converge toward:

- runtime outputs by key,
- runtime segments by key,
- `globalFrameCounter`,
- compact telemetry,
- queue state.

The canonical per-segment runtime object is `RenderSegmentState`.

Its expected long-lived fields are:

- `segmentKey`,
- `renderMode`,
- `PixelView<Color>` or equivalent topology-derived binding,
- `RuntimePaletteHandle`,
- `render::BaseEffectPtr`,
- `renderedFrames`,
- `nextFrameDueAtMs`.

Additional long-lived fields require explicit justification. A field is allowed only if it is:

- required to render the next frame,
- required to safely adopt topology changes,
- required to expose applied truth that cannot be derived cheaply from runtime handles.

## Direct Command Mutation Contract

Phase A assumes every render command is interpretable without consulting a render-side configured snapshot.

The direct-mutation contract is:

| Command | Required direct-mutation payload |
| --- | --- |
| `AddOutput` | full `OutputConfig`, `outputGeneration`, `mappingGeneration` |
| `DeleteOutput` | `outputKey`, `outputGeneration`, `mappingGeneration` |
| `AddSegment` | full `ConfiguredRenderSegmentState`, optional `SegmentDefinitionConfig`, `mappingGeneration` |
| `DeleteSegment` | `segmentKey`, `mappingGeneration` |
| `SetSegmentRenderMode` | `segmentKey`, replacement `renderMode` |
| `SetSegmentPalette` | `segmentKey`, replacement `PaletteSourceConfig` |
| `SetSegmentEffectStage` | `segmentKey`, `stageIndex`, replacement effect-stage payload |
| `DeleteSegmentEffectStage` | `segmentKey`, `stageIndex` |
| `SetSegmentEffectStages` | `segmentKey`, full replacement ordered stage vector |
| `SetSegmentDisplay` | `segmentKey`, full replacement external pixel payload |

These commands do not need to represent minimal serialized deltas. They need to be sufficient commands for direct runtime mutation after dequeue.

That means:

- update commands may carry replacement payloads rather than tiny diffs,
- topology-changing commands must carry enough information to refresh cached `PixelView` bindings,
- external display commands must be consumable during queue drain,
- Core 1 should not need to re-derive requested state by consulting `configuredState_`.

## Applied Read-Model Boundary

The applied read model is a projection, not a runtime store.

Phase A keeps `query.rendering.applied` as an external seam, but it defines the target ownership boundary now:

- runtime storage belongs to the renderer,
- read-model DTOs belong to the control/query surface,
- read-model DTOs must be materialized from runtime state and telemetry,
- renderer-owned mutable state should not be widened merely to make the applied query richer.

This boundary means the current `AppliedRenderStateSnapshot` is treated as a temporary implementation shape rather than a design requirement.

## Phase A Guard Rails

Phase A is complete only if the following assertions remain true:

- new rewrite work does not expand the render-side configured shadow,
- new command handlers are designed around direct runtime mutation rather than new reconcile steps,
- command payloads remain self-sufficient for direct mutation,
- applied query DTOs are treated as projections over runtime state rather than as justification for new retained renderer mirrors.

Coverage for these assumptions comes from:

- this boundary note,
- the state inventory note,
- the rebuild backlog,
- native render-pipeline tests that lock direct command payload assumptions.

## Phase A Outcome

Phase A does not delete the old mirror model yet.

It does something more important first:

- defines what is being preserved,
- defines what is being replaced,
- defines the runtime target shape,
- defines the command contract that the rewrite will rely on,
- defines the read-model boundary so query DTOs do not drive runtime storage design.
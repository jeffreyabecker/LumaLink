# Rendering Pipeline State Inventory

## Purpose

This note inventories the concrete data the rendering stack keeps in memory about current render state.

The goal is to make two things explicit:

- which state is intentionally retained at each layer,
- which retained fields look like duplication or implementation convenience rather than durable domain truth.

This is based on the current implementation in:

- `src/kernel/RenderingManager.*`
- `src/kernel/ConfiguredRenderStateStore.h`
- `src/render/RenderPipeline.*`
- `src/render/RenderStateTypes.h`
- `src/config/RenderingConfigs.h` for render DTO definitions

The rewrite boundary and target runtime contract derived from this inventory are documented in [render-runtime-rewrite-boundary.md](./render-runtime-rewrite-boundary.md).

## High-Level Shape

Today the rendering stack keeps state in five distinct layers:

1. Persisted render intent in the `render-state` config document.
2. Control-side configured render snapshot in `RenderingManager`.
3. Render-command batches that replay configured changes into the render task.
4. Render-side configured snapshot shadow in `RenderPipeline`.
5. Render-side applied runtime snapshot and telemetry in `RenderPipeline`.

That means the same logical segment intent is often present in three forms at once:

- persisted config,
- manager-owned configured snapshot,
- render-owned configured/applied state.

That duplication is partly intentional because Core 0 owns committed intent and Core 1 owns application of that intent. The question is whether the per-field duplication inside those layers is still justified.

## Layer 1: Persisted Render Intent

The filesystem document `render-state` stores only committed control intent per segment.

### Stored per segment

| Field | Meaning | Persisted |
| --- | --- | --- |
| `segmentKey` | stable segment identity | yes |
| `renderMode` | off, effect, or external | yes |
| `paletteSource` | palette catalog id or inline stops string | yes |
| `paletteParameters[]` | requested palette generator settings | yes |
| `effectStages[]` | requested ordered effect stages with parameter values | yes |

### Not persisted

- no topology generation counters,
- no per-segment change masks,
- no resolved effect metadata,
- no live palette/effect instances,
- no scheduling state,
- no external display buffer,
- no rendered frame counters.

This layer is lean and reads like actual user intent.

## Layer 2: Control-Side Configured Snapshot

`RenderingManager` owns a `ConfiguredRenderStateStore`, which materializes the persisted intent plus control-side bookkeeping.

### Snapshot-wide fields

| Field | Meaning | Likely needed |
| --- | --- | --- |
| `stateVersion` | global monotonic version for configured changes | yes |
| `outputGeneration` | output-topology generation | yes |
| `mappingGeneration` | segment-topology generation | yes |
| `lastCommittedChangeMask` | classification input for the most recent commit | maybe |
| `lastCommittedChangeClass` | trivial vs intrusive summary | maybe |
| `segments[]` | configured segment state vector | yes |

### Per-segment fields

| Field | Meaning | Likely needed |
| --- | --- | --- |
| `segmentKey` | segment identity | yes |
| `renderMode` | committed render mode | yes |
| `paletteSource` | committed palette selection | yes |
| `paletteParameters[]` | committed palette generator settings | yes |
| `effectAssignment.requestedEffectId` | committed effect selection | yes |
| `effectAssignment.parameterValues[]` | canonicalized committed effect params | yes |
| `pendingChangeMask` | last computed diff for this segment | questionable |
| `lastChangedStateVersion` | last version that touched this segment | questionable |

### Notes

- `RenderingManager` canonicalizes effect parameters against the effect catalog before storing them, so configured state is already normalized rather than raw user input.
- `pendingChangeMask` and `lastChangedStateVersion` are written during store mutation, but the current code does not appear to consume them anywhere outside the configured store itself.
- Because `publishConfiguredSegmentChanges(...)` computes diffs by comparing the previous and current snapshots directly, these two per-segment bookkeeping fields currently look redundant.

## Layer 3: Render Command Batches

`RenderingManager` publishes immutable render-command batches into the render queue.

### Retained in flight

| Command | Payload retained until dequeue |
| --- | --- |
| `AddOutput` | full `OutputDescriptor`, `outputGeneration`, `mappingGeneration` |
| `DeleteOutput` | `outputKey`, `outputGeneration`, `mappingGeneration` |
| `AddSegment` | full `ConfiguredRenderSegmentState`, optional `SegmentDefinitionConfig`, `mappingGeneration` |
| `DeleteSegment` | `segmentKey`, `mappingGeneration` |
| `SetSegmentRenderMode` | `segmentKey`, `renderMode` |
| `SetSegmentPalette` | `segmentKey`, `paletteSource`, `paletteParameters[]` |
| `SetSegmentEffectStage` | `segmentKey`, `stageIndex`, one `ConfiguredRenderEffectStage` |
| `DeleteSegmentEffectStage` | `segmentKey`, `stageIndex` |
| `SetSegmentDisplay` | `segmentKey`, full color vector |

### Notes

- This layer is intentionally duplicative because it is the cross-core handoff.
- The heavyweight command here is `SetSegmentDisplay`, because it carries a full frame-sized color vector for external segments.
- The command layer is transient, but peak memory still matters because queue depth multiplies command payload size.

## Layer 4: Render-Side Configured Snapshot Shadow

`RenderPipeline` keeps its own `ConfiguredRenderStateStore` named `configuredState_`.

This is a second full copy of configured render intent on the render side. It contains the same field set described in Layer 2, including:

- global version and topology generations,
- last committed change mask/class,
- per-segment mode, palette source, requested effect assignment,
- per-segment `pendingChangeMask` and `lastChangedStateVersion`.

### Why it exists

- render commands are applied incrementally, not as a single shared immutable snapshot,
- the pipeline reconciles that configured shadow against applied runtime state,
- topology commands may arrive alongside configured intent changes.

### Cost

This means configured intent currently exists in memory at least twice long-term:

- once in `RenderingManager`,
- once in `RenderPipeline`.

That duplication is expected under the current control-side vs render-side ownership split. The questionable part is that the render-side copy also carries per-segment change bookkeeping fields that do not appear to influence render behavior.

## Layer 5: Applied Runtime Snapshot

`RenderPipeline` currently keeps an `AppliedRenderStateSnapshot` that mixes observable render truth with several internal cache fields.

Under the intended command-batch architecture, this structure is not fundamental. `RenderingManager` already computes and enqueues ordered `RenderCommand` batches while processing control-side mutations, so Core 1 does not need `AppliedRenderStateSnapshot` for command planning or synchronization. Its remaining role is renderer-side mirroring for queries and diagnostics.

### Snapshot-wide fields

| Field | Meaning | Category |
| --- | --- | --- |
| `configuredStateVersion` | last configured version adopted by render | required synchronization |
| `appliedStateVersion` | current applied-state version | read model / synchronization |
| `outputGeneration` | adopted output topology generation | required synchronization |
| `mappingGeneration` | adopted mapping generation | required synchronization |
| `renderedFramesTotal` | total frames rendered by pipeline | telemetry |
| `lastAppliedChangeMask` | last aggregate applied diff | diagnostics |
| `lastAppliedChangeClass` | trivial vs intrusive summary | diagnostics |
| `segments[]` | per-segment applied/runtime state | required |

### Per-segment fields kept today

| Field | Meaning | Category |
| --- | --- | --- |
| `segmentKey` | segment identity | required |
| `renderMode` | currently applied mode | required |
| `selectedPaletteSource` | palette selection currently in force | read model + cache |
| `appliedConfigFingerprint` | hash of full configured segment | optimization cache |
| `appliedEffectSelectionFingerprint` | hash of requested effect id | optimization cache |
| `appliedEffectParametersFingerprint` | hash of effect parameter vector | optimization cache |
| `palette` | live runtime palette handle | required runtime object |
| `effectAssignment.configured` | requested effect id + params copied again | partial duplication |
| `effectAssignment.resolvedEffectId` | actual effect used | required applied truth |
| `effectAssignment.resolvedSourceModule` | source module for resolved effect | required applied truth |
| `effectAssignment.fallbackReason` | why fallback happened | diagnostics |
| `effectAssignment.instance` | live effect instance | required runtime object |
| `effectAssignment.resolvedCatalogVersion` | effect catalog version used for resolution | diagnostics / cache |
| `effectAssignment.requestedEffectAvailable` | whether request matched catalog | applied truth |
| `effectAssignment.usingFallback` | whether fallback is active | applied truth |
| `renderedFrames` | segment-local completed render counter used for sequencing and diagnostics | required runtime state |
| `nextEligibleFrameIndex` | next cadence slot when the segment may render | required runtime state |
| `lastAppliedChangeMask` | last segment-level applied diff | diagnostics |
| `lastAppliedChangeClass` | trivial vs intrusive summary | diagnostics |
| `appliedStateVersion` | version last applied to this segment | diagnostics / read model |
| `externalDisplayBuffer` | buffered external colors | heavyweight runtime cache |
| `externalDisplayPending` | whether external buffer still needs blit | required with current design |
| `offPixelsCleared` | whether off-mode pixels were already cleared | optimization cache |

### Important runtime duplication inside this layer

- `selectedPaletteSource` duplicates the configured palette selection already present in render-side configured state.
- `effectAssignment.configured` duplicates the requested effect id and parameters already present in render-side configured state.
- `renderedFrames` is tracked in `AppliedRenderSegmentState`, while `Render::BaseEffect` also keeps its own `renderedFrames_` and `lastFrameNumber_` counters internally.
- three fingerprints are retained solely to avoid deeper equality checks during reconcile.

## Layer 6: Other Render-Owned State Adjacent to Current State

Besides configured and applied snapshots, `RenderPipeline` also keeps adjacent runtime state that affects memory footprint.

### Topology and mapping state

| Field | Meaning |
| --- | --- |
| `outputsConfig_` | render-side copy of output descriptors |
| `segmentConfig_` | render-side copy of segment definitions |
| `buildResult_` | built output descriptors and live output runtime objects |
| `resolver_` | segment-to-pixel mapping resolver |
| `consecutiveBusySkips_` | per-output busy counters |
| `outputGeneration_` | local adopted output generation |
| `mappingGeneration_` | local adopted mapping generation |

### Telemetry

`RenderPipelineTelemetry` keeps:

- output totals,
- addressable output totals,
- show call counts,
- busy-skip counts,
- mapping miss counts,
- busy warning counts,
- total rendered frame count,
- last frame start timestamp,
- next frame due timestamp,
- last applied change mask/class.

This telemetry is compact and mostly reasonable.

## What Looks Intentionally Retained

The following state looks justified by the current architecture:

- manager-side configured snapshot, because Core 0 owns committed intent and persistence,
- live runtime palette handles and live effect instances,
- per-segment scheduling state such as `renderedFrames` and `nextEligibleFrameIndex`,
- output build results and resolver state,
- pipeline telemetry.

The main caveat is that the render-side configured shadow looks transitional rather than fundamental. Under the current batched command model, Core 1 does need its own mutable runtime state, but it does not necessarily need a second long-lived copy of the configured DTO graph.

## What Looks Most Suspicious

These fields are the strongest candidates for over-retention.

### 1. `pendingChangeMask` and `lastChangedStateVersion` on configured segments

These are stored in both manager-side and render-side configured snapshots, but the current implementation does not appear to read them anywhere meaningful.

If that remains true, they are pure memory duplication and can likely be removed.

### 2. Triple fingerprint cache on applied segments

`appliedConfigFingerprint`, `appliedEffectSelectionFingerprint`, and `appliedEffectParametersFingerprint` are all optimization fields.

They may still be worth it, but they should justify themselves because every applied segment permanently pays for:

- one 64-bit full-config fingerprint,
- one 64-bit effect-selection fingerprint,
- one 64-bit effect-parameter fingerprint.

This is a strong candidate for simplification to either:

- one full-config fingerprint only, or
- no stored fingerprints if command granularity already makes selective diffing unnecessary.

### 3. Requested effect state duplicated inside both configured and applied snapshots

The render task currently keeps requested effect information in two places:

- `configuredState_.segments[*].effectAssignment`,
- `appliedState_.segments[*].effectAssignment.configured`.

That duplication may be defensible for applied-state read models, but it is still duplication of the same requested data.

### 4. Palette selection duplicated inside both configured and applied snapshots

The render task keeps palette selection in:

- `configuredState_.segments[*].paletteSource`,
- `appliedState_.segments[*].selectedPaletteSource`.

If `selectedPaletteSource` never intentionally diverges from configured palette selection, it is mostly a cache/read-model copy.

### 5. Frame counters duplicated between pipeline and effect base class

`AppliedRenderSegmentState.renderedFrames` is the scheduler-facing counter actually used when calling `effect->render(...)`.

`Render::BaseEffect` then also stores:

- `renderedFrames_`,
- `lastFrameNumber_`,
- `initialized_`.

`initialized_` is useful. The counters may also be useful for some effect implementations, but they are still another layer of runtime duplication and should be treated as intentional rather than free.

### 6. `externalDisplayBuffer` on every applied segment object

This is the heaviest retained field because it can hold a full color vector.

Only external-mode segments need it in practice, but every `AppliedRenderSegmentState` structurally carries the member. The vector's dynamic storage is only allocated when used, so the waste is not catastrophic, but it is still a notable retained-state bucket.

Under the intended command model, this buffer should not survive as long-lived renderer state at all. When a segment is in `renderMode == External`, the renderer should not invoke effect rendering for that segment, so a `SetSegmentDisplay` payload can be copied directly into the segment's `PixelView` during queue drain and marked for output show in the same mutation pass.

That means the bigger issue is not just queue-plus-buffer duplication. It is that the current design retains a second copy of a payload that should be consumable immediately during command application.

## Plan To Minimize Retained State

The target end-state should be that the renderer keeps only the runtime state it needs to render the next frame and nothing more.

### Target renderer-owned state

At steady state, the render task should aim to retain only:

- `map<outputKey, OutputHandle>`
- `map<segmentKey, RenderSegmentState>`
- `globalFrameCounter`
- compact telemetry and queue machinery

Where `RenderSegmentState` is intentionally small and runtime-oriented:

- `segmentKey`
- `renderMode`
- `PixelView<Color>` or equivalent cached topology-derived view
- `RuntimePaletteHandle`
- `RuntimeEffectHandle`
- `renderedFrames`
- `nextEligibleFrameIndex`

External-mode pixel payloads are intentionally not part of that target state. If `renderMode == External`, the latest `SetSegmentDisplay` command should write pixels directly during queue drain instead of being retained as a deferred external-frame buffer.

If additional state is required, it should clear one of these bars:

- required to render the next frame,
- required to safely adopt a topology change,
- required to expose applied truth that cannot be derived cheaply from the runtime objects.

Anything that is only a copy of configured intent should be pushed back into command payloads or manager-owned state.

### Key design shift

The current implementation still treats the renderer as if it needs a local configured-state database and then a second applied-state database.

The batched command architecture should let us simplify that model:

- Core 0 owns configured truth.
- Core 0 computes the exact mutations required.
- The queued `RenderCommand` batch is the authoritative handoff.
- Core 1 applies those mutations directly into minimal runtime state.

That means the render-side `ConfiguredRenderStateStore` should be treated as removable infrastructure, not a permanent part of the design.

### Planned de-duplication of render-side shadow config

#### 1. Remove `RenderPipeline::configuredState_` as a long-lived mirror

Instead of updating a render-side `ConfiguredRenderStateStore` and then reconciling it into `appliedState_`, each command should mutate the runtime state directly.

Examples:

- `SetSegmentRenderMode` updates the segment's `renderMode` and resets runtime scheduling as needed.
- `SetSegmentPalette` rebuilds or invalidates the segment's `RuntimePaletteHandle` directly.
- `SetSegmentEffect` swaps the `RuntimeEffectHandle`, resolves fallback metadata, and resets scheduling.
- `SetSegmentEffectParameters` applies parameters directly to the live effect instance.
- `SetSegmentDisplay` writes directly into the segment's `PixelView` during queue drain when `renderMode == External`.
- `AddSegment` creates a fresh `RenderSegmentState` with all required runtime handles.
- `DeleteSegment` erases the runtime segment entry.

This removes one full render-side copy of:

- `renderMode`,
- `paletteSource`,
- requested effect id,
- requested effect parameters,
- per-segment change bookkeeping,
- configured snapshot-wide version metadata.

#### 2. Treat command payloads as self-sufficient mutations

Every render command should carry everything Core 1 needs to perform the mutation without consulting a render-side configured snapshot.

That implies these rules:

- add commands carry full construction payloads,
- update commands carry the complete replacement payload for the field they mutate,
- delete commands carry the stable key only,
- topology-changing commands carry enough information to rebuild cached `PixelView` bindings.

This matches the current direction already taken by commands like:

- `AddOutput`
- `AddSegment`
- `SetSegmentPalette`
- `SetSegmentEffectParameters`
- `SetSegmentDisplay`

The architectural goal should be: if a command can be applied correctly after dequeue, there should be no need to also retain a render-side configured DTO copy just to interpret that command later.

For `SetSegmentDisplay`, that principle should be applied strictly: because external-mode segments do not run the effect renderer, the command payload should be consumed during queue drain rather than copied into a long-lived external buffer for later frame work.

#### 3. Collapse applied state into runtime state

The current `AppliedRenderStateSnapshot` mixes three concerns:

- actual runtime state,
- read-model projection data,
- diff/cache helpers.

The plan should be to make `RenderSegmentState` the only long-lived per-segment render object and remove `AppliedRenderStateSnapshot` as retained mutable renderer state. If any applied-state query surface remains, it should be built on demand from runtime state and telemetry.

In practice that means:

- keep runtime handles and scheduler fields in `RenderSegmentState`,
- trim resolved effect and fallback metadata from the renderer-owned query surface rather than preserving them as a separate long-lived applied-state projection,
- remove cached copies of configured palette/effect request data unless the read model truly requires them,
- compute any remaining public read model on demand from runtime state plus lightweight telemetry.

#### 4. Stop storing configured-field fingerprints on the render side

If commands are already field-granular, the renderer should not need a second diff engine based on fingerprints.

The preferred sequence is:

- manager computes diffs,
- manager emits minimal commands,
- renderer applies commands directly,
- renderer does not re-diff against a local configured snapshot.

Under that model, these fields should become unnecessary on Core 1:

- `appliedConfigFingerprint`
- `appliedEffectSelectionFingerprint`
- `appliedEffectParametersFingerprint`

#### 5. Move frame sequence ownership out of segment snapshots where possible

The target state uses `globalFrameCounter` instead of a duplicate configured-plus-applied version chain and instead of broad per-segment diff bookkeeping.

If an effect needs local frame history, that should live in the effect instance itself.

The renderer-owned segment record should ideally keep only:

- `nextEligibleFrameIndex`
- runtime handles
- display mode
- topology binding

If a per-segment frame counter still turns out to be necessary for sequencing semantics, it should be justified as runtime state, not carried forward just because the current structure already has one.

#### 6. Make topology commands refresh cached `PixelView` bindings

If `RenderSegmentState` retains `PixelView<Color>`, then topology-changing commands must own responsibility for refreshing or invalidating those views.

That means commands such as:

- `AddOutput`
- `DeleteOutput`
- `AddSegment`
- `DeleteSegment`

should be the only places that rebuild or invalidate cached segment pixel bindings.

This keeps `PixelView` as a derived runtime handle rather than a reason to keep full descriptor or configured-state copies around.

#### 7. Narrow external display retention

External display updates should also follow the same principle: keep only what is needed to honor the latest command.

Because segments in `renderMode == External` should not run effect rendering, `SetSegmentDisplay` can be treated as an immediate mutation during `drainCommandQueue()`:

- resolve the target segment,
- verify it is in external mode,
- copy the payload directly into the segment's `PixelView`,
- mark outputs dirty for show,
- drop the command payload.

The preferred order of simplification is therefore:

- first remove the render-side configured shadow,
- then remove long-lived `externalDisplayBuffer` retention entirely by consuming `SetSegmentDisplay` during queue drain.

The important point is that large external color payloads should not be duplicated into retained runtime state when the renderer can safely consume them immediately.

### Suggested staged migration

1. Remove render-side uses of `ConfiguredRenderStateStore::pendingChangeMask` and `lastChangedStateVersion`, then delete those fields entirely if nothing depends on them.
2. Change `RenderPipeline` command handlers to mutate `RenderSegmentState` directly instead of first mutating `configuredState_`.
3. Replace reconcile-time diffing with direct command application logic and explicit runtime resets.
4. Delete the render-side fingerprint fields once direct command application covers all update paths.
5. Delete `AppliedRenderStateSnapshot` as a long-lived renderer-owned structure and, if still needed, build any applied-state query response directly from `map<segmentKey, RenderSegmentState>` plus telemetry at query time.
6. Change `SetSegmentDisplay` to consume payloads during `drainCommandQueue()` for external-mode segments and delete long-lived retained external display buffers.

### Expected result

If this plan is followed, the renderer should stop retaining a second configured DTO graph and instead converge toward a runtime-oriented structure that is much closer to:

- output handles by key,
- `RenderSegmentState` by key,
- one global frame counter,
- generic telemetry,
- at most a lightweight query projection built on demand.

### Remaining questions

There is no remaining design question here: `AppliedRenderStateSnapshot` should not survive as a long-lived renderer-owned state object. `RenderingManager` can continue queuing command batches as it processes incoming control-side changes, and the renderer should keep only `RenderSegmentState` plus generic telemetry.

That would align the in-memory render model with the command-batch architecture: commands carry the mutation payload, Core 0 owns configured truth, and Core 1 owns only the runtime state needed to render.

Implementation tracking for this reduction work lives in [../backlog/task-lists/04-render-state-reconciliation-backlog.md](../backlog/task-lists/04-render-state-reconciliation-backlog.md).

## Current Read Model vs Internal State

The current applied-state read model is already much leaner than internal state.

It exposes:

- segment identity and mode,
- frame/scheduling counters,
- global versions and totals.

Under the target minimized model, that query surface should be trimmed further or removed entirely as a persistent renderer-owned structure. If it remains, it should be materialized on demand rather than backed by `AppliedRenderStateSnapshot`.

It should not need to expose:

- selected palette source,
- requested and resolved effect ids,
- fallback metadata,
- frame/scheduling counters,
- last applied change metadata unless those fields remain justified by a specific diagnostics requirement.

It does not expose:

- fingerprints,
- live palette handles,
- live effect instances,
- external display color buffers,
- `offPixelsCleared`,
- configured-segment `pendingChangeMask`,
- configured-segment `lastChangedStateVersion`.

That is a good sign: the public contract is already narrower than internal storage, which makes it practical to delete the retained applied snapshot and compute any remaining query DTOs only when needed.

## Bottom Line

The architecture is not over-retaining state because command publication requires it. `RenderingManager` already owns configured truth and publishes ordered command batches. The main excess is that Core 1 still mirrors too much of that world in retained renderer-owned structures.

Today the system is intentionally split into:

- persisted configured intent,
- control-side configured truth,
- render-side configured shadow,
- render-side applied truth.

The configured-truth split is defensible for the planned Core 0 / Core 1 ownership model. The applied snapshot mirror is much less defensible now that command batches are already the authoritative handoff.

The strongest evidence of excess is instead at the per-field level:

- unused configured-segment bookkeeping,
- multiple stored fingerprints,
- requested palette/effect data copied into both configured and applied render-side structures,
- resolved effect and fallback metadata retained for a query surface that should be trimmed,
- `AppliedRenderStateSnapshot` itself, because it is now mostly a query convenience rather than a rendering requirement,
- duplicated frame counters across pipeline and effect base class,
- large external display buffers retained per segment.

If the goal is to reduce retained state without changing the architectural ownership model, those are the first places worth trimming.
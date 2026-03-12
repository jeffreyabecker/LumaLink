# PicoLED Render State Reconciliation Backlog

Purpose: establish a proper configured-state versus applied-state model for rendering so the render pipeline can classify pending changes, apply them at safe frame boundaries, and expose committed-vs-applied progress without mixing control intent with live render runtime state.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Problem Statement

The current render pipeline stores only a partially applied runtime view in `ManagedSegmentRenderer`.

It currently captures:

- `segmentKey`
- selected `paletteId`
- live palette handle
- live effect instance
- per-renderer frame counter
- next-frame scheduling timestamp

It does not yet model the full render configuration domain that the pipeline actually needs to reconcile:

- segment on/off state
- segment palette selection as committed configuration rather than only cached applied runtime data
- segment effect selection by stable registration id
- segment effect configuration / parameter values
- change metadata that tells the render task what changed and whether a reset/rebuild is required
- explicit configured-state versus applied-state version tracking

That gap makes it hard to:

- hand off Core 0 render intent to Core 1 deterministically,
- distinguish intrusive output-topology changes from trivial per-segment edits,
- expose reliable `stateVersion` versus `renderAppliedStateVersion` progress,
- avoid ad hoc immediate mutation APIs on `RenderPipeline`.

## Target Design Rules

1. Configured render state is the committed control-side source of truth.
2. Applied render state is a render-owned projection derived from configured state.
3. The render pipeline compares configured-state metadata to applied-state metadata at the top of the frame loop before rendering.
4. Change classification is explicit and stable:
   - intrusive changes: output configuration, segment-to-output mapping changes, segment creation/removal, or any change that invalidates renderer topology or output views
   - trivial changes: segment on/off, palette selection, effect selection, and effect parameter/configuration updates
5. Intrusive changes rebuild or reset the affected applied render structures before frame generation.
6. Trivial changes update existing applied state without forcing output-topology rebuilds.
7. Both committed and applied versions are observable so adapters and diagnostics can report lag and pending apply work.

## End-State Simplification Goals

The reconciliation work should converge on a substantially smaller and cleaner render/runtime surface than the current intermediate shape.

- `OutputManager` should be renamed to `RenderingManager`.
- `RenderingManager` should move under the kernel-owned runtime surface rather than remaining a separate `output/` domain root.
- `OutputFactory` should move into the rendering domain.
- `PaletteManager::resolvePalette()` should stay gone; render-owned code should select a committed palette definition locally and then call `buildRuntimePaletteFromDefinition(...)`.
- `EffectManager::createEffect()` should stop being the instance-construction seam; effect creation should move to a rendering-owned `EffectFactory`.
- The standalone `src/output/` domain should disappear once its responsibilities are absorbed into the rendering runtime surface.
- The public `RenderPipeline` surface should collapse to essentially one runtime entrypoint: `loop()`.

Phase B2 landed notes:

- `PaletteFactory` now owns runtime palette construction and palette resolution from committed definitions.
- `EffectFactory` now owns live effect creation while `EffectManager` remains a registration/catalog owner.
- `RenderingManager` is kernel-owned and owns configured render state rather than runtime output mutation.
- `OutputFactory` and `OutputMapping` now live under `src/render/`.
- The standalone `src/output/` domain has been removed.
- The public `RenderPipeline` surface is now loop-centric with passive observation and test-only seams for injected runtime state.

These are target-architecture constraints for the remaining phases, not a claim that every rename and file move is already complete in Phase A.

## State Model To Land

Configured render state should ultimately include at least:

- global render configuration metadata/version
- per-segment identity and enabled flag
- selected palette id
- selected effect id
- effect parameter values/configuration payload
- per-segment change metadata sufficient to classify pending apply work

Segment topology and output-run mapping should live in descriptor configuration (`segments`) rather than be duplicated in configured render state.

Applied render state should ultimately include at least:

- current applied configuration version
- per-segment applied palette/effect binding
- live effect instance and runtime state
- output/mapping generation metadata used to detect intrusive invalidation
- last apply reason / change mask for diagnostics
- next-frame scheduling metadata

## Phase A - State Model and Ownership Boundaries

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RS-01 | done | Define configured render-state DTOs for segment enabled state, output binding, palette id, effect id, and effect parameter values | none | One transport-neutral DTO set can represent the committed render configuration without live runtime objects |
| RS-02 | done | Define applied render-state DTOs/records for live segment bindings, effect instances, scheduling data, and applied version metadata | RS-01 | Render-owned state is represented separately from committed configuration and does not double as the control-side source of truth |
| RS-03 | done | Define render change metadata and change-classification rules (`intrusive` vs `trivial`) | RS-01, RS-02 | Every render-relevant mutation maps to a stable apply classification with documented examples and no ambiguous fallback behavior |
| RS-04 | done | Define the Core 0 authoritative owner for configured render state and the Core 1 authoritative owner for applied render state in code-facing docs/contracts | RS-01, RS-02 | Ownership and handoff rules are explicit in docs and in the service boundaries used by later implementation work |

Phase A landed notes:

- Configured render intent now has a transport-neutral DTO model in `src/render/RenderState.h`.
- Applied render state is represented separately from configured state and is exposed as render-owned applied records rather than as the control mutation surface.
- `RenderPipeline` now follows a pull model: it consumes configured snapshots from an `IConfiguredRenderStateSource` at `begin()` and frame boundaries instead of accepting direct per-segment mutation as its primary API.
- Effect instance creation is routed through a render-side resolver seam so configured state can carry stable `effectId` values while applied state owns the live instances.
- Palette runtime materialization is still transitional in the current code and should follow the same end-state move into a rendering-side `PaletteFactory`.
- The remaining phases should use this pull-model seam to simplify the runtime surface further rather than re-expanding `RenderPipeline` or preserving the long-term `output/` split.

## Phase B - Snapshot, Diff, and Apply Pipeline

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RS-05 | todo | Implement a versioned configured render-state snapshot handoff from control-side ownership to the render pipeline | RS-01, RS-04 | Render task consumes immutable snapshots rather than direct setter mutations on live applied state |
| RS-06 | todo | Implement frame-start configured-vs-applied metadata comparison inside `RenderPipeline` | RS-02, RS-03, RS-05 | Each loop can determine whether apply work is needed before rendering begins |
| RS-07 | todo | Implement trivial apply flow for segment on/off, palette selection, effect selection, and effect parameter updates | RS-06 | Trivial changes update applied state deterministically without rebuilding output topology |
| RS-08 | todo | Implement intrusive apply flow for output config, mapping, and topology-invalidating segment changes | RS-06 | Intrusive changes rebuild/reset affected renderers and views at safe boundaries before the next frame |
| RS-09 | todo | Define effect reset/recreate rules across each change class | RS-03, RS-07, RS-08 | Palette changes preserve effect instance, effect changes recreate instance, and intrusive topology changes follow one documented reset policy |

## Phase B2 - Runtime Surface Simplification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RS-09A | done | Introduce rendering-owned palette runtime helpers and move runtime palette construction out of `PaletteManager` | RS-01 | `buildRuntimePaletteFromDefinition(...)` owns live palette materialization, while render-owned code now keeps palette-id selection local instead of exposing a public resolve helper |
| RS-09B | done | Introduce rendering-owned `EffectFactory` and move live effect creation out of `EffectManager::createEffect()` | RS-01, RS-02 | Rendering code constructs live effects through `EffectFactory` while `EffectManager` is reduced to registration/catalog responsibilities |
| RS-09C | done | Rename `OutputManager` to `RenderingManager` and move it into the kernel-owned rendering runtime surface | RS-05, RS-08 | Runtime output ownership is exposed as `RenderingManager`, wired as a kernel-owned render service rather than a separate `output` domain root |
| RS-09D | done | Move `OutputFactory` into the rendering domain and align build/adoption seams with `RenderingManager` | RS-09C | Output build logic lives under rendering ownership and no longer presents as a separate top-level `output` subsystem |
| RS-09E | done | Collapse the standalone `src/output/` domain into rendering-owned code | RS-09A, RS-09B, RS-09C, RS-09D | `src/output/` is removed after its remaining types are re-homed under rendering with includes, tests, and docs updated accordingly |
| RS-09F | done | Reduce the public `RenderPipeline` surface to a loop-centric runtime seam | RS-05, RS-06, RS-07, RS-08, RS-09A, RS-09B | Public `RenderPipeline` API is effectively limited to `loop()` and passive observation while configuration, build, effect creation, and palette resolution live outside the pipeline surface |

## Phase C - Control, Persistence, and Projection

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RS-10 | done | Add command-side mutation paths for render configuration that write committed configured state instead of mutating `RenderPipeline` directly | RS-01, RS-05, RS-09F | Render-related commands update committed config/state metadata and never reach into applied render internals |
| RS-11 | done | Add read models that expose committed render configuration without projecting transient applied runtime state | RS-05, RS-06 | Queries/adapters can read committed render intent cleanly without depending on hot-loop applied-state internals |
| RS-12 | todo | Persist committed render configuration sufficient to replay render intent after reboot | RS-01, RS-10 | Render intent survives reboot and rehydrates into the same committed configuration shape without persisting transient snapshot/change metadata |
| RS-13 | todo | Add only the minimal render-facing metadata that remains worth exposing after keeping applied-state progress transient and internal | RS-11 | Render-facing telemetry/read models expose only durable or operationally useful fields rather than hot-loop apply-version churn |

## Phase D - Diagnostics, Tests, and Completion Gates

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RS-14 | todo | Add diagnostics/log events for render apply decisions, skipped apply work, intrusive rebuilds, and apply failures | RS-07, RS-08, RS-13 | Observability can explain why and when render state was reapplied or deferred |
| RS-15 | todo | Add native tests covering configured-vs-applied diffing, trivial updates, intrusive rebuilds, and committed-vs-applied version lag | RS-07, RS-08, RS-11 | Tests fail on stale apply metadata, unnecessary rebuilds, or missed resets |
| RS-16 | todo | Add smoke coverage for boot, apply, palette/effect change, intrusive mapping change, and stable recovery after rebuild | RS-12, RS-14, RS-15 | Device/native smoke paths prove the render pipeline applies the right class of update at runtime |

## Relationship To Existing Backlogs

- This backlog is the missing state/reconciliation substrate underneath `P2-08`, `P2-09`, `FX-11`, `FX-12`, `FX-13`, and `FX-14`.
- `FX-11` through `FX-15` should build on the configured/applied render state model from this backlog rather than growing a second effect-assignment state path inside `RenderPipeline`.
- `P5-10` observability work should consume the stable rendering metadata exposed here rather than inventing a parallel render-lag counter model.

## Exit Criteria

This backlog is complete when:

- render configuration intent is stored separately from applied render runtime state,
- the render loop reconciles configured vs applied metadata before rendering,
- intrusive and trivial changes follow documented and test-covered apply paths,
- adapters/read models expose committed render intent without coupling to transient applied runtime state,
- direct ad hoc mutation of live applied render state is no longer the primary integration path for control-side updates.
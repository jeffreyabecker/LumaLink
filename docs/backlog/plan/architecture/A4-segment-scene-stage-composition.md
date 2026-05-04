# A4 — Segment Scene Stage Composition

## Objective

Extend the rendering model so a single segment can carry more than two concurrent effect assignments without preserving the current hard-coded `base effect + optional overlay` ceiling.

The design should remove the schema and runtime assumptions that every segment has exactly one `effectAssignment` and one `overlayAssignment`, while preserving the existing ownership split:

- Core 0 owns configured render intent and persistence.
- Core 1 owns live effect instances and frame execution.

## Historical Constraint

Before the stage-list rollout, the stack was structurally limited to two effect slots per segment:

- persisted config used `effectId/effectParameters` plus `overlayId/overlayParameters`,
- configured state stored `effectAssignment` plus `overlayAssignment`,
- `RenderPipeline` kept one `instance` plus one `overlayInstance`,
- the render loop executed at most two effect instances in fixed order.

That shape is sufficient for `fill + intensity-in-time overlay`, but it blocks any segment composition such as:

- `fill + sparkle + intensity modulation`,
- `wipe + twinkle + brightness gate`,
- future chains of reusable filter-style overlays.

## Design Goals

1. Replace the fixed two-slot model with an ordered effect stage list per segment.
2. Keep configured state normalized and versioned on Core 0.
3. Keep live instance ownership and execution on Core 1.
4. Preserve deterministic execution order and stable fallback behavior.
5. Avoid forcing a full multi-buffer compositor rewrite for the first rollout.
6. Leave a clean extension path for future multi-source blending or transitions.

## Non-Goals For First Rollout

- Do not add arbitrary source-to-source blend graphs.
- Do not add node-editor style effect routing.
- Do not support mid-chain topology mutation during a frame.
- Do not expand the effect API into a generalized image-processing graph yet.

## Proposed Model

### 1. Segment render intent becomes an ordered stage list

Replace the current `effectAssignment` and `overlayAssignment` pair with one ordered `effectStages[]` collection.

Suggested configured DTO shape:

```cpp
enum class EffectStageKind : uint8_t
{
    Source,
    Filter,
};

struct ConfiguredRenderEffectStage
{
    std::string effectId;
    JsonDocument parameterValues;
    bool enabled = true;
};

struct ConfiguredRenderSegmentState
{
    std::string segmentKey{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    PaletteSourceConfig paletteSource{};
    std::vector<ConfiguredRenderEffectStage> effectStages{};
};
```

The authoritative stage address is the array index in `effectStages[]`.

- persisted order is execution order,
- CQRS mutations should address stages by `stageIndex`,
- reordering is an explicit operation because it changes visual output,
- clients that want friendly labels may project them in a separate read model, but labels are not the mutation identity.

That keeps the contract aligned with the real rendering semantics: `ColorLoopEffect, SparkleOverlay, IntensitySpaceOverlay` is intentionally different from `ColorLoopEffect, IntensitySpaceOverlay, SparkleOverlay`, so order must be represented directly rather than inferred from named slots.

### 2. Effect registrations declare stage semantics

Effect metadata needs one new contract field so the renderer and validators know whether a registration is allowed as the first stage, later stages, or both.

Suggested registration extension:

```cpp
enum class EffectStageKind : uint8_t
{
    Source,
    Filter,
};

struct EffectRegistration
{
    ...
    EffectStageKind stageKind = EffectStageKind::Source;
};
```

First-rollout interpretation:

- `Source`: writes the segment's main frame content.
- `Filter`: consumes and mutates the already-rendered segment content in place.

This keeps the existing `BaseEffect` render signature usable for the first delivery. Current mappings would be:

- `fill`, `wipe`, `sweep`, `colorloop` -> `Source`
- `intensity_in_time_overlay`, `intensity_in_space_overlay` -> `Filter`

### 3. Validation rules stay strict

The first rollout should intentionally support a constrained but scalable chain model:

- zero configured stages means the renderer synthesizes the fallback `base` stage using the default fill effect,
- at most one enabled `Source` stage per segment,
- the enabled `Source` stage must appear before any enabled `Filter` stage,
- `Filter` stages may appear zero or more times after the `Source` stage,
- unknown effect ids remain stored as requested ids but resolve to stable fallback behavior at apply time,
- invalid stage ordering is rejected on the Core 0 validation path.

This removes the hard two-effect limit now while avoiding premature graph complexity.

### 4. Runtime state becomes an ordered stage runtime

Replace the runtime pair of pointers with one ordered stage vector:

```cpp
struct RenderEffectStageRuntime
{
    std::string effectId{};
    EffectStageKind stageKind = EffectStageKind::Source;
    render::BaseEffectPtr instance{};
};

struct RenderSegmentState
{
    ...
    std::vector<RenderEffectStageRuntime> effectStages{};
};
```

Render execution rule for the first rollout:

1. clear or prepare the segment pixel view when the segment is due,
2. execute the enabled `Source` stage into the segment pixel view,
3. execute each enabled `Filter` stage in list order against that same pixel view,
4. schedule the next due time from the minimum requested delay returned by the active stages.

This preserves deterministic ordering and keeps the current in-place overlay behavior intact.

### 5. Render command planning should hand off the full effect pipeline

The current queue differentiates base-effect and overlay updates. That becomes fragile once stages are no longer fixed slots.

For the first multi-effect rollout, the command model should prefer one canonical per-segment pipeline update rather than many slot-specific commands.

Recommended direction:

- introduce one render command carrying the full normalized `effectStages[]` list for a segment,
- keep `renderMode` and `paletteSource` as independent commands because they remain orthogonal,
- treat any stage-list structural change as one atomic pipeline update on Core 1.

That avoids inventing a large command matrix before the stage model settles.

## Persistence And CQRS Contract

### Persisted schema

Replace:

- `effectId`
- `effectParameters`
- `overlayId`
- `overlayParameters`

with:

- `effectStages[]`

Suggested JSON shape:

```json
{
  "segmentKey": "main",
  "renderMode": "effect",
  "paletteSource": { "kind": "stops", "stops": "0,000000|255,FFFFFF" },
  "effectStages": [
    {
      "enabled": true,
            "effectId": "fill",
            "parameterValues": {}
    },
    {
      "enabled": true,
            "effectId": "intensity_in_time_overlay",
            "parameterValues": {}
    }
  ]
}
```

### Migration outcome

The migration seam is now closed:

- persisted and read-model payloads use `effectStages[]` as the only supported configured shape,
- each stage now persists the same field names used in runtime state: `effectId` and `parameterValues`,
- legacy `effectId/effectParameters` and `overlayId/overlayParameters` fields are no longer synthesized into stage indexes on read,
- writes continue to emit only the canonical `effectStages[]` shape.

### CQRS contract direction

The canonical control model is stage-list only. Legacy fixed-slot commands should be treated as removed compatibility debt rather than active shims.

Recommended new commands:

- `ReplaceSegmentEffectStages`
- `InsertSegmentEffectStage`
- `ReplaceSegmentEffectStage`
- `RemoveSegmentEffectStage`
- `SetSegmentEffectStageParameters`
- `ReorderSegmentEffectStages`

Implementation policy:

- control writes target ordered stage indexes or whole-pipeline replacement,
- no transport-level privilege is assigned to stage index `0` or stage index `1`,
- read models return the full ordered stage list so adapters and later UI work do not depend on fixed slot names.

Suggested command payload direction:

```cpp
struct ReplaceSegmentEffectStageCommand
{
    std::string segmentKey;
    size_t stageIndex = 0;
    ConfiguredRenderEffectStage stage;
};

struct RemoveSegmentEffectStageCommand
{
    std::string segmentKey;
    size_t stageIndex = 0;
};

struct ReorderSegmentEffectStagesCommand
{
    std::string segmentKey;
    size_t fromStageIndex = 0;
    size_t toStageIndex = 0;
};
```

## Ownership And Diff Policy

The ownership boundary does not change:

- `RenderingManager` remains the authoritative writer for configured `effectStages[]` intent,
- `RenderPipeline` remains the authoritative owner of live stage instances and applied execution order.

Diff/planning changes:

- replace `EffectSelection/EffectParameters/OverlaySelection/OverlayParameters` with stage-list oriented change classification,
- treat stage addition, removal, reorder, enablement change, or requested effect-id change as `EffectPipelineStructure`,
- treat parameter-only updates as `EffectPipelineParameters`,
- allow the first rollout to map both classes to one full per-segment pipeline rebind command if that keeps the Core 1 apply path simpler and safer.

## Fallback Semantics

Fallback should remain deterministic and observable.

First-rollout policy:

- if the chain has no valid enabled `Source`, inject the configured fallback `base` stage,
- if a `Filter` effect id is missing, drop that stage from the applied chain and mark the runtime read model accordingly,
- if a stage has invalid parameters, reject the Core 0 mutation before persistence,
- if an effect registration changes stage kind in a future firmware image, the configured chain is revalidated on boot and invalid orderings are normalized or rejected with diagnostics.

Normalization note:

- the fallback source stage is a runtime normalization rule, not a persisted reserved-key convention,
- once the chain is loaded, the first valid `Source` stage in index order is the source of truth for base rendering,
- later enabled `Filter` stages execute in ascending index order.

## Rollout Strategy

### Phase 1

- Generalize the data model from fixed slots to ordered stages.
- Support one source stage plus any number of filter stages.
- Keep `BaseEffect` API unchanged.
- Keep legacy command compatibility shims.

### Phase 2

- Add richer filter families such as sparkle/glitter overlays.
- Expose full stage-list read models and control surfaces.
- Remove internal assumptions that stage `0` and stage `1` are the only meaningful positions.

### Phase 3

- If needed, add a new effect API and scratch-buffer model for true multi-source blending, crossfades, or generator-to-generator transitions.
- Extend registration metadata beyond `Source` and `Filter` only when that work becomes concrete.

## Backlog Breakdown

- A4.M1 Stage-list state model and legacy migration.
- A4.M2 Effect registration stage metadata and validation.
- A4.M3 RenderingManager diff, persistence, and render-command planning changes.
- A4.M4 RenderPipeline runtime stage execution.
- A4.M5 CQRS contract migration and compatibility shims.
- A4.M6 Multi-stage test coverage and diagnostics.

## Ticket Seeds

### A4-ME-T1 Stage List Schema

- Story: Replace the fixed base-plus-overlay schema with ordered `effectStages[]` per segment.
- Depends on: FX-14.
- Deliverables:
    - configured DTO shape,
    - persisted schema migration,
    - ordering validation.
- DoD: legacy persisted render-state documents load and normalize into the canonical stage-list form.

### A4-ME-T2 Registration Stage Semantics

- Story: Extend `EffectRegistration` with `Source` vs `Filter` semantics and validate stage placement using catalog metadata.
- Depends on: A4-ME-T1.
- Deliverables:
    - registration metadata field,
    - built-in catalog annotations,
    - validation errors for invalid stage ordering.
- DoD: a filter-only chain or a post-filter source insertion is rejected before commit.

### A4-ME-T3 Render Command Simplification

- Story: Publish one atomic per-segment effect-pipeline update command rather than separate base and overlay commands.
- Depends on: A4-ME-T1, A4-ME-T2.
- Deliverables:
    - new render command payload,
    - `RenderingManager` planning changes,
    - queue/apply tests.
- DoD: any stage-list mutation reaches Core 1 as one ordered immutable pipeline update.

### A4-ME-T4 Runtime Stage Execution

- Story: Replace the fixed `instance + overlayInstance` runtime with ordered stage execution on `RenderPipeline`.
- Depends on: A4-ME-T3.
- Deliverables:
    - runtime stage vector,
    - sequential execution logic,
    - min-delay scheduling across active stages.
- DoD: a segment can run `source + filter + filter` deterministically in one frame cycle.

### A4-ME-T5 Contract Migration

- Story: Add stage-list command/query contracts and retire legacy single-effect and overlay compatibility seams.
- Depends on: A4-ME-T1, A4-ME-T3.
- Deliverables:
    - canonical stage-list CQRS contracts,
    - legacy shim behavior,
    - read-model updates.
- DoD: adapters can consume the canonical stage list without depending on fixed slot names or legacy fixed-slot fallbacks.

### A4-ME-T6 Multi-Stage Coverage

- Story: Add native coverage for schema migration, validation, runtime execution order, fallback behavior, and diagnostics.
- Depends on: A4-ME-T4, A4-ME-T5.
- Deliverables:
    - migration tests,
    - multi-stage render tests,
    - failure-path diagnostics tests.
- DoD: regressions reintroducing a two-slot assumption fail in native CI.

## Acceptance Criteria

- A segment can persist and execute more than two effects in one ordered chain.
- Current base-plus-overlay configs migrate without manual repair.
- Core 0 remains the only writer of configured stage lists.
- Core 1 remains the only owner of live effect instances.
- Missing or invalid filter stages never leave the segment unrendered.
- The shipped overlay families can grow beyond one reserved overlay slot without another schema rewrite.
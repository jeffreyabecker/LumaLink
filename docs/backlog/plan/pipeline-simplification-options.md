# Pipeline Simplification Options

**Status:** Design plan (not yet tasked)  
**Context:** Scenes are now first-class backend members with `SceneManager` and `SceneApplicationService`. This changes the value proposition of the granular segment-render-state API surface and the underlying persistence model.

---

## Problem Statement

The current render-state management surface grew organically to support per-segment, per-property mutations from the front end:

- **13 distinct HTTP mutation endpoints** for segment state alone (enabled, render-mode, palette, effect-stages×3, display, upsert, delete, plus draft apply/discard).
- **~10 dedicated `RenderingManager` staging methods** mirroring each property axis for draft workflows.
- **Per-field persistence** via `render-state.msgpack` with a flat `ConfiguredRenderSegmentState` record per segment, each carrying palette, effect stages, render mode, and enabled flag.
- **Frontend must understand the segmented property model** even though scenes are now the primary user-facing intent mechanism.

With scenes owning the creative intent (effect selection, parameter resolution, palette binding), the segment-level property API is now largely an implementation detail that the front end rarely needs to touch directly.

---

## Option A — Facade Refactor (Hide Segment Render-State Details)

**Goal:** Keep the existing backend internals but dramatically reduce the API surface the front end needs to know about.

### Design

1. **Introduce a single "apply scene to segments" endpoint as the primary creative control.**  
   - `POST /api/scenes/{sceneId}/apply` — body carries `{ targetSegmentKeys[], parameterInputs[] }`.  
   - This endpoint already exists via `SceneApplicationService`; the change is making it the **only** way the front end assigns effects and palettes.

2. **Collapse the per-property segment-state endpoints behind a minimal set.**  
   Keep only:
   | Endpoint | Purpose |
   |---|---|
   | `GET /api/rendering/segments/overview` | Topology + active/inactive status |
   | `PUT /api/rendering/segment-states/{key}/enabled` | Toggle segment on/off |
   | `POST /api/scenes/{sceneId}/apply` | Assign creative intent via scene |
   | `GET /api/rendering/segment-states` | Read current state (debug / advanced) |

   **Remove from the front-end contract** (keep in firmware, mark internal):
   - Per-segment palette, effect-stages, render-mode, display mutation endpoints.
   - Draft apply/discard endpoints (scene apply handles this atomically).

3. **Simplify frontend state model.**  
   - Pages dealing with "what is playing" only need scene identity + segment keys.  
   - No palette/effect/parameter editing UI outside the scene-apply flow.
   - `useSegments` composable drops render-intent draft management.

4. **Keep `RenderingManager` internals unchanged.**  
   - `SceneApplicationService` continues to call the granular staging methods internally.
   - Internal-only HTTP handlers can remain for firmware-owned diagnostics or tightly controlled internal flows, gated behind a path prefix like `/api/internal/rendering/...`.
   - This is not a compatibility commitment for deleted legacy browser modules or pages.

### Pros

- Minimal backend code change; mostly endpoint reorganization and frontend simplification.
- Fully backward-compatible at the firmware level for firmware-owned diagnostics and controlled internal flows; this does not imply support for deleted legacy browser modules.
- Front end sees a dramatically smaller, intent-driven contract.
- Low risk; can be done incrementally.

### Cons

- Underlying complexity still exists and must be maintained.
- `ConfiguredRenderSegmentState` still carries the full per-property shape even though the primary mutation path is always "whole segment replace via scene."
- Staging/draft machinery in `RenderingManager` remains even if unused by the front end.

### Estimated Scope

- HTTP controller changes: small (re-route or gate existing handlers).
- Frontend: moderate (remove render-intent editing from segment composable, simplify pages).
- Backend: near-zero.

---

## Option B — Deep Refactor (Simplify Render-State Persistence and Apply)

**Goal:** Redesign the configured render-state model so that scenes are the unit of persistence, and per-segment configured state becomes a derived projection rather than a primary store.

### Design

#### B.1 — Scene-Anchored Persistence

Replace the current `render-state.msgpack` (flat list of `ConfiguredRenderSegmentState` records) with a **scene-assignment document**:

```
render-state.msgpack (new shape)
├── globalLightState: { enabled, brightness }
├── assignments[]:
│     ├── segmentKey: string
│     ├── sceneId: string
│     ├── abstractParameterInputs[]: { paramId, value }
│     └── enabled: bool
```

- Each assignment records **which scene is applied to which segment, with what parameter inputs**.
- The full `ConfiguredRenderSegmentState` (effect stages, palette, render mode) is **materialized at startup and after each mutation** by resolving the scene definition through `SceneApplicationService`.
- No separate per-property persistence; the scene + inputs tuple is the source of truth.

#### B.2 — Eliminate Per-Property Staging

Replace the current `~10 staging methods` with a single staging primitive:

```cpp
// RenderingManager
void stageSceneAssignment(std::string_view segmentKey,
                          std::string_view sceneId,
                          std::span<const SceneParameterInput> inputs);
void stageSegmentEnabled(std::string_view segmentKey, bool enabled);
void applyStagedAssignments();
void discardStagedAssignments();
```

- Staging operates on **scene assignments**, not on effect/palette/parameter atoms.
- The underlying `ConfiguredRenderSegmentState` is still computed for the render command queue, but it's a transient projection, not the persisted shape.

#### B.3 — Startup Reconciliation

On boot:

1. Load `render-state.msgpack` (scene assignments).
2. For each assignment, resolve `SceneApplicationService::apply(sceneId, inputs)` → `ConfiguredRenderSegmentState`.
3. Publish render commands from the resolved state.

If a scene has been deleted or modified since last shutdown, reconciliation produces a clear outcome:
- **Scene deleted:** assignment becomes orphaned → segment disabled (or kept at last-known state with a flag, user's choice).
- **Scene modified:** re-resolution picks up the new definition automatically.

#### B.4 — Simplified HTTP Surface

| Endpoint | Purpose |
|---|---|
| `GET /api/rendering/segments/overview` | Topology + assignment summary |
| `PUT /api/rendering/assignments/{segmentKey}` | Assign scene + inputs to segment |
| `DELETE /api/rendering/assignments/{segmentKey}` | Clear assignment (deactivate) |
| `PUT /api/rendering/assignments/{segmentKey}/enabled` | Toggle on/off |
| `GET /api/rendering/assignments` | All current assignments |
| `POST /api/rendering/draft/apply` | Commit staged assignments |
| `POST /api/rendering/draft/discard` | Abandon staged assignments |

Per-property endpoints (`palette`, `effect-stages`, `render-mode`, `display`) are removed entirely.

#### B.5 — Eliminate `SegmentRenderMode` via Synthetic System Scenes

The current `SegmentRenderMode` enum (`Off`, `Effect`, `External`) is a render-pipeline concept that leaks into the configured state, the HTTP API, and the frontend. In Option B, this enum is replaced entirely by scene assignments:

| Current Mode | Replacement Scene | Behavior |
|---|---|---|
| `Effect` | User-defined scene | Normal effect/palette rendering |
| `Off` | `system:off` | No-op scene; performs no color mutation per frame |
| `External` | `system:external` | Passthrough for DDP/E1.31 input; no local effect rendering |

**Key properties of system scenes:**
- Distinguished by a reserved `system:` ID prefix.
- Not stored in the user-facing scene library; not visible in homepage curation or scene browsing.
- Registered at startup by `SceneApplicationService` (or a dedicated system-scene provider) as in-memory-only definitions.
- `system:off` resolves to a single no-op effect stage that leaves the pixel buffer untouched. The render pipeline treats it identically to any other scene — no special-case branching.
- `system:external` resolves to zero local effect stages and signals the pipeline to accept externally-driven pixel data.

**Impact:** `SegmentRenderMode` is removed from `ConfiguredRenderSegmentState`, `RenderSegmentState`, the render command vocabulary, and the HTTP contract. The pipeline's per-segment eligibility check simplifies to: *does this segment have a scene assignment and is it enabled?* Mode-specific branching in the render loop collapses into the scene's resolved effect chain (which may be empty or no-op).

#### B.6 — Render Command Vocabulary Simplification

The current render command vocabulary has **13 command types**. Several of these exist solely because the control side can mutate individual configured-state properties in isolation. With assignment-based persistence, the unit of creative change is always *whole segment replaced via resolved scene*, which makes most per-property commands unnecessary.

**Command reduction table:**

| Current Command | Status in Option B | Rationale |
|---|---|---|
| `AddOutputRenderCommand` | **Keep** | Output topology is independent of scene assignments |
| `DeleteOutputRenderCommand` | **Keep** | Same |
| `AddSegmentRenderCommand` | **Keep — becomes the sole creative-intent command** | Scene resolution always produces a complete segment snapshot; this command already carries the full `ConfiguredRenderSegmentState` + optional topology |
| `DeleteSegmentRenderCommand` | **Keep** | Segment removal is still a distinct topology event |
| `SetGlobalLightStateRenderCommand` | **Keep** | Global power is not scene-scoped |
| `SetGlobalBrightnessRenderCommand` | **Keep** | Global brightness is not scene-scoped |
| `SetSegmentEnabledRenderCommand` | **Keep** | Enable/disable is a lightweight toggle that doesn't require full segment re-resolution |
| `SetSegmentRenderModeRenderCommand` | **Remove** | `SegmentRenderMode` is eliminated; mode is implicit in the resolved scene |
| `SetSegmentPaletteRenderCommand` | **Remove** | Palette is always resolved as part of the scene snapshot; no independent palette mutation path |
| `SetSegmentEffectStageRenderCommand` | **Remove** | Effect stages are always resolved as part of the scene snapshot; no per-stage mutation path |
| `DeleteSegmentEffectStageRenderCommand` | **Remove** | Same |
| `SetSegmentDisplayRenderCommand` | **Keep** | External pixel data still arrives frame-by-frame from DDP/E1.31; `system:external` scene assignment opens the gate, but pixel pushes remain a separate command |

**Result: 13 commands → 8 commands.** Five per-property segment mutation commands are absorbed by the existing `AddSegmentRenderCommand`, which already carries a full segment snapshot.

**Impact on differential publishing:**

Today, `RenderingManager::publishConfiguredSegmentChanges()` detects individual property changes (enabled, render mode, palette, effect stages) and emits the narrowest possible command for each. This diff logic is ~100 lines and is one of the more complex parts of command planning.

With assignment-based persistence, scene apply always produces a full resolved segment snapshot. The differential publishing logic simplifies to:

1. Segment added → `AddSegmentRenderCommand` (full snapshot, same as today).
2. Segment removed → `DeleteSegmentRenderCommand`.
3. Segment assignment changed (different scene or different parameter inputs) → `AddSegmentRenderCommand` (full snapshot replacement).
4. Segment enabled/disabled → `SetSegmentEnabledRenderCommand` (lightweight toggle).

Per-property diffing for palette, effect stages, and render mode disappears entirely. The planning code no longer needs to walk the effect-stage list looking for insertions, deletions, or parameter changes — it just sends a snapshot.

**Sending larger state structures across the queue:**

Because creative changes are no longer decomposed into many small per-property messages, each scene-apply mutation can cross the queue as a single `AddSegmentRenderCommand` carrying the complete resolved projection. This has several benefits:

- **Atomicity:** The render side never observes a half-applied creative change (e.g. new palette but old effect stages). Today this is mitigated by batch-atomic publication, but the batch itself contains multiple dependent commands whose ordering matters. A single snapshot command eliminates intra-batch ordering concerns for creative changes.
- **Simpler pipeline apply:** `RenderPipeline::applyCommand()` no longer needs the `setSegmentPalette()`, `setSegmentEffectStage()`, `deleteSegmentEffectStage()`, or `setSegmentRenderMode()` apply paths. The only creative-intent apply path is `addOrUpdateSegment()`, which already handles full segment construction.
- **Reduced queue pressure:** A Scene apply to N segments produces N snapshot commands instead of up to N × (1 mode + 1 palette + M effect-stage) commands. For a 3-stage scene applied to 4 segments, the current worst case is ~20 commands; the new model sends 4.
- **Payload size trade-off:** Individual snapshot commands are larger than individual property commands, but the total bytes crossing the queue per apply operation are comparable or smaller because there are fewer commands and no redundant segment-key repetition across per-property messages.

**What stays message-driven:**

The cross-core queue remains the synchronization boundary between Core 0 (control) and Core 1 (render). Commands are still enqueued as batches and drained at frame boundaries. The change is in *granularity*, not in the fundamental message-passing architecture:

- Topology events (output add/delete, segment add/delete) remain individual commands.
- Global light state remains individual commands.
- External pixel pushes (`SetSegmentDisplayRenderCommand`) remain per-frame commands.
- Creative-intent changes move from N per-property commands to 1 snapshot command per affected segment.

#### B.7 — Resolved-Instance Render Commands (Remove Pipeline Service Dependencies)

Today the render pipeline holds optional `const EffectManager*` and `const PaletteCatalogStore*` pointers, injected at construction. It uses them for exactly two things:

- `resolvePalette(paletteSource)` → calls `paletteCatalogStore_->createPalette(...)` to turn a source string into a `RuntimePaletteHandle`.
- `resolveEffect(effectId)` → calls `effectManager_->find(effectId)->createInstance()` to turn an effect ID into a `BaseEffectPtr`.

Both are pure factory lookups that produce owned `std::unique_ptr` instances. With assignment-based persistence (B.1) and snapshot commands (B.6), the command producer (`RenderingManager` on Core 0) already resolves the full scene before publishing. Extending this to resolve palettes and instantiate effects at scene-apply time is a natural consequence of the snapshot model.

**Change:** `AddSegmentRenderCommand` carries fully-resolved `RuntimePaletteHandle` and `std::vector<BaseEffectPtr>` (or an equivalent resolved stage list) instead of `paletteSource` strings and effect-stage ID strings. The pipeline moves the owned instances directly into `RenderSegmentState` rather than performing any lookup.

**Pipeline impact:**
- Remove `const EffectManager*` and `const PaletteCatalogStore*` constructor parameters and member fields from `RenderPipeline`.
- Remove `#include "kernel/EffectManager.h"` and `#include "kernel/PaletteCatalogStore.h"` from `RenderPipeline.h` / `.cpp`.
- Remove `resolvePalette()`, `resolveEffect()`, and the associated fallback logic from the pipeline entirely.
- `addOrUpdateSegment()` becomes a pure move-assignment of already-resolved runtime state.

**Fallback logic migration:**
- The hardcoded `FillEffect` last-resort fallback in `resolveEffect()` and the black-to-white fallback in `resolvePalette()` both move to `RenderingManager` (or `SceneApplicationService`), where the full manager surface is available.
- If an effect ID is invalid or a palette source is unresolvable, the control side resolves the fallback *before* publishing — the pipeline never sees an unresolved identifier.

**Architectural benefit:** Core 1 becomes a pure render-tick loop with no service dependencies, no factory allocations, and no string lookups during frame time. All service-dependent resolution happens on Core 0 where the managers are owned and where startup reconciliation already runs. This also makes the pipeline trivially testable without any effect or palette infrastructure — just hand it pre-built instances.

### Pros

- Single source of truth: scene assignment, not a sprawling per-property record.
- Persistence is smaller and more meaningful (scene ID + inputs vs. full resolved state).
- Eliminates ~10 staging methods and their mirrored HTTP endpoints.
- Reduces render command vocabulary from 13 to 8 types; removes ~100 lines of per-property differential publishing logic.
- Scene apply produces one snapshot command per segment instead of N per-property commands, improving queue atomicity and reducing intra-batch ordering concerns.
- Render commands carry fully-resolved palette and effect instances; `RenderPipeline` has zero service dependencies (`EffectManager`, `PaletteCatalogStore` removed from its constructor), making Core 1 a pure render-tick loop with no factory allocations or string lookups at frame time.
- Scene edits automatically propagate to all assigned segments on next apply or reboot.
- Frontend contract is minimal and intent-driven by construction.

### Cons

- Significant backend refactor: `RenderingManager`, `ConfiguredRenderStateStore`, persistence codecs, and `SceneApplicationService` all change.
- Startup reconciliation adds a new failure mode (deleted/modified scenes).
- `ConfiguredRenderSegmentState` still needed as a transient format for render command assembly, but no longer persisted.
- Migration path required for existing `render-state.msgpack` documents.
- `SegmentRenderMode` removal touches the render command vocabulary, `RenderSegmentState`, and pipeline eligibility logic in addition to the configured-state layer.
- System scenes (`system:off`, `system:external`) add a small convention to the scene model that must be understood by the pipeline.
- Individual snapshot commands are larger than individual property commands and now carry owned runtime instances (palettes, effects), though total queue traffic per apply is comparable or smaller.

### Estimated Scope

- Persistence: moderate (new codec, migration, new document shape).
- `RenderingManager`: significant (replace per-property staging with assignment staging, add reconciliation).
- `SceneApplicationService`: moderate (must support bulk startup resolution, orphan handling).
- HTTP controllers: moderate (new assignment endpoints, remove per-property endpoints).
- Frontend: moderate (new assignment-oriented composable, remove render-intent editing).
- Tests: significant (new persistence round-trip tests, reconciliation edge cases).

---

## Comparison Matrix

| Dimension | Option A (Facade) | Option B (Deep Refactor) |
|---|---|---|
| Backend code change | Minimal | Significant |
| Frontend simplification | High | High |
| Persistence simplification | None | High |
| Render command types | 13 (unchanged) | 8 (5 per-property commands removed) |
| Command planning complexity | Unchanged | Simplified; no per-property diffing |
| Scene propagation on edit | Manual re-apply | Automatic on resolution |
| Risk | Low | Moderate |
| `SegmentRenderMode` | Unchanged | Eliminated; replaced by system scenes |
| Incremental delivery | Yes | Partially (can phase B.1→B.4) |
| Pipeline service dependencies | Unchanged (`EffectManager*`, `PaletteCatalogStore*`) | Eliminated; pipeline receives pre-resolved instances |
| Long-term maintenance burden | Unchanged | Reduced |

---

## Recommendation Path

These options are not mutually exclusive. A staged approach:

1. **Ship Option A first** — gate internal endpoints, simplify frontend contract, validate that scenes-as-primary-intent works at the UX level.
2. **Evaluate Option B** after the front end is stable on the facade contract. If per-property persistence proves to be a maintenance burden or scene-propagation is a real user need, proceed with B.1–B.5 as a follow-up phase.

Option A de-risks Option B by proving the intent model before committing to the persistence rewrite.

# Scene Assignment Render-State Refactor Backlog

Purpose: sequence the deeper render-state refactor that replaces persisted per-property segment render state with Scene assignments, assuming the frontend contract work in `003-api-reorganization-backlog.md` has already landed and stabilized the browser surface.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: doing.

- `ASSIGN-01` and `ASSIGN-02` are complete.
- Phase 6 has active partial progress: effect-authoring helpers were moved into `modules/effects_core/`, repo-scoped CMake task and launch wiring is in place, and the native CMake build/test path is currently green.
- The overall backlog is not yet close to complete: persisted assignment truth, synthetic system Scenes, `SegmentRenderMode` removal, assignment-driven render commands, and migration or reconciliation work have not landed yet.

## Scope

This backlog covers:
- replacing `render-state.msgpack` with a Scene-assignment document
- making Scene assignment the only persisted segment render-intent record
- removing `SegmentRenderMode` in favor of synthetic system Scenes such as `system:off` and `system:external`
 - removing `SegmentRenderMode` in favor of synthetic system Scenes such as `system:off` and `system:external` (both implemented by the core `Nil` effect)
- simplifying staging to assignment-level operations instead of per-property mutations
- reducing the render command vocabulary from 13 to 8 types by removing per-property segment mutation commands
- simplifying command planning so that creative-intent changes produce one snapshot command per segment instead of N per-property commands
- reducing render-command and runtime branching caused by mode-specific configured state
- migrating existing persisted render-state data into the new assignment model
- carrying fully-resolved palette and effect instances in render commands so `RenderPipeline` has zero service dependencies (`EffectManager`, `PaletteCatalogStore` removed from its constructor) and no scene-awareness at all
- moving all concrete effect implementations and effect-authoring helpers out of `src/render/` into effect modules so the core compiles without any user effects

## Non-Goals

- redesigning output or segment-definition persistence outside the needs of assignment-based render state
- changing Scene authoring semantics beyond what is required for synthetic system Scenes and assignment persistence
- introducing browser-visible synthetic system Scenes in the normal Scene library UI
- changing render ownership boundaries so that `RenderPipeline` becomes a control-side source of truth
- adding preset catalogs or new visual features unrelated to assignment-driven simplification

## Preconditions

- `003-api-reorganization-backlog.md` is complete and the browser no longer depends on granular segment render-state mutation endpoints.
- `SceneApplicationService` is already the stable frontend-facing creative-assignment path.
- Ownership documentation has been updated to reflect the Option A facade boundary.

## Architectural Rules

- Persist Scene assignments, not expanded per-property configured render state.
- Keep `RenderingManager` as the control-side owner of committed assignment truth.
- Treat synthetic system Scenes as reserved implementation concepts with `system:` IDs.
- Do not reintroduce a parallel mode enum once system Scenes are in place.
- Keep `ConfiguredRenderSegmentState` only as a transient control-side projection if the render command layer still needs it during the migration.
- Keep scene IDs, scene lookup, and synthetic-scene resolution entirely on Core 0 control-side seams such as `SceneApplicationService` and `RenderingManager`.
- `RenderPipeline` must remain scene agnostic: it may apply resolved segment snapshots, runtime palettes, effect instances, and display frames, but it must never interpret scene IDs, load scene records, or branch on scene concepts.

### Segment Activation and Homepage Availability

Today the browser Segments page has a "show on home" checkbox whose meaning is: *does a `ConfiguredRenderSegmentState` record exist for this segment?* Checked = `upsertRenderingSegmentState`, unchecked = `removeRenderingSegmentState`. The segments overview API reports this as the `active` flag.

In the assignment model, **assignment existence replaces configured-state-record existence** as the activation concept:

- A segment with an assignment record (any scene, including `system:off`) is *assigned* and eligible for homepage display.
- A segment with no assignment record is *unassigned* and inactive — not shown on the homepage.
- The `enabled` field within an assignment controls whether the assigned segment is currently rendering, but does not affect homepage availability. An assigned-but-disabled segment still appears on the homepage (just not actively rendering).

This means:
- The "show on home" checkbox becomes "create or remove an assignment record" rather than "create or remove a configured-state record."
- When the user checks the box on a segment that has never had a scene applied, the backend must assign a default scene (or `system:off`) so the assignment record exists.
- When the user unchecks the box, the assignment record is removed, deactivating the segment.
- The segments overview API's `active` field maps to assignment existence instead of configured-state-record existence.

## Work Phases

## Phase 0 - Baseline and Exit Criteria

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ASSIGN-01 | done | Verify the API reorganization backlog is complete and browser workflows depend only on the simplified contract | `003-api-reorganization-backlog.md` | The frontend has no supported dependency on granular palette, effect-stage, render-mode, or display mutation endpoints |
| ASSIGN-02 | done | Define explicit exit criteria for replacing persisted render state with assignments and removing `SegmentRenderMode` | ASSIGN-01 | Completion criteria are documented for persistence shape, control-side ownership, `SegmentRenderMode` removal, render-command simplification, migration behavior, and required automated coverage so later tasks can be accepted against concrete outcomes |

### ASSIGN-02 Exit Criteria

The assignment refactor is complete only when all of the following are true:

- Persistence truth: `rendering/render-state.msgpack` persists only assignment-oriented records plus global light state. Persisted records do not carry `renderMode`, palette source strings, effect-stage vectors, or other expanded per-property configured render-state fields.
- No parallel persisted fallback model: assignment persistence does not preserve a hidden parallel expanded configured-state document for rollback, compatibility, or dual-write behavior.
- Control-side ownership: `RenderingManager` owns committed assignment truth, while `SceneApplicationService` resolves assignments into transient render-ready projections on Core 0. `RenderPipeline` does not interpret scene IDs and does not become a source of truth for committed intent.
- Runtime contract: `SegmentRenderMode` is removed from control-side configured DTOs, persistence codecs, render commands, and runtime branching. `system:off` and `system:external` are the only replacements for the old public mode concepts.
- Render-command simplification: creative-intent changes publish one full snapshot command per affected segment rather than palette, effect-stage, or render-mode mutation sequences. The runtime consumes pre-resolved state and does not perform scene resolution as part of command apply.
- Migration behavior: startup can deterministically load older persisted data, migrate it to assignment records, and handle deleted scenes, unknown effect IDs, invalid parameter inputs, and malformed stored records with documented fallback behavior.
- Required automated coverage: tests prove persistence round-trip behavior, startup reconciliation behavior, synthetic system-scene behavior, homepage activation based on assignment existence, and runtime behavior without `SegmentRenderMode` or per-property creative-intent mutation commands.

### Current Progress Against ASSIGN-02 Exit Criteria

- Persistence truth: not started. `rendering/render-state.msgpack` is still owned by the expanded configured render-state codec path rather than an assignment document shape.
- No parallel persisted fallback model: not started. No assignment persistence model exists yet, so there is nothing to enforce against hidden dual-write or compatibility persistence.
- Control-side ownership: partial. `SceneApplicationService` already exists as the scene-apply seam, but `RenderingManager` still owns expanded configured segment state rather than assignments, and `RenderPipeline` still carries palette and effect service dependencies.
- Runtime contract: not started. `SegmentRenderMode` still exists in configured DTOs, persistence specs, render commands, render-loop eligibility logic, and scene-apply staging.
- Render-command simplification: not started. Per-property palette, effect-stage, and render-mode command types plus diff-publishing logic are still present.
- Migration behavior: not started. There is no persisted-assignment migration or startup reconciliation path yet.
- Required automated coverage: partial. Native CMake build/test validation is currently passing after the effect-helper relocation, but no assignment-specific persistence, reconciliation, system-scene, or assignment-activation coverage exists yet.

## Phase 1 - Assignment Model and Persistence Shape

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ASSIGN-03 | todo | Define the canonical assignment document shape for `render-state.msgpack` including `segmentKey`, `sceneId`, abstract parameter inputs, and `enabled` | ASSIGN-02 | The persisted document shape is stable, documented, and free of per-property render-state fields |
| ASSIGN-04 | todo | Design the synthetic system Scene catalog for `system:off` and `system:external` including reserved-ID rules and visibility constraints | ASSIGN-03 | System Scene semantics, registration rules, and browser-visibility rules are specified clearly |
| ASSIGN-05 | todo | Define the migration path from existing per-property `render-state.msgpack` records into assignment-based persistence | ASSIGN-03, ASSIGN-04 | Existing saved state can be upgraded deterministically or rejected with a documented fallback behavior |
| ASSIGN-06 | todo | Update ownership and boundary docs to describe assignment-based configured truth and synthetic system Scenes as the target model | ASSIGN-03, ASSIGN-04 | Documentation clearly states that committed render truth is an assignment set, not a per-property configured-state record set |

## Phase 2 - RenderingManager and SceneApplicationService Refactor

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ASSIGN-07 | todo | Replace per-property staging methods in `RenderingManager` with assignment-level staging methods | ASSIGN-03 | `RenderingManager` stages Scene assignments and enable-state changes instead of palette/effect/render-mode atoms |
| ASSIGN-08 | todo | Refactor committed render-state storage so `RenderingManager` owns assignment records as the persisted truth | ASSIGN-03, ASSIGN-07 | Committed control-side state can be read and mutated entirely through assignment-oriented APIs |
| ASSIGN-09 | todo | Extend `SceneApplicationService` to resolve both user Scenes and synthetic system Scenes into transient control-side render projections | ASSIGN-04, ASSIGN-08 | The same control-side seam can expand normal Scenes and `system:*` Scenes into scene-free render-command-ready projections before anything reaches `RenderPipeline` |
| ASSIGN-10 | todo | Implement startup reconciliation from persisted assignments into transient configured render projections and render command publication | ASSIGN-05, ASSIGN-09 | Boot loads assignments, resolves them on the control side, handles orphan or invalid references deterministically, and publishes a coherent initial render batch without teaching `RenderPipeline` about scenes |

## Phase 3 - Remove `SegmentRenderMode` and Simplify Render Commands

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ASSIGN-11 | todo | Remove `SegmentRenderMode` from configured-state DTOs and persistence codecs | ASSIGN-08, ASSIGN-09 | Control-side render-state types and codecs no longer store or serialize a mode enum |
| ASSIGN-12 | todo | Remove `SetSegmentRenderModeRenderCommand`, `SetSegmentPaletteRenderCommand`, `SetSegmentEffectStageRenderCommand`, and `DeleteSegmentEffectStageRenderCommand` from the render command vocabulary | ASSIGN-09, ASSIGN-11 | Render command types reduced from 13 to 8; per-property segment mutation commands no longer exist |
| ASSIGN-13 | todo | Simplify differential command planning so creative-intent changes produce a single `AddSegmentRenderCommand` snapshot per affected segment instead of per-property command sequences | ASSIGN-12 | `RenderingManager` no longer diffs palette, effect stages, or render mode individually; scene apply emits one snapshot command per segment |
| ASSIGN-14 | todo | Update `RenderSegmentState` and render-loop eligibility logic to rely on resolved runtime snapshots, enable state, and resolved effect chains instead of mode branching | ASSIGN-10, ASSIGN-13 | The runtime loop no longer branches on `Off`, `Effect`, or `External` mode values and does not need scene context |
| ASSIGN-15 | todo | Implement `system:off` and `system:external` as synthetic Scenes backed by the core `Nil` effect — `system:off` resolves on the control side to a `Nil` instance that produces no color output; `system:external` resolves on the control side to a `Nil` instance used as the logical placeholder when external-input passthrough is in effect | ASSIGN-04, ASSIGN-14 | Both synthetic Scenes resolve through the normal control-side scene-resolution path without reintroducing special-case public mode concepts; the `Nil` effect is the canonical no-op implementation for these system Scenes, and `RenderPipeline` still sees only resolved runtime state |
| ASSIGN-16 | todo | Remove obsolete pipeline apply methods for deleted command types | ASSIGN-12, ASSIGN-14 | `RenderPipeline` no longer has `setSegmentPalette()`, `setSegmentEffectStage()`, `deleteSegmentEffectStage()`, or `setSegmentRenderMode()` apply paths |
| ASSIGN-16a | todo | Extend `AddSegmentRenderCommand` to carry fully-resolved `RuntimePaletteHandle` and `std::vector<BaseEffectPtr>` instead of `paletteSource` strings and effect-stage ID strings; update `RenderingManager` (or `SceneApplicationService`) to resolve palettes and instantiate effects on Core 0 before publishing | ASSIGN-13, ASSIGN-15 | Render commands carry owned runtime instances; the control side handles all scene expansion, factory lookups, and fallback logic before enqueuing |
| ASSIGN-16b | todo | Remove `const EffectManager*` and `const PaletteCatalogStore*` from `RenderPipeline` constructor, member fields, and includes; delete `resolvePalette()`, `resolveEffect()`, and associated fallback logic from the pipeline | ASSIGN-16a | `RenderPipeline` has zero `#include`s of kernel service headers; `addOrUpdateSegment()` move-assigns pre-resolved instances into `RenderSegmentState` |

## Phase 4 - HTTP and Frontend Contract Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ASSIGN-17 | todo | Replace remaining assignment-related HTTP routes with explicit assignment endpoints and remove obsolete public terminology that implies per-property configured segment state | ASSIGN-08, ASSIGN-11 | The supported HTTP contract exposes assignment concepts only |
| ASSIGN-18 | todo | Update the segments overview API so `active` reflects assignment existence instead of configured-state-record existence; ensure the frontend "show on home" checkbox creates a default assignment (e.g. `system:off`) when no scene has been applied and removes the assignment when unchecked | ASSIGN-08, ASSIGN-17 | The homepage availability contract is driven by assignment records; a segment with no assignment is inactive and not shown on the homepage |
| ASSIGN-19 | todo | Remove obsolete generated-client operations and browser assumptions that still reference render mode or expanded configured render-state edits | ASSIGN-17, ASSIGN-18 | Browser code and generated clients no longer reference `renderMode` or per-property mutation flows |
| ASSIGN-20 | todo | Keep any temporary firmware-only compatibility shims narrowly scoped and time-boxed during the migration | ASSIGN-17 | Compatibility seams are isolated and do not become the new primary API |

## Phase 5 - Migration, Validation, and Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ASSIGN-21 | todo | Add persistence round-trip tests for assignment documents including synthetic system Scene records | ASSIGN-05, ASSIGN-15 | Tests prove `render-state.msgpack` load and save behavior for normal and synthetic Scene assignments |
| ASSIGN-22 | todo | Add startup reconciliation tests covering missing Scenes, invalid parameter inputs, `system:off`, and `system:external` | ASSIGN-10, ASSIGN-15 | Runtime startup behavior is deterministic across success and failure cases |
| ASSIGN-23 | todo | Add tests proving segment activation and homepage availability are driven by assignment existence, including the default-assignment creation path for segments with no prior scene apply | ASSIGN-18 | Tests verify that the overview API reports `active` from assignment records and that the show-on-home flow creates and removes assignment records correctly |
| ASSIGN-24 | todo | Add render-loop and render-command tests proving the runtime no longer depends on `SegmentRenderMode` branching, per-property mutation commands, pipeline-side service lookups, or any scene-aware branching | ASSIGN-13, ASSIGN-14, ASSIGN-15, ASSIGN-16, ASSIGN-16b | Tests verify assignment-driven runtime behavior with snapshot commands carrying pre-resolved instances, no regressions in off or external-input flows, and no need for `RenderPipeline` to understand scenes |
| ASSIGN-25 | todo | Remove obsolete compatibility code, deprecated docs language, and dead tests that assume per-property persisted render state or per-property render commands | ASSIGN-19, ASSIGN-21, ASSIGN-22, ASSIGN-23, ASSIGN-24 | The repo no longer describes or tests the old persisted shape or deleted command types as current behavior |

## Phase 6 - Effect Code Isolation into Modules

With system scenes handled entirely by control-side resolution of `off` and `external`, the render pipeline no longer needs any concrete effect implementation compiled into `src/`. This phase moves effect code out of the core so the app can compile with only system-scene resolution on the control side and no user effects when effect modules are excluded.

**Current state:** Partial progress has landed, but the phase is not complete:
- `FillEffect` now lives in `modules/effects_core/firmware/FillEffect.h`, but `RenderPipeline.cpp` still includes it directly and hardcodes it as the fallback instance.
- `EffectsHelper`, `WaveformEngine`, and the former `src/render/effects/` authoring helpers were moved into `modules/effects_core/firmware/`; `src/render/effects/` no longer exists.
- The native CMake build/test path currently passes with the relocated helper code in place.

**Target state:** `src/render/` retains only the abstract `BaseEffect` interface, `EffectParameterDescriptor` metadata types, and `EffectRegistration`. All concrete implementations and effect-authoring utilities move into `modules/effects_core/` (or a shared `include/` if multiple effect modules need them). The render pipeline already has no service dependencies after Phase 3; this phase completes the picture by ensuring the pipeline has no concrete effect `#include`s either and remains fully scene agnostic.

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| ASSIGN-26 | doing | Move `FillEffect` from `src/render/FillEffect.h` into `modules/effects_core/` and register it through the normal module effect registration path instead of hardcoding it as the control-side fallback | ASSIGN-16b | `FillEffect` is no longer compiled into `src/`; it is discovered and instantiated through `EffectManager` like every other effect |
| ASSIGN-27 | todo | Ensure the control-side fallback for a missing or unknown effect ID results in a no-op render (segment renders black or retains last frame) rather than requiring a compiled-in concrete effect type | ASSIGN-26 | The control side can resolve any registered effect and gracefully handles unknown IDs; a build with no effect modules produces a functional app that can run system scenes only |
| ASSIGN-28 | doing | Move `EffectsHelper` and the `src/render/effects/` authoring utilities (`BackgroundMode`, `BlendMode`, `TravelMode`, `WrapMode`, `Waveform`, `FixedPoint`, `BackgroundColorSampler`, `PixelViewSampler`, `EnumParserHelper`) out of `src/render/` into a shared effect-authoring include path or directly into `modules/effects_core/` | ASSIGN-26 | Effect-authoring helpers are no longer part of the core render compilation unit; `src/render/` contains only abstract interfaces and metadata types |
| ASSIGN-29 | todo | Verify the app compiles and boots with `effects_core` and `fire` modules excluded, producing a minimal binary that supports only `system:off`, `system:external`, and segment enable/disable | ASSIGN-27, ASSIGN-28 | A native CMake build with those modules removed succeeds; the runtime starts, accepts assignments to system scenes, and renders without user effects |
| ASSIGN-30 | todo | Update module documentation and `docs/vision-plan/03-module-system.md` to describe the effect-isolation boundary and the expectation that all concrete effects are module-contributed | ASSIGN-29 | Documentation states that the core render pipeline is effect-agnostic and that effect modules are opt-in compilation units |

## Sequencing Notes

- Do not start this backlog until the API reorganization work is complete and stable.
- Land the persistence shape and migration plan before deleting old control-side state concepts.
- Remove `SegmentRenderMode` only after synthetic system Scenes are fully defined and resolvable.
- Keep system Scenes implementation-owned and out of normal Scene browsing and homepage curation.
- Prefer shrinking public concepts first, then shrinking internal concepts once migration safety is in place.
- Preserve the cast-target direction throughout: scene concepts stop at control-side assignment and resolution seams, while `RenderPipeline` remains a scene-agnostic runtime executor.
- Effect code isolation (Phase 6) depends on system scenes being functional but is otherwise independent of the HTTP and frontend cleanup phases; it can proceed in parallel with Phase 4 once Phase 3 is stable.
- Resolved-instance render commands (ASSIGN-16a/16b) should land within Phase 3 after snapshot commands are working; this is the natural point where factory lookups migrate from Core 1 to Core 0.

## Source References

- [../plan/pipeline-simplification-options.md](../plan/pipeline-simplification-options.md)
- [../task-lists/003-api-reorganization-backlog.md](../task-lists/003-api-reorganization-backlog.md)
- [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md)
- [../../usage/render-runtime-rewrite-boundary.md](../../usage/render-runtime-rewrite-boundary.md)
# Render Pipeline Command Ownership Backlog

Purpose: define and sequence the work needed to move render-command application logic out of `RenderPipeline` and into the commands themselves while preserving render-loop ownership, direct command mutation, and render-side state boundaries.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/app-state-ownership.md`
- `docs/usage/render-loop-lifecycle.md`
- `docs/usage/render-runtime-rewrite-boundary.md`
- `docs/vision-plan/06-rendering-and-effects.md`
- `docs/vision-plan/11-freertos-tasks.md`

## Problem Statement

The current render pipeline owns both:

- render-loop orchestration, queue drain timing, and output show flow
- command interpretation and command-specific runtime mutation logic

Today this coupling appears as:

- `RenderPipeline::applyCommand(const RenderCommand&)`
- a `switch` over `RenderCommandType`
- one private helper per command such as `addOrUpdateOutput(...)`, `setSegmentPalette(...)`, and `deleteSegmentEffectStage(...)`

That shape works, but it creates three problems:

- the pipeline is the only place that knows how each command mutates runtime state
- command behavior is harder to unit test in isolation because tests have to enter through `RenderPipeline`
- adding new commands increases the size of the pipeline class and reinforces the pipeline as a central mutation dispatcher rather than a render-loop owner

The target direction is command-owned application logic.

Each concrete render command should know how to apply itself to render-owned runtime state through a narrow state seam, while `RenderPipeline` remains the owner of:

- queue draining at frame boundaries
- render-loop scheduling and tick progression
- frame rendering and output show orchestration
- post-render callback dispatch

Before that refactor, the render pipeline dependency contract needs to be corrected.

The current pipeline constructor and startup flow still allow nullable `effectManager`, `paletteCatalogStore`, and `logger` inputs, and `App::refreshServices(...)` currently conditionally backfills default implementations into the service registry if those services are missing.

That is weaker than the real runtime contract.

For the pipeline to run correctly:

- `IFindEffectRegistrations` must be bound
- `ICreatePalettes` must be bound
- `Logger` must be bound

Those services must already be present in the service registry before render-pipeline instantiation. If any are missing at that point, startup should treat that as a critical runtime error and terminate initialization rather than continuing with nullable pointers or conditional fallback behavior.

## Design Goals

1. Keep ordered `RenderCommand` batches as the only cross-core mutation handoff into the render domain.
2. Move command-specific mutation logic behind a command-owned `applyTo(...)` seam.
3. Introduce a dedicated render-owned runtime state object instead of keeping mutable apply-time state on `RenderPipeline`.
4. Preserve direct command mutation without reintroducing manager-side or pipeline-side configured shadow reconciliation.
5. Make command behavior unit-testable without requiring the full render-loop surface.
6. Keep render-loop scheduling, output show timing, and callback orchestration out of command classes.

## Non-Goals

- Do not redesign the command queue contract or change command publication ownership in `RenderingManager`.
- Do not move render-loop scheduling or output transmit policy into commands.
- Do not widen command payloads beyond what the existing direct-mutation contract already requires unless a concrete deficiency is found.
- Do not perform a broad runtime-storage redesign unrelated to command ownership.
- Do not split command files into individual headers in the first behavioral pass if doing so would obscure the refactor.

The intended end-state command layout is explicit even if it does not land in the first behavioral pass:

- one file per concrete command
- under `src/render/commands/`

## Target Model

### Ownership boundary

- `RenderPipeline` remains the render-loop orchestrator.
- `RenderPipelineState` becomes a render-owned runtime data aggregate with minimal behavior.
- dependency-backed apply inputs move to a separate dependency bundle rather than inflating `RenderPipelineState`.
- `RenderCommand` becomes the polymorphic command-application seam.
- concrete commands own the sequence of state mutations required for their behavior.

### `RenderPipeline` responsibilities after the refactor

- own `RenderCommandQueueDrainer`
- own `RenderFrameRenderer`
- own post-render callback registration and notification
- own `loop()` and tick progression
- log command application at the orchestration boundary when useful
- require fully bound non-null render dependencies before construction
- delegate command mutation to `RenderCommand::applyTo(RenderPipelineState&, RenderPipelineDependencies&)`

### `RenderPipelineState` responsibilities after the refactor

- own runtime outputs by key
- own runtime segments by key
- own global light state and global brightness
- own render-side dirty or show-needed state currently represented by `pendingOutputShow_`
- expose fields directly enough that commands can apply mutations against the owned runtime data without a second dispatch layer
- avoid owning command-intent helpers and avoid becoming a service object in disguise

### Apply-helper responsibilities after the refactor

- stay smaller than a helper class with one method per old pipeline helper
- prefer a dependency bundle plus command-local free functions or private static helpers over a broad imperative support API
- expose only the dependency handles needed for nontrivial work such as output construction, effect lookup, palette creation, and logging

### `RenderCommand` responsibilities after the refactor

- expose `virtual bool applyTo(RenderPipelineState& state, RenderPipelineDependencies& dependencies) const = 0;`
- keep a stable `typeCode()` for logging, telemetry, and incremental migration support
- keep payload ownership local to each concrete command type
- own the actual application logic and directly mutate state fields wherever no helper seam is needed

## Proposed Object Shapes

These sketches are intentionally approximate. They describe target seams and ownership, not a line-for-line implementation requirement.

### `RenderPipelineState`

```cpp
namespace lumalink
{

struct RenderPipelineState
{
    std::map<std::string, OutputRuntimeState> outputs_{};
    std::map<std::string, RenderSegmentState> runtimeSegments_{};
    bool pendingOutputShow_ = false;
    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
};

} // namespace lumalink
```

### `RenderPipelineDependencies`

```cpp
namespace lumalink
{

class ICreateOutputBusses;
class IFindEffectRegistrations;
class ICreatePalettes;
class Logger;

struct RenderPipelineDependencies
{
    ICreateOutputBusses& outputFactory_;
  const IFindEffectRegistrations& effectManager_;
  const ICreatePalettes& paletteCatalogStore_;
  Logger& logger_;
};

} // namespace lumalink
```

### `RenderCommand`

```cpp
namespace lumalink
{

class RenderPipelineState;
class RenderPipelineDependencies;

class RenderCommand
{
  public:
    virtual ~RenderCommand() = 0;

    RenderCommandType typeCode() const;
    virtual bool applyTo(RenderPipelineState& state, RenderPipelineDependencies& dependencies) const = 0;

  protected:
    explicit RenderCommand(RenderCommandType typeCode);

  private:
    RenderCommandType typeCode_;
};

} // namespace lumalink
```

### Representative command shapes

```cpp
class SetGlobalBrightnessRenderCommand final : public RenderCommand
{
  public:
    explicit SetGlobalBrightnessRenderCommand(lw::Color::ComponentType brightness);

    bool applyTo(RenderPipelineState& state, RenderPipelineDependencies& dependencies) const override
    {
        (void)dependencies;

        if (state.globalBrightness_ == brightness)
        {
            return true;
        }

        state.globalBrightness_ = brightness;
        for (auto& [key, output] : state.outputs_)
        {
            (void)key;
            if (output.bus != nullptr)
            {
                output.bus->setBrightness(brightness);
            }
        }

        state.pendingOutputShow_ = true;
        return true;
    }

    lw::Color::ComponentType brightness = lw::Color::MaxComponent;
};

class SetSegmentPaletteRenderCommand final : public RenderCommand
{
  public:
    SetSegmentPaletteRenderCommand(std::string segmentKey,
                                   std::string paletteSource,
                                   std::vector<RenderPaletteParameterDto> paletteParameters = {});

    bool applyTo(RenderPipelineState& state, RenderPipelineDependencies& dependencies) const override
    {
      const auto runtimeSegmentIterator = state.runtimeSegments_.find(segmentKey);
      if (runtimeSegmentIterator == state.runtimeSegments_.end())
      {
        return false;
      }

      RenderSegmentState& runtimeSegment = runtimeSegmentIterator->second;
      runtimeSegment.palette = resolvePalette(dependencies, paletteSource);
      applyPaletteParameters(runtimeSegment.palette.get(), paletteParameters);
      resetSegmentRuntime(runtimeSegment);
      return true;
    }

  private:
    static RuntimePaletteHandle resolvePalette(RenderPipelineDependencies& dependencies,
                                               std::string_view paletteSource);
    static void applyPaletteParameters(RuntimePaletteInterface* palette,
                                       std::span<const RenderPaletteParameterDto> paletteParameters);
    static void resetSegmentRuntime(RenderSegmentState& runtimeSegment);

  public:
    std::string segmentKey{};
    std::string paletteSource{};
    std::vector<RenderPaletteParameterDto> paletteParameters{};
};
```

The intent of this sketch is that any helper that only serves one command or is a thin wrapper over standard-library operations should stay local to that command implementation rather than being elevated into a shared support class.

### `RenderPipeline` after the cutover

```cpp
class RenderPipeline
{
  public:
    bool loop();

  private:
    ThreadSafeQueue<RenderCommandBatch>& renderCommandQueue_;
    RenderPipelineState state_;
    RenderPipelineDependencies dependencies_;
    RenderCommandQueueDrainer commandQueueDrainer_;
    RenderFrameRenderer frameRenderer_;

    bool applyCommand(const RenderCommand& command)
    {
      return command.applyTo(state_, dependencies_);
    }
};
```

## Design Constraints And Guard Rails

### Fix invalid nullability propagation before the command refactor

The backlog should not proceed directly into command refactoring while the pipeline still accepts nullable render dependencies.

The current nullable propagation is invalid because:

- the pipeline already assumes a logger-backed operational path
- render command application depends on effect and palette services as part of normal runtime behavior
- the application already has default concrete implementations available
- missing required bindings at pipeline construction time is a startup contract failure, not an expected runtime mode

The hard requirement for this backlog is:

- ensure concrete `IFindEffectRegistrations`, `ICreatePalettes`, and `Logger` services are bound into `ServiceRegistry` before pipeline construction
- construct the pipeline and command dependency bundle with references, not nullable pointers
- fail startup immediately if those services are absent when pipeline creation is attempted
- stop treating `App::refreshServices(...)` as the place that makes these render dependencies appear on demand

### Keep `RenderPipelineState` narrow

`RenderPipelineState` should not become a renamed copy of the old `RenderPipeline` private helper surface.

Prefer treating it as an owned data structure first, not as an object with a large mutator API.

Avoid state methods that simply restate command intent, such as:

- `setSegmentPalette(...)`
- `setSegmentEffectStage(...)`
- `deleteSegmentEffectStage(...)`
- `setGlobalBrightness(...)`

Prefer putting that logic in the corresponding command unless the operation is truly shared across multiple commands.

### Keep dependency-backed helpers out of `RenderPipelineState`

When commands need more than direct field mutation, prefer a separate helper seam rather than inflating the state object.

In practice, that seam should usually be a dependency bundle plus command-local helpers, not a large `RenderPipelineApplySupport` method surface.

Only a small subset of the current pipeline helpers look likely to earn shared reuse across multiple commands:

- palette resolution
- effect-stage runtime construction
- palette parameter application
- runtime reset policy

Several other candidates do not justify a shared support API:

- `findRuntimeSegment(...)` is a direct map lookup
- `buildOutputBus(...)` appears to have one command caller
- `resolveSegmentPixels(...)` appears to have one command caller
- `adoptOutputBus(...)` appears to have one primary caller even if it still needs careful invariant handling
- `clearOutputPixels(...)` is a `std::fill`-shaped helper
- `copyDisplayBufferToPixels(...)` is a `std::copy` plus `std::fill`-shaped helper

The support seam is therefore appropriate only when commands would otherwise duplicate:

- output deserialization and bus construction
- runtime palette creation and settings application
- effect instance construction and parameter application
- segment pixel binding and topology validation
- runtime reset policy

Those are reusable render-domain operations or dependency-backed seams, not state responsibilities.

### Keep render-loop policy out of commands

Commands should not own or observe:

- tick scheduling
- queue drain timing policy
- output transmit policy
- post-render callbacks
- overrun handling

Those remain pipeline responsibilities.

### Preserve runtime ownership and lifetimes

The runtime currently stores `std::string_view` output references in `RenderSegmentState::outputKeys`.

The refactor must preserve the lifetime guarantee that those views refer to stable keys owned by render-state storage.

### Prefer a two-step refactor over a broad file shuffle

The behavioral change should land before the header-splitting cleanup so failures are attributable to one class of change at a time.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| RPCO-DEC-0 | done | Confirm that render-pipeline dependencies are mandatory startup prerequisites rather than nullable runtime options | Favor early termination on missing service-registry bindings |
| RPCO-DEC-1 | done | Confirm that `RenderPipelineState` is primarily a field-owning runtime aggregate and that dependency-backed helpers live outside it | Favor direct field mutation from commands |
| RPCO-DEC-2 | done | Decide whether `RenderCommandType` remains long-term after virtual dispatch is live | Do not keep `RenderCommandType` long-term; remove once virtual-dispatch migration proves stable |
| RPCO-DEC-3 | done | Use one file per concrete command under `src/render/commands/` | The behavioral pass may land before the split, but the final layout is fixed |
| RPCO-DEC-4 | done | Decide whether `RenderPipelineTestAccess` should pivot to exposing `RenderPipelineState` directly or whether dedicated state-test fixtures should replace it | Prefer direct state-targeted fixtures for command tests |
| RPCO-DEC-5 | done | Decide whether command helpers should be expressed as command-local free functions plus `RenderPipelineDependencies` rather than a `RenderPipelineApplySupport` class | Favor the smallest form that keeps dependency-backed logic out of state |

## Phase 0 - Dependency Contract Fix

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RPCO-00 | done | Lock the render-pipeline startup contract so `IFindEffectRegistrations`, `ICreatePalettes`, and `Logger` are treated as mandatory dependencies | none | The backlog explicitly states that these services are required before pipeline creation and are not optional runtime inputs |
| RPCO-01 | done | Ensure concrete default implementations are bound into `ServiceRegistry` before any attempt to instantiate `RenderPipeline` | RPCO-00 | Startup no longer relies on conditional or post-hoc backfill for effect, palette, or logger dependencies |
| RPCO-02 | done | Replace nullable pointer propagation for render-pipeline dependency inputs with reference-based construction | RPCO-00, RPCO-01 | `RenderPipeline` and `RenderPipelineDependencies` are constructed with references for effect lookup, palette creation, and logging |
| RPCO-03 | done | Treat missing required render dependencies at pipeline construction time as a critical startup failure that aborts initialization | RPCO-02 | Application startup fails fast instead of continuing with null dependencies or degraded pipeline behavior |
| RPCO-04 | deferred | Add startup and native tests that prove pipeline construction fails when required bindings are absent and succeeds when defaults are bound before construction | RPCO-01, RPCO-03 | Tests cover the corrected startup contract and prevent nullability regressions |

## Phase A - Architecture Lock

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RPCO-10 | done | Lock the ownership boundary between `RenderPipeline`, `RenderPipelineState`, and `RenderCommand` | RPCO-03 | The backlog explicitly fixes orchestration on `RenderPipeline`, mutable runtime ownership on `RenderPipelineState`, and command-specific mutation on concrete commands |
| RPCO-11 | done | Confirm that the direct command mutation contract from the render-runtime rewrite remains unchanged by this refactor | RPCO-10 | The refactor plan does not introduce a new configured shadow or render-side reconciliation path |
| RPCO-12 | done | Choose the migration strategy for command file splitting and test fixture shape | RPCO-10 | The plan clearly states whether file reorganization lands with or after the behavioral cutover |

## Phase B - Introduce `RenderPipelineState`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RPCO-20 | todo | Add `RenderPipelineState` as a render-owned runtime container | RPCO-10 | The new class exists and owns the mutable runtime state currently stored on `RenderPipeline` |
| RPCO-21 | todo | Move output runtime ownership, runtime segment ownership, global light state, global brightness, and pending-show state into `RenderPipelineState` | RPCO-20 | `RenderPipeline` no longer stores those members directly |
| RPCO-22 | todo | Keep `RenderPipelineState` intentionally small and data-oriented instead of rebuilding a mutator surface around it | RPCO-20 | State mostly exposes owned runtime data rather than one method per command or helper concern |
| RPCO-23 | todo | Introduce a minimal reference-based dependency bundle for commands and keep reusable helpers local unless more than one command actually needs them | RPCO-02, RPCO-20 | Commands receive explicit non-null dependencies without a broad shared helper class |
| RPCO-24 | todo | Update `RenderFrameRenderer` wiring so it renders against `RenderPipelineState`-owned runtime segments and pending-show state | RPCO-21, RPCO-22 | Frame rendering reads the same runtime state through the new owner without behavior change |
| RPCO-25 | todo | Keep `RenderPipeline` as an orchestration shell over queue draining, rendering, callbacks, and owned dependency wiring | RPCO-21, RPCO-23, RPCO-24 | `RenderPipeline` keeps loop ownership and no longer contains command-specific mutation helpers |

## Phase C - Move Application Logic Into Commands

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RPCO-30 | todo | Add `virtual bool applyTo(RenderPipelineState& state, RenderPipelineDependencies& dependencies) const = 0` to `RenderCommand` | RPCO-20, RPCO-23 | All concrete commands implement a polymorphic apply seam over explicit runtime data plus explicit dependencies |
| RPCO-31 | todo | Migrate `AddOutputRenderCommand` and `DeleteOutputRenderCommand` so the command owns the apply sequence and directly mutates state fields, using explicit dependencies and only truly shared helpers | RPCO-30 | Output lifecycle commands no longer collapse into thin wrappers over same-named state methods |
| RPCO-32 | todo | Migrate `AddSegmentRenderCommand` and `DeleteSegmentRenderCommand` so the command owns the apply sequence and directly mutates state fields, using explicit dependencies and only truly shared helpers | RPCO-30 | Segment topology commands contain their own behavior rather than forwarding intent into the state object |
| RPCO-33 | todo | Migrate global-state commands for global light and global brightness so the command directly mutates state storage and performs any required fan-out work itself | RPCO-30, RPCO-21 | Global render-state commands apply without pipeline-owned switch dispatch and without state mutator methods |
| RPCO-34 | todo | Migrate segment mutation commands for enabled state, render mode, palette, effect stages, and external display so the command owns the mutation sequence and directly mutates state wherever explicit dependencies are unnecessary | RPCO-30 | Segment mutation commands apply through command-owned logic rather than command-to-state forwarding |
| RPCO-35 | todo | Collapse `RenderPipeline::applyCommand(...)` to logging plus `command.applyTo(state_, dependencies_)` | RPCO-31, RPCO-32, RPCO-33, RPCO-34 | The pipeline no longer switches on concrete command types for mutation |

## Phase D - Command File Layout Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RPCO-40 | todo | Create `src/render/commands/` as the canonical home for render commands | RPCO-12, RPCO-35 | The repo has one explicit, stable home for render commands |
| RPCO-41 | todo | Split concrete commands into one file per command under `src/render/commands/` once behavioral migration is stable | RPCO-40 | Each concrete command owns its own header or translation unit surface without changing behavior |
| RPCO-42 | todo | Trim includes and forward declarations across render command, dependency, and state headers after the split | RPCO-41 | Include surfaces are minimal and public dependencies remain narrow |

## Phase E - Tests And Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| RPCO-50 | todo | Add direct command-application tests that target `RenderPipelineState` without entering the full render loop | RPCO-35 | Commands are unit-testable in isolation through the new state seam |
| RPCO-51 | todo | Keep or add integration tests that still prove queue drain ordering and frame-boundary application through `RenderPipeline` | RPCO-35 | Pipeline integration coverage remains focused on orchestration rather than per-command mutation details |
| RPCO-52 | todo | Refactor `RenderPipelineTestAccess` or replace it with dedicated state fixtures suited to command-level tests | RPCO-50 | Tests no longer depend on pipeline-private mutation helpers to validate command semantics |
| RPCO-53 | todo | Remove obsolete pipeline-private command helper declarations and tests that only exist to support switch-dispatch behavior | RPCO-35, RPCO-50, RPCO-51 | No dead dispatch helpers or helper-specific tests remain |
| RPCO-54 | todo | Update ownership and render-runtime docs if implemented seams differ from the current documented boundaries | RPCO-25, RPCO-35 | Docs reflect the final split between pipeline orchestration, render-state data, and reference-based dependencies |

## Test Matrix

The command-level test surface should move toward one focused test group per command, plus a thinner orchestration layer at the pipeline level.

### Command tests against `RenderPipelineState`

| Command | Scenario | Expected Result |
|---|---|---|
| `AddOutputRenderCommand` | valid output config for new key | output bus is built, adopted, brightness matches current global brightness, no unrelated segments are removed |
| `AddOutputRenderCommand` | invalid or non-object config | returns `false`, output map unchanged |
| `AddOutputRenderCommand` | replacement of existing output key | output is replaced, dependent implicit single-output segment rebinds when valid, invalid dependent mappings are pruned consistently |
| `DeleteOutputRenderCommand` | existing output with dependent segments | output is erased and dependent runtime segments are removed |
| `DeleteOutputRenderCommand` | missing output key | operation remains deterministic and does not corrupt state |
| `AddSegmentRenderCommand` | implicit segment with matching output key | runtime segment is created with bound pixels and default runtime reset state |
| `AddSegmentRenderCommand` | mapped segment with valid runs | runtime segment concatenates output slices in declared order |
| `AddSegmentRenderCommand` | mapped segment with unknown output or overlapping runs | returns `false`, runtime segment is not inserted |
| `DeleteSegmentRenderCommand` | existing external segment with nonzero pixels | segment pixels are cleared, pending show is set, segment is erased |
| `DeleteSegmentRenderCommand` | missing segment | returns `false`, state unchanged |
| `SetGlobalLightStateRenderCommand` | toggle on to off or off to on | global flag changes and pending show is set |
| `SetGlobalBrightnessRenderCommand` | change brightness with existing outputs | state brightness changes, all current outputs receive new brightness, pending show is set |
| `SetGlobalBrightnessRenderCommand` | brightness change before later output adoption | subsequently adopted output inherits the current global brightness |
| `SetSegmentEnabledRenderCommand` | existing segment toggled | enabled flag changes and runtime scheduling state resets |
| `SetSegmentEnabledRenderCommand` | missing segment | returns `false`, state unchanged |
| `SetSegmentRenderModeRenderCommand` | existing segment mode change | render mode changes and runtime scheduling state resets |
| `SetSegmentPaletteRenderCommand` | existing segment with palette source and parameters | palette handle is replaced, settings are applied, runtime scheduling resets |
| `SetSegmentPaletteRenderCommand` | missing segment | returns `false`, state unchanged |
| `SetSegmentEffectStageRenderCommand` | insert or replace in-range stage | runtime stage instance is replaced and runtime scheduling resets |
| `SetSegmentEffectStageRenderCommand` | sparse stage index beyond current size | stage vector grows with null gaps as needed and requested stage is installed |
| `DeleteSegmentEffectStageRenderCommand` | remove middle stage from multi-stage segment | later stages compact left and runtime scheduling resets |
| `DeleteSegmentEffectStageRenderCommand` | out-of-range stage index | returns `false`, state unchanged |
| `SetSegmentDisplayRenderCommand` | external enabled segment with pixels | colors copy into runtime pixel view, `offPixelsCleared` resets, pending show is set |
| `SetSegmentDisplayRenderCommand` | disabled or non-external segment | returns `true`, pixels stay unchanged, no invalid mutation occurs |

### Pipeline orchestration tests that should remain on `RenderPipeline`

| Area | Scenario | Expected Result |
|---|---|---|
| queue drain ordering | ordered batch with multiple commands affecting one segment | commands apply in batch order and final runtime state matches the ordered batch intent |
| frame-boundary application | commands enqueued before `loop()` | command mutations occur during queue drain before due-frame rendering |
| rendering integration | applied effect-stage mutation followed by render tick | new runtime effect instance participates in the next due render |
| output show integration | mutations that set pending show | render loop attempts output show according to existing output readiness rules |
| callback integration | registered post-render callback with runtime mutation | callback sees updated runtime pipeline state after the render step |

## Sequencing Notes

- Land `RenderPipelineState` before changing dispatch style so state movement and behavioral movement can be debugged separately.
- Keep `RenderCommandType` through the migration even after virtual dispatch lands; remove it only if later evidence shows it has no remaining value.
- Migrate tests in parallel with the behavioral seam so regressions surface at the command boundary rather than only in large integration tests.
- Split command files only after the polymorphic apply seam is stable.
- If a command needs multiple state mutations, keep the orchestration in the command and prefer direct state-field mutation.
- Keep dependency-backed logic out of `RenderPipelineState`, but do not automatically promote every old pipeline helper into a shared support API.
- Prefer explicit dependencies plus command-local helpers until a second real caller exists.
- Do not introduce a generic command-context abstraction unless repeated command needs justify more than explicit state plus explicit dependencies.

## Known Impacted Areas

- `src/render/RenderPipeline.h`
- `src/render/RenderPipeline.cpp`
- `src/render/RenderCommand.h`
- `src/render/RenderCommandQueueDrainer.h`
- `src/render/RenderFrameRenderer.h`
- any new `src/render/RenderPipelineState.h` and `src/render/RenderPipelineState.cpp`
- `src/render/commands/`
- `test/support/include/RenderPipelineTestAccess.h`
- `test/test_native/integration/test_a4_render_pipeline.cpp`
- `src/App.cpp`

## Exit Intent

This backlog is complete when required render dependencies are already bound in the service registry before pipeline construction, startup fails fast when those dependencies are missing, render-owned mutable state lives behind `RenderPipelineState`, each concrete render command applies itself through `applyTo(RenderPipelineState&, RenderPipelineDependencies&)`, `RenderPipeline` no longer owns a command-type switch or command-specific mutation helpers, command semantics are covered by direct state-targeted tests, and the remaining pipeline integration tests focus on orchestration rather than per-command mutation detail.
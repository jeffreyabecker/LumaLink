# LumaLink Main App Src Structure Reorganization Backlog

Purpose: make the main runtime structure under `src/` legible and ownership-driven so that `App` is a clear composition root, core infrastructure lives in predictable places, and rendering or app-domain code is no longer split across `src/` and deep module-owned paths.

This backlog explicitly ignores the long-term fate of `src/platform/`. The user expects that area to disappear after a later in-process refactor, so this plan does not treat `src/platform/` as a stable organizing boundary.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/vision-plan/01-project-structure.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/usage/app-state-ownership.md`
- `docs/vision-plan/03-module-system.md`

## Problem Statement

The current top-level `src/` layout is hard to reason about because ownership is split across folder boundaries that do not match the runtime graph assembled by `App`.

Observed confusion points:

- `App` directly composes types from `src/kernel/`, `src/render/`, `src/module/`, `src/observability/`, and deep module-owned paths such as `modules/effects_core/firmware/...` and `modules/presets/firmware/...`.
- Rendering responsibilities are fragmented across `src/kernel/RenderingManager.*`, `src/render/*`, `src/module/OutputTypeDescriptor.h`, and `modules/effects_core/firmware/*`.
- `src/module/` contains both module-framework types and app-wide service or output descriptor seams that are not really module-framework concerns.
- `src/config/` currently mixes generic config DTOs with rendering-owned config types and specs.
- Foundational runtime owners such as `EffectManager`, `PaletteCatalogStore`, `SceneManager`, `SceneApplicationService`, and `PresetValueStore` are not consistently located under `src/`, even though `App` treats them as first-class runtime roots.
- A few explicit compatibility or alias seams still remain in `src/`, especially `src/render/PaletteDomainCompat.h`, the legacy build-macro bridge in `src/LumaLinkBuild.h`, and project-owned `lw::*` aliases in `src/render/RuntimePaletteTypes.h`.

The result is that a contributor cannot infer ownership from the folder layout alone. A new change to rendering, scenes, presets, or service wiring often requires searching multiple top-level folders plus module-owned firmware directories before the real owner becomes clear.

## Audit Summary

### Current top-level `src/` split

- `src/config/`: config DTOs plus rendering-related config/spec types
- `src/kernel/`: core services, task runtime seam, rendering manager, system control service, and rendering registration seams
- `src/module/`: module lifecycle types plus `ServiceRegistry` and `OutputTypeDescriptor`
- `src/observability/`: logging and boot log helpers
- `src/render/`: render pipeline, render state, output factory, effect base types, and render command plumbing
- `src/App.*`: composition root, service exposure, and startup flow

### Concrete structural issues to fix

1. `src/render/` is not the full render domain. Rendering ownership is split across `src/kernel/`, `src/module/`, and `modules/effects_core/firmware/`.
2. `src/module/OutputTypeDescriptor.h` is render-domain code placed under the module framework.
3. `src/module/ServiceRegistry.h` is app-wide service wiring metadata placed under the module framework.
4. `src/kernel/Tasks.h` mixes the task registry with the runtime seam used to execute tasks.
5. `App.h` imports deep module-owned paths for foundational service roots, which makes `App` sensitive to internal module layout.
6. `src/config/` contains render-domain specs that should live beside the render owner that persists or interprets them.
7. Foundational scene and preset services are not clearly classified as either module-local or app-owned.
8. `src/` still contains explicit compatibility or alias cleanup targets that should be removed rather than carried forward into the reorganization.

### Symbol-level ownership issues to fix

1. `RenderingManager` is not just a manager. It currently combines persisted render-definition ownership, render-intent mutation, effect-stage normalization, topology cascade rules, and render-command publication.
2. `OutputTypeDescriptor.h` is not just a descriptor contract. It also owns `OutputDefinition`, output info DTOs, JSON specs, schema generation, and a globally bound codec singleton.
3. `OutputFactory` is not just a factory. It currently acts as descriptor registry, output-bus builder, and codec binding owner for `OutputDefinitionCodec`.
4. `RenderPipeline` is not just the render loop. It currently owns command application, runtime output adoption, runtime segment state, callback registration, and frame rendering.
5. `EffectRegistration.h` is overloaded with parameter DTOs, parameter JSON specs, effect catalog DTOs, and runtime instance-factory registration.
6. `IFindEffectRegistrations` and `ICreatePalettes` each mix a narrow lookup or create seam with a built-in default provider implementation that should not live in the same header as the abstract contract.
7. `SceneManager` currently combines record models, filesystem CRUD, built-in lookup metadata, homepage curation, and document parse or serialize helpers.
8. `SceneApplicationService` combines apply-request DTOs and specs with orchestration logic; the request model should not have to live in the same symbol seam as the applier.
9. `PaletteCatalogStore` currently combines generator registration, stopped-palette persistence, homepage curation, and runtime palette creation behind one owner, which makes it both a library store and a resolver.
10. `ServiceRegistry` is not just misplaced. Its current string-tag plus `std::any` service locator design makes `App` wiring and module consumption less explicit than they should be.

## Goals

- Make folder ownership line up with runtime ownership.
- Make `App` a composition root rather than the place where folder inconsistencies are papered over.
- Consolidate the render domain under one `src/` area.
- Reduce the contents of `src/module/` to actual module-framework concerns.
- Keep config codecs and specs close to the owner that reads or writes them.
- Preserve the current runtime graph and public behavior while reshaping layout.

## Non-Goals

- Removing or redesigning `src/platform/`
- Reworking module selection or the generated module registry model
- Changing HTTP, browser UI, or transport contracts as part of this layout cleanup
- Rewriting rendering behavior, scene semantics, or preset semantics beyond what is required for file moves and boundary cleanup

## Recommended Target Structure

The most pragmatic path is to keep the existing `src/render/` root and consolidate rendering under it, rather than introducing a second rename from `render` to `rendering` during the same refactor.

Recommended end-state:

```text
src/
  App.cpp
  App.h
  LumaLinkBuild.h
  LumaLinkConfig.h

  config/
    DeviceConfig.h

  kernel/
    ConfigurationManager.*
    HardwareManager.*
    SystemControlService.*
    Tasks.*
    ServiceRegistry.h

  module/
    Module.h
    ModuleManager.*
    ModuleRegistration.h
    ModuleRegistry.h

  observability/
    BootLog.*
    Logger.*

  render/
    effects/
      BaseEffect.h
      EffectManager.*
      EffectRegistration.h
      IFindEffectRegistrations.h
      EffectParameters.h
    palettes/
      PaletteCatalogStore.*
      ICreatePalettes.h
      RuntimePaletteTypes.h
    outputs/
      OutputFactory.*
      OutputTypeDescriptor.h
      DebugOnlyOutput.h
    pipeline/
      RenderPipeline.*
      RenderFrameRenderer.*
      RenderCommand.h
      RenderCommandQueue.h
      RenderCommandQueueDrainer.*
      RenderTiming.h
    state/
      RenderStateTypes.h
      RenderSegmentState.*
      ConfiguredRenderSegmentStateDiff.*
    RenderingManager.*
    RenderingConfigs.h
    RenderingConfigJsonSpecs.h

  scenes/
    SceneManager.*
    SceneApplicationService.*
    SceneExpressionParser.*
    SceneJsonSpecs.h

  presets/
    PresetValueStore.*
```

Boundary rules for that end-state:

- `kernel/` owns generic runtime infrastructure and cross-domain service coordination.
- `render/` owns output descriptors, palette and effect registration, render configuration intent, command planning, and the render pipeline runtime.
- `module/` owns module lifecycle and registration only.
- `scenes/` and `presets/` become explicit app domains if `App` continues to own and expose those services directly.
- If scenes or presets are intentionally module-local instead, then `App` should stop directly owning or exposing them rather than keeping them buried under `modules/.../firmware/`.

## Explicit Shim And Alias Cleanup Targets

- Remove `src/render/PaletteDomainCompat.h` by replacing its include sites with direct canonical palette-domain includes and constants.
- Retire the legacy macro bridge behavior in `src/LumaLinkBuild.h` once repo-owned call sites use canonical `LUMALINK_*` selectors directly.
- Remove project-owned `lw::*` restatement aliases from `src/render/RuntimePaletteTypes.h` unless a type remains a real domain wrapper with behavior beyond a rename.
- Remove ownerless generic helper seams for DTOs or specs instead of recreating them under new names. In the current workspace `ConfigJsonTypes.h` is already absent, but the underlying cleanup target remains: keep DTOs and specs beside the domain owner that uses them.
- Do not introduce a `src/PaletteCatalogStore.h` or similar forwarding seam during migration. Promote the real owner into a coherent `src/` domain instead.

## Deeper Reorganization Proposal

The deeper fix is to reorganize symbols by responsibility, not only by folder.

### `App`

- Keep `App` as the composition root and lifecycle coordinator.
- Stop using `App` as the escape hatch for every app-owned service type.
- Prefer a narrower accessor surface over exposing every manager directly if a service is only needed during bootstrap or module registration.

### `kernel/`

- Keep only generic infrastructure here: configuration persistence gateway, hardware resource ownership, task registration, system control aggregation, and app boot wiring helpers.
- Replace the current `ServiceRegistry` service locator with a more explicit app-services or module-services surface.
- If dynamic lookup is still required, isolate service tags and the lookup container from the rest of the module framework so the pattern is clearly app-runtime infrastructure, not module ownership.

### `render/` split by symbol role

#### `render/effects/`

- Split `EffectRegistration.h` into separate symbol seams:
  - parameter DTOs and enums,
  - parameter JSON specs or traits,
  - effect catalog entry DTOs,
  - runtime effect registration or factory contract.
- Move the default fallback effect provider out of the lookup interface header and into a builtins or fallback seam.
- Keep `EffectManager` focused on registration and lookup, not JSON-spec ownership.

#### `render/palettes/`

- Split `PaletteCatalogStore` into at least two concerns:
  - palette library ownership for persisted stopped palettes and homepage curation,
  - runtime palette resolver or generator registry for `createPalette()` and startup registrations.
- Move fallback palette creation out of `ICreatePalettes.h` into a builtins or fallback seam.
- Remove alias wrappers in `RuntimePaletteTypes.h` unless they encode real domain behavior beyond type restatement.

#### `render/outputs/`

- Split `OutputTypeDescriptor.h` into:
  - output definition DTOs,
  - output descriptor contract,
  - output definition codec or schema binding.
- Remove the static global binding inside `OutputDefinitionCodec`; move descriptor resolution behind an explicit registry dependency.
- Split `OutputFactory` into:
  - output type registry or catalog,
  - output bus builder.

#### `render/state/`

- Keep configured render intent DTOs and state-diff helpers together here.
- Keep owner-local JSON specs with those DTOs instead of relying on unrelated generic config seams.
- Consider separating topology DTOs from live segment render-state DTOs if the configured versus applied boundary keeps expanding.

#### `render/pipeline/`

- Reduce `RenderPipeline` to render-loop ownership, command draining, and frame execution.
- Move command application into a dedicated applier or runtime-mutation seam.
- Move runtime output and runtime segment storage into a dedicated runtime-state owner if the live state model keeps growing.
- Move post-render callback registration out of the main pipeline type if it remains an observer extension surface rather than a core render-loop concern.

#### `render/control/`

- Promote `RenderingManager` into an explicit control-side render owner rather than a generic kernel manager.
- Split its current responsibilities into narrower seams if practical:
  - persisted render-definition store,
  - configured render-intent mutator,
  - normalization or canonicalization helpers,
  - render-command planner or publisher.

### `scenes/`

- Split `SceneManager` into:
  - scene record models and JSON specs,
  - scene library store for CRUD and curation,
  - built-in lookup metadata if those lookups remain a separate concern.
- Split `SceneApplicationService` into:
  - scene apply request or response DTOs and JSON specs,
  - scene apply orchestrator.
- Keep the scene applier dependent on explicit render and effect seams instead of bundling those dependencies into scene model headers.

### `presets/`

- `PresetValueStore` is comparatively cohesive today.
- The main symbol-level decision is whether it remains an app-owned persistence domain or becomes fully module-local.
- If it stays app-owned, keep its DTO specs next to the store instead of letting preset contracts leak into unrelated utility headers.

## Symbol-Level Refactor Principles

1. Separate model types from codecs and from runtime executors.
2. Separate registry surfaces from factory or fallback implementations.
3. Avoid headers that combine DTOs, abstract interfaces, concrete defaults, and global singleton-like binding state.
4. Prefer owner-local helper types over generic cross-domain DTO utility headers.
5. Keep configured-state ownership and applied-runtime ownership as explicit separate seams.

## Refactor Principles

1. Prefer ownership cleanup over cosmetic renaming.
2. Minimize churn by reusing `src/render/` instead of renaming the top-level domain in the same pass.
3. Move interfaces beside the owner that consumes them.
4. Keep module-facing registration seams explicit and stable during migration.
5. Keep public runtime behavior stable while includes and folder locations change.
6. Update docs when ownership or folder responsibility changes.

## Implementation Phases

## Phase A - Lock the Folder Ownership Model

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRC-01 | todo | Lock top-level `src/` ownership rules | none | This backlog and the supporting docs clearly define what belongs in `kernel`, `module`, `render`, `config`, `observability`, `scenes`, and `presets` |
| SRC-02 | todo | Decide whether scenes are app-owned or module-local | SRC-01 | `SceneManager` and `SceneApplicationService` have a documented home: either promoted into `src/scenes/` or hidden behind module-owned seams so `App` no longer imports them directly |
| SRC-03 | todo | Decide whether presets are app-owned or module-local | SRC-01 | `PresetValueStore` has a documented home: either promoted into `src/presets/` or removed from direct `App` ownership |
| SRC-04 | todo | Define migration compatibility rules for include paths | SRC-01 | The plan states where temporary forwarding headers are acceptable and when they must be removed |

## Phase B - Reduce `src/module/` To Actual Module Framework Code

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRC-05 | todo | Move `ServiceRegistry` out of `src/module/` | SRC-01 | `ServiceRegistry` lives under `src/kernel/` or another app-runtime seam and `src/module/` no longer owns app-wide service tag metadata |
| SRC-06 | todo | Move `OutputTypeDescriptor` out of `src/module/` | SRC-01 | Output descriptor contracts live under `src/render/outputs/` and render code no longer depends on a module-framework folder for output types |
| SRC-07 | todo | Audit `src/module/` for non-framework spillover | SRC-05, SRC-06 | `src/module/` contains only module lifecycle, registration, and generated registry concerns |
| SRC-07A | todo | Replace the service-locator shape with a clearer runtime service surface | SRC-05 | `ServiceRegistry` no longer acts as an unbounded string-tag plus `std::any` locator and module-facing service access is explicit about what is exported |

## Phase C - Consolidate The Render Domain Under `src/render/`

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRC-08 | todo | Move `RenderingManager` into `src/render/` | SRC-01 | `RenderingManager` is physically located under the render domain and `src/kernel/` no longer owns render configuration intent |
| SRC-09 | todo | Move render registration seams beside their render owners | SRC-08 | `EffectRegistration.h`, `IFindEffectRegistrations.h`, and `ICreatePalettes.h` live under render-owned folders instead of `src/kernel/` |
| SRC-10 | todo | Subdivide `src/render/` into clearer subdomains | SRC-08 | Effects, palettes, outputs, pipeline, and render state have stable subfolders and updated include paths |
| SRC-11 | todo | Move render-owned config specs out of `src/config/` | SRC-08 | `RenderingConfigs.h` and `RenderingConfigJsonSpecs.h` live with the render owner that persists and interprets them |
| SRC-12 | todo | Move `DebugOnlyOutput` under render output ownership | SRC-06, SRC-10 | The debug output descriptor lives under `src/render/outputs/` or a render-owned builtin output seam, not under `src/kernel/` |
| SRC-12A | todo | Remove render compatibility and alias seams | SRC-08, SRC-10 | `PaletteDomainCompat.h`, generic config shims, and project-owned LumaWave rename aliases are removed or replaced with owner-local types and canonical dependency symbols |
| SRC-12B | todo | Split overloaded render headers into model, codec, registry, and runtime seams | SRC-09, SRC-10, SRC-11 | `EffectRegistration.h`, `OutputTypeDescriptor.h`, `OutputFactory.h`, and related headers no longer combine unrelated roles in one symbol seam |
| SRC-12C | todo | Narrow `RenderPipeline` to loop and runtime execution ownership | SRC-10, SRC-12B | Command application, callback registration, or live-state storage are separated when they are not core render-loop responsibilities |
| SRC-12D | todo | Narrow `RenderingManager` to control-side render ownership | SRC-08, SRC-11, SRC-12B | Persisted definition ownership, mutation orchestration, normalization helpers, and command publication are separated enough that `RenderingManager` no longer acts as a catch-all render control type |

## Phase D - Promote Foundational App Domains Out Of Deep Module Paths

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRC-13 | todo | Promote `EffectManager` out of `modules/effects_core/firmware/` | SRC-08, SRC-09 | `App` and tests include `EffectManager` from `src/render/` rather than a deep module-owned path |
| SRC-14 | todo | Promote `PaletteCatalogStore` out of `modules/effects_core/firmware/` | SRC-08, SRC-09 | `PaletteCatalogStore` lives under a render-owned folder in `src/` and its ownership in `docs/usage/app-state-ownership.md` remains accurate |
| SRC-15 | todo | Promote scene services into an explicit `src/scenes/` domain or remove direct `App` ownership | SRC-02 | `App` no longer includes `modules/effects_core/firmware/scenes/...` directly |
| SRC-16 | todo | Promote preset storage into an explicit `src/presets/` domain or remove direct `App` ownership | SRC-03 | `App` no longer includes `modules/presets/firmware/PresetValueStore.h` directly |
| SRC-16A | todo | Split scene symbols into model, store, and apply seams | SRC-15 | Scene DTOs and JSON specs no longer live in the same header as library persistence and apply orchestration |
| SRC-16B | todo | Split palette symbols into library-store and runtime-resolver seams | SRC-14, SRC-12B | Persisted palette library ownership is distinct from runtime palette creation and generator registration |

## Phase E - Shrink `App` To A Clear Composition Root

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRC-17 | todo | Replace deep module includes in `App.h` with `src/`-owned domain includes | SRC-13, SRC-14, SRC-15, SRC-16 | `App.h` composes runtime roots through coherent `src/` domains and no longer reaches into deep module firmware paths for foundational services |
| SRC-18 | todo | Re-audit `App` accessor surface after moves | SRC-17 | Every `App` accessor still has a justified owner and the header no longer acts as a leak point for accidental folder structure coupling |
| SRC-19 | todo | Verify startup flow still matches documented ownership | SRC-17, SRC-18 | `setUp()`, `start()`, and shutdown still initialize owners in a coherent order and the folder structure matches the runtime graph |
| SRC-19A | todo | Remove fallback-provider ownership from `App` where it belongs to builtins or registries | SRC-12B, SRC-17 | `DefaultEffectRegistrationProvider` and `DefaultPaletteCreator` no longer need to be `App` member-owned compatibility helpers unless they are true runtime roots |

## Phase F - Cleanup, Tests, And Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| SRC-20 | todo | Update project structure docs for the new `src/` ownership map | SRC-07, SRC-12, SRC-19 | `docs/vision-plan/01-project-structure.md` describes the actual post-refactor layout instead of the pre-refactor split |
| SRC-21 | todo | Update state ownership docs for scenes, presets, and render roots | SRC-14, SRC-15, SRC-16, SRC-19 | `docs/usage/app-state-ownership.md` reflects the actual owners and access paths after the moves |
| SRC-22 | todo | Update includes and tests to the new structure | SRC-19 | Native tests and any affected runtime code build cleanly using the canonical new include paths |
| SRC-23 | todo | Remove transitional forwarding headers and dead folders | SRC-20, SRC-21, SRC-22 | No compatibility shims remain for the moved files and obsolete folders are gone |

## Risks And Constraints

- Keep the refactor ownership-driven. A broad rename with no boundary cleanup will just move confusion around.
- Avoid creating circular dependencies between render configuration code and the render pipeline runtime. The control-side owner and render-side applier should stay separated by the command queue and narrow interfaces.
- Preserve module contribution seams for effects, palettes, and outputs while relocating the foundational managers they contribute to.
- Do not let `src/module/` become a catch-all again after the first wave of moves.
- Any decision that changes whether scenes or presets are app-owned must be reflected in `docs/usage/app-state-ownership.md` in the same implementation phase.
- Because `src/platform/` is intentionally out of scope here, do not block this backlog on the later in-process platform cleanup.

## Recommended Order Of Execution

1. Lock the ownership model and scene or preset decisions first.
2. Move `ServiceRegistry` and `OutputTypeDescriptor` out of `src/module/`.
3. Split overloaded render and scene headers by symbol responsibility before or during the folder moves.
4. Consolidate render-owned files under `src/render/`.
5. Promote foundational scene, effect, palette, and preset services out of deep module-owned paths where `App` currently depends on them.
6. Update `App`, tests, and docs only after the folder owners and symbol seams are stable.

## Notes

- This backlog intentionally prefers a lower-churn consolidation under `src/render/` over a simultaneous `render` to `rendering` rename.
- If a later cleanup still wants `src/render/` renamed, that should be treated as a follow-on backlog after ownership is already coherent.
- The success condition is not just fewer folders. The success condition is that a contributor can predict where an app-owned type belongs by its runtime responsibility and whether a symbol is a model, codec, registry, or runtime executor.

# A4 — Rendering Domain (Effects and Palettes)

## Objective

Deliver deterministic rendering with strict ownership, explicit effect/palette semantics, direct reuse of LumaWave palette/generator primitives, and module-extensible effect/palette registries.

Include policy:

- LumaLink public headers for this architecture should avoid exposing LumaWave types when practical.
- References here to palette and generator primitives describe runtime behavior; private implementation files may include the narrow LumaWave headers they need.

## Scope

- Segment model and render task ownership.
- Effect registration/instance lifecycle.
- Palette model, generator lifecycle, and sampling behavior.
- Module-contributed effect and palette/generator source registration and ownership.
- Effect↔palette interaction contract and testing.

## Required Capabilities

1. Render task owns all segment/effect mutable runtime state.
2. Every segment always has a non-null effect instance.
3. Effect metadata assumes palette participation and describes blend/sampling behavior rather than opt-in usage modes.
4. Variable-size palettes represented as LumaWave `PaletteStop` sequences.
5. Palette generators are first-class runtime sources (`StaticStops`, `Solid`, `Rainbow`, `RandomSmooth`, `RandomCycle`).
6. Deterministic sampling from palette sources into strip/light pixel views via `samplePalette(...)`.
7. Stable frame scheduling (`scheduleHintTicks`, cadence-owned call or tick counters) for both effects and palette generators.
8. Blend/wrap/sampling policy is explicit and serializable in segment render config.
9. Modules may contribute effect descriptors and palette/generator sources through a controlled registry seam.
10. Registry mutations are atomic at safe frame/reconfigure boundaries and never mid-frame.
11. Render/effect/palette runtime mutation is Core 1-owned; Core 0 contributes updates via A2 command handoff.
12. Render catalog/state apply points are observable via `renderAppliedStateVersion`.

## Core Interfaces

```cpp
struct EffectDescriptor
{
    std::string_view id;
    std::string_view name;
    std::span<const EffectParameterDescriptor> parameters;
    std::string_view paletteBlendPolicy = "replace";
};

enum class PaletteSourceKind : uint8_t
{
    StaticStops,
    SolidGenerator,
    RainbowGenerator,
    RandomSmoothGenerator,
    RandomCycleGenerator,
};

enum class PaletteBlendFamily : uint8_t
{
    Linear,
    Nearest,
    Step,
    HoldMidpoint,
    Smoothstep,
    Cubic,
    Cosine,
    GammaLinear,
    Quantized,
    DitheredLinear,
};

enum class PaletteWrapFamily : uint8_t
{
    Clamp,
    Circular,
    Mirror,
    HoldFirst,
    HoldLast,
    Blackout,
    Window,
    ModuloSpan,
    OffsetCircular,
};

enum class PaletteNearestTiePolicy : uint8_t
{
    Stable,
    Left,
    Right,
};

struct PaletteRuntimeConfig
{
    PaletteSourceKind sourceKind = PaletteSourceKind::StaticStops;
    PaletteBlendFamily blend = PaletteBlendFamily::Linear;
    PaletteWrapFamily wrap = PaletteWrapFamily::Clamp;
    PaletteNearestTiePolicy nearestTie = PaletteNearestTiePolicy::Stable;
    uint16_t step = 1;                       // palette index/frame step
    uint8_t brightnessScale = 255;           // maps to PaletteSampleOptions::brightnessScale
    Color outOfRangeColor{};                 // maps to PaletteSampleOptions::outOfRangeColor
};

struct EffectRegistryEntry
{
    std::string_view id;
    EffectDescriptor descriptor;
    EffectFactory factory;
    std::string_view providerModule;
};

struct PaletteSourceRegistryEntry
{
    std::string_view id;
    PaletteSourceKind sourceKind;
    PaletteRuntimeConfig config;
    std::string_view providerModule;
};

class EffectInstance
{
public:
    virtual ~EffectInstance() = default;
    virtual EffectFrame render(Segment& seg, const Kernel& kernel, uint32_t call) = 0;
    std::vector<EffectParameterValue> params;
};
```

LumaWave palette seam consumed by A4:

```cpp
template <typename TColor>
struct PaletteStop
{
    size_t index;
    TColor color;
};

template <typename TColor>
class Palette
{
public:
    explicit Palette(span<const PaletteStop<TColor>> stops);
    span<const PaletteStop<TColor>> stops() const;
    size_t maxIndex() const;
};

template <typename TBlend = BlendLinearContiguous, typename TWrap = WrapClamp,
          typename TPaletteLike, typename TIndexRange, typename TOutputRange>
constexpr size_t samplePalette(const TPaletteLike& palette,
                               TIndexRange&& paletteIndexes,
                               TOutputRange&& outputColors,
                               PaletteSampleOptions<typename TPaletteLike::StopType::ColorType> options = {});
```

Generator support to expose in runtime model:

- `Generator::StaticStops<TColor>`
- `Generator::Solid<TColor, TStopCount>`
- `Generator::Rainbow<TColor, TStopCount>`
- `Generator::RandomSmooth<TColor, TStopCount>`
- `Generator::RandomCycle<TColor, TStopCount>`

Generator lifecycle contract:

- Generators are mutable state owned by render task.
- `update(...)` occurs once per frame before sampling.
- Random generators must use persisted seed/state for deterministic replay after reboot/reconfigure.
- `stops()` output is treated as frame-local source data for sampling.

Core-affinity contract:

- Core 1 owns live effect instances, generator instances, and palette sampling execution.
- Core 0 command handlers produce immutable update intents/snapshots for Core 1 application.
- Core 1 applies intents at frame-safe boundaries only.
- No Core 0 adapter/module path may directly mutate Core 1 render-owned structures.

## Effect↔Palette Behavior Rules

- Segment owns current palette selection.
- Palette changes do not recreate effect instance.
- Effects must not depend on hidden global palette pointers.
- If explicit color params coexist with palette sampling, blend policy is declared in descriptor metadata.
- Effects assume a palette source is always bound through the segment assignment model.
- If an effect combines sampled palette colors with explicit color params, that blend policy is declared in descriptor metadata.
- Palette source mutation (generator params/seed/speed) must not replace effect instance.
- If an active effect id is unavailable in the current boot-registered catalog, affected segments are rebound to a configured fallback effect in the next safe swap.
- If an active palette/generator source id is unavailable in the current boot-registered catalog, affected segments are rebound to a configured fallback palette source in the next safe swap.

## Module Extension Contract

- Module contributions for effects and palette/generator sources are registered through A7 lifecycle hooks, not ad hoc global mutation.
- Boot-time catalog construction and configuration-driven catalog changes produce a new registry generation and apply atomically at render-safe boundary.
- Registry generation id is exposed diagnostically so adapters can detect catalog changes.
- Mid-frame registry mutation is disallowed.
- Unavailable-id behavior must be explicit:
    - invalid or missing ids resolve to stable error/fallback behavior,
    - fallback rebinding occurs during atomic swap.
- Registry entries carry `providerModule` ownership metadata so runtime, diagnostics, and adapters can report where a catalog entry came from.
- Registry generation changes are committed on Core 0 and applied on Core 1 with ordered handoff.

## Sampling and Policy Contract

- Render code samples directly into output `PixelView` windows using `samplePalette(...)`.
- Default policy baseline:
    - blend: linear contiguous,
    - wrap: clamp,
    - nearest tie: stable,
    - brightness scale: full.
- Policy overrides map to LumaWave types:
    - blend family -> `BlendLinearContiguous`, `BlendNearestContiguous`, `BlendStepContiguous`, `BlendSmoothstepContiguous`, etc.
    - wrap family -> `WrapClamp`, `WrapCircular`, `WrapMirror`, `WrapBlackout`, etc.
    - nearest tie -> `NearestTieStable|Left|Right` when using nearest sampling.
- Transition sampling (`fromPalette`, `toPalette`, `blend8`) is first-class for crossfade effects.
- Out-of-range behavior is governed by wrap mode and `PaletteSampleOptions::outOfRangeColor`.

## Determinism Contract

- Given fixed effect params, palette source config, seed/state, and frame index progression, sampled output must be deterministic.
- Random generator state (`RandomSmooth`/`RandomCycle`) is part of runtime state snapshot and must be included in reconfigure migration rules.
- No wall-clock dependency is allowed unless explicitly declared by effect metadata.
- Cross-core ordering must preserve command commit order when applying render updates.

## Integration Contracts

- A4→A6: descriptors drive typed UI rendering.
- A4→A5: commands mutate effect assignments, params, and palette selection.
- A4→A8: report render latency, skip counts, and effect errors.

Additional contracts:

- A4→A3: palette sampling writes target A3-provided strip/light view mappings only.
- A4→A2: palette source and generator parameter updates are commandable/configurable entities.
- A4→A7: module lifecycle events drive effect/palette catalog registration and ownership metadata.
- A4→A2: publish `renderAppliedStateVersion` progress for adapter/read-model projection.

## Backlog Breakdown

- A4.1 Segment store + ownership enforcement.
- A4.2 EffectManager lifecycle operations.
- A4.3 PaletteManager source registry, serialization, and sampling.
- A4.4 Effect/palette conformance test pack.
- A4.5 Metadata API projection for adapters/UI.
- A4.6 LumaWave palette/generator policy adapter layer.
- A4.7 Module-contributed effect/palette catalog lifecycle.

## Ticket Seeds (Ready for Tracking)

### A4-T1 Palette Source Registry

- Story: Represent static palettes and generator-backed palettes under one runtime source contract.
- Depends on: A3-T2.
- Deliverables:
    - source-kind enum + DTOs,
    - static-stop and generator config schema,
    - runtime source handle lifecycle.
- DoD:
    - segment can bind any supported source kind without effect recreation.

### A4-T2 Generator Lifecycle and State

- Story: Implement render-owned lifecycle for `Solid`, `Rainbow`, `RandomSmooth`, and `RandomCycle` generators.
- Depends on: A4-T1.
- Deliverables:
    - per-generator config/state model,
    - frame-step update orchestration,
    - seed/state persistence and restore.
- DoD:
    - random generators produce deterministic output for replayed state.

### A4-T3 Sampling Policy Mapping

- Story: Map serialized blend/wrap/tie policy to LumaWave sampling templates and runtime dispatch.
- Depends on: A4-T1.
- Deliverables:
    - policy mapper,
    - default policy profile,
    - nearest tie-break support.
- DoD:
    - policy matrix tests pass for blend/wrap combinations.

### A4-T4 Palette Transition Sampling

- Story: Support dual-source transition sampling (`from -> to`) with `blend8` progression.
- Depends on: A4-T2, A4-T3.
- Deliverables:
    - transition sampling adapter,
    - transition state model,
    - long-run stability tests.
- DoD:
    - transition output is smooth and deterministic under fixed progression.

### A4-T5 Effect Metadata and Validation

- Story: Enforce mandatory palette binding and palette interaction validation at assignment and render-time.
- Depends on: A4-T1.
- Deliverables:
    - validator rules,
    - error codes/events for missing/invalid palette bindings,
    - metadata projection for adapters.
- DoD:
    - invalid effect/palette combos are rejected before render path.

### A4-T6 Module Effect Catalog Lifecycle

- Story: Allow modules to contribute boot-time effect definitions with stable ownership metadata and safe fallback semantics for unavailable ids.
- Depends on: A4-T1, A7.2.
- Deliverables:
    - module-owned effect registry entries,
    - generation/version tracking,
    - unavailable-id fallback policy.
- DoD:
    - firmware images with missing effect ids never leave dangling effect bindings.

### A4-T7 Module Palette Source Catalog Lifecycle

- Story: Allow modules to contribute boot-time static and generator-backed palette sources with stable ownership metadata and safe fallback semantics for unavailable ids.
- Depends on: A4-T1, A4-T2, A7.2.
- Deliverables:
    - module-owned palette source entries,
    - fallback rebinding when configured source ids are unavailable,
    - diagnostics for catalog deltas.
- DoD:
    - unavailable palette source ids do not crash render loop and result in deterministic fallback.

## Acceptance Criteria

- Switching palette updates next frame without resetting effect state.
- Effect assignment replaces only instance state, not segment geometry.
- Palette mode semantics are test-covered for all built-in effects.
- LumaWave generator-backed palettes run in the same render loop as static palettes.
- Blend/wrap policy choices are visible in config and reflected in sampled output behavior.
- Module-provided effects and palette/generator sources have stable ownership metadata and unavailable ids resolve without render instability.
- Core 0 command commits converge on Core 1-applied render state in order, with observable version progress.


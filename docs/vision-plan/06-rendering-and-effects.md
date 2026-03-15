# PicoLED — Rendering, Effects & Palettes

## Overview

The rendering system is PicoLED's core visual engine. It manages the pipeline from effect computation to physical LED output. The design draws heavily from WLED's proven `Segment` + `WS2812FX` model but introduces cleaner abstractions, richer effect parameters, and thread-safe operation via FreeRTOS.

Compatibility note: API examples that use `std::span` assume the project C++23 compatibility header `include/span.hpp`.

### Key Design Principles

- **Effects own their state.** All runtime data (heat maps, counters, accumulators) lives inside *effect instances*, not inside segments. Segments are pixel surfaces; effects are stateful renderers.
- **Registration ≠ Instance.** An `Effect` is a *descriptor + factory* (registered once). An `EffectInstance` is a *live, stateful renderer* (created per segment assignment). Multiple segments can use the same effect type with independent state.
- **Palettes are variable-size.** The `Palette` class stores an arbitrary number of gradient stops, not a fixed 16-entry array.
- **Effect/palette contract is explicit.** Segments own the active palette selection; every effect renders against that palette and must not rely on hidden global palette state.
- **Safe defaults per segment.** Every segment always has a palette and an effect instance: default palette is a single-color palette, and default effect is `DefaultEffect`, which directly samples the active palette without adding extra motion or modulation.
- **Output classes are explicit.** Addressable strips (pixel surfaces) and lights (single logical channels/endpoints) are different runtime/UI models. Single-point outputs must never be represented as 1-pixel strips just because the underlying transport can expose one pixel.

---

## Architecture

Surface simplification rule:

- Configured render state is owned by the kernel-side `RenderingManager`.
- `RenderingManager` is responsible for validating control-side changes, persisting them, and planning the ordered `RenderCommand` sequence needed to realize those changes on Core 1.
- `RenderPipeline` owns runtime output adoption, mapping resolution, palette/effect application, applied-state truth, and frame execution.
- `RenderPipeline` should keep a minimal public surface centered on `loop()` plus passive observation of applied render state.
- Runtime palette construction lives behind `buildRuntimePaletteFromDefinition(...)` in `render/PaletteFactory.h`, while committed `PaletteSourceConfig` payloads stay inside render-owned runtime code rather than routing segment palette selection back through `PaletteManager`.
- Effect registrations live next to `EffectManager`; live instance creation currently flows through `EffectManager::createEffect()` or injected `IRenderEffectResolver` implementations.
- Output build and range-resolution code live under `src/render/`; the standalone `src/output/` domain is gone.

Render handoff rule:

- Cross-core render mutation happens through a dedicated render command queue, not by sharing mutable segment/effect structures and not by reusing the CQRS command bus as the render-task ingress.
- `RenderCommand` entries are immutable after enqueue. Ownership transfers from the producer to the queue, then from the queue to the render task on dequeue.
- Queue synchronization must protect only enqueue/dequeue. Command application happens after dequeue with no queue lock held.
- Render-owned state must be externally readable through snapshots/query projections so control-side code can observe applied truth without taking ownership of render mutation.

```
┌──────────────────────────────────────────────────────────────────┐
│                       Render Task (Core 1)                       │
│                                                                  │
│   ┌────────────────────────────────────────────────────────┐     │
│   │                   RenderPipeline                        │     │
│   │                                                        │     │
│   │   For each Segment:                                    │     │
│   │     1. Check cadence-slot eligibility                  │     │
│   │     2. Prepare context (palette, brightness)           │     │
│   │     3. Call instance.render() → writes to seg buffer   │     │
│   │     4. Apply module overlays                           │     │
│   │     5. Call module overlay hooks                       │     │
│   │                                                        │     │
│   │   After all segments:                                  │     │
│   │     6. Apply render-stage overlays / global controls   │     │
│   │     7. Show owned outputs → push to all outputs        │     │
│   │     8. Update FPS counters                             │     │
│   └────────────────────────────────────────────────────────┘     │
│                              │                                    │
│                    ┌─────────┴──────────┐                        │
│                    │   RenderingManager  │                        │
│                    │ ┌────────┬────────┬───┐│                     │
│                    │ │ Strip0 │ Strip1 │…  ││                     │
│                    │ └──┬───┴──┬───┴───┘│                        │
│                    └────┼──────┼────────┘                        │
│                         │      │                                  │
│            LumaWave IPixelBus<Color> strip outputs                 │
└──────────────────────────────────────────────────────────────────┘
```

---

## Strip, Light, and Output Model

### LumaWave Driver Contract

PicoLED's output path is built directly on LumaWave's runtime interfaces:

- `IPixelBus<Color>` (`begin()`, `show()`, `isReadyToUpdate()`, `pixelBuffer()`, `topologyOrNull()`).
- `PixelBus<Color>` composition of per-strand:
    - `IProtocol<Color>` for color-to-wire encoding,
  - `ITransport` for hardware output,
    - optional `IShader<Color>` for frame-stage transforms.

Design implication: PicoLED should orchestrate output lifecycle and mapping, not re-implement protocol/transport logic.

PicoLED should expose a local wrapper layer (for example `IOutputSurface`) so render code targets one normalized output contract while still leveraging LumaWave for addressable transport/protocol execution.

Interface color policy:

- PicoLED uses `using Color = lw::Rgbcw16Color` as its canonical internal/output-surface type.
- All rendering and output-surface work is done in 16-bit 5-channel color.
- Addressable writes flow through `span<Color>`.
- LumaWave performs protocol-specific narrowing/remapping to strip wire color formats.
- This intentionally relies on LumaWave conversion behavior instead of per-output manual narrowing in PicoLED.

Palette ownership split:

- `PaletteManager` owns the committed palette catalog and persistence-facing validation.
- Rendering-side palette utility functions turn committed palette definitions into live runtime palette objects.
- `PaletteManager` exposes committed palette definitions and catalog versioning; it does not construct live runtime palette instances.

### RenderingManager

The end-state `RenderingManager` is the control-side owner of configured outputs, segment-to-output mapping descriptors, and persisted render intent. It validates mutations, persists them, and emits the ordered render-command sequence that tells the render task exactly what to rebuild or update.

For addressable rendering, the preferred seam is a precomputed range-to-`PixelView` mapping rather than a per-pixel lookup API. PicoLED should stay thin here and let LumaWave's view slicing/chunk composition represent subranges and aggregates directly.

```cpp
class RenderingManager
{
public:
    explicit RenderingManager(ConfigurationManager& config);

    void begin();
    bool applyConfiguredChange(const RenderingMutation& mutation);
    bool enqueuePlannedCommands(IRenderCommandQueue& queue);

    [[nodiscard]] ConfiguredRenderStateSnapshot configuredSnapshot() const;

private:
    ConfigurationManager& _config;
    OutputsConfig _outputs;
    SegmentConfig _segments;
    RenderStateConfig _renderState;
};
```

`RenderPipeline` owns the live outputs, mapping resolver, effect instances, palette handles, scheduling state, and per-frame execution on Core 1. `RenderingManager` does not directly mutate those runtime structures.

### Why this replaces the old wrapper model

The previous `BusBase`/`BusDigital`/`Bus` layering reflected a NeoPixelBus-era design where PicoLED owned most pixel transforms itself. In the updated strip/light output model with LumaWave:

- transform stages are naturally shader-based (`IShader`),
- protocol and transport are already modular seams,
- buffer ownership and dirty/always-update behavior are in `PixelBus<Color>`.

PicoLED therefore stays thinner and more maintainable by using `IPixelBus<Color>` as its primary hardware abstraction.

This manager should be kernel-owned in the long-term runtime graph. The current `OutputManager` name and separate `output/` folder are transitional implementation details, not the intended steady-state architecture.

### Render-time behavior

The render loop should be treated as a fixed-cadence lifecycle, not as an unconstrained "render whenever due" loop.

Per cadence slot:

1. Drain and apply queued render-command batches at the frame boundary.
2. Scan runtime segments and render only those whose next eligible update falls on the current cadence slot.
3. Apply overlay and frame-wide output policies.
4. Attempt `show()` on dirty outputs that report ready, without blocking on busy outputs.
5. Publish telemetry and wait for the next scheduled cadence boundary.

Detailed timing and phase rules live in [../usage/render-loop-lifecycle.md](../usage/render-loop-lifecycle.md).

Power limiting, gamma, and similar pixel-domain transforms should be attached as shader stages in the LumaWave composition path.

Lights are not part of segment pixel mapping unless an explicit aggregate strip surface composes them. Direct light control uses a dedicated light-channel path (for example: on/off, scalar dimmer, CCT, fixed RGBW tuple) with output-class-specific controls.

---

## Segment Model

A `Segment` is a **pixel surface** mapped onto the global LED index space. Segments are owned by the render domain (`RenderPipeline` + segment store) and may span one strip output or multiple strip outputs, as long as the absolute pixel range `[start, stop)` is valid.

Important: this segment model is for strips and explicit strip aggregates only. Single-point lights are modeled separately and do not participate in virtual pixel geometry (`grouping`, `spacing`, `mirror`, etc.) unless first composed into an aggregate strip surface.

Each segment always owns:
- a palette value used for color sampling,
- a `std::unique_ptr<EffectInstance>` that is never null.

The default segment state is a single-color palette and a `DefaultEffect` instance that directly samples the active palette across the segment with no extra motion. Because the default palette is single-color, the default visible result is a solid fill.

```cpp
class Segment
{
public:
    // ─── Bounds (global absolute LED index space) ──────
    uint16_t start = 0;
    uint16_t stop = 0;

    // ─── Visual Configuration ──────────────────────────
    Palette palette = Palette::single(Color::White);
    uint8_t opacity = 255;

    // ─── Geometry Options ──────────────────────────────
    bool on = true;
    bool reverse = false;
    bool mirror = false;
    uint8_t grouping = 1;
    uint8_t spacing = 0;
    int16_t offset = 0;

    // ─── Active Effect Instance ────────────────────────
    /// The live effect instance rendering into this segment.
    /// Segment owns the instance and guarantees it is never null.
    std::unique_ptr<EffectInstance> effectInstance =
        std::make_unique<DefaultEffect>();

    // ─── Pixel Access ──────────────────────────────────

    /// Write a contiguous run of virtual pixels starting at baseIndex.
    /// Applies grouping, spacing, mirror, reverse, and offset transforms.
    /// This is the primary hot-path method — batch writes avoid per-pixel
    /// virtual-call and transform overhead. Under the hood, absolute indices
    /// may map to one or more physical strip outputs.
    void setPixelColor(uint16_t baseIndex, std::range<const Color> pixels);

    /// Read a contiguous run of virtual pixels starting at baseIndex
    /// into the caller-provided buffer.
    void getPixelColor(uint16_t baseIndex, std::range<Color> pixels) const;

    /// Fill all pixels with a color.
    void fill(Color color);

    /// Number of virtual pixels (accounting for grouping, spacing, mirror).
    [[nodiscard]] uint16_t virtualLength() const;

private:
    RenderingManager& outputs_;
};
```

### Key Improvements Over WLED Segments

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **Role** | Mixed pixel surface + effect state + params | Pure pixel surface — geometry and visual config only |
| **Effect state** | `data`, `step`, `call`, `aux0`, `aux1` on segment | Owned by `EffectInstance` subclasses, with ownership held by Segment |
| **Parameters** | 2 sliders + 3 custom + 3 checkboxes (fixed) | Dynamic params on `EffectInstance`, per effect type |
| **Effect binding** | Integer `effectId` indexes into a flat array | `std::unique_ptr<EffectInstance>` on each segment (never null) |
| **Palette access** | Via static `_currentPalette` on Segment class | Palette value owned directly by Segment |
| **Thread safety** | Volatile flags and semaphores | Render task owns all segments exclusively |
| **Strip/output coverage** | Segment mostly assumed within one strip mapping path | Segment range is absolute and may cross output boundaries |
| **2D support** | Built into Segment with complex coordinate transforms | Reserved for a future Segment2D subclass |

---

## Effect System

### Registration vs. Instance

The effect system distinguishes between two roles:

- **`Effect`** — A *registration*. Describes an effect type (name, id, parameter descriptors, palette behavior, and UI control hints) and acts as a factory for instances. Registered once at boot. Stateless and shared.
- **`EffectInstance`** — A *live renderer*. Created by a registration's factory method and bound to a single segment at a time. Owns all runtime state: frame counters, timing, parameter values, and arbitrary working data (heat maps, accumulators, etc.). Destroyed when the segment switches to a different effect.

Authoring rules:

- Overlay-stage renderers are a separate concept from source-stage effects and should be named accordingly. Use `*Overlay` and `*OverlayInstance` style names rather than `*Effect` names for overlay implementations.
- Do not introduce shipped/default preset catalogs or preset variants as part of first-pass effect and overlay work. Add the canonical parameterized family first, with implementation defaults only; preset taxonomy can be added later if it is explicitly called for.

Target ownership note:

- Effect registration/catalog concerns live with `EffectManager`, while rendering still supports injected effect resolvers for tests or alternate runtime seams.

### PaletteFactory

Palette definitions and palette runtime objects should follow the same split as effect registration versus effect instances.

- `PaletteManager` owns catalog state, ordering, persistence, and validation.
- `render/PaletteFactory.h` provides shared runtime palette types plus `buildRuntimePaletteFromDefinition(...)` for materializing a live palette from a committed definition.
- Render-owned code should keep the segment's committed `PaletteSourceConfig` local and use `buildRuntimePaletteFromDefinition(...)` directly from that embedded source payload, instead of treating `PaletteManager` as both catalog owner and runtime constructor.

This separation means multiple segments can run the same effect type with completely independent state, and effect state survives segment geometry changes.

### Common Types

```cpp
namespace PicoLED
{

/// The return value from an effect instance's render function.
struct EffectFrame
{
    uint16_t delayMs;   // Milliseconds until next frame
};

/// Describes a single configurable parameter exposed by an effect.
struct EffectParameterDescriptor
{
    std::string_view name;          // Display name: "Wave Speed"
    std::string_view id;            // JSON key: "wave_speed"
    std::string_view icon;          // Optional icon token: "gauge"
    ParameterType type;             // Slider, Toggle, Select, Color, etc.
    int32_t minValue = 0;
    int32_t maxValue = 255;
    int32_t initialValue = 128;

    // For Select type
    std::span<const std::string_view> options = {};
};

enum class ParameterType : uint8_t
{
    Slider,
    Toggle,
    Select,
    Color,
    Range,      // min/max pair
};

/// The value of a parameter at runtime.
struct EffectParameterValue
{
    std::string_view id;
    int32_t value = 0;
};

} // namespace PicoLED
```

### EffectInstance (Live Renderer)

`EffectInstance` is the base class for all running effect state. Each segment owns exactly one instance via `std::unique_ptr<EffectInstance>`. The pointer is never null: default construction uses `DefaultEffect`.

The `RenderPipeline` tracks cadence-slot eligibility and frame counting externally, passing the frame count into `render()`. This keeps the instance focused on rendering logic and avoids duplicating pipeline concerns inside every effect.

```cpp
class EffectInstance
{
public:
    virtual ~EffectInstance() = default;

    /// Render one frame into the segment's pixel buffer.
    /// @param seg    The segment to write pixels into.
    /// @param kernel Access to palettes, config, etc.
    /// @param call   Frame counter for this instance (managed by RenderPipeline).
    /// @return Frame timing info (delay until next frame).
    virtual EffectFrame render(Segment& seg, const Kernel& kernel, uint32_t call) = 0;

    /// Called once after creation, before the first render.
    /// Use to allocate / initialise working data based on segment geometry.
    virtual void setup(const Segment& seg, const Kernel& kernel) {}

    /// Called when the segment's geometry changes (resize, re-group, etc.).
    /// Lets the instance resize internal state without losing continuity.
    virtual void onSegmentChanged(const Segment& seg) {}

    // ─── Runtime State ─────────────────────────────────
    bool frozen = false;

    // ─── Parameter Values ──────────────────────────────
    std::vector<EffectParameterValue> params;

    /// Get a parameter value by id, or return a default.
    [[nodiscard]] int32_t getParam(std::string_view id, int32_t defaultVal = 0) const;

    /// Set a parameter value by id.
    void setParam(std::string_view id, int32_t value);
};
```

### Effect (Registration / Factory)

`Effect` is stateless metadata plus a factory. Registered once at boot, never modified at runtime.

```cpp
class Effect
{
public:
    virtual ~Effect() = default;

    /// Human-readable name.
    [[nodiscard]] virtual std::string_view name() const = 0;

    /// Unique identifier for serialization (e.g. "fire", "rainbow_chase").
    [[nodiscard]] virtual std::string_view id() const = 0;

    /// Parameter descriptors — defines the UI controls this effect exposes.
    [[nodiscard]] virtual std::span<const EffectParameterDescriptor> parameters() const
    {
        return {};
    }

    /// Tags for categorization and search.
    [[nodiscard]] virtual std::span<const std::string_view> tags() const
    {
        return {};
    }

    /// Create a new live instance of this effect.
    /// The returned instance owns its own state and is bound to one segment.
    [[nodiscard]] virtual std::unique_ptr<EffectInstance> createInstance() const = 0;
};
```

### Example: Fire Effect

The registration and instance are separate classes. A convenience macro or CRTP base can reduce boilerplate, but the raw form is shown here for clarity.

```cpp
// ─── Instance (live state) ─────────────────────────────────────

class FireInstance : public EffectInstance
{
public:
    void setup(const Segment& seg, const Kernel& /*kernel*/) override
    {
        heat_.resize(seg.virtualLength(), 0);
    }

    void onSegmentChanged(const Segment& seg) override
    {
        heat_.resize(seg.virtualLength(), 0);
    }

    EffectFrame render(Segment& seg, const Kernel& kernel, uint32_t call) override
    {
        auto len = seg.virtualLength();
        auto cooling = getParam("cooling", 55);
        auto sparking = getParam("sparking", 120);
        auto speed = getParam("speed", 128);

        // Cool down
        for (uint16_t i = 0; i < len; ++i)
        {
            heat_[i] = subtractSafe(heat_[i], random8(0, ((cooling * 10) / len) + 2));
        }

        // Drift up
        for (uint16_t i = len - 1; i >= 2; --i)
        {
            heat_[i] = (heat_[i - 1] + heat_[i - 2] + heat_[i - 2]) / 3;
        }

        // Spark
        if (random8() < sparking)
        {
            uint16_t y = random8(7);
            heat_[y] = addSafe(heat_[y], random8(160, 255));
        }

        // Map to colors
        std::vector<Color> pixels(len);
        for (uint16_t i = 0; i < len; ++i)
        {
            pixels[i] = heatColor(heat_[i]);
        }
        seg.setPixelColor(0, pixels);

        return EffectFrame{ static_cast<uint16_t>(255 - speed) / 4 };
    }

private:
    std::vector<uint8_t> heat_;   // per-pixel heat map
};

// ─── Registration (metadata + factory) ─────────────────────────

class FireEffect : public Effect
{
public:
    std::string_view name() const override { return "Fire"; }
    std::string_view id() const override { return "fire"; }

    std::span<const EffectParameterDescriptor> parameters() const override
    {
        static constexpr EffectParameterDescriptor params[] = {
            { "Cooling",   "cooling",   ParameterType::Slider, 20, 100, 55 },
            { "Sparking",  "sparking",  ParameterType::Slider, 50, 200, 120 },
            { "Speed",     "speed",     ParameterType::Slider, 0, 255, 128 },
            { "Reversed",  "reversed",  ParameterType::Toggle, 0, 1, 0 },
        };
        return params;
    }

    std::span<const std::string_view> tags() const override
    {
        static constexpr std::string_view t[] = { "fire", "warm", "animated" };
        return t;
    }

    std::unique_ptr<EffectInstance> createInstance() const override
    {
        return std::make_unique<FireInstance>();
    }
};
```

### EffectManager

The `EffectManager` is responsible for both the **registry** of effect types and the **lifecycle** of live instances.

```cpp
class EffectManager
{
public:
    // ═══════════════════════════════════════════════════
    //  Registration (boot-time)
    // ═══════════════════════════════════════════════════

    /// Register an effect type. Takes ownership of the registration object.
    void registerEffect(std::unique_ptr<Effect> effect);

    /// Look up an effect registration by string id (e.g. "fire").
    [[nodiscard]] const Effect* findRegistration(std::string_view id) const;

    /// All registered effect types (for UI metadata).
    [[nodiscard]] std::span<const std::unique_ptr<Effect>> registrations() const;

    /// Total registered effect types.
    [[nodiscard]] uint16_t registrationCount() const;

    /// Serialize all effect metadata as JSON (names, ids, params, tags).
    void serializeMetadata(JsonArray& out) const;

    // ═══════════════════════════════════════════════════
    //  Instance Lifecycle (runtime)
    // ═══════════════════════════════════════════════════

    /// Create a new live instance of an effect type.
    /// Initialises parameter values from the registration's defaults.
    /// Returns nullptr if the effect id is unknown.
    [[nodiscard]] std::unique_ptr<EffectInstance> createInstance(
        std::string_view effectId) const;

    /// Convenience: create and bind an instance to a segment.
    /// - Calls createInstance(effectId)
    /// - Calls instance->setup(seg, kernel)
    /// - Replaces seg.effectInstance via move-assignment
    /// - Returns a non-owning pointer/reference for immediate use.
    EffectInstance* assignEffect(
        Segment& seg, std::string_view effectId, const Kernel& kernel);

private:
    std::vector<std::unique_ptr<Effect>> registrations_;
};
```

#### Instance Lifecycle

```
1. User selects effect "fire" for segment 2
2. EffectManager::assignEffect(seg2, "fire", kernel)
     a. findRegistration("fire") → FireEffect*
     b. fireEffect->createInstance() → unique_ptr<FireInstance>
     c. Populate instance.params from registration's parameter defaults
     d. instance->setup(seg2, kernel) — initialise heat map
    e. seg2.effectInstance = std::move(instance)
    g. RenderPipeline records {nextEligibleFrameIndex=currentFrame, call=0} for the new instance
3. On each render frame:
    RenderPipeline checks cadence-slot eligibility, then calls:
       seg2.effectInstance->render(seg2, kernel, call++)
4. User switches to "rainbow" → old FireInstance is destroyed,
   new RainbowInstance is created and assigned, call counter resets.
```

### Effect Parameter Advantages Over WLED

WLED encodes effect metadata in cryptic PROGMEM strings like:

```
"Fire 2012@Cooling,Sparking;!,!;!;1"
```

This forces a fixed set of parameter slots, mixes metadata with rendering, and requires a parser to decode.

PicoLED separates concerns cleanly:
- **Registration vs. instance** — metadata is declared once on the `Effect` registration; runtime state lives in the `EffectInstance`. Multiple segments running the same effect type have independent state.
- **Typed descriptors** — the web UI auto-generates controls of the correct type from `EffectParameterDescriptor`, including explicit form-control hints such as `slider`, `numeric`, `color-picker`, `radio`, and `select`.
- **Unlimited parameters** — effects can have any number of parameters, not just speed + intensity + 3 customs.
- **Self-contained state** — the instance owns its working data as typed members and param values. Scheduling (`nextEligibleFrameIndex`, `call`) is managed by the RenderPipeline. Segments know nothing about effect internals.
- **Default values** are declared on the registration's descriptors and copied into each new instance.
- **Tags** allow filtering and categorization in the UI. In the current registration DTO, they are stored as a comma-separated string so the shipped `effects.core` catalog can expose family groupings without being split into multiple built-in modules.

---

## Palette System

### Palette Class

PicoLED uses a variable-size `Palette` instead of the fixed-16-entry `CRGBPalette16` from FastLED. A palette is an ordered list of gradient stops at arbitrary positions in `[0, 255]`. This allows everything from 2-stop linear gradients to 256-stop hand-mapped color tables.

```cpp
/// A single color stop in a gradient.
struct GradientStop
{
    uint8_t position;   // 0–255 along the gradient
    Color color;

    bool operator==(const GradientStop&) const = default;
    bool operator!=(const GradientStop&) const = default;
};

/// A variable-size color palette defined by gradient stops.
class Palette
{
public:
    Palette() = default;

    /// Construct from an initializer list of stops.
    Palette(std::initializer_list<GradientStop> stops);

    /// Construct from a span (e.g. constexpr arrays).
    explicit Palette(std::span<const GradientStop> stops);

    /// Add a stop. Maintains sorted order by position.
    void addStop(GradientStop stop);

    /// Remove the stop nearest to a position.
    void removeStopNearest(uint8_t position);

    /// Access all stops (sorted by position).
    [[nodiscard]] std::span<const GradientStop> stops() const;

    /// Number of stops.
    [[nodiscard]] uint16_t size() const;

    /// Sample the palette at a position [0..255].
    /// Linearly interpolates between the two surrounding stops.
    /// @param position  Position along the gradient (0–255).
    /// @param brightness  Applied as a post-multiply (0–255).
    /// @param wrap  If true, wraps around (stop 255 blends into stop 0).
    [[nodiscard]] Color sample(uint8_t position,
                                uint8_t brightness = 255,
                                bool wrap = true) const;

    /// Serialize to a JSON array of {"pos": N, "r": R, "g": G, "b": B, "w": W}.
    void serialize(JsonArray& out) const;

    /// Deserialize from a JSON array.
    static Palette deserialize(const JsonArray& arr);

private:
    std::vector<GradientStop> stops_;   // sorted by position
};
```

#### Design Rationale

| Aspect | FastLED `CRGBPalette16` | PicoLED `Palette` |
|--------|------------------------|-------------------|
| **Entry count** | Fixed 16 | Any number of gradient stops |
| **Memory** | 48 bytes always (16 × RGB) | `sizeof(GradientStop) × N` — scales with complexity |
| **Interpolation** | Implicit 16-slot linear ramp | Explicit per-stop positions with linear interp |
| **Serialization** | Custom binary PROGMEM format | Standard JSON array |
| **Extensibility** | Only via FastLED API | Direct gradient editor in web UI |

A palette with 16 evenly-spaced stops at positions `{0, 17, 34, ..., 255}` is equivalent to a `CRGBPalette16`, so there is no loss of expressiveness.

#### Built-in Palette Examples

```cpp
// Two-stop gradient
static const Palette PaletteOcean({
    { 0,   Color{0, 0, 64} },
    { 128, Color{0, 128, 255} },
    { 255, Color{0, 255, 192} },
});

// Fine-grained lava palette (arbitrary stop count)
static const Palette PaletteLava({
    { 0,   Color{0, 0, 0} },
    { 64,  Color{128, 0, 0} },
    { 128, Color{255, 64, 0} },
    { 192, Color{255, 200, 50} },
    { 224, Color{255, 255, 200} },
    { 255, Color{255, 255, 255} },
});
```

### PaletteManager

```cpp
class PaletteManager
{
public:
    PaletteManager();

    /// Load built-in palettes (called at boot).
    void loadBuiltins();

    /// Load custom palettes from /palettes.json.
    void loadCustom();

    /// Get a palette by index.
    [[nodiscard]] const Palette& get(uint8_t index) const;

    /// Get palette name by index.
    [[nodiscard]] std::string_view getName(uint8_t index) const;

    /// Total palette count (built-in + custom).
    [[nodiscard]] uint16_t count() const;

    /// Add a custom palette. Returns its index.
    uint8_t addCustom(std::string_view name, Palette palette);

    /// Remove a custom palette.
    void removeCustom(uint8_t index);

    /// Serialize palette list as JSON (names + indices, for the UI).
    void serializeList(JsonArray& out) const;

    /// Build a palette from segment colors (derived palettes).
    [[nodiscard]] Palette fromSegmentColors(std::span<const Color, 3> colors) const;

    /// Sample a palette at a position [0..255] with 8-bit brightness.
    /// Convenience wrapper around palette.sample().
    [[nodiscard]] Color sample(const Palette& palette, uint8_t index,
                                uint8_t brightness = 255, bool wrap = true) const;

private:
    struct PaletteEntry
    {
        std::string name;    // Mutable for custom palettes
        Palette palette;
        bool isBuiltin;
    };

    std::vector<PaletteEntry> palettes_;
};
```

### Built-in Palettes

Implementation note:

- Firmware code that consumes LumaWave palette support should avoid exposing LumaWave types from PicoLED public headers.
- In private implementation files, prefer the narrowest LumaWave headers needed for palette types and parsing helpers.

Same rich set as WLED: Rainbow, Forest, Ocean, Lava, Party, Heat, Cloud, plus WLED's extended gradient palettes. Defined as `constexpr` `GradientStop` arrays and loaded at boot.

### Custom Palettes

Stored in `/palettes.json` on LittleFS. Users can create custom gradients via the web UI's visual gradient editor, and modules can register palettes programmatically.

### Effect ↔ Palette Interaction Contract

Palettes are a first-class capability in the LumaWave-era architecture, so effect/palette behavior must be deterministic and uniform across APIs.

Rules:

1. Segment owns palette selection.
    - The segment's palette choice is the default color source for effects.
    - Switching effects does not implicitly change the segment palette.

2. Every effect uses the segment palette.
    - Palette sampling is part of the effect contract, not an optional capability bit.
    - Effects may still declare how sampled palette colors combine with explicit params or internal math.

3. Palette changes do not recreate effect instances.
    - Updating a segment palette should affect subsequent frames of the same `EffectInstance`.
    - Effect instance lifetime is tied to effect assignment, not palette edits.

4. Configured and applied effect assignment state are distinct.
    - Control-side configured render state stores the requested base effect id plus validated parameter values, and may also store an optional overlay effect assignment that post-processes the rendered segment colors before output.
    - Render-side applied state stores the resolved effect id, source-module ownership, fallback reason when needed, and the live effect instance.

5. No hidden global palette state.
    - Effects read palette context through segment/kernel inputs only.
    - Global/static "current palette" pointers are not allowed.

6. Color parameters compose with palette explicitly.
    - If an effect has explicit color params and also uses a palette, blend/override behavior must be documented by that effect's metadata.
    - UI should surface this interaction so users understand which control is dominant.

Recommended metadata additions on `Effect` registrations:

- `paletteBlendPolicy` (for example `replace`, `multiply`, `add`, `lerp`) when sampled palette colors are combined with explicit color params.
- `paletteSamplingNotes` or equivalent descriptive metadata when the effect uses the segment palette in a non-obvious way.

This prevents the confusing WLED-style coupling where effect, palette, and control semantics are partially implicit.

---

## Render Pipeline

```cpp
class RenderPipeline
{
public:
    RenderPipeline(OutputManager& outputs, EffectManager& effects,
                   PaletteManager& palettes, ModuleManager& modules,
                   IRenderCommandQueue& commandQueue);

    /// The main render loop — called continuously from the render FreeRTOS task.
    void loop(Kernel& kernel);

    /// Passive applied-state observation for diagnostics and queries.
    [[nodiscard]] AppliedRenderStateSnapshot snapshot() const;

    /// Get actual measured FPS.
    [[nodiscard]] uint16_t measuredFps() const;

private:
    void drainCommandQueue();
    void applyCommand(RenderCommand&& command);
    void renderFrame(Kernel& kernel);
    void applyGlobalOutputPolicies();

    OutputManager& outputs_;
    EffectManager& effects_;
    PaletteManager& palettes_;
    ModuleManager& modules_;
    IRenderCommandQueue& commandQueue_;

    uint32_t cadenceAnchorMs_ = 0;
    uint32_t frameIndex_ = 0;

    /// Per-instance scheduling state, keyed by EffectInstance pointer.
    struct InstanceTiming
    {
        uint32_t nextEligibleFrameIndex = 0;
        uint32_t call = 0;
    };
    std::unordered_map<EffectInstance*, InstanceTiming> instanceTimings_;
};
```

### Frame Rendering Flow

```
loop(kernel):
    1. waitUntil(nextCadenceBoundary)
    2. drainCommandQueue()
    3. frameIndex = computeScheduledFrameIndex()
    4. for each runtime segment:
         if segment is off: clear once if needed
         else if segment is external: keep external pixels
         else if segment.nextEligibleFrameIndex <= frameIndex:
             a. render effect into the segment pixel view
             b. quantize requested delay onto cadence slots
             c. update segment.nextEligibleFrameIndex
    5. call overlay and frame-wide policy passes
    6. for each dirty output:
         if output.isReadyToUpdate(): output.show()
         else: keep output dirty and record busy skip
    7. publish telemetry and sleep until the next cadence slot
```

Effects may still request lower update rates, but the scheduler should translate those delays onto cadence slots rather than storing free-running wall-clock deadlines. That keeps animation pacing and frame pacing separate.

---

## Color Type

A unified color type replacing WLED's scattered `uint32_t` packing:

```cpp
struct Color
{
    uint8_t r = 0, g = 0, b = 0, w = 0;

    constexpr Color() = default;
    constexpr Color(uint8_t r, uint8_t g, uint8_t b, uint8_t w = 0)
        : r(r), g(g), b(b), w(w) {}

    /// Construct from packed 32-bit WRGB.
    static constexpr Color fromU32(uint32_t packed);

    /// Pack to 32-bit WRGB.
    [[nodiscard]] constexpr uint32_t toU32() const;

    /// Blend toward another color.
    [[nodiscard]] constexpr Color blend(Color other, uint8_t amount) const;

    /// Fade toward black.
    [[nodiscard]] constexpr Color fade(uint8_t amount) const;

    /// Additive blend with saturation clamping.
    [[nodiscard]] constexpr Color add(Color other) const;

    static constexpr Color Black   {0, 0, 0, 0};
    static constexpr Color White   {255, 255, 255, 0};
    static constexpr Color Red     {255, 0, 0, 0};
    static constexpr Color Green   {0, 255, 0, 0};
    static constexpr Color Blue    {0, 0, 255, 0};

    bool operator==(const Color&) const = default;
    bool operator!=(const Color&) const = default;
};
```

---

## Comparison: WLED vs. PicoLED Rendering

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **Task isolation** | Runs in main `loop()`, guarded by volatile flags | Dedicated FreeRTOS render task on Core 1 |
| **Effect type** | `uint16_t (*)(void)` function pointer | `Effect` registration + `EffectInstance` live renderer |
| **Effect metadata** | PROGMEM strings `"Name@s1,s2;c1,c2;pal;flags"` | `EffectParameterDescriptor` structs on registration |
| **Effect state** | Spread across Segment fields (`data`, `aux0`, etc.) | Typed members on `EffectInstance` subclasses; scheduling in `RenderPipeline` |
| **Effect params** | Fixed: speed, intensity, 3 custom, 3 check | Dynamic `std::vector<EffectParameterValue>` on instance |
| **Effect/palette interaction** | Often implicit and effect-specific with shared global assumptions | Explicit contract that every effect uses the segment-owned palette, with per-effect blend semantics when needed |
| **Colors** | `uint32_t` packed WRGB with helper macros | `Color` struct with named fields and methods |
| **Palettes** | `CRGBPalette16` (fixed 16 entries) | `Palette` with variable-size `GradientStop` vector |
| **Palette storage** | Mixed into `Segment` statics + `palettes.h` | Standalone `PaletteManager` service |
| **Power limiting** | Inline in `show()` | LumaWave shader stage (`CurrentLimiterShader`) in output composition |
| **Output abstraction** | `Bus` → `PolyBus` type-erased dispatch by int | `OutputManager` over `IPixelBus<Color>` instances with per-strand `IProtocol`/`ITransport`/`IShader` composition |
| **Segment role** | Mixed pixel surface + effect state + params | Pure pixel surface — geometry and visual config only |
| **2D support** | Baked into Segment with coordinate transforms | Deferred to `Segment2D` subclass |

# A4 — Rendering Domain (Effects and Palettes)

## Objective

Deliver deterministic rendering with strict ownership, explicit effect/palette semantics, and metadata-rich effect contracts for control/UI systems.

## Scope

- Segment model and render task ownership.
- Effect registration/instance lifecycle.
- Palette model and sampling behavior.
- Effect↔palette interaction contract and testing.

## Required Capabilities

1. Render task owns all segment/effect mutable runtime state.
2. Every segment always has a non-null effect instance.
3. Effect metadata includes palette usage (`required|optional|ignored`).
4. Variable-size palettes with deterministic interpolation.
5. Stable frame scheduling (`delayMs`, `call` counters).

## Core Interfaces

```cpp
enum class PaletteMode : uint8_t
{
    Required,
    Optional,
    Ignored,
};

struct EffectDescriptor
{
    std::string_view id;
    std::string_view name;
    std::span<const EffectParameterDescriptor> parameters;
    PaletteMode paletteMode = PaletteMode::Optional;
    std::string_view paletteBlendPolicy = "replace";
};

class EffectInstance
{
public:
    virtual ~EffectInstance() = default;
    virtual EffectFrame render(Segment& seg, const Kernel& kernel, uint32_t call) = 0;
    std::vector<EffectParameterValue> params;
};
```

## Effect↔Palette Behavior Rules

- Segment owns current palette selection.
- Palette changes do not recreate effect instance.
- Effects must not depend on hidden global palette pointers.
- If explicit color params coexist with palette sampling, blend policy is declared in descriptor metadata.

## Integration Contracts

- A4→A6: descriptors drive typed UI rendering.
- A4→A5: commands mutate effect assignments, params, and palette selection.
- A4→A8: report render latency, skip counts, and effect errors.

## Backlog Breakdown

- A4.1 Segment store + ownership enforcement.
- A4.2 EffectManager lifecycle operations.
- A4.3 PaletteManager serialization and sampling.
- A4.4 Effect/palette conformance test pack.
- A4.5 Metadata API projection for adapters/UI.

## Acceptance Criteria

- Switching palette updates next frame without resetting effect state.
- Effect assignment replaces only instance state, not segment geometry.
- Palette mode semantics are test-covered for all built-in effects.

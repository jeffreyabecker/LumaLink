#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "ColorTypes.h"
#include "render/PaletteDefinitions.h"
#include "render/BaseEffect.h"

namespace PicoLED
{

enum class RenderStateChange : uint32_t
{
    None = 0,
    SegmentAdded = 1U << 0,
    SegmentRemoved = 1U << 1,
    RenderMode = 1U << 2,
    PaletteParameters = 1U << 3,
    PaletteSelection = 1U << 4,
    EffectSelection = 1U << 5,
    EffectParameters = 1U << 6,
    OverlaySelection = 1U << 7,
    OverlayParameters = 1U << 8,
    OutputTopology = 1U << 9,
    SegmentTopology = 1U << 10,
};

inline constexpr std::string_view SegmentRenderModeOff = "off";
inline constexpr std::string_view SegmentRenderModeEffect = "effect";
inline constexpr std::string_view SegmentRenderModeExternal = "external";

enum class SegmentRenderMode : uint8_t
{
    Off,
    Effect,
    External,
};

[[nodiscard]] inline std::string_view toString(const SegmentRenderMode renderMode)
{
    switch (renderMode)
    {
        case SegmentRenderMode::Off:
            return SegmentRenderModeOff;

        case SegmentRenderMode::Effect:
            return SegmentRenderModeEffect;

        case SegmentRenderMode::External:
            return SegmentRenderModeExternal;
    }

    return SegmentRenderModeEffect;
}

[[nodiscard]] inline bool tryParseSegmentRenderMode(const std::string_view value, SegmentRenderMode& renderMode)
{
    if (value == SegmentRenderModeOff)
    {
        renderMode = SegmentRenderMode::Off;
        return true;
    }

    if (value == SegmentRenderModeEffect)
    {
        renderMode = SegmentRenderMode::Effect;
        return true;
    }

    if (value == SegmentRenderModeExternal)
    {
        renderMode = SegmentRenderMode::External;
        return true;
    }

    return false;
}

enum class RenderChangeClass : uint8_t
{
    None,
    Trivial,
    Intrusive,
};

using RenderEffectParameterValue = Render::EffectParameterValue;

enum class RenderEffectStageKind : uint8_t
{
    Source,
    Filter,
};

struct RenderEffectParameterDto
{
    std::string id{};
    RenderEffectParameterValue value = int32_t{0};

    [[nodiscard]] bool operator==(const RenderEffectParameterDto& other) const = default;
};

using RenderPaletteParameterDto = RenderEffectParameterDto;

struct ConfiguredRenderEffectStage
{
    std::string requestedEffectId{};
    std::vector<RenderEffectParameterDto> parameterValues{};
    bool enabled = true;

    [[nodiscard]] bool operator==(const ConfiguredRenderEffectStage& other) const = default;
};

struct ConfiguredRenderSegmentState
{
    std::string segmentKey{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    std::vector<RenderPaletteParameterDto> paletteParameters{};
    std::vector<ConfiguredRenderEffectStage> effectStages{};
};

[[nodiscard]] inline ConfiguredRenderEffectStage
makeConfiguredRenderEffectStage(std::string requestedEffectId = {},
                                std::vector<RenderEffectParameterDto> parameterValues = {}, const bool enabled = true)
{
    ConfiguredRenderEffectStage stage;
    stage.requestedEffectId = std::move(requestedEffectId);
    stage.parameterValues = std::move(parameterValues);
    stage.enabled = enabled;
    return stage;
}

[[nodiscard]] inline bool hasEnabledConfiguredRenderSourceStage(const ConfiguredRenderSegmentState& segment)
{
    for (const ConfiguredRenderEffectStage& stage : segment.effectStages)
    {
        if (stage.enabled)
        {
            return true;
        }
    }

    return false;
}

} // namespace PicoLED
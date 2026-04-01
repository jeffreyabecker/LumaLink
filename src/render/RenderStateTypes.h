#pragma once

#include <array>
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
    SegmentEnabled = 1U << 2,
    RenderMode = 1U << 3,
    PaletteParameters = 1U << 4,
    PaletteSelection = 1U << 5,
    EffectSelection = 1U << 6,
    EffectParameters = 1U << 7,
    OverlaySelection = 1U << 8,
    OverlayParameters = 1U << 9,
    OutputTopology = 1U << 10,
    SegmentTopology = 1U << 11,
};

inline constexpr RenderStateChange operator|(const RenderStateChange lhs, const RenderStateChange rhs)
{
    return static_cast<RenderStateChange>(static_cast<uint32_t>(lhs) | static_cast<uint32_t>(rhs));
}

inline constexpr RenderStateChange operator&(const RenderStateChange lhs, const RenderStateChange rhs)
{
    return static_cast<RenderStateChange>(static_cast<uint32_t>(lhs) & static_cast<uint32_t>(rhs));
}

inline RenderStateChange& operator|=(RenderStateChange& lhs, const RenderStateChange rhs)
{
    lhs = lhs | rhs;
    return lhs;
}

inline constexpr std::string_view SegmentRenderModeOff = "off";
inline constexpr std::string_view SegmentRenderModeEffect = "effect";
inline constexpr std::string_view SegmentRenderModeExternal = "external";

enum class SegmentRenderMode : uint8_t
{
    Off,
    Effect,
    External,
};

inline constexpr std::array<std::string_view, 3> SegmentRenderModeNames = {
    SegmentRenderModeOff,
    SegmentRenderModeEffect,
    SegmentRenderModeExternal,
};

[[nodiscard]] inline std::string_view toString(const SegmentRenderMode renderMode)
{
    return SegmentRenderModeNames[static_cast<uint8_t>(renderMode)];
}

[[nodiscard]] inline bool tryParseSegmentRenderMode(const std::string_view value, SegmentRenderMode& renderMode)
{
    for (uint8_t index = 0; index < static_cast<uint8_t>(SegmentRenderModeNames.size()); ++index)
    {
        if (value == SegmentRenderModeNames[index])
        {
            renderMode = static_cast<SegmentRenderMode>(index);
            return true;
        }
    }

    return false;
}

using RenderEffectParameterValue = Render::EffectParameterValue;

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
    bool enabled = true;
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

} // namespace PicoLED
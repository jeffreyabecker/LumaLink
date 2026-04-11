#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "config/ConfigJsonTypes.h"
#include "render/BaseEffect.h"

namespace lumalink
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
    EffectStages = 1U << 6,
    OutputTopology = 1U << 7,
    SegmentTopology = 1U << 8,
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

enum class SegmentRenderMode : uint8_t
{
    Off,
    Effect,
    External,
};

using RenderEffectParameterValue = render::EffectParameterValue;

using RenderEffectParameterDto = NamedValue<RenderEffectParameterValue>;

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

    [[nodiscard]] bool operator==(const ConfiguredRenderSegmentState& other) const = default;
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

} // namespace lumalink
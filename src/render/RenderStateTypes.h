#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
#include "modules/effects_core/firmware/EffectRegistration.h"
#include <LumaLinkJson.h>
#include "IdSpec.h"
#include "render/BaseEffect.h"
#include "render/JsonObjectDocument.h"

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

struct RenderEffectParameterDto
{
    std::string id;
    RenderEffectParameterValue value;

    bool operator==(const RenderEffectParameterDto& other) const = default;
};

using RenderEffectParameterDtoSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"id", IdSpec>,
                                 lumalink::json::spec::field<"value", render::EffectParameterValueSpec>>;

struct ConfiguredRenderEffectStage
{
    std::string requestedEffectId{};
    JsonDocument parameterValues = render::makeEmptyJsonObjectDocument();
    bool enabled = true;

    bool operator==(const ConfiguredRenderEffectStage& other) const
    {
        return requestedEffectId == other.requestedEffectId && enabled == other.enabled &&
               render::jsonDocumentEquals(parameterValues, other.parameterValues);
    }
};

struct ConfiguredRenderSegmentState
{
    std::string segmentKey{};
    bool enabled = true;
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    std::string paletteSource{};
    JsonDocument paletteParameters = render::makeEmptyJsonObjectDocument();
    std::vector<ConfiguredRenderEffectStage> effectStages{};

    bool operator==(const ConfiguredRenderSegmentState& other) const
    {
        return segmentKey == other.segmentKey && enabled == other.enabled && renderMode == other.renderMode &&
               paletteSource == other.paletteSource &&
               render::jsonDocumentEquals(paletteParameters, other.paletteParameters) && effectStages == other.effectStages;
    }
};

 inline ConfiguredRenderEffectStage
makeConfiguredRenderEffectStage(std::string requestedEffectId = {},
                                JsonDocument parameterValues = render::makeEmptyJsonObjectDocument(),
                                const bool enabled = true)
{
    ConfiguredRenderEffectStage stage;
    stage.requestedEffectId = std::move(requestedEffectId);
    stage.parameterValues = std::move(parameterValues);
    stage.enabled = enabled;
    return stage;
}

inline JsonDocument makeEffectParameterObjectDocument(const std::span<const RenderEffectParameterDto> parameters)
{
    JsonDocument document = render::makeEmptyJsonObjectDocument();
    JsonObject object = document.as<JsonObject>();

    for (const RenderEffectParameterDto& parameter : parameters)
    {
        std::visit(
            [&object, &parameter](const auto& concreteValue)
            {
                object[parameter.id] = concreteValue;
            },
            parameter.value);
    }

    return document;
}

inline ConfiguredRenderEffectStage makeConfiguredRenderEffectStage(std::string requestedEffectId,
                                                                   std::vector<RenderEffectParameterDto> parameterValues,
                                                                   const bool enabled = true)
{
    return makeConfiguredRenderEffectStage(std::move(requestedEffectId),
                                           makeEffectParameterObjectDocument(parameterValues), enabled);
}

} // namespace lumalink
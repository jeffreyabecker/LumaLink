#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "ColorTypes.h"
#include "config/PaletteConfig.h"
#include "render/BaseEffect.h"

namespace PicoLED
{

enum class RenderStateChange : uint32_t
{
    None = 0,
    SegmentAdded = 1U << 0,
    SegmentRemoved = 1U << 1,
    RenderMode = 1U << 2,
    PaletteSelection = 1U << 4,
    EffectSelection = 1U << 5,
    EffectParameters = 1U << 6,
    OutputTopology = 1U << 7,
    SegmentTopology = 1U << 8,
};

enum class SegmentRenderMode : uint8_t
{
    Off,
    Effect,
    External,
};

inline constexpr std::string_view SegmentRenderModeOff = "off";
inline constexpr std::string_view SegmentRenderModeEffect = "effect";
inline constexpr std::string_view SegmentRenderModeExternal = "external";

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

struct RenderEffectParameterDto
{
    std::string id{};
    RenderEffectParameterValue value = int32_t{0};

    [[nodiscard]] bool operator==(const RenderEffectParameterDto& other) const = default;
};

struct ConfiguredRenderEffectAssignment
{
    std::string requestedEffectId{};
    std::vector<RenderEffectParameterDto> parameterValues{};

    [[nodiscard]] bool operator==(const ConfiguredRenderEffectAssignment& other) const = default;
};

struct AppliedRenderEffectAssignmentState
{
    ConfiguredRenderEffectAssignment configured{};
    std::string resolvedEffectId{};
    std::string resolvedSourceModule{};
    std::string fallbackReason{};
    Render::BaseEffectPtr instance{};

    uint32_t resolvedCatalogVersion = 0;
    bool requestedEffectAvailable = false;
    bool usingFallback = true;
};

struct ConfiguredRenderSegmentState
{
    std::string segmentKey{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    PaletteSourceConfig paletteSource{};
    ConfiguredRenderEffectAssignment effectAssignment{};
};

struct ConfiguredRenderStateSnapshot
{
    uint32_t stateVersion = 0;
    uint32_t outputGeneration = 0;
    uint32_t mappingGeneration = 0;
    RenderStateChange lastCommittedChangeMask = RenderStateChange::None;
    RenderChangeClass lastCommittedChangeClass = RenderChangeClass::None;
    std::vector<ConfiguredRenderSegmentState> segments{};
};

struct AppliedRenderSegmentState
{
    std::string segmentKey{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    PaletteSourceConfig selectedPaletteSource{};
    RuntimePaletteHandle palette{};
    AppliedRenderEffectAssignmentState effectAssignment{};
    uint32_t renderedFrames = 0;
    uint32_t nextFrameDueAtMs = 0;
    RenderStateChange lastAppliedChangeMask = RenderStateChange::None;
    RenderChangeClass lastAppliedChangeClass = RenderChangeClass::None;
    uint32_t appliedStateVersion = 0;
    std::vector<Color> externalDisplayBuffer{};
    bool externalDisplayPending = false;
    bool offPixelsCleared = false;
};

struct AppliedRenderStateSnapshot
{
    uint32_t configuredStateVersion = 0;
    uint32_t appliedStateVersion = 0;
    uint32_t outputGeneration = 0;
    uint32_t mappingGeneration = 0;
    uint32_t renderedFramesTotal = 0;
    RenderStateChange lastAppliedChangeMask = RenderStateChange::None;
    RenderChangeClass lastAppliedChangeClass = RenderChangeClass::None;
    std::vector<AppliedRenderSegmentState> segments{};
};

struct RenderSegmentState
{
    std::string segmentKey{};
    SegmentRenderMode renderMode = SegmentRenderMode::Effect;
    PaletteSourceConfig selectedPaletteSource{};
    ConfiguredRenderEffectAssignment configuredEffectAssignment{};
    std::string resolvedEffectId{};
    std::string resolvedSourceModule{};
    std::string fallbackReason{};
    uint32_t resolvedCatalogVersion = 0;
    bool requestedEffectAvailable = false;
    bool usingFallback = true;
    RuntimePaletteHandle palette{};
    Render::BaseEffectPtr instance{};
    std::vector<PixelView::ChunkType> pixelChunks{};
    PicoLED::PixelView pixels;
    uint32_t renderedFrames = 0;
    uint32_t nextFrameDueAtMs = 0;
    bool offPixelsCleared = false;
    RenderStateChange lastAppliedChangeMask = RenderStateChange::None;
    RenderChangeClass lastAppliedChangeClass = RenderChangeClass::None;
    uint32_t appliedStateVersion = 0;
};

} // namespace PicoLED
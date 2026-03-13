#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "config/RenderStateConfig.h"
#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"

namespace PicoLED
{

namespace RenderingControl
{

struct AppliedRenderSegmentReadModel
{
    std::string segmentKey;
    bool enabled = true;
    std::string selectedPaletteId;
    std::string requestedEffectId;
    std::string resolvedEffectId;
    std::string resolvedSourceModule;
    std::string fallbackReason;
    bool requestedEffectAvailable = false;
    bool usingFallback = true;
    uint32_t renderedFrames = 0;
    uint32_t nextFrameDueAtMs = 0;
    uint32_t lastAppliedChangeMask = 0;
    uint8_t lastAppliedChangeClass = 0;
    uint32_t appliedStateVersion = 0;
};

struct AppliedRenderStateReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t configuredStateVersion = 0;
    uint32_t appliedStateVersion = 0;
    uint32_t outputGeneration = 0;
    uint32_t mappingGeneration = 0;
    uint32_t renderedFramesTotal = 0;
    uint32_t lastAppliedChangeMask = 0;
    uint8_t lastAppliedChangeClass = 0;
    std::vector<AppliedRenderSegmentReadModel> segments;
};

struct OutputsConfigReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t outputGeneration = 0;
    OutputsConfig outputsConfig;
};

struct SegmentConfigReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t mappingGeneration = 0;
    SegmentConfig segmentConfig;
};

struct RenderStateConfigReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    RenderStateConfig renderStateConfig;
};

struct GetOutputsConfigQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.outputs";
};

struct GetSegmentConfigQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.segments";
};

struct GetRenderStateConfigQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.state";
};

struct GetAppliedRenderStateQuery
{
    static constexpr std::string_view TypeKey = "query.rendering.applied";
};

struct ReplaceOutputsConfigCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.outputs.replace";

    OutputsConfig outputsConfig;
};

struct ReplaceSegmentConfigCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segments.replace";

    SegmentConfig segmentConfig;
};

struct ReplaceRenderStateConfigCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.state.replace";

    RenderStateConfig renderStateConfig;
};

struct SetSegmentEnabledCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.enabled.set";

    std::string segmentKey;
    bool enabled = true;
};

struct SetSegmentPaletteCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.palette.set";

    std::string segmentKey;
    std::string paletteId;
};

struct SetSegmentEffectCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect.set";

    std::string segmentKey;
    std::string effectId;
    std::vector<RenderEffectParameterConfig> effectParameters;
};

} // namespace RenderingControl

} // namespace PicoLED

#include "control/contracts/rendering/RenderingControlJsonCodecs.h"
#pragma once

#include <cstdint>
#include <string_view>

#include "config/RenderStateConfig.h"
#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"

namespace PicoLED
{

namespace RenderingControl
{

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
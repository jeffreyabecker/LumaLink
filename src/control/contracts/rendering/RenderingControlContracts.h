#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ColorTypes.h"
#include "render/PaletteDefinitions.h"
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
    std::string renderMode = std::string(SegmentRenderModeEffect);
    uint32_t renderedFrames = 0;
    uint32_t nextFrameDueAtMs = 0;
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

struct SetSegmentRenderModeCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.render-mode.set";

    std::string segmentKey;
    std::string renderMode = std::string(SegmentRenderModeEffect);
};

struct SetSegmentPaletteCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.palette.set";

    std::string segmentKey;
    std::string paletteSource;
    std::vector<RenderPaletteParameterConfig> paletteParameters;
};

struct SetSegmentEffectCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effect.set";

    std::string segmentKey;
    std::string effectId;
    std::vector<RenderEffectParameterConfig> effectParameters;
};

struct ReplaceSegmentEffectStagesCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.effects.replace";

    std::string segmentKey;
    std::vector<RenderEffectStageConfig> effectStages;
};

struct SetSegmentOverlayCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.overlay.set";

    std::string segmentKey;
    std::string overlayId;
    std::vector<RenderEffectParameterConfig> overlayParameters;
};

struct SetSegmentDisplayCommand
{
    static constexpr std::string_view TypeKey = "command.rendering.segment.display.set";

    std::string segmentKey;
    std::vector<Color> colors;
};

} // namespace RenderingControl

} // namespace PicoLED

#include "control/contracts/rendering/RenderingControlJsonCodecs.h"
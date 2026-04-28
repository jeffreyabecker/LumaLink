#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "ICreateRenderingResources.h"
#include "Logger.h"
#include "colors/Color.h"
#include "core/IPixelBus.h"
#include "render/RenderSegmentState.h"

namespace lumalink
{
struct OutputRuntimeState
{
    std::unique_ptr<lw::IPixelBus<lw::Color>> bus = {};
    uint32_t busySkipCount = 0;
};

struct RenderPipelineState
{
    const ICreateRenderingResources& renderingResources;
    Logger logger;
    std::map<std::string, OutputRuntimeState> outputs{};
    std::map<std::string, RenderSegmentState> segments{};
    render::EffectRenderingContext frameTimingContext{};
    bool pendingOutputShow = false;
    bool globalLightEnabled = true;
    lw::Color::ComponentType globalBrightness = lw::Color::MaxComponent;
    uint32_t pipelineTickIndex = 0;
    RenderPipelineState(const ICreateRenderingResources& resources, Logger logger)
        : renderingResources(resources), logger(std::move(logger))
    {
    }
};

} // namespace lumalink
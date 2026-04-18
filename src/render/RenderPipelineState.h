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
    std::unique_ptr<lw::IPixelBus<lw::Color>> bus{};
    uint32_t busySkipCount = 0;
};

struct RenderPipelineState
{
    const ICreateRenderingResources* renderingResources_ = nullptr;
    Logger* logger_ = nullptr;
    std::map<std::string, OutputRuntimeState> outputs_{};
    std::map<std::string, RenderSegmentState> runtimeSegments_{};
    render::EffectRenderingContext frameTimingContext_{};
    bool pendingOutputShow_ = false;
    bool globalLightEnabled_ = true;
    lw::Color::ComponentType globalBrightness_ = lw::Color::MaxComponent;
};

} // namespace lumalink
#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetGlobalBrightnessRenderCommand::applyTo(RenderPipelineState& state,
                                               RenderPipelineDependencies& dependencies) const
{
    if (state.globalBrightness_ != brightness)
    {
        dependencies.logger.debug("Global brightness: {} -> {}", state.globalBrightness_, brightness);
    }

    state.globalBrightness_ = brightness;
    for (auto& [key, output] : state.outputs_)
    {
        (void)key;
        if (output.bus != nullptr)
        {
            output.bus->setBrightness(state.globalBrightness_);
        }
    }

    state.pendingOutputShow_ = true;
    return true;
}

} // namespace lumalink

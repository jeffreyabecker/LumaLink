#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetGlobalBrightnessRenderCommand::applyTo(RenderPipelineState& state) const
{
    if (state.globalBrightness != brightness)
    {
        state.logger.log<LogLevel::Debug>("Global brightness: {} -> {}", state.globalBrightness, brightness);
    }

    state.globalBrightness = brightness;
    for (auto& [key, output] : state.outputs)
    {
        (void)key;
        if (output.bus != nullptr)
        {
            output.bus->setBrightness(state.globalBrightness);
        }
    }

    state.pendingOutputShow = true;
    return true;
}

} // namespace lumalink

#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetGlobalLightStateRenderCommand::applyTo(RenderPipelineState& state) const
{
    if (state.globalLightEnabled != enabled)
    {
        state.logger.log<LogLevel::Info>("Global light state: {}", enabled ? "on" : "off");
    }

    state.globalLightEnabled = enabled;
    state.pendingOutputShow = true;
    return true;
}

} // namespace lumalink

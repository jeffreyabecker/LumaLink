#include "render/RenderCommand.h"

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool SetGlobalLightStateRenderCommand::applyTo(RenderPipelineState& state) const
{
    if (state.globalLightEnabled_ != enabled)
    {
        if (state.logger_ != nullptr)
        {
            state.logger_->info("Global light state: {}", enabled ? "on" : "off");
        }
    }

    state.globalLightEnabled_ = enabled;
    state.pendingOutputShow_ = true;
    return true;
}

} // namespace lumalink

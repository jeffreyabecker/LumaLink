#include "render/RenderCommand.h"

#include <algorithm>
#include <string>
#include <vector>

#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool DeleteOutputRenderCommand::applyTo(RenderPipelineState& state) const
{
    state.outputs_.erase(outputKey);
    if (state.logger_ != nullptr)
    {
        state.logger_->info("Deleted render output: {}", outputKey);
    }

    std::vector<std::string> invalidSegments;
    for (const auto& [segmentKey, runtimeSegment] : state.runtimeSegments_)
    {
        const bool referencesOutput =
            std::any_of(runtimeSegment.outputKeys.begin(), runtimeSegment.outputKeys.end(),
                        [this](const std::string_view currentKey) { return currentKey == outputKey; });
        if (referencesOutput)
        {
            invalidSegments.push_back(segmentKey);
        }
    }

    for (const std::string& segmentKey : invalidSegments)
    {
        state.runtimeSegments_.erase(segmentKey);
    }

    return true;
}

} // namespace lumalink

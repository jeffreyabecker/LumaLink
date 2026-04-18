#include "render/RenderCommand.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "module/OutputTypeSpecs.h"
#include "render/commands/RenderCommandApplyShared.h"

namespace lumalink
{

bool AddOutputRenderCommand::applyTo(RenderPipelineState& state) const
{
    const std::string_view key = outputKey;
    if (key.empty())
    {
        return false;
    }

    const JsonObjectConst config = outputConfig.as<JsonObjectConst>();
    if (config.isNull())
    {
        return false;
    }

    const auto output = lumalink::json::deserialize<OutputDefinition, OutputDefinitionSpec>(JsonVariantConst(config));
    if (!output.has_value())
    {
        return false;
    }

    if (state.renderingResources_ == nullptr)
    {
        return false;
    }

    std::unique_ptr<lw::IPixelBus<lw::Color>> bus = state.renderingResources_->createOutputBus(*output);
    if (bus == nullptr)
    {
        if (state.logger_ != nullptr)
        {
            state.logger_->warn("Failed to build render output: {}", std::string(key));
        }
        return false;
    }

    bus->setBrightness(state.globalBrightness_);
    const bool replacingExisting = state.outputs_.find(std::string(key)) != state.outputs_.end();

    OutputRuntimeState runtimeOutput;
    runtimeOutput.bus = std::move(bus);
    state.outputs_[std::string(key)] = std::move(runtimeOutput);

    const auto outputIterator = state.outputs_.find(std::string(key));
    if (outputIterator == state.outputs_.end())
    {
        return false;
    }

    std::vector<std::string> invalidSegments;
    for (auto& [segmentKey, runtimeSegment] : state.runtimeSegments_)
    {
        (void)segmentKey;
        const bool referencesOutput =
            std::any_of(runtimeSegment.outputKeys.begin(), runtimeSegment.outputKeys.end(),
                        [&key](const std::string_view currentKey) { return currentKey == key; });
        if (!referencesOutput)
        {
            continue;
        }

        if (runtimeSegment.outputKeys.size() == 1U && runtimeSegment.outputKeys.front() == runtimeSegment.segmentKey &&
            runtimeSegment.segmentKey == key)
        {
            runtimeSegment.outputKeys = std::vector<std::string_view>{outputIterator->first};
            runtimeSegment.pixels = outputIterator->second.bus->pixels();
            continue;
        }

        invalidSegments.push_back(runtimeSegment.segmentKey);
    }

    for (const std::string& segmentKey : invalidSegments)
    {
        state.runtimeSegments_.erase(segmentKey);
    }

    if (state.logger_ != nullptr)
    {
        state.logger_->info("{} render output: {}", replacingExisting ? "Replaced" : "Adopted", std::string(key));
        state.logger_->trace("Render output {} now bound; outputs={} invalidatedSegments={}", std::string(key),
                             state.outputs_.size(), invalidSegments.size());
    }

    return true;
}

} // namespace lumalink

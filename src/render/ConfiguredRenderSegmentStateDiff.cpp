#include "render/ConfiguredRenderSegmentStateDiff.h"

#include <algorithm>
#include <iterator>

namespace
{

void appendEffectStageDiffCommands(const lumalink::ConfiguredRenderSegmentState& startWith,
                                   const lumalink::ConfiguredRenderSegmentState& moveTo,
                                   lumalink::RenderCommandBatch& commands)
{
    const std::size_t sharedPrefixCount = [&startWith, &moveTo]() -> std::size_t
    {
        const std::size_t compareCount = std::min(startWith.effectStages.size(), moveTo.effectStages.size());
        std::size_t index = 0;
        for (; index < compareCount; ++index)
        {
            if (!(startWith.effectStages[index] == moveTo.effectStages[index]))
            {
                break;
            }
        }

        return index;
    }();

    for (std::size_t index = startWith.effectStages.size(); index > sharedPrefixCount; --index)
    {
        commands.push_back(std::make_unique<lumalink::DeleteSegmentEffectStageRenderCommand>(
            moveTo.segmentKey, static_cast<uint32_t>(index - 1U)));
    }

    for (std::size_t index = sharedPrefixCount; index < moveTo.effectStages.size(); ++index)
    {
        commands.push_back(std::make_unique<lumalink::SetSegmentEffectStageRenderCommand>(
            moveTo.segmentKey, static_cast<uint32_t>(index), moveTo.effectStages[index]));
    }
}

} // namespace

namespace lumalink
{

RenderCommandBatch ConfiguredRenderSegmentStateDiff::diff(const ConfiguredRenderSegmentState& startWith,
                                                          const ConfiguredRenderSegmentState& moveTo)
{
    RenderCommandBatch commands;
    if (startWith == moveTo)
    {
        return commands;
    }

    if (startWith.segmentKey != moveTo.segmentKey)
    {
        if (!startWith.segmentKey.empty())
        {
            commands.push_back(std::make_unique<DeleteSegmentRenderCommand>(startWith.segmentKey));
        }

        commands.push_back(std::make_unique<AddSegmentRenderCommand>(moveTo, std::nullopt));
        return commands;
    }

    if (startWith.enabled != moveTo.enabled)
    {
        commands.push_back(std::make_unique<SetSegmentEnabledRenderCommand>(moveTo.segmentKey, moveTo.enabled));
    }

    if (startWith.renderMode != moveTo.renderMode)
    {
        commands.push_back(std::make_unique<SetSegmentRenderModeRenderCommand>(moveTo.segmentKey, moveTo.renderMode));
    }

    if (startWith.paletteSource != moveTo.paletteSource || startWith.paletteParameters != moveTo.paletteParameters)
    {
        commands.push_back(std::make_unique<SetSegmentPaletteRenderCommand>(moveTo.segmentKey, moveTo.paletteSource,
                                                                            moveTo.paletteParameters));
    }

    if (startWith.effectStages != moveTo.effectStages)
    {
        appendEffectStageDiffCommands(startWith, moveTo, commands);
    }

    return commands;
}

} // namespace lumalink
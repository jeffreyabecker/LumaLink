#include "kernel/RenderingManager.h"

namespace
{

constexpr const char* OutputsModuleName = "outputs";
constexpr const char* SegmentModuleName = "segments";

} // namespace

namespace PicoLED
{

RenderingManager::RenderingManager(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

bool RenderingManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!configurationManager_.ready())
    {
        return false;
    }

    outputsConfig_ = configurationManager_.read<OutputsConfig>(OutputsModuleName);
    segmentConfig_ = configurationManager_.read<SegmentConfig>(SegmentModuleName);
    initialized_ = true;
    return initialized_;
}

bool RenderingManager::ready() const
{
    return initialized_;
}

ConfiguredRenderStateSnapshot RenderingManager::snapshot() const
{
    return configuredState_.snapshot();
}

const OutputsConfig& RenderingManager::outputsConfig() const
{
    return outputsConfig_;
}

const SegmentConfig& RenderingManager::segmentConfig() const
{
    return segmentConfig_;
}

bool RenderingManager::upsertSegment(ConfiguredRenderSegmentState segment)
{
    if (!initialized_)
    {
        return false;
    }

    return configuredState_.upsertSegment(std::move(segment));
}

bool RenderingManager::removeSegment(std::string_view segmentKey)
{
    if (!initialized_)
    {
        return false;
    }

    return configuredState_.removeSegment(segmentKey);
}

bool RenderingManager::clear()
{
    if (!initialized_)
    {
        return false;
    }

    return configuredState_.clear();
}

bool RenderingManager::setSegmentEnabled(std::string_view segmentKey, const bool enabled)
{
    if (!initialized_)
    {
        return false;
    }

    return configuredState_.setSegmentEnabled(segmentKey, enabled);
}

bool RenderingManager::setSegmentPalette(std::string_view segmentKey, std::string paletteId)
{
    if (!initialized_)
    {
        return false;
    }

    return configuredState_.setSegmentPalette(segmentKey, std::move(paletteId));
}

bool RenderingManager::setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters)
{
    if (!initialized_)
    {
        return false;
    }

    return configuredState_.setSegmentEffect(segmentKey, std::move(effectId), std::move(effectParameters));
}

bool RenderingManager::replaceOutputsConfig(OutputsConfig outputsConfig)
{
    if (!initialized_)
    {
        return false;
    }

    if (!configurationManager_.write(OutputsModuleName, outputsConfig))
    {
        return false;
    }

    outputsConfig_ = std::move(outputsConfig);
    ++outputGeneration_;
    return configuredState_.setTopologyGenerations(outputGeneration_, mappingGeneration_);
}

bool RenderingManager::replaceSegmentConfig(SegmentConfig segmentConfig)
{
    if (!initialized_)
    {
        return false;
    }

    if (!configurationManager_.write(SegmentModuleName, segmentConfig))
    {
        return false;
    }

    segmentConfig_ = std::move(segmentConfig);
    ++mappingGeneration_;
    return configuredState_.setTopologyGenerations(outputGeneration_, mappingGeneration_);
}

bool RenderingManager::setTopologyGenerations(const uint32_t outputGeneration, const uint32_t mappingGeneration)
{
    if (!initialized_)
    {
        return false;
    }

    outputGeneration_ = outputGeneration;
    mappingGeneration_ = mappingGeneration;
    return configuredState_.setTopologyGenerations(outputGeneration, mappingGeneration);
}

} // namespace PicoLED
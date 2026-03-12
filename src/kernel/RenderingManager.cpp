#include "kernel/RenderingManager.h"

#include <algorithm>

namespace
{

constexpr const char* OutputsModuleName = "outputs";
constexpr const char* SegmentModuleName = "segments";
constexpr const char* RenderStateModuleName = "render-state";

[[nodiscard]] PicoLED::SegmentRenderStateConfig makeDefaultSegmentRenderStateConfig(const std::string_view segmentKey)
{
    PicoLED::SegmentRenderStateConfig segment;
    segment.segmentKey = segmentKey;
    return segment;
}

[[nodiscard]] PicoLED::ConfiguredRenderSegmentState
makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    PicoLED::ConfiguredRenderSegmentState segment;
    segment.segmentKey = segmentKey;
    return segment;
}

[[nodiscard]] PicoLED::ConfiguredRenderSegmentState
toConfiguredRenderSegment(const PicoLED::SegmentRenderStateConfig& config)
{
    PicoLED::ConfiguredRenderSegmentState segment;
    segment.segmentKey = config.segmentKey;
    segment.enabled = config.enabled;
    segment.paletteId = config.paletteId;
    segment.effectId = config.effectId;
    segment.effectParameters.reserve(config.effectParameters.size());
    for (const PicoLED::RenderEffectParameterConfig& parameter : config.effectParameters)
    {
        segment.effectParameters.push_back(PicoLED::RenderEffectParameterDto{parameter.id, parameter.value});
    }

    return segment;
}

[[nodiscard]] PicoLED::RenderStateConfig normalizeRenderStateConfig(const PicoLED::SegmentConfig& segmentConfig,
                                                                    const PicoLED::RenderStateConfig& persisted)
{
    PicoLED::RenderStateConfig normalized;

    if (!segmentConfig.segments.empty())
    {
        normalized.segments.reserve(segmentConfig.segments.size());
        for (const PicoLED::SegmentDefinitionConfig& definition : segmentConfig.segments)
        {
            const auto iterator = std::find_if(persisted.segments.begin(), persisted.segments.end(),
                                               [&definition](const PicoLED::SegmentRenderStateConfig& segment)
                                               { return segment.segmentKey == definition.key; });

            if (iterator != persisted.segments.end())
            {
                normalized.segments.push_back(*iterator);
            }
            else
            {
                normalized.segments.push_back(makeDefaultSegmentRenderStateConfig(definition.key));
            }
        }

        return normalized;
    }

    normalized = persisted;
    return normalized;
}

[[nodiscard]] PicoLED::RenderStateConfig buildRenderStateConfig(const PicoLED::ConfiguredRenderStateSnapshot& snapshot)
{
    PicoLED::RenderStateConfig config;
    config.segments.reserve(snapshot.segments.size());

    for (const PicoLED::ConfiguredRenderSegmentState& segment : snapshot.segments)
    {
        PicoLED::SegmentRenderStateConfig entry;
        entry.segmentKey = segment.segmentKey;
        entry.enabled = segment.enabled;
        entry.paletteId = segment.paletteId;
        entry.effectId = segment.effectId;
        entry.effectParameters.reserve(segment.effectParameters.size());

        for (const PicoLED::RenderEffectParameterDto& parameter : segment.effectParameters)
        {
            entry.effectParameters.push_back(PicoLED::RenderEffectParameterConfig{parameter.id, parameter.value});
        }

        config.segments.push_back(std::move(entry));
    }

    return config;
}

[[nodiscard]] bool containsConfiguredSegment(const PicoLED::ConfiguredRenderStateSnapshot& snapshot,
                                             const std::string_view segmentKey)
{
    return std::any_of(snapshot.segments.begin(), snapshot.segments.end(),
                       [segmentKey](const PicoLED::ConfiguredRenderSegmentState& segment)
                       { return segment.segmentKey == segmentKey; });
}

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
    const RenderStateConfig persistedRenderState = configurationManager_.read<RenderStateConfig>(RenderStateModuleName);

    ConfiguredRenderStateStore candidate;
    if (!segmentConfig_.segments.empty())
    {
        for (const SegmentDefinitionConfig& definition : segmentConfig_.segments)
        {
            const auto iterator =
                std::find_if(persistedRenderState.segments.begin(), persistedRenderState.segments.end(),
                             [&definition](const SegmentRenderStateConfig& segment)
                             { return segment.segmentKey == definition.key; });

            if (iterator != persistedRenderState.segments.end())
            {
                (void)candidate.upsertSegment(toConfiguredRenderSegment(*iterator));
            }
            else
            {
                (void)candidate.upsertSegment(makeDefaultConfiguredRenderSegment(definition.key));
            }
        }
    }
    else
    {
        for (const SegmentRenderStateConfig& persistedSegment : persistedRenderState.segments)
        {
            (void)candidate.upsertSegment(toConfiguredRenderSegment(persistedSegment));
        }
    }

    const RenderStateConfig normalizedRenderState = buildRenderStateConfig(candidate.snapshot());
    if (!(normalizedRenderState == persistedRenderState) &&
        !configurationManager_.write(RenderStateModuleName, normalizedRenderState))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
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

RenderStateConfig RenderingManager::renderStateConfig() const
{
    return buildRenderStateConfig(configuredState_.snapshot());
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

    if (!segmentConfig_.segments.empty() && !hasSegmentDefinition(segment.segmentKey))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.upsertSegment(std::move(segment)))
    {
        return false;
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    return true;
}

bool RenderingManager::removeSegment(std::string_view segmentKey)
{
    if (!initialized_)
    {
        return false;
    }

    if (hasSegmentDefinition(segmentKey))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.removeSegment(segmentKey))
    {
        return false;
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    return true;
}

bool RenderingManager::clear()
{
    if (!initialized_)
    {
        return false;
    }

    if (!segmentConfig_.segments.empty())
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.clear())
    {
        return false;
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    return true;
}

bool RenderingManager::setSegmentEnabled(std::string_view segmentKey, const bool enabled)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.setSegmentEnabled(segmentKey, enabled))
    {
        return false;
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    return true;
}

bool RenderingManager::setSegmentPalette(std::string_view segmentKey, std::string paletteId)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.setSegmentPalette(segmentKey, std::move(paletteId)))
    {
        return false;
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    return true;
}

bool RenderingManager::setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.setSegmentEffect(segmentKey, std::move(effectId), std::move(effectParameters)))
    {
        return false;
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    return true;
}

bool RenderingManager::replaceRenderStateConfig(RenderStateConfig renderStateConfig)
{
    if (!initialized_)
    {
        return false;
    }

    const RenderStateConfig normalizedConfig = normalizeRenderStateConfig(segmentConfig_, renderStateConfig);
    ConfiguredRenderStateStore candidate = configuredState_;
    const ConfiguredRenderStateSnapshot currentSnapshot = configuredState_.snapshot();

    for (const ConfiguredRenderSegmentState& configuredSegment : currentSnapshot.segments)
    {
        const bool stillPresent = std::any_of(normalizedConfig.segments.begin(), normalizedConfig.segments.end(),
                                              [&configuredSegment](const SegmentRenderStateConfig& segment)
                                              { return segment.segmentKey == configuredSegment.segmentKey; });
        if (!stillPresent)
        {
            (void)candidate.removeSegment(configuredSegment.segmentKey);
        }
    }

    for (const SegmentRenderStateConfig& segment : normalizedConfig.segments)
    {
        (void)candidate.upsertSegment(toConfiguredRenderSegment(segment));
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    return true;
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

    ConfiguredRenderStateStore candidate = configuredState_;
    for (const ConfiguredRenderSegmentState& configuredSegment : configuredState_.snapshot().segments)
    {
        const bool stillDefined = std::any_of(segmentConfig.segments.begin(), segmentConfig.segments.end(),
                                              [&configuredSegment](const SegmentDefinitionConfig& definition)
                                              { return definition.key == configuredSegment.segmentKey; });
        if (!stillDefined)
        {
            (void)candidate.removeSegment(configuredSegment.segmentKey);
        }
    }

    for (const SegmentDefinitionConfig& definition : segmentConfig.segments)
    {
        if (!containsConfiguredSegment(candidate.snapshot(), definition.key))
        {
            (void)candidate.upsertSegment(makeDefaultConfiguredRenderSegment(definition.key));
        }
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    segmentConfig_ = std::move(segmentConfig);
    ++mappingGeneration_;
    (void)candidate.setTopologyGenerations(outputGeneration_, mappingGeneration_);
    configuredState_ = std::move(candidate);
    return true;
}

bool RenderingManager::setTopologyGenerations(const uint32_t outputGeneration, const uint32_t mappingGeneration)
{
    if (!initialized_)
    {
        return false;
    }

    outputGeneration_ = outputGeneration;
    mappingGeneration_ = mappingGeneration;
    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.setTopologyGenerations(outputGeneration, mappingGeneration))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    return true;
}

bool RenderingManager::hasSegmentDefinition(const std::string_view segmentKey) const
{
    return std::any_of(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                       [segmentKey](const SegmentDefinitionConfig& definition)
                       { return definition.key == segmentKey; });
}

bool RenderingManager::persistConfiguredState(const ConfiguredRenderStateSnapshot& snapshot)
{
    return configurationManager_.write(RenderStateModuleName, buildRenderStateConfig(snapshot));
}

} // namespace PicoLED
#include "kernel/RenderingManager.h"

#include <algorithm>
#include <functional>
#include <utility>

#include "kernel/EffectManager.h"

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

[[nodiscard]] PicoLED::RenderStateConfig buildRenderStateConfig(
    const PicoLED::ConfiguredRenderStateSnapshot& snapshot,
    const std::function<PicoLED::SegmentRenderStateConfig(const PicoLED::ConfiguredRenderSegmentState&)>&
        convertSegment)
{
    PicoLED::RenderStateConfig config;
    config.segments.reserve(snapshot.segments.size());

    for (const PicoLED::ConfiguredRenderSegmentState& segment : snapshot.segments)
    {
        config.segments.push_back(convertSegment(segment));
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

[[nodiscard]] bool isHexColorString(const std::string& value)
{
    if (value.size() != 7 || value[0] != '#')
    {
        return false;
    }

    return std::all_of(value.begin() + 1, value.end(),
                       [](const char character)
                       {
                           return (character >= '0' && character <= '9') || (character >= 'a' && character <= 'f') ||
                                  (character >= 'A' && character <= 'F');
                       });
}

} // namespace

namespace PicoLED
{

RenderingManager::RenderingManager(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

void RenderingManager::bindEffectManager(const EffectManager& effectManager)
{
    effectManager_ = &effectManager;
}

void RenderingManager::bindRenderCommandQueue(IRenderCommandQueue& renderCommandQueue)
{
    renderCommandQueue_ = &renderCommandQueue;

    if (initialized_)
    {
        publishTopologyState(configuredState_.snapshot());
    }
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

    const RenderStateConfig normalizedRenderState =
        buildRenderStateConfig(candidate.snapshot(), [this](const ConfiguredRenderSegmentState& segment)
                               { return toSegmentRenderStateConfig(segment); });
    if (!(normalizedRenderState == persistedRenderState) &&
        !configurationManager_.write(RenderStateModuleName, normalizedRenderState))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    initialized_ = true;
    publishTopologyState(configuredState_.snapshot());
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
    return buildRenderStateConfig(configuredState_.snapshot(), [this](const ConfiguredRenderSegmentState& segment)
                                  { return toSegmentRenderStateConfig(segment); });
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
    publishConfiguredState(configuredState_.snapshot());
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
    publishConfiguredState(configuredState_.snapshot());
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
    publishConfiguredState(configuredState_.snapshot());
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
    publishConfiguredState(configuredState_.snapshot());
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
    publishConfiguredState(configuredState_.snapshot());
    return true;
}

bool RenderingManager::setSegmentEffect(std::string_view segmentKey, std::string effectId,
                                        std::vector<RenderEffectParameterDto> effectParameters)
{
    if (!initialized_)
    {
        return false;
    }

    ConfiguredRenderEffectAssignment normalizedAssignment;
    if (!normalizeEffectAssignment(std::move(effectId), std::move(effectParameters), normalizedAssignment))
    {
        return false;
    }

    ConfiguredRenderStateStore candidate = configuredState_;
    if (!candidate.setSegmentEffect(segmentKey, std::move(normalizedAssignment.requestedEffectId),
                                    std::move(normalizedAssignment.parameterValues)))
    {
        return false;
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredState(configuredState_.snapshot());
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
        const ConfiguredRenderSegmentState configuredSegment = toConfiguredRenderSegment(segment);
        (void)candidate.upsertSegment(configuredSegment);
    }

    if (!persistConfiguredState(candidate.snapshot()))
    {
        return false;
    }

    configuredState_ = std::move(candidate);
    publishConfiguredState(configuredState_.snapshot());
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
    if (!configuredState_.setTopologyGenerations(outputGeneration_, mappingGeneration_))
    {
        return false;
    }

    publishTopologyState(configuredState_.snapshot());
    return true;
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
    publishTopologyState(configuredState_.snapshot());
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
    publishTopologyState(configuredState_.snapshot());
    return true;
}

void RenderingManager::publishConfiguredState(const ConfiguredRenderStateSnapshot& snapshot)
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    RenderCommand command;
    command.kind = RenderCommandKind::ReplaceConfiguredState;
    command.configuredState = snapshot;
    (void)renderCommandQueue_->enqueue(std::move(command));
}

void RenderingManager::publishTopologyState(const ConfiguredRenderStateSnapshot& snapshot)
{
    if (renderCommandQueue_ == nullptr)
    {
        return;
    }

    RenderCommand command;
    command.kind = RenderCommandKind::SyncTopology;
    command.outputsConfig = outputsConfig_;
    command.segmentConfig = segmentConfig_;
    command.configuredState = snapshot;
    (void)renderCommandQueue_->enqueue(std::move(command));
}

bool RenderingManager::hasSegmentDefinition(const std::string_view segmentKey) const
{
    return std::any_of(segmentConfig_.segments.begin(), segmentConfig_.segments.end(),
                       [segmentKey](const SegmentDefinitionConfig& definition)
                       { return definition.key == segmentKey; });
}

bool RenderingManager::persistConfiguredState(const ConfiguredRenderStateSnapshot& snapshot)
{
    return configurationManager_.write(
        RenderStateModuleName, buildRenderStateConfig(snapshot, [this](const ConfiguredRenderSegmentState& segment)
                                                      { return toSegmentRenderStateConfig(segment); }));
}

bool RenderingManager::normalizeEffectAssignment(std::string effectId,
                                                 std::vector<RenderEffectParameterDto> effectParameters,
                                                 ConfiguredRenderEffectAssignment& normalizedAssignment) const
{
    normalizedAssignment.requestedEffectId = std::move(effectId);

    if (normalizedAssignment.requestedEffectId.empty() || effectManager_ == nullptr || !effectManager_->ready())
    {
        normalizedAssignment.parameterValues = std::move(effectParameters);
        return true;
    }

    const Render::EffectRegistration* registration = effectManager_->find(normalizedAssignment.requestedEffectId);
    if (registration == nullptr)
    {
        normalizedAssignment.parameterValues = std::move(effectParameters);
        return true;
    }

    normalizedAssignment.parameterValues.reserve(registration->parameters.size());

    for (const Render::EffectParameterDescriptor& descriptor : registration->parameters)
    {
        const auto suppliedIterator = std::find_if(effectParameters.begin(), effectParameters.end(),
                                                   [&descriptor](const RenderEffectParameterDto& parameter)
                                                   { return parameter.id == descriptor.id; });

        Render::EffectParameterValue normalizedValue = descriptor.initialValue;
        if (suppliedIterator != effectParameters.end())
        {
            if (!canonicalizeParameterValue(descriptor, suppliedIterator->value, normalizedValue))
            {
                return false;
            }
        }

        normalizedAssignment.parameterValues.push_back(
            RenderEffectParameterDto{descriptor.id, std::move(normalizedValue)});
    }

    for (const RenderEffectParameterDto& parameter : effectParameters)
    {
        const auto descriptorIterator = std::find_if(registration->parameters.begin(), registration->parameters.end(),
                                                     [&parameter](const Render::EffectParameterDescriptor& descriptor)
                                                     { return descriptor.id == parameter.id; });
        if (descriptorIterator == registration->parameters.end())
        {
            return false;
        }
    }

    return true;
}

bool RenderingManager::canonicalizeParameterValue(const Render::EffectParameterDescriptor& descriptor,
                                                  const Render::EffectParameterValue& value,
                                                  Render::EffectParameterValue& normalizedValue) const
{
    switch (descriptor.valueType)
    {
        case Render::EffectParameterValueType::Integer:
        {
            if (!std::holds_alternative<int32_t>(value))
            {
                return false;
            }

            const int32_t concreteValue = std::get<int32_t>(value);
            const int32_t minValue = std::holds_alternative<int32_t>(descriptor.minValue)
                                         ? std::get<int32_t>(descriptor.minValue)
                                         : static_cast<int32_t>(std::get<float>(descriptor.minValue));
            const int32_t maxValue = std::holds_alternative<int32_t>(descriptor.maxValue)
                                         ? std::get<int32_t>(descriptor.maxValue)
                                         : static_cast<int32_t>(std::get<float>(descriptor.maxValue));
            if (concreteValue < minValue || concreteValue > maxValue)
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Float:
        {
            if (!std::holds_alternative<float>(value))
            {
                return false;
            }

            const float concreteValue = std::get<float>(value);
            const float minValue = std::holds_alternative<float>(descriptor.minValue)
                                       ? std::get<float>(descriptor.minValue)
                                       : static_cast<float>(std::get<int32_t>(descriptor.minValue));
            const float maxValue = std::holds_alternative<float>(descriptor.maxValue)
                                       ? std::get<float>(descriptor.maxValue)
                                       : static_cast<float>(std::get<int32_t>(descriptor.maxValue));
            if (concreteValue < minValue || concreteValue > maxValue)
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Boolean:
            if (!std::holds_alternative<bool>(value))
            {
                return false;
            }

            normalizedValue = std::get<bool>(value);
            return true;

        case Render::EffectParameterValueType::Enum:
        {
            if (!std::holds_alternative<std::string>(value))
            {
                return false;
            }

            const std::string& concreteValue = std::get<std::string>(value);
            const auto optionIterator = std::find_if(descriptor.options.begin(), descriptor.options.end(),
                                                     [&concreteValue](const Render::EffectParameterOption& option)
                                                     { return option.id == concreteValue; });
            if (optionIterator == descriptor.options.end())
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }

        case Render::EffectParameterValueType::Color:
        {
            if (!std::holds_alternative<std::string>(value))
            {
                return false;
            }

            const std::string& concreteValue = std::get<std::string>(value);
            if (!isHexColorString(concreteValue))
            {
                return false;
            }

            normalizedValue = concreteValue;
            return true;
        }
    }

    return false;
}

ConfiguredRenderSegmentState RenderingManager::toConfiguredRenderSegment(const SegmentRenderStateConfig& config) const
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = config.segmentKey;
    segment.enabled = config.enabled;
    segment.paletteId = config.paletteId;

    std::vector<RenderEffectParameterDto> effectParameters;
    effectParameters.reserve(config.effectParameters.size());
    for (const RenderEffectParameterConfig& parameter : config.effectParameters)
    {
        effectParameters.push_back(RenderEffectParameterDto{parameter.id, parameter.value});
    }

    ConfiguredRenderEffectAssignment normalizedAssignment;
    if (!normalizeEffectAssignment(config.effectId, std::move(effectParameters), normalizedAssignment))
    {
        normalizedAssignment.requestedEffectId = config.effectId;
        normalizedAssignment.parameterValues.clear();
    }

    segment.effectAssignment = std::move(normalizedAssignment);
    return segment;
}

SegmentRenderStateConfig RenderingManager::toSegmentRenderStateConfig(const ConfiguredRenderSegmentState& segment) const
{
    SegmentRenderStateConfig entry;
    entry.segmentKey = segment.segmentKey;
    entry.enabled = segment.enabled;
    entry.paletteId = segment.paletteId;
    entry.effectId = segment.effectAssignment.requestedEffectId;
    entry.effectParameters.reserve(segment.effectAssignment.parameterValues.size());

    for (const RenderEffectParameterDto& parameter : segment.effectAssignment.parameterValues)
    {
        entry.effectParameters.push_back(RenderEffectParameterConfig{parameter.id, parameter.value});
    }

    return entry;
}

} // namespace PicoLED
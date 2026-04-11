#include "modules/effects_core/firmware/scenes/SceneApplicationService.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace lumalink
{

namespace
{

using NumericSceneParameterValue = std::variant<int32_t, bool>;
using ResolvedSceneParameterValue = std::variant<int32_t, bool, SceneLookupChoiceValue>;

struct ResolvedSceneParameter
{
    SceneAbstractParameterType type = SceneAbstractParameterType::Slider;
    ResolvedSceneParameterValue value = int32_t{0};
};

 SceneApplyMutationResult mutationResult(const SceneApplyMutationOutcome outcome,
                                                      const uint32_t stateVersion,
                                                      const std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    return SceneApplyMutationResult{outcome, stateVersion, previousStateVersion};
}

 uint32_t effectiveStateVersion(const RenderingManager& renderingManager)
{
    return renderingManager.hasStagedSegments() ? renderingManager.stagedStateVersion()
                                                : renderingManager.stateVersion();
}

 bool hasSegmentDefinition(const RenderingManager& renderingManager, const std::string_view segmentKey)
{
    return std::any_of(
        renderingManager.segmentConfig().segments.begin(), renderingManager.segmentConfig().segments.end(),
        [segmentKey](const SegmentDefinitionConfig& definition) { return definition.key == segmentKey; });
}

 bool isSegmentKeyAllowed(const RenderingManager& renderingManager, const std::string_view segmentKey)
{
    if (segmentKey.empty())
    {
        return false;
    }

    if (renderingManager.segmentConfig().segments.empty())
    {
        return true;
    }

    return hasSegmentDefinition(renderingManager, segmentKey);
}

 const ConfiguredRenderSegmentState* findEffectiveSegment(const RenderingManager& renderingManager,
                                                                       const std::string_view segmentKey)
{
    const std::span<const ConfiguredRenderSegmentState> segments = renderingManager.effectiveSegments();
    const auto iterator =
        std::find_if(segments.begin(), segments.end(), [segmentKey](const ConfiguredRenderSegmentState& segment)
                     { return segment.segmentKey == segmentKey; });
    return iterator == segments.end() ? nullptr : &(*iterator);
}

 bool tryResolveLookupChoice(const SceneAbstractParameterDescriptor& descriptor,
                                          const SceneAbstractParameterInputValue& inputValue,
                                          SceneLookupChoiceValue& resolvedValue)
{
    const std::span<const SceneLookupChoice> choices =
        descriptor.choices.empty() && descriptor.builtInType.has_value()
            ? SceneManager::builtInLookupChoices(*descriptor.builtInType)
            : std::span<const SceneLookupChoice>(descriptor.choices.data(), descriptor.choices.size());

    if (choices.empty())
    {
        return false;
    }

    if (std::holds_alternative<int32_t>(inputValue))
    {
        const int32_t selectedIndex = std::get<int32_t>(inputValue);
        if (selectedIndex < 0 || static_cast<std::size_t>(selectedIndex) >= choices.size())
        {
            return false;
        }

        resolvedValue = choices[static_cast<std::size_t>(selectedIndex)].value;
        return true;
    }

    if (!std::holds_alternative<std::string>(inputValue))
    {
        return false;
    }

    const std::string& selectedText = std::get<std::string>(inputValue);
    for (const SceneLookupChoice& choice : choices)
    {
        if (choice.displayName == selectedText)
        {
            resolvedValue = choice.value;
            return true;
        }

        if (std::holds_alternative<std::string>(choice.value) && std::get<std::string>(choice.value) == selectedText)
        {
            resolvedValue = choice.value;
            return true;
        }
    }

    return false;
}

 bool
resolveAbstractParameters(const SceneDefinitionRecord& scene, const std::vector<SceneAbstractParameterInput>& inputs,
                          std::unordered_map<std::string, ResolvedSceneParameter>& resolvedParameters)
{
    resolvedParameters.clear();

    std::unordered_map<std::string, SceneAbstractParameterInputValue> inputById;
    for (const SceneAbstractParameterInput& input : inputs)
    {
        if (input.id.empty() || !inputById.emplace(input.id, input.value).second)
        {
            return false;
        }
    }

    for (const SceneAbstractParameterDescriptor& descriptor : scene.abstractParameters)
    {
        if (descriptor.id.empty() || resolvedParameters.contains(descriptor.id))
        {
            return false;
        }

        const auto inputIterator = inputById.find(descriptor.id);
        const SceneAbstractParameterInputValue* inputValue =
            inputIterator == inputById.end() ? nullptr : &inputIterator->second;

        ResolvedSceneParameter resolved;
        resolved.type = descriptor.type;

        switch (descriptor.type)
        {
            case SceneAbstractParameterType::Slider:
            case SceneAbstractParameterType::Select:
            {
                int32_t value = descriptor.defaultValue.value_or(0);
                if (inputValue != nullptr)
                {
                    if (std::holds_alternative<int32_t>(*inputValue))
                    {
                        value = std::get<int32_t>(*inputValue);
                    }
                    else if (std::holds_alternative<bool>(*inputValue))
                    {
                        value = std::get<bool>(*inputValue) ? 1 : 0;
                    }
                    else
                    {
                        return false;
                    }
                }

                if (descriptor.minValue.has_value())
                {
                    value = std::max(value, *descriptor.minValue);
                }
                if (descriptor.maxValue.has_value())
                {
                    value = std::min(value, *descriptor.maxValue);
                }
                resolved.value = value;
                break;
            }

            case SceneAbstractParameterType::Toggle:
            {
                bool value = descriptor.defaultValue.value_or(0) != 0;
                if (inputValue != nullptr)
                {
                    if (std::holds_alternative<bool>(*inputValue))
                    {
                        value = std::get<bool>(*inputValue);
                    }
                    else if (std::holds_alternative<int32_t>(*inputValue))
                    {
                        value = std::get<int32_t>(*inputValue) != 0;
                    }
                    else
                    {
                        return false;
                    }
                }
                resolved.value = value;
                break;
            }

            case SceneAbstractParameterType::Lookup:
            {
                SceneLookupChoiceValue lookupValue;
                if (inputValue != nullptr)
                {
                    if (!tryResolveLookupChoice(descriptor, *inputValue, lookupValue))
                    {
                        return false;
                    }
                }
                else
                {
                    if (!descriptor.defaultChoice.has_value())
                    {
                        return false;
                    }

                    if (!tryResolveLookupChoice(
                            descriptor,
                            SceneAbstractParameterInputValue{static_cast<int32_t>(*descriptor.defaultChoice)},
                            lookupValue))
                    {
                        return false;
                    }
                }

                resolved.value = lookupValue;
                break;
            }
        }

        resolvedParameters.emplace(descriptor.id, std::move(resolved));
    }

    return true;
}

 render::EffectParameterValue
clampResolvedValue(const render::EffectParameterDescriptor* descriptor, const SceneStageParameterValue& rawValue,
                   const std::unordered_map<std::string, ResolvedSceneParameter>& resolvedParameters,
                   const std::unordered_map<std::string, double>& constants,
                   const SceneExpressionEvaluator& expressionEvaluator, bool& ok)
{
    ok = true;

    if (std::holds_alternative<SceneScalarValue>(rawValue))
    {
        const SceneScalarValue& scalar = std::get<SceneScalarValue>(rawValue);
        if (std::holds_alternative<int32_t>(scalar))
        {
            return std::get<int32_t>(scalar);
        }
        if (std::holds_alternative<double>(scalar))
        {
            return static_cast<float>(std::get<double>(scalar));
        }
        if (std::holds_alternative<bool>(scalar))
        {
            return std::get<bool>(scalar);
        }
        return std::get<std::string>(scalar);
    }

    if (std::holds_alternative<SceneReferenceValue>(rawValue))
    {
        const std::string& parameterId = std::get<SceneReferenceValue>(rawValue).parameterId;
        const auto iterator = resolvedParameters.find(parameterId);
        if (iterator == resolvedParameters.end() ||
            !std::holds_alternative<SceneLookupChoiceValue>(iterator->second.value))
        {
            ok = false;
            return int32_t{0};
        }

        const SceneLookupChoiceValue& lookup = std::get<SceneLookupChoiceValue>(iterator->second.value);
        if (std::holds_alternative<int32_t>(lookup))
        {
            return std::get<int32_t>(lookup);
        }
        if (std::holds_alternative<double>(lookup))
        {
            return static_cast<float>(std::get<double>(lookup));
        }
        return std::get<std::string>(lookup);
    }

    const auto resolveSymbol = [&resolvedParameters, &constants](const std::string_view identifier,
                                                                  double& value) -> bool
    {
        const auto constantIterator = constants.find(std::string(identifier));
        if (constantIterator != constants.end())
        {
            value = constantIterator->second;
            return true;
        }

        const auto parameterIterator = resolvedParameters.find(std::string(identifier));
        if (parameterIterator == resolvedParameters.end())
        {
            return false;
        }

        const ResolvedSceneParameter& parameter = parameterIterator->second;
        if (std::holds_alternative<SceneLookupChoiceValue>(parameter.value))
        {
            return false;
        }

        if (std::holds_alternative<bool>(parameter.value))
        {
            value = std::get<bool>(parameter.value) ? 1.0 : 0.0;
            return true;
        }

        value = static_cast<double>(std::get<int32_t>(parameter.value));
        return true;
    };

    double roundedValue = 0.0;
    if (!expressionEvaluator.evaluateRounded(std::get<SceneExpressionValue>(rawValue).expression, resolveSymbol,
                                             roundedValue))
    {
        ok = false;
        return int32_t{0};
    }

    if (descriptor == nullptr)
    {
        return static_cast<int32_t>(roundedValue);
    }

    switch (descriptor->valueType)
    {
        case render::EffectParameterValueType::Boolean:
            return roundedValue != 0.0;

        case render::EffectParameterValueType::Float:
        {
            double clamped = roundedValue;
            const double minimum = std::holds_alternative<float>(descriptor->minValue)
                                       ? static_cast<double>(std::get<float>(descriptor->minValue))
                                       : static_cast<double>(std::get<int32_t>(descriptor->minValue));
            const double maximum = std::holds_alternative<float>(descriptor->maxValue)
                                       ? static_cast<double>(std::get<float>(descriptor->maxValue))
                                       : static_cast<double>(std::get<int32_t>(descriptor->maxValue));
            clamped = std::clamp(clamped, minimum, maximum);
            return static_cast<float>(clamped);
        }

        case render::EffectParameterValueType::Integer:
        case render::EffectParameterValueType::Enum:
        case render::EffectParameterValueType::Color:
        default:
        {
            const int32_t minimum = std::holds_alternative<float>(descriptor->minValue)
                                        ? static_cast<int32_t>(std::lround(std::get<float>(descriptor->minValue)))
                                        : std::get<int32_t>(descriptor->minValue);
            const int32_t maximum = std::holds_alternative<float>(descriptor->maxValue)
                                        ? static_cast<int32_t>(std::lround(std::get<float>(descriptor->maxValue)))
                                        : std::get<int32_t>(descriptor->maxValue);
            const int32_t clamped = std::clamp(static_cast<int32_t>(roundedValue), minimum, maximum);
            return clamped;
        }
    }
}

 bool resolveSceneStages(const SceneDefinitionRecord& scene, const IFindEffectRegistrations& effectManager,
                                      const RuntimeControlSnapshot& runtimeSnapshot,
                                      const std::unordered_map<std::string, ResolvedSceneParameter>& resolvedParameters,
                                      const SceneExpressionEvaluator& expressionEvaluator,
                                      std::vector<ConfiguredRenderEffectStage>& resolvedStages)
{
    resolvedStages.clear();
    resolvedStages.reserve(scene.stages.size());

    std::unordered_map<std::string, double> constants = {
        {"ms_per_tick", static_cast<double>(std::max<uint32_t>(1U, runtimeSnapshot.millisecondsPerTick))}};

    for (const SceneStageRecord& stage : scene.stages)
    {
        std::vector<RenderEffectParameterDto> parameterValues;
        parameterValues.reserve(stage.parameters.size());

        const render::EffectRegistration* registration = effectManager.find(stage.effectId);
        for (const SceneStageParameter& parameter : stage.parameters)
        {
            const render::EffectParameterDescriptor* descriptor = nullptr;
            if (registration != nullptr)
            {
                const auto descriptorIterator =
                    std::find_if(registration->parameters.begin(), registration->parameters.end(),
                                 [&parameter](const render::EffectParameterDescriptor& candidate)
                                 { return candidate.id == parameter.parameterId; });
                if (descriptorIterator != registration->parameters.end())
                {
                    descriptor = &(*descriptorIterator);
                }
            }

            bool ok = false;
            render::EffectParameterValue resolvedValue =
                clampResolvedValue(descriptor, parameter.value, resolvedParameters, constants, expressionEvaluator,
                                  ok);
            if (!ok)
            {
                return false;
            }

            parameterValues.push_back(RenderEffectParameterDto{parameter.parameterId, std::move(resolvedValue)});
        }

        resolvedStages.push_back(makeConfiguredRenderEffectStage(stage.effectId, std::move(parameterValues), true));
    }

    return true;
}

} // namespace

SceneApplicationService::SceneApplicationService(const SceneManager& sceneManager,
                                                 const IFindEffectRegistrations& effectManager,
                                                 RenderingManager& renderingManager,
                                                 IRuntimeControlSurface* runtimeControl)
    : sceneManager_(sceneManager), effectManager_(&effectManager), renderingManager_(renderingManager),
      runtimeControl_(runtimeControl)
{
}

void SceneApplicationService::bindEffectManager(const IFindEffectRegistrations& effectManager)
{
    effectManager_ = &effectManager;
}

SceneApplyMutationResult SceneApplicationService::applyScene(const SceneApplyRequest& request) const
{
    const uint32_t previousStateVersion = effectiveStateVersion(renderingManager_);
    if (request.sceneId.empty() || request.segmentKeys.empty() || renderingManager_.hasStagedSegments())
    {
        return mutationResult(request.sceneId.empty() || request.segmentKeys.empty()
                                  ? SceneApplyMutationOutcome::InvalidRequest
                                  : SceneApplyMutationOutcome::Conflict,
                              previousStateVersion, previousStateVersion);
    }

    const std::optional<SceneDefinitionRecord> scene = sceneManager_.findScene(request.sceneId);
    if (!scene.has_value())
    {
        return mutationResult(SceneApplyMutationOutcome::NotFound, previousStateVersion, previousStateVersion);
    }

    std::unordered_map<std::string, ResolvedSceneParameter> resolvedParameters;
    if (!resolveAbstractParameters(*scene, request.abstractParameters, resolvedParameters))
    {
        return mutationResult(SceneApplyMutationOutcome::InvalidRequest, previousStateVersion, previousStateVersion);
    }

    const RuntimeControlSnapshot runtimeSnapshot =
        runtimeControl_ == nullptr ? RuntimeControlSnapshot{} : runtimeControl_->getRuntimeControlSnapshot();

    if (effectManager_ == nullptr)
    {
        return mutationResult(SceneApplyMutationOutcome::Conflict, previousStateVersion, previousStateVersion);
    }

    std::vector<ConfiguredRenderEffectStage> resolvedStages;
    if (!resolveSceneStages(*scene, *effectManager_, runtimeSnapshot, resolvedParameters, expressionEvaluator_,
                            resolvedStages))
    {
        return mutationResult(SceneApplyMutationOutcome::InvalidRequest, previousStateVersion, previousStateVersion);
    }

    bool changed = false;
    std::vector<std::string> uniqueSegmentKeys;
    for (const std::string& segmentKey : request.segmentKeys)
    {
        if (segmentKey.empty() ||
            std::find(uniqueSegmentKeys.begin(), uniqueSegmentKeys.end(), segmentKey) != uniqueSegmentKeys.end())
        {
            return mutationResult(SceneApplyMutationOutcome::InvalidRequest, previousStateVersion,
                                  previousStateVersion);
        }

        uniqueSegmentKeys.push_back(segmentKey);
    }

    for (const std::string& segmentKey : uniqueSegmentKeys)
    {
        if (!isSegmentKeyAllowed(renderingManager_, segmentKey))
        {
            (void)renderingManager_.discardStagedSegments();
            return mutationResult(SceneApplyMutationOutcome::NotFound, effectiveStateVersion(renderingManager_),
                                  previousStateVersion);
        }

        const ConfiguredRenderSegmentState* current = findEffectiveSegment(renderingManager_, segmentKey);
        if (current == nullptr)
        {
            ConfiguredRenderSegmentState segment;
            segment.segmentKey = segmentKey;
            segment.enabled = true;
            if (!renderingManager_.stageSegment(std::move(segment)))
            {
                (void)renderingManager_.discardStagedSegments();
                return mutationResult(SceneApplyMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                                      previousStateVersion);
            }

            changed = true;
            current = findEffectiveSegment(renderingManager_, segmentKey);
        }

        if (current != nullptr && !current->enabled)
        {
            if (!renderingManager_.stageSegmentEnabled(segmentKey, true))
            {
                (void)renderingManager_.discardStagedSegments();
                return mutationResult(SceneApplyMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                                      previousStateVersion);
            }

            changed = true;
        }

        if (current != nullptr && current->renderMode != SegmentRenderMode::Effect)
        {
            if (!renderingManager_.stageSegmentRenderMode(segmentKey, SegmentRenderMode::Effect))
            {
                (void)renderingManager_.discardStagedSegments();
                return mutationResult(SceneApplyMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                                      previousStateVersion);
            }

            changed = true;
        }

        const ConfiguredRenderSegmentState* updated = findEffectiveSegment(renderingManager_, segmentKey);
        if (updated == nullptr || updated->effectStages != resolvedStages)
        {
            if (!renderingManager_.stageSegmentEffectStages(segmentKey, resolvedStages))
            {
                (void)renderingManager_.discardStagedSegments();
                return mutationResult(SceneApplyMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                                      previousStateVersion);
            }

            changed = true;
        }
    }

    if (!changed)
    {
        return mutationResult(SceneApplyMutationOutcome::NoChange, previousStateVersion, previousStateVersion);
    }

    if (!renderingManager_.applyStagedSegments())
    {
        (void)renderingManager_.discardStagedSegments();
        return mutationResult(SceneApplyMutationOutcome::Conflict, effectiveStateVersion(renderingManager_),
                              previousStateVersion);
    }

    return mutationResult(SceneApplyMutationOutcome::Applied, renderingManager_.stateVersion(), previousStateVersion);
}

} // namespace lumalink
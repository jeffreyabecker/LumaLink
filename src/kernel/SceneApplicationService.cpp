#include "kernel/SceneApplicationService.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace PicoLED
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

[[nodiscard]] SceneApplyMutationResult mutationResult(const SceneApplyMutationOutcome outcome,
                                                      const uint32_t stateVersion,
                                                      const std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    return SceneApplyMutationResult{outcome, stateVersion, previousStateVersion};
}

[[nodiscard]] uint32_t effectiveStateVersion(const RenderingManager& renderingManager)
{
    return renderingManager.hasStagedSegments() ? renderingManager.stagedStateVersion()
                                                : renderingManager.stateVersion();
}

[[nodiscard]] bool hasSegmentDefinition(const RenderingManager& renderingManager, const std::string_view segmentKey)
{
    return std::any_of(
        renderingManager.segmentConfig().segments.begin(), renderingManager.segmentConfig().segments.end(),
        [segmentKey](const SegmentDefinitionConfig& definition) { return definition.key == segmentKey; });
}

[[nodiscard]] bool isSegmentKeyAllowed(const RenderingManager& renderingManager, const std::string_view segmentKey)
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

[[nodiscard]] const ConfiguredRenderSegmentState* findEffectiveSegment(const RenderingManager& renderingManager,
                                                                       const std::string_view segmentKey)
{
    const std::span<const ConfiguredRenderSegmentState> segments = renderingManager.effectiveSegments();
    const auto iterator =
        std::find_if(segments.begin(), segments.end(), [segmentKey](const ConfiguredRenderSegmentState& segment)
                     { return segment.segmentKey == segmentKey; });
    return iterator == segments.end() ? nullptr : &(*iterator);
}

[[nodiscard]] bool tryResolveLookupChoice(const SceneAbstractParameterDescriptor& descriptor,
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

[[nodiscard]] bool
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

class ExpressionParser
{
  public:
    ExpressionParser(const std::string_view expression,
                     const std::unordered_map<std::string, ResolvedSceneParameter>& parameters,
                     const std::unordered_map<std::string, double>& constants)
        : expression_(expression), parameters_(parameters), constants_(constants)
    {
    }

    [[nodiscard]] bool parse(double& value)
    {
        position_ = 0;
        if (!parseExpression(value))
        {
            return false;
        }

        skipWhitespace();
        return position_ == expression_.size();
    }

  private:
    [[nodiscard]] bool parseExpression(double& value)
    {
        if (!parseTerm(value))
        {
            return false;
        }

        while (true)
        {
            skipWhitespace();
            if (match('+'))
            {
                double rhs = 0.0;
                if (!parseTerm(rhs))
                {
                    return false;
                }

                value += rhs;
                continue;
            }

            if (match('-'))
            {
                double rhs = 0.0;
                if (!parseTerm(rhs))
                {
                    return false;
                }

                value -= rhs;
                continue;
            }

            return true;
        }
    }

    [[nodiscard]] bool parseTerm(double& value)
    {
        if (!parseFactor(value))
        {
            return false;
        }

        while (true)
        {
            skipWhitespace();
            if (match('*'))
            {
                double rhs = 0.0;
                if (!parseFactor(rhs))
                {
                    return false;
                }

                value *= rhs;
                continue;
            }

            if (match('/'))
            {
                double rhs = 0.0;
                if (!parseFactor(rhs) || rhs == 0.0)
                {
                    return false;
                }

                value /= rhs;
                continue;
            }

            return true;
        }
    }

    [[nodiscard]] bool parseFactor(double& value)
    {
        skipWhitespace();
        if (match('-'))
        {
            if (!parseFactor(value))
            {
                return false;
            }

            value = -value;
            return true;
        }

        return parsePrimary(value);
    }

    [[nodiscard]] bool parsePrimary(double& value)
    {
        skipWhitespace();
        if (match('('))
        {
            if (!parseExpression(value))
            {
                return false;
            }

            skipWhitespace();
            return match(')');
        }

        if (position_ >= expression_.size())
        {
            return false;
        }

        const char current = expression_[position_];
        if (std::isalpha(static_cast<unsigned char>(current)) != 0 || current == '_')
        {
            std::string identifier;
            if (!parseIdentifier(identifier))
            {
                return false;
            }

            skipWhitespace();
            if (match('('))
            {
                return parseFunctionCall(identifier, value);
            }

            return resolveIdentifier(identifier, value);
        }

        return parseNumber(value);
    }

    [[nodiscard]] bool parseFunctionCall(const std::string& name, double& value)
    {
        std::vector<double> arguments;
        skipWhitespace();
        if (!match(')'))
        {
            while (true)
            {
                double argument = 0.0;
                if (!parseExpression(argument))
                {
                    return false;
                }

                arguments.push_back(argument);
                skipWhitespace();
                if (match(')'))
                {
                    break;
                }

                if (!match(','))
                {
                    return false;
                }
            }
        }

        if (name == "min" && arguments.size() == 2)
        {
            value = std::min(arguments[0], arguments[1]);
            return true;
        }

        if (name == "max" && arguments.size() == 2)
        {
            value = std::max(arguments[0], arguments[1]);
            return true;
        }

        if (name == "clamp" && arguments.size() == 3)
        {
            value = std::clamp(arguments[0], arguments[1], arguments[2]);
            return true;
        }

        if (name == "abs" && arguments.size() == 1)
        {
            value = std::abs(arguments[0]);
            return true;
        }

        return false;
    }

    [[nodiscard]] bool resolveIdentifier(const std::string& identifier, double& value) const
    {
        const auto constantIterator = constants_.find(identifier);
        if (constantIterator != constants_.end())
        {
            value = constantIterator->second;
            return true;
        }

        const auto parameterIterator = parameters_.find(identifier);
        if (parameterIterator == parameters_.end())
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
    }

    [[nodiscard]] bool parseIdentifier(std::string& identifier)
    {
        const std::size_t start = position_;
        while (position_ < expression_.size())
        {
            const char current = expression_[position_];
            if (std::isalnum(static_cast<unsigned char>(current)) == 0 && current != '_')
            {
                break;
            }

            ++position_;
        }

        if (position_ == start)
        {
            return false;
        }

        identifier.assign(expression_.substr(start, position_ - start));
        return true;
    }

    [[nodiscard]] bool parseNumber(double& value)
    {
        const std::size_t start = position_;
        bool sawDigit = false;
        bool sawDot = false;
        while (position_ < expression_.size())
        {
            const char current = expression_[position_];
            if (std::isdigit(static_cast<unsigned char>(current)) != 0)
            {
                sawDigit = true;
                ++position_;
                continue;
            }

            if (current == '.' && !sawDot)
            {
                sawDot = true;
                ++position_;
                continue;
            }

            break;
        }

        if (!sawDigit)
        {
            return false;
        }

        const std::string number(expression_.substr(start, position_ - start));
        char* endPointer = nullptr;
        value = std::strtod(number.c_str(), &endPointer);
        return endPointer != nullptr && *endPointer == '\0';
    }

    void skipWhitespace()
    {
        while (position_ < expression_.size() && std::isspace(static_cast<unsigned char>(expression_[position_])) != 0)
        {
            ++position_;
        }
    }

    [[nodiscard]] bool match(const char token)
    {
        if (position_ < expression_.size() && expression_[position_] == token)
        {
            ++position_;
            return true;
        }

        return false;
    }

    std::string_view expression_;
    const std::unordered_map<std::string, ResolvedSceneParameter>& parameters_;
    const std::unordered_map<std::string, double>& constants_;
    std::size_t position_ = 0;
};

[[nodiscard]] Render::EffectParameterValue
clampResolvedValue(const Render::EffectParameterDescriptor* descriptor, const SceneStageParameterValue& rawValue,
                   const std::unordered_map<std::string, ResolvedSceneParameter>& resolvedParameters,
                   const std::unordered_map<std::string, double>& constants, bool& ok)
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

    double expressionValue = 0.0;
    ExpressionParser parser(std::get<SceneExpressionValue>(rawValue).expression, resolvedParameters, constants);
    if (!parser.parse(expressionValue) || !std::isfinite(expressionValue))
    {
        ok = false;
        return int32_t{0};
    }

    const double roundedValue = std::round(expressionValue);
    if (descriptor == nullptr)
    {
        return static_cast<int32_t>(roundedValue);
    }

    switch (descriptor->valueType)
    {
        case Render::EffectParameterValueType::Boolean:
            return roundedValue != 0.0;

        case Render::EffectParameterValueType::Float:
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

        case Render::EffectParameterValueType::Integer:
        case Render::EffectParameterValueType::Enum:
        case Render::EffectParameterValueType::Color:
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

[[nodiscard]] bool resolveSceneStages(const SceneDefinitionRecord& scene, const EffectManager& effectManager,
                                      const RuntimeControlSnapshot& runtimeSnapshot,
                                      const std::unordered_map<std::string, ResolvedSceneParameter>& resolvedParameters,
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

        const Render::EffectRegistration* registration = effectManager.find(stage.effectId);
        for (const SceneStageParameter& parameter : stage.parameters)
        {
            const Render::EffectParameterDescriptor* descriptor = nullptr;
            if (registration != nullptr)
            {
                const auto descriptorIterator =
                    std::find_if(registration->parameters.begin(), registration->parameters.end(),
                                 [&parameter](const Render::EffectParameterDescriptor& candidate)
                                 { return candidate.id == parameter.parameterId; });
                if (descriptorIterator != registration->parameters.end())
                {
                    descriptor = &(*descriptorIterator);
                }
            }

            bool ok = false;
            Render::EffectParameterValue resolvedValue =
                clampResolvedValue(descriptor, parameter.value, resolvedParameters, constants, ok);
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

SceneApplicationService::SceneApplicationService(const SceneManager& sceneManager, const EffectManager& effectManager,
                                                 RenderingManager& renderingManager,
                                                 IRuntimeControlSurface* runtimeControl)
    : sceneManager_(sceneManager), effectManager_(effectManager), renderingManager_(renderingManager),
      runtimeControl_(runtimeControl)
{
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

    std::vector<ConfiguredRenderEffectStage> resolvedStages;
    if (!resolveSceneStages(*scene, effectManager_, runtimeSnapshot, resolvedParameters, resolvedStages))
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

} // namespace PicoLED
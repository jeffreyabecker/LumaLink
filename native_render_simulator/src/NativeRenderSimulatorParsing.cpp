#include <algorithm>
#include <cctype>
#include <utility>

namespace PicoLED::NativeRenderSimulator::Detail
{

[[nodiscard]] std::string trimAscii(const std::string_view value)
{
    std::size_t start = 0;
    while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start])) != 0)
    {
        ++start;
    }

    std::size_t end = value.size();
    while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0)
    {
        --end;
    }

    return std::string(value.substr(start, end - start));
}

[[nodiscard]] std::string uppercaseAscii(std::string value)
{
    for (char& character : value)
    {
        character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    }

    return value;
}

[[nodiscard]] std::string normalizeParameterKey(const std::string_view value)
{
    std::string normalized = trimAscii(value);
    for (char& character : normalized)
    {
        if (character == '-' || character == '.' || character == ' ')
        {
            character = '_';
            continue;
        }

        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }

    return normalized;
}

[[nodiscard]] bool isSafeRunNameCharacter(const char character)
{
    return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '-' || character == '_';
}

[[nodiscard]] const JsonObjectConst resolveObject(const JsonObjectConst& parent, const char* key)
{
    if (!parent[key].is<JsonObjectConst>())
    {
        return JsonObjectConst();
    }

    return parent[key].as<JsonObjectConst>();
}

[[nodiscard]] const JsonArrayConst resolveArray(const JsonObjectConst& parent, const char* key)
{
    if (!parent[key].is<JsonArrayConst>())
    {
        return JsonArrayConst();
    }

    return parent[key].as<JsonArrayConst>();
}

[[nodiscard]] const Render::EffectParameterDescriptor*
findParameterDescriptor(const std::span<const Render::EffectParameterDescriptor> descriptors, const std::string_view id)
{
    const std::string normalizedId = normalizeParameterKey(id);
    const auto iterator = std::find_if(descriptors.begin(), descriptors.end(),
                                       [&normalizedId](const Render::EffectParameterDescriptor& descriptor)
                                       { return descriptor.id == normalizedId; });
    return iterator == descriptors.end() ? nullptr : &(*iterator);
}

[[nodiscard]] bool shouldSkipInlineParameterKey(const std::string_view key,
                                                const std::span<const std::string_view> reservedKeys)
{
    const std::string normalizedKey = normalizeParameterKey(key);
    return std::find(reservedKeys.begin(), reservedKeys.end(), normalizedKey) != reservedKeys.end();
}

[[nodiscard]] bool appendParameterSpec(const std::string_view parameterId, const JsonVariantConst& parameterValue,
                                       const std::span<const Render::EffectParameterDescriptor> descriptors,
                                       std::vector<RenderParameterSpec>& parameters, std::string& errorMessage)
{
    const Render::EffectParameterDescriptor* descriptor = findParameterDescriptor(descriptors, parameterId);
    if (descriptor == nullptr)
    {
        errorMessage = "Unknown parameter id: " + std::string(parameterId);
        return false;
    }

    RenderParameterSpec parameter;
    parameter.id = descriptor->id;
    parameter.value = Render::Detail::readEffectParameterValue(parameterValue, descriptor->valueType);
    parameters.push_back(std::move(parameter));
    return true;
}

[[nodiscard]] bool parseParameterArray(const JsonArrayConst& parameterArray,
                                       const std::span<const Render::EffectParameterDescriptor> descriptors,
                                       std::vector<RenderParameterSpec>& parameters, std::string& errorMessage)
{
    for (const JsonVariantConst parameterValue : parameterArray)
    {
        if (!parameterValue.is<JsonObjectConst>())
        {
            errorMessage = "Each parameter entry must be an object with id and value fields";
            return false;
        }

        const JsonObjectConst parameterObject = parameterValue.as<JsonObjectConst>();
        const std::string id = normalizeParameterKey(parameterObject["id"] | "");
        if (id.empty())
        {
            errorMessage = "Parameter id must not be empty";
            return false;
        }

        if (!appendParameterSpec(id, parameterObject["value"], descriptors, parameters, errorMessage))
        {
            return false;
        }
    }

    return true;
}

[[nodiscard]] bool parseParameterObject(const JsonObjectConst& parameterObject,
                                        const std::span<const Render::EffectParameterDescriptor> descriptors,
                                        const std::span<const std::string_view> reservedKeys,
                                        std::vector<RenderParameterSpec>& parameters, std::string& errorMessage)
{
    for (const JsonPairConst keyValue : parameterObject)
    {
        const std::string_view rawKey = keyValue.key().c_str();
        if (shouldSkipInlineParameterKey(rawKey, reservedKeys))
        {
            continue;
        }

        if (!appendParameterSpec(rawKey, keyValue.value(), descriptors, parameters, errorMessage))
        {
            return false;
        }
    }

    return true;
}

[[nodiscard]] bool parseEffectHeader(const JsonObjectConst& effectObject, EffectStageSpec& effect,
                                     std::optional<JsonObjectConst>& compactParameterObject, std::string& errorMessage)
{
    if (effectObject["id"].is<const char*>() || effectObject["effectId"].is<const char*>())
    {
        effect.id = trimAscii(effectObject["id"].is<const char*>() ? (effectObject["id"] | "")
                                                                   : (effectObject["effectId"] | ""));
        effect.enabled = effectObject["enabled"] | true;
        compactParameterObject.reset();
        return true;
    }

    std::optional<JsonObjectConst> nestedParameters;
    std::string nestedEffectId;
    std::size_t memberCount = 0;
    for (const JsonPairConst keyValue : effectObject)
    {
        ++memberCount;
        nestedEffectId = trimAscii(keyValue.key().c_str());
        if (nestedEffectId.empty())
        {
            errorMessage = "Effect id must not be empty";
            return false;
        }

        if (!keyValue.value().is<JsonObjectConst>())
        {
            errorMessage = "Compact effect entries must map the effect id to a parameter object";
            return false;
        }

        nestedParameters = keyValue.value().as<JsonObjectConst>();
    }

    if (memberCount != 1)
    {
        errorMessage = "Each compact effect entry must contain exactly one effect id key";
        return false;
    }

    effect.id = std::move(nestedEffectId);
    effect.enabled = true;
    compactParameterObject = nestedParameters;
    return true;
}

[[nodiscard]] bool parseSingleSimulationConfig(const JsonObjectConst& root, SimulationConfig& config,
                                               std::string& errorMessage)
{
    config.pixelCount = root["pixelCount"].is<uint32_t>() ? (root["pixelCount"] | uint32_t{0})
                                                          : (root["pixelViewLength"] | uint32_t{0});
    config.durationTicks = root["durationTicks"].is<uint32_t>() ? (root["durationTicks"] | uint32_t{0})
                           : root["durationMs"].is<uint32_t>()  ? (root["durationMs"] | uint32_t{0})
                                                                : (root["duration"] | uint32_t{0});

    const std::string format =
        trimAscii(root["outputFormat"].is<const char*>() ? (root["outputFormat"] | "") : (root["channelFormat"] | ""));
    config.outputFormat = format;

    const JsonVariantConst paletteValue = root["palette"];
    const JsonObjectConst paletteObject =
        paletteValue.is<JsonObjectConst>() ? paletteValue.as<JsonObjectConst>() : JsonObjectConst();
    if (paletteValue.is<const char*>())
    {
        config.palette.source = trimAscii(paletteValue | "");
    }
    else if (!paletteObject.isNull())
    {
        if (paletteObject["id"].is<const char*>())
        {
            config.palette.source = trimAscii(paletteObject["id"] | "");
        }
        else if (paletteObject["source"].is<const char*>())
        {
            config.palette.source = trimAscii(paletteObject["source"] | "");
        }
        else
        {
            config.palette.source = trimAscii(root["paletteSource"] | "");
        }
    }
    else
    {
        config.palette.source = trimAscii(root["paletteSource"] | "");
    }

    if (config.pixelCount == 0)
    {
        errorMessage = "pixelCount must be greater than zero";
        return false;
    }

    if (config.durationTicks == 0)
    {
        errorMessage = "durationTicks must be greater than zero";
        return false;
    }

    if (!tryParseOutputEncoding(config.outputFormat).has_value())
    {
        errorMessage = "outputFormat must be one of RGB8, RGB16, RGBW8, RGBW16, RGBCW8, or RGBCW16";
        return false;
    }

    const JsonArrayConst directEffects = resolveArray(root, "effects");
    const JsonArrayConst effectsArray = !directEffects.isNull() ? directEffects : resolveArray(root, "effectStages");
    for (const JsonVariantConst effectValue : effectsArray)
    {
        if (!effectValue.is<JsonObjectConst>())
        {
            errorMessage = "Each effect entry must be an object";
            return false;
        }

        const JsonObjectConst effectObject = effectValue.as<JsonObjectConst>();
        EffectStageSpec effect;
        std::optional<JsonObjectConst> compactParameterObject;
        if (!parseEffectHeader(effectObject, effect, compactParameterObject, errorMessage))
        {
            return false;
        }

        if (effect.id.empty())
        {
            errorMessage = "Effect id must not be empty";
            return false;
        }

        config.effects.push_back(std::move(effect));
    }

    return true;
}

[[nodiscard]] bool parseSimulationDocument(const JsonDocument& document, std::vector<NamedSimulationConfig>& runs,
                                           bool& multiRunInput, std::string& errorMessage)
{
    if (!document.is<JsonObjectConst>())
    {
        errorMessage = "Simulation JSON root must be an object";
        return false;
    }

    const JsonObjectConst root = document.as<JsonObjectConst>();
    const JsonObjectConst runsObject = resolveObject(root, "runs");
    if (runsObject.isNull())
    {
        NamedSimulationConfig run;
        run.runName.clear();
        serializeJson(root, run.serializedSpecJson);
        if (!parseSingleSimulationConfig(root, run.config, errorMessage))
        {
            return false;
        }

        runs.push_back(std::move(run));
        multiRunInput = false;
        return true;
    }

    multiRunInput = true;
    for (const JsonPairConst runEntry : runsObject)
    {
        const std::string runName = trimAscii(runEntry.key().c_str());
        if (runName.empty())
        {
            errorMessage = "Run names must not be empty";
            return false;
        }

        if (!runEntry.value().is<JsonObjectConst>())
        {
            errorMessage = "Each named run must be a simulation object";
            return false;
        }

        NamedSimulationConfig run;
        run.runName = runName;
        const JsonObjectConst runObject = runEntry.value().as<JsonObjectConst>();
        serializeJson(runObject, run.serializedSpecJson);
        if (!parseSingleSimulationConfig(runObject, run.config, errorMessage))
        {
            errorMessage = "Run '" + runName + "': " + errorMessage;
            return false;
        }

        runs.push_back(std::move(run));
    }

    if (runs.empty())
    {
        errorMessage = "Multi-run input must contain at least one named run";
        return false;
    }

    return true;
}

[[nodiscard]] bool loadParameterSpecs(const JsonObjectConst& root, const PaletteCatalogStore& paletteCatalogStore,
                                      const EffectManager& effectManager, SimulationConfig& config,
                                      std::string& errorMessage)
{
    static constexpr std::array<std::string_view, 3> PaletteReservedKeys = {"id", "source", "parameters"};
    static constexpr std::array<std::string_view, 4> EffectReservedKeys = {"id", "effectid", "enabled", "parameters"};

    const JsonVariantConst paletteValue = root["palette"];
    const JsonObjectConst paletteObject =
        paletteValue.is<JsonObjectConst>() ? paletteValue.as<JsonObjectConst>() : JsonObjectConst();
    const JsonArrayConst paletteParameters =
        !paletteObject.isNull() ? resolveArray(paletteObject, "parameters") : resolveArray(root, "paletteParameters");
    const std::span<const Render::EffectParameterDescriptor> paletteDescriptors =
        paletteParameterDescriptors(paletteCatalogStore, config.palette.source);
    if (!paletteParameters.isNull() &&
        !parseParameterArray(paletteParameters, paletteDescriptors, config.palette.parameters, errorMessage))
    {
        return false;
    }
    if (paletteParameters.isNull() && !paletteObject.isNull() &&
        !parseParameterObject(paletteObject, paletteDescriptors, PaletteReservedKeys, config.palette.parameters,
                              errorMessage))
    {
        return false;
    }

    const JsonArrayConst directEffects = resolveArray(root, "effects");
    const JsonArrayConst effectsArray = !directEffects.isNull() ? directEffects : resolveArray(root, "effectStages");
    std::size_t index = 0;
    for (const JsonVariantConst effectValue : effectsArray)
    {
        if (!effectValue.is<JsonObjectConst>())
        {
            errorMessage = "Each effect entry must be an object";
            return false;
        }

        const JsonObjectConst effectObject = effectValue.as<JsonObjectConst>();
        EffectStageSpec& effect = config.effects[index];
        std::optional<JsonObjectConst> compactParameterObject;
        if (!parseEffectHeader(effectObject, effect, compactParameterObject, errorMessage))
        {
            return false;
        }

        if (!effect.enabled)
        {
            ++index;
            continue;
        }

        const Render::EffectRegistration* registration =
            resolveEffectRegistration(effectManager, effect.id, errorMessage);
        if (registration == nullptr)
        {
            return false;
        }

        const JsonArrayConst legacyParameters = resolveArray(effectObject, "parameters");
        if (!legacyParameters.isNull() &&
            !parseParameterArray(legacyParameters, registration->parameters, effect.parameters, errorMessage))
        {
            return false;
        }

        if (legacyParameters.isNull() && compactParameterObject.has_value() &&
            !parseParameterObject(*compactParameterObject, registration->parameters, {}, effect.parameters,
                                  errorMessage))
        {
            return false;
        }

        if (legacyParameters.isNull() && !compactParameterObject.has_value() &&
            !parseParameterObject(effectObject, registration->parameters, EffectReservedKeys, effect.parameters,
                                  errorMessage))
        {
            return false;
        }

        ++index;
    }

    return true;
}

[[nodiscard]] bool loadParameterSpecsForRuns(const JsonDocument& document,
                                             const PaletteCatalogStore& paletteCatalogStore,
                                             const EffectManager& effectManager,
                                             std::vector<NamedSimulationConfig>& runs, const bool multiRunInput,
                                             std::string& errorMessage)
{
    const JsonObjectConst root = document.as<JsonObjectConst>();
    if (!multiRunInput)
    {
        return loadParameterSpecs(root, paletteCatalogStore, effectManager, runs.front().config, errorMessage);
    }

    const JsonObjectConst runsObject = resolveObject(root, "runs");
    for (NamedSimulationConfig& run : runs)
    {
        const JsonObjectConst runObject = resolveObject(runsObject, run.runName.c_str());
        if (runObject.isNull())
        {
            errorMessage = "Missing run object for '" + run.runName + "'";
            return false;
        }

        if (!loadParameterSpecs(runObject, paletteCatalogStore, effectManager, run.config, errorMessage))
        {
            errorMessage = "Run '" + run.runName + "': " + errorMessage;
            return false;
        }
    }

    return true;
}

} // namespace PicoLED::NativeRenderSimulator::Detail
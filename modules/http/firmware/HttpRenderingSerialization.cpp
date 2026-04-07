#include "modules/http/firmware/HttpRenderingSerialization.h"

#include <algorithm>
#include <charconv>
#include <initializer_list>

#include "render/OutputJson.h"
#include "render/RenderingJsonSupport.h"
#include "util/Json.h"

namespace lumalink::http_rendering_serialization
{

namespace
{

[[nodiscard]] std::string_view outputType(const JsonObjectConst outputConfig)
{
    return outputConfig[rendering_json::Detail::OutputJsonKeys::Type] | "";
}

[[nodiscard]] std::string_view outputTitle(const JsonObjectConst outputConfig)
{
    return lumalink::outputTitle(outputConfig);
}

[[nodiscard]] uint32_t outputLength(const JsonObjectConst outputConfig)
{
    return outputConfig[rendering_json::Detail::OutputJsonKeys::Length] | 0U;
}

void copyJsonObjectExcludingKeys(JsonObject target, const JsonObjectConst source,
                                 const std::initializer_list<std::string_view> excludedKeys)
{
    for (const JsonPairConst pair : source)
    {
        const std::string_view key = pair.key().c_str();
        if (std::find(excludedKeys.begin(), excludedKeys.end(), key) != excludedKeys.end())
        {
            continue;
        }

        target[key] = pair.value();
    }
}

void writeNamedValue(JsonObject json, const RenderEffectParameterDto& value)
{
    json["id"] = value.id;
    rendering_json::Detail::writeRenderStateParameterValue(json, "value", value.value);
}

void writeEffectStage(JsonObject json, const ConfiguredRenderEffectStage& stage)
{
    json["effectId"] = stage.requestedEffectId;
    json["enabled"] = stage.enabled;

    JsonArray parameters = json["parameters"].to<JsonArray>();
    for (const RenderEffectParameterDto& parameter : stage.parameterValues)
    {
        JsonObject parameterJson = parameters.add<JsonObject>();
        writeNamedValue(parameterJson, parameter);
    }
}

} // namespace

lumalink::http::handlers::HandlerResult jsonResponse(lumalink::http::core::HttpStatus status, JsonDocument&& body)
{
    return lumalink::http::handlers::HandlerResult::responseResult(
        lumalink::http::response::JsonResponse::create(status, body));
}

lumalink::http::handlers::HandlerResult problemResponse(lumalink::http::core::HttpStatus status, std::string code,
                                                        std::string message)
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["code"] = std::move(code);
    root["message"] = std::move(message);
    return jsonResponse(status, std::move(response));
}

lumalink::http::handlers::HandlerResult mutationResponse(std::string_view outcome, uint32_t stateVersion,
                                                         std::optional<uint32_t> previousStateVersion)
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["outcome"] = outcome;
    root["stateVersion"] = stateVersion;
    if (previousStateVersion.has_value())
    {
        root["previousStateVersion"] = *previousStateVersion;
    }

    return jsonResponse(lumalink::http::core::HttpStatus::Ok(), std::move(response));
}

uint32_t effectiveStateVersion(const RenderingManager& renderingManager)
{
    return renderingManager.hasStagedSegments() ? renderingManager.stagedStateVersion()
                                                : renderingManager.stateVersion();
}

const OutputDefinition* findOutput(const RenderingManager& renderingManager, const std::string_view outputKeyValue)
{
    const auto& outputs = renderingManager.outputsConfig().outputs;
    const auto it = std::find_if(outputs.begin(), outputs.end(), [outputKeyValue](const OutputDefinition& output)
                                 { return outputKey(output) == outputKeyValue; });
    return it == outputs.end() ? nullptr : &(*it);
}

const SegmentDefinitionConfig* findSegmentDefinition(const RenderingManager& renderingManager,
                                                     const std::string_view segmentKey)
{
    const auto& segments = renderingManager.segmentConfig().segments;
    const auto it = std::find_if(segments.begin(), segments.end(), [segmentKey](const SegmentDefinitionConfig& segment)
                                 { return segment.key == segmentKey; });
    return it == segments.end() ? nullptr : &(*it);
}

const ConfiguredRenderSegmentState* findEffectiveSegment(const RenderingManager& renderingManager,
                                                         const std::string_view segmentKey)
{
    const std::span<const ConfiguredRenderSegmentState> segments = renderingManager.effectiveSegments();
    const auto it =
        std::find_if(segments.begin(), segments.end(), [segmentKey](const ConfiguredRenderSegmentState& segment)
                     { return segment.segmentKey == segmentKey; });
    return it == segments.end() ? nullptr : &(*it);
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

    return findSegmentDefinition(renderingManager, segmentKey) != nullptr;
}

std::optional<uint32_t> parseUint32(const std::string_view value)
{
    uint32_t parsed = 0;
    const char* begin = value.data();
    const char* end = value.data() + value.size();
    const auto [ptr, error] = std::from_chars(begin, end, parsed);
    if (error != std::errc{} || ptr != end)
    {
        return std::nullopt;
    }

    return parsed;
}

bool parseNamedValue(const JsonObjectConst& json, RenderEffectParameterDto& value)
{
    value.id = json["id"] | "";
    if (value.id.empty() || json["value"].isNull())
    {
        return false;
    }

    value.value = rendering_json::Detail::renderStateParameterValueFromJson(json["value"].as<JsonVariantConst>());
    return true;
}

bool parseEffectStage(const JsonObjectConst& json, ConfiguredRenderEffectStage& stage)
{
    stage.requestedEffectId = json["effectId"] | "";
    if (stage.requestedEffectId.empty())
    {
        return false;
    }

    stage.enabled = json["enabled"].isNull() ? true : static_cast<bool>(json["enabled"] | true);
    stage.parameterValues.clear();

    JsonArrayConst parameters = json["parameters"].as<JsonArrayConst>();
    stage.parameterValues.reserve(parameters.size());
    for (JsonVariantConst parameterValue : parameters)
    {
        RenderEffectParameterDto parameter;
        if (!parseNamedValue(parameterValue.as<JsonObjectConst>(), parameter))
        {
            return false;
        }

        stage.parameterValues.push_back(std::move(parameter));
    }

    return true;
}

bool parseOutputDefinitionRequest(const JsonDocument& body, OutputDefinition& output, std::string& error)
{
    const JsonObjectConst request = body["output"].as<JsonObjectConst>();
    if (request.isNull())
    {
        error = "Field 'output' is required";
        return false;
    }

    const std::string outputKeyValue = request["outputKey"] | "";
    const std::string titleValue = request["title"] | "";
    const std::string typeValue = request["type"] | "";
    const uint32_t lengthValue = request["length"] | 0U;
    if (outputKeyValue.empty() || typeValue.empty() || lengthValue == 0U)
    {
        error = "Fields 'output.outputKey', 'output.type', and 'output.length' are required";
        return false;
    }

    JsonDocument document;
    JsonObject internal = document.to<JsonObject>();
    const JsonObjectConst config = request["config"].as<JsonObjectConst>();
    if (!config.isNull())
    {
        copyJsonObjectExcludingKeys(internal, config, {});
    }

    internal[rendering_json::Detail::OutputJsonKeys::Key] = outputKeyValue;
    if (!titleValue.empty())
    {
        internal[rendering_json::Detail::OutputJsonKeys::Title] = titleValue;
    }
    internal[rendering_json::Detail::OutputJsonKeys::Type] = typeValue;
    internal[rendering_json::Detail::OutputJsonKeys::Length] = lengthValue;
    output = OutputDefinition(std::move(document));
    return true;
}

bool parseSegmentDefinitionRequest(const JsonDocument& body, SegmentDefinitionConfig& segment, std::string& error)
{
    const JsonObjectConst request = body["segment"].as<JsonObjectConst>();
    if (request.isNull())
    {
        error = "Field 'segment' is required";
        return false;
    }

    segment.key = request["segmentKey"] | "";
    segment.title = request["title"] | "";
    segment.curated = request["curated"].isNull() ? false : static_cast<bool>(request["curated"] | false);
    if (segment.key.empty() || segment.title.empty())
    {
        error = "Fields 'segment.segmentKey' and 'segment.title' are required";
        return false;
    }

    segment.runs.clear();
    JsonArrayConst runs = request["runs"].as<JsonArrayConst>();
    for (JsonVariantConst runValue : runs)
    {
        const JsonObjectConst runJson = runValue.as<JsonObjectConst>();
        SegmentRunConfig run;
        run.outputKey = runJson["outputKey"] | "";
        run.physicalStart = runJson["pixelStart"] | 0U;
        run.physicalLength = runJson["pixelLength"] | 0U;
        if (run.outputKey.empty() || run.physicalLength == 0U)
        {
            error = "Each segment run requires 'outputKey' and 'pixelLength'";
            return false;
        }

        segment.runs.push_back(std::move(run));
    }

    return true;
}

bool parseDisplayColorsRequest(const JsonDocument& body, std::vector<lw::Color>& colors, std::string& error)
{
    const std::string encodedColors = body["colors"] | "";
    if (encodedColors.empty())
    {
        error = "Field 'colors' is required";
        return false;
    }

    return rendering_json::Detail::decodeDisplayColors(encodedColors, colors, error);
}

void writeOutputDefinition(JsonObject json, const OutputDefinition& output)
{
    const JsonObjectConst outputConfig = outputJson(output);
    json["outputKey"] = std::string(outputKey(output));
    const std::string_view title = outputTitle(outputConfig);
    json["title"] = title.empty() ? std::string(outputKey(output)) : std::string(title);
    json["type"] = std::string(outputType(outputConfig));
    json["length"] = outputLength(outputConfig);

    JsonObject config = json["config"].to<JsonObject>();
    copyJsonObjectExcludingKeys(
        config, outputConfig,
        {rendering_json::Detail::OutputJsonKeys::Key, rendering_json::Detail::OutputJsonKeys::Title,
         rendering_json::Detail::OutputJsonKeys::Type, rendering_json::Detail::OutputJsonKeys::Length});
}

void writeSegmentDefinition(JsonObject json, const SegmentDefinitionConfig& segment)
{
    json["segmentKey"] = segment.key;
    json["title"] = segment.title;
    json["curated"] = segment.curated;

    JsonArray runs = json["runs"].to<JsonArray>();
    for (const SegmentRunConfig& run : segment.runs)
    {
        JsonObject runJson = runs.add<JsonObject>();
        runJson["outputKey"] = run.outputKey;
        runJson["pixelStart"] = run.physicalStart;
        runJson["pixelLength"] = run.physicalLength;
    }
}

void writeSegmentState(JsonObject json, const ConfiguredRenderSegmentState& segment)
{
    json["segmentKey"] = segment.segmentKey;
    json["enabled"] = segment.enabled;
    json["renderMode"] = std::string(toString(segment.renderMode));
    json["paletteSource"] = segment.paletteSource;

    JsonArray paletteParameters = json["paletteParameters"].to<JsonArray>();
    for (const RenderPaletteParameterDto& parameter : segment.paletteParameters)
    {
        JsonObject parameterJson = paletteParameters.add<JsonObject>();
        writeNamedValue(parameterJson, parameter);
    }

    JsonArray effectStages = json["effectStages"].to<JsonArray>();
    for (const ConfiguredRenderEffectStage& stage : segment.effectStages)
    {
        JsonObject stageJson = effectStages.add<JsonObject>();
        writeEffectStage(stageJson, stage);
    }
}

JsonDocument makeOutputCapabilitiesDocument(const OutputFactory& outputFactory)
{
    JsonDocument response;
    JsonObject root = response.to<JsonObject>();
    root["schemaVersion"] = HttpApiSchemaVersion;
    root["capabilityVersion"] = RenderingCapabilityVersion;

    JsonArray capabilities = root["capabilities"].to<JsonArray>();
    for (const OutputTypeDescriptor* descriptor : outputFactory.descriptors())
    {
        if (descriptor == nullptr)
        {
            continue;
        }

        JsonObject capability = capabilities.add<JsonObject>();
        capability["type"] = std::string(descriptor->type());
        capability["description"] = std::string(descriptor->description());

        JsonObject configSchema = capability["configSchema"].to<JsonObject>();
        configSchema["type"] = "object";
        configSchema["description"] = std::string(descriptor->description());
        JsonObject properties = configSchema["properties"].to<JsonObject>();
        JsonArray required = configSchema["required"].to<JsonArray>();

        for (const OutputTypePropertyMetadata& property : descriptor->metadata().properties)
        {
            JsonObject propertySchema = properties[std::string(property.key)].to<JsonObject>();

            if (!property.schemaOverride.empty())
            {
                JsonDocument overrideSchema;
                if (deserializeJson(overrideSchema, std::string(property.schemaOverride)) == DeserializationError::Ok)
                {
                    propertySchema.set(overrideSchema.as<JsonVariantConst>());
                }
            }

            if (propertySchema.isNull() || propertySchema.size() == 0)
            {
                switch (property.kind)
                {
                    case OutputTypePropertyKind::Boolean:
                        propertySchema["type"] = "boolean";
                        break;
                    case OutputTypePropertyKind::Integer:
                        propertySchema["type"] = "integer";
                        break;
                    case OutputTypePropertyKind::Object:
                        propertySchema["type"] = "object";
                        break;
                    case OutputTypePropertyKind::Array:
                        propertySchema["type"] = "array";
                        break;
                    case OutputTypePropertyKind::String:
                    default:
                        propertySchema["type"] = "string";
                        break;
                }
            }

            if (!property.title.empty())
            {
                propertySchema["title"] = std::string(property.title);
            }

            if (!property.description.empty())
            {
                propertySchema["description"] = std::string(property.description);
            }

            if (property.minimum.has_value())
            {
                propertySchema["minimum"] = *property.minimum;
            }

            if (property.maximum.has_value())
            {
                propertySchema["maximum"] = *property.maximum;
            }

            if (!property.enumValues.empty())
            {
                JsonArray values = propertySchema["enum"].to<JsonArray>();
                for (const std::string_view enumValue : property.enumValues)
                {
                    values.add(std::string(enumValue));
                }
            }

            if (!property.constValue.empty())
            {
                propertySchema["const"] = std::string(property.constValue);
            }

            if (property.required)
            {
                required.add(std::string(property.key));
            }
        }

        JsonArray resourceHints = capability["resourceHints"].to<JsonArray>();
        for (const std::string_view resourceHint : descriptor->metadata().resourceHints)
        {
            resourceHints.add(std::string(resourceHint));
        }
    }

    return response;
}

} // namespace lumalink::http_rendering_serialization
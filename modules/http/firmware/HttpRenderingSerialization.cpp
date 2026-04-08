#include "modules/http/firmware/HttpRenderingSerialization.h"

#include <algorithm>
#include <initializer_list>

#include "modules/http/firmware/HttpRenderingJsonSpecs.h"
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

} // namespace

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

http_rendering_json::OutputDefinitionView makeOutputDefinitionView(const OutputDefinition& output,
                                                                   JsonDocument& configDocument)
{
    const JsonObjectConst outputConfig = outputJson(output);
    JsonObject config = configDocument.to<JsonObject>();
    copyJsonObjectExcludingKeys(
        config, outputConfig,
        {rendering_json::Detail::OutputJsonKeys::Key, rendering_json::Detail::OutputJsonKeys::Title,
         rendering_json::Detail::OutputJsonKeys::Type, rendering_json::Detail::OutputJsonKeys::Length});

    return http_rendering_json::OutputDefinitionView{
        .outputKey = std::string(outputKey(output)),
        .title = std::string(outputTitle(outputConfig).empty() ? outputKey(output) : outputTitle(outputConfig)),
        .type = std::string(outputType(outputConfig)),
        .length = outputLength(outputConfig),
        .config = configDocument.as<JsonVariantConst>(),
    };
}

JsonDocument makeOutputCapabilitiesDocument(const OutputFactory& outputFactory)
{
    http_rendering_json::OutputCapabilitiesResponse responseView;
    responseView.schemaVersion = HttpApiSchemaVersion;
    responseView.capabilityVersion = RenderingCapabilityVersion;

    std::vector<JsonDocument> configSchemas;
    configSchemas.reserve(outputFactory.descriptors().size());

    for (const OutputTypeDescriptor* descriptor : outputFactory.descriptors())
    {
        if (descriptor == nullptr)
        {
            continue;
        }

        configSchemas.emplace_back();
        JsonObject configSchema = configSchemas.back().to<JsonObject>();
        configSchema["type"] = "object";
        configSchema["description"] = std::string(descriptor->description());
        JsonObject properties = configSchema["properties"].to<JsonObject>();
        JsonArray required = configSchema["required"].to<JsonArray>();

        for (const OutputTypePropertyMetadata& property : descriptor->metadata().properties)
        {
            JsonObject propertySchema = properties[std::string(property.key)].to<JsonObject>();

            if (property.schemaOverride.has_value())
            {
                JsonDocument overrideSchema;
                if (deserializeJson(overrideSchema, *property.schemaOverride) == DeserializationError::Ok)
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

            if (property.title.has_value())
            {
                propertySchema["title"] = *property.title;
            }

            if (property.description.has_value())
            {
                propertySchema["description"] = *property.description;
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
                for (const std::string& enumValue : property.enumValues)
                {
                    values.add(enumValue);
                }
            }

            if (property.constValue.has_value())
            {
                propertySchema["const"] = *property.constValue;
            }

            if (property.required)
            {
                required.add(property.key);
            }
        }

        responseView.capabilities.push_back(http_rendering_json::OutputCapability{
            .type = std::string(descriptor->type()),
            .description = std::string(descriptor->description()),
            .configSchema = configSchemas.back().as<JsonVariantConst>(),
            .resourceHints = descriptor->metadata().resourceHints,
        });
    }

    JsonDocument response;
    const auto encoded =
        lumalink::json::serialize<http_rendering_json::OutputCapabilitiesResponseSpec>(responseView, response);
    if (!encoded.has_value())
    {
        return JsonDocument();
    }

    return response;
}

} // namespace lumalink::http_rendering_serialization
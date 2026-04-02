#include "modules/http/firmware/HttpModule.h"

#include "platform/HttpServerAdvancedCompat.h"

#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <stop_token>
#include <utility>
#include <vector>

#include "PicoLedBuild.h"

#include "kernel/RenderingManager.h"
#include "msgbus/MessageBus.h"
#include "msgbus/rendering/RenderingJsonSupport.h"
#include "kernel/Tasks.h"
#include "observability/Logger.h"
#include "platform/ITransportFactory.h"
#include "render/OutputFactory.h"
#include "render/OutputJson.h"

#if PICOLED_PLATFORM_ARDUINO
#include <FreeRTOS.h>
#include <task.h>
#elif PICOLED_PLATFORM_NATIVE
#include <thread>
#endif

namespace PicoLED
{

namespace
{

constexpr uint16_t DefaultHttpPort = 80;
constexpr uint16_t HttpModuleRank = 10;
constexpr uint32_t HttpTaskStackSize = 4096;
constexpr uint32_t HttpTaskPriority = 3;
constexpr std::string_view HttpSource = "http";
constexpr std::string_view ApiPrefix = "/api";
constexpr std::string_view HttpTaskName = "http.loop";
constexpr std::string_view HttpTaskOwner = "http";
constexpr uint32_t HttpApiSchemaVersion = 1;

[[nodiscard]] std::string buildLocalRuntimeUrl(const uint16_t listenPort)
{
    return std::string("http://localhost:") + std::to_string(listenPort) + '/';
}

const std::array<PicoLED::MsgBus::Control::TransportBindingDescriptor, 1> ControlCatalogHttpBindings = {
    PicoLED::MsgBus::Control::makeHttpGetTransportBinding("/control/catalog")};

using HandlerResult = HttpServerAdvanced::IHttpHandler::HandlerResult;

void pauseHttpTask()
{
#if PICOLED_PLATFORM_ARDUINO
    vTaskDelay(pdMS_TO_TICKS(1));
#elif PICOLED_PLATFORM_NATIVE
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
#endif
}

[[nodiscard]] std::string mountApiRoute(std::string_view addressTemplate)
{
    std::string route(ApiPrefix);
    if (!addressTemplate.starts_with('/'))
    {
        route += '/';
    }

    route += addressTemplate;
    return route;
}

[[nodiscard]] HttpServerAdvanced::HttpStatus successStatusForBinding(std::string_view successSemantic)
{
    if (successSemantic == "http.202")
    {
        return HttpServerAdvanced::HttpStatus::Accepted();
    }

    if (successSemantic == "http.204")
    {
        return HttpServerAdvanced::HttpStatus::NoContent();
    }

    return HttpServerAdvanced::HttpStatus::Ok();
}

[[nodiscard]] HttpServerAdvanced::HttpStatus errorStatusForCode(std::string_view code)
{
    if (code == MessagePayloadInvalidCode || code == MessageRequestInvalidCode)
    {
        return HttpServerAdvanced::HttpStatus::BadRequest();
    }

    if (code == MessageNotSupportedCode || code.ends_with("NOT_FOUND"))
    {
        return HttpServerAdvanced::HttpStatus::NotFound();
    }

    return HttpServerAdvanced::HttpStatus::InternalServerError();
}

[[nodiscard]] JsonDocument makeHttpErrorBody(std::string_view code, std::string_view message)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["ok"] = false;
    json["code"] = code.data();
    json["message"] = message.data();
    return document;
}

[[nodiscard]] HandlerResult makeJsonResult(const HttpServerAdvanced::HttpStatus& status, const JsonDocument& document)
{
    return HttpServerAdvanced::HandlerResult::responseResult(
        HttpServerAdvanced::JsonResponse::create(status, document));
}

[[nodiscard]] JsonDocument makeProblemBody(std::string_view code, std::string_view message)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["code"] = code.data();
    json["message"] = message.data();
    return document;
}

[[nodiscard]] HandlerResult makeProblemResult(const HttpServerAdvanced::HttpStatus& status, std::string_view code,
                                              std::string_view message)
{
    return makeJsonResult(status, makeProblemBody(code, message));
}

[[nodiscard]] HandlerResult makeBadRequest(std::string_view code, std::string_view message)
{
    return makeProblemResult(HttpServerAdvanced::HttpStatus::BadRequest(), code, message);
}

[[nodiscard]] HandlerResult makeNotFound(std::string_view code, std::string_view message)
{
    return makeProblemResult(HttpServerAdvanced::HttpStatus::NotFound(), code, message);
}

[[nodiscard]] HandlerResult makeConflict(std::string_view code, std::string_view message)
{
    return makeProblemResult(HttpServerAdvanced::HttpStatus::Conflict(), code, message);
}

[[nodiscard]] JsonDocument makeMutationResultBody(std::string_view outcome, const uint32_t stateVersion,
                                                  const std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = HttpApiSchemaVersion;
    json["outcome"] = outcome.data();
    json["stateVersion"] = stateVersion;
    if (previousStateVersion.has_value())
    {
        json["previousStateVersion"] = *previousStateVersion;
    }
    return document;
}

[[nodiscard]] HandlerResult makeMutationResult(std::string_view outcome, const uint32_t stateVersion,
                                               const std::optional<uint32_t> previousStateVersion = std::nullopt)
{
    return makeJsonResult(HttpServerAdvanced::HttpStatus::Ok(),
                          makeMutationResultBody(outcome, stateVersion, previousStateVersion));
}

[[nodiscard]] const OutputDefinition* findOutputDefinition(const RenderingManager& renderingManager,
                                                           const std::string_view outputKey)
{
    for (const OutputDefinition& output : renderingManager.outputsConfig().outputs)
    {
        if (PicoLED::outputKey(output) == outputKey)
        {
            return &output;
        }
    }

    return nullptr;
}

[[nodiscard]] const SegmentDefinitionConfig* findSegmentDefinition(const RenderingManager& renderingManager,
                                                                   const std::string_view segmentKey)
{
    for (const SegmentDefinitionConfig& segment : renderingManager.segmentConfig().segments)
    {
        if (segment.key == segmentKey)
        {
            return &segment;
        }
    }

    return nullptr;
}

[[nodiscard]] const ConfiguredRenderSegmentState*
findSegmentState(std::span<const ConfiguredRenderSegmentState> segments, const std::string_view segmentKey)
{
    for (const ConfiguredRenderSegmentState& segment : segments)
    {
        if (segment.segmentKey == segmentKey)
        {
            return &segment;
        }
    }

    return nullptr;
}

void writeNamedValue(JsonObject& json, const std::string_view id, const RenderEffectParameterValue& value)
{
    json["id"] = std::string(id);
    std::visit([&json](const auto& concreteValue) { json["value"] = concreteValue; }, value);
}

void writeEffectStage(JsonObject& json, const ConfiguredRenderEffectStage& stage)
{
    json["effectId"] = stage.requestedEffectId;
    json["enabled"] = stage.enabled;

    JsonArray parametersJson = json["parameters"].to<JsonArray>();
    for (const RenderEffectParameterDto& parameter : stage.parameterValues)
    {
        JsonObject parameterJson = parametersJson.add<JsonObject>();
        writeNamedValue(parameterJson, parameter.id, parameter.value);
    }
}

void writeSegmentState(JsonObject& json, const ConfiguredRenderSegmentState& segment)
{
    json["segmentKey"] = segment.segmentKey;
    json["enabled"] = segment.enabled;
    json["renderMode"] = std::string(toString(segment.renderMode));
    json["paletteSource"] = segment.paletteSource;

    JsonArray paletteParametersJson = json["paletteParameters"].to<JsonArray>();
    for (const RenderPaletteParameterDto& parameter : segment.paletteParameters)
    {
        JsonObject parameterJson = paletteParametersJson.add<JsonObject>();
        writeNamedValue(parameterJson, parameter.id, parameter.value);
    }

    JsonArray effectStagesJson = json["effectStages"].to<JsonArray>();
    for (const ConfiguredRenderEffectStage& stage : segment.effectStages)
    {
        JsonObject stageJson = effectStagesJson.add<JsonObject>();
        writeEffectStage(stageJson, stage);
    }
}

void writeSegmentDefinition(JsonObject& json, const SegmentDefinitionConfig& segment)
{
    json["segmentKey"] = segment.key;
    json["title"] = segment.title;

    JsonArray runsJson = json["runs"].to<JsonArray>();
    for (const SegmentRunConfig& run : segment.runs)
    {
        JsonObject runJson = runsJson.add<JsonObject>();
        runJson["outputKey"] = run.outputKey;
        runJson["pixelStart"] = run.physicalStart;
        runJson["pixelLength"] = run.physicalLength;
    }
}

void writeOutputDefinition(JsonObject& json, const OutputDefinition& output)
{
    const JsonObjectConst source = outputJson(output);
    json["outputKey"] = std::string(PicoLED::outputKey(output));

    std::string type;
    if (!source[MsgBus::Rendering::Detail::OutputJsonKeys::Type].isNull())
    {
        type = source[MsgBus::Rendering::Detail::OutputJsonKeys::Type].as<std::string>();
    }
    else if (!source[MsgBus::Rendering::Detail::OutputJsonKeys::Driver].isNull())
    {
        type = source[MsgBus::Rendering::Detail::OutputJsonKeys::Driver].as<std::string>();
    }

    json["type"] = type;
    json["length"] = source[MsgBus::Rendering::Detail::OutputJsonKeys::Length] | 0U;

    JsonObject configJson = json["config"].to<JsonObject>();
    for (JsonPairConst keyValue : source)
    {
        const std::string_view key = keyValue.key().c_str();
        if (key == MsgBus::Rendering::Detail::OutputJsonKeys::Key ||
            key == MsgBus::Rendering::Detail::OutputJsonKeys::Type ||
            key == MsgBus::Rendering::Detail::OutputJsonKeys::Driver ||
            key == MsgBus::Rendering::Detail::OutputJsonKeys::Length)
        {
            continue;
        }

        configJson[keyValue.key().c_str()] = keyValue.value();
    }
}

[[nodiscard]] JsonDocument buildRenderingOutputCapabilitiesDocument(const OutputFactory& outputFactory)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = HttpApiSchemaVersion;
    json["capabilityVersion"] = 1U;

    JsonDocument catalogSchemaDocument;
    const auto catalogSchemaError = deserializeJson(catalogSchemaDocument, outputFactory.catalogOutputConfigSchema());
    const JsonObjectConst catalogSchemaObject =
        catalogSchemaError ? JsonObjectConst() : catalogSchemaDocument.as<JsonObjectConst>();

    JsonArray capabilitiesJson = json["capabilities"].to<JsonArray>();
    for (const OutputTypeDescriptor* descriptor : outputFactory.descriptors())
    {
        if (descriptor == nullptr)
        {
            continue;
        }

        JsonObject capabilityJson = capabilitiesJson.add<JsonObject>();
        capabilityJson["type"] = std::string(descriptor->type());
        capabilityJson["description"] = std::string(descriptor->description());

        JsonObject configSchemaJson = capabilityJson["configSchema"].to<JsonObject>();
        if (!catalogSchemaObject.isNull())
        {
            for (JsonVariantConst schemaVariant : catalogSchemaObject["oneOf"].as<JsonArrayConst>())
            {
                const JsonObjectConst schemaObject = schemaVariant.as<JsonObjectConst>();
                const JsonVariantConst typeProperty = schemaObject["properties"]["tp"];
                const JsonVariantConst driverProperty = schemaObject["properties"]["drv"];
                const std::string_view typeConst = typeProperty.isNull() ? "" : (typeProperty["const"] | "");
                const std::string_view driverConst = driverProperty.isNull() ? "" : (driverProperty["const"] | "");
                if (typeConst == descriptor->type() || driverConst == descriptor->type())
                {
                    configSchemaJson.set(schemaObject);
                    break;
                }
            }
        }

        JsonArray resourceHintsJson = capabilityJson["resourceHints"].to<JsonArray>();
        for (const std::string_view resourceHint : descriptor->metadata().resourceHints)
        {
            resourceHintsJson.add(std::string(resourceHint));
        }
    }

    return document;
}

[[nodiscard]] JsonDocument buildRenderingOutputsDocument(const RenderingManager& renderingManager)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = HttpApiSchemaVersion;
    json["stateVersion"] = renderingManager.stateVersion();

    JsonArray outputsJson = json["outputs"].to<JsonArray>();
    for (const OutputDefinition& output : renderingManager.outputsConfig().outputs)
    {
        JsonObject outputJsonObject = outputsJson.add<JsonObject>();
        writeOutputDefinition(outputJsonObject, output);
    }

    return document;
}

[[nodiscard]] JsonDocument buildRenderingOutputDocument(const RenderingManager& renderingManager,
                                                        const OutputDefinition& output)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = HttpApiSchemaVersion;
    json["stateVersion"] = renderingManager.stateVersion();
    JsonObject outputJsonObject = json["output"].to<JsonObject>();
    writeOutputDefinition(outputJsonObject, output);
    return document;
}

[[nodiscard]] JsonDocument buildRenderingSegmentDefinitionDocument(const RenderingManager& renderingManager,
                                                                   const SegmentDefinitionConfig& segment)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = HttpApiSchemaVersion;
    json["stateVersion"] = renderingManager.stateVersion();
    JsonObject segmentJson = json["segment"].to<JsonObject>();
    writeSegmentDefinition(segmentJson, segment);
    return document;
}

[[nodiscard]] JsonDocument buildRenderingSegmentStatesDocument(const RenderingManager& renderingManager)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = HttpApiSchemaVersion;
    json["stateVersion"] = renderingManager.stagedStateVersion();

    JsonArray segmentsJson = json["segments"].to<JsonArray>();
    for (const ConfiguredRenderSegmentState& segment : renderingManager.effectiveSegments())
    {
        JsonObject segmentJson = segmentsJson.add<JsonObject>();
        writeSegmentState(segmentJson, segment);
    }

    return document;
}

[[nodiscard]] JsonDocument buildRenderingSegmentStateDocument(const RenderingManager& renderingManager,
                                                              const ConfiguredRenderSegmentState& segment)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = HttpApiSchemaVersion;
    json["stateVersion"] = renderingManager.stagedStateVersion();
    JsonObject segmentJson = json["segment"].to<JsonObject>();
    writeSegmentState(segmentJson, segment);
    return document;
}

[[nodiscard]] JsonDocument buildRenderingSegmentsOverviewDocument(const RenderingManager& renderingManager)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = HttpApiSchemaVersion;
    json["stateVersion"] = renderingManager.stagedStateVersion();

    JsonArray segmentsJson = json["segments"].to<JsonArray>();
    const std::span<const ConfiguredRenderSegmentState> effectiveSegments = renderingManager.effectiveSegments();
    for (const SegmentDefinitionConfig& segmentDefinition : renderingManager.segmentConfig().segments)
    {
        JsonObject entryJson = segmentsJson.add<JsonObject>();
        JsonObject segmentJson = entryJson["segment"].to<JsonObject>();
        writeSegmentDefinition(segmentJson, segmentDefinition);

        const ConfiguredRenderSegmentState* activeState = findSegmentState(effectiveSegments, segmentDefinition.key);
        entryJson["active"] = activeState != nullptr;
        if (activeState != nullptr)
        {
            JsonObject activeStateJson = entryJson["activeState"].to<JsonObject>();
            writeSegmentState(activeStateJson, *activeState);
        }
    }

    return document;
}

[[nodiscard]] bool resolveOutputTypeField(const OutputFactory& outputFactory, const std::string_view type,
                                          std::string& typeField)
{
    JsonDocument catalogSchemaDocument;
    if (deserializeJson(catalogSchemaDocument, outputFactory.catalogOutputConfigSchema()))
    {
        return false;
    }

    for (JsonVariantConst schemaVariant : catalogSchemaDocument["oneOf"].as<JsonArrayConst>())
    {
        const JsonObjectConst schemaObject = schemaVariant.as<JsonObjectConst>();
        const JsonVariantConst typeProperty = schemaObject["properties"]["tp"];
        const JsonVariantConst driverProperty = schemaObject["properties"]["drv"];
        const std::string_view typeConst = typeProperty.isNull() ? "" : (typeProperty["const"] | "");
        const std::string_view driverConst = driverProperty.isNull() ? "" : (driverProperty["const"] | "");
        if (typeConst == type)
        {
            typeField = MsgBus::Rendering::Detail::OutputJsonKeys::Type;
            return true;
        }

        if (driverConst == type)
        {
            typeField = MsgBus::Rendering::Detail::OutputJsonKeys::Driver;
            return true;
        }
    }

    return false;
}

[[nodiscard]] bool parseNormalizedOutput(const JsonObjectConst& json, const OutputFactory& outputFactory,
                                         OutputDefinition& output, std::string& error)
{
    const std::string outputKey = json["outputKey"] | "";
    const std::string type = json["type"] | "";
    if (outputKey.empty())
    {
        error = "Field 'output.outputKey' is required";
        return false;
    }

    if (type.empty())
    {
        error = "Field 'output.type' is required";
        return false;
    }

    JsonDocument document;
    JsonObject rawOutputJson = document.to<JsonObject>();
    const JsonVariantConst configVariant = json["config"].as<JsonVariantConst>();
    if (!configVariant.isNull())
    {
        const JsonObjectConst configJson = configVariant.as<JsonObjectConst>();
        if (configJson.isNull())
        {
            error = "Field 'output.config' must be a JSON object";
            return false;
        }

        rawOutputJson.set(configJson);
    }

    std::string typeField;
    if (!resolveOutputTypeField(outputFactory, type, typeField))
    {
        error = "Field 'output.type' is not a registered output type";
        return false;
    }

    rawOutputJson[MsgBus::Rendering::Detail::OutputJsonKeys::Key] = outputKey;
    rawOutputJson[typeField.c_str()] = type;
    rawOutputJson[MsgBus::Rendering::Detail::OutputJsonKeys::Length] = json["length"] | 0U;

    const std::optional<MsgBus::MessageDispatchError> validationError = outputFactory.validateConfig(rawOutputJson);
    if (validationError.has_value())
    {
        error = validationError->message;
        return false;
    }

    output = OutputDefinition(std::move(document));
    return true;
}

[[nodiscard]] bool parseNamedValueArray(const JsonVariantConst& value,
                                        std::vector<RenderEffectParameterDto>& parameters, std::string& error,
                                        const char* fieldName)
{
    if (value.isNull())
    {
        parameters.clear();
        return true;
    }

    const JsonArrayConst array = value.as<JsonArrayConst>();
    if (array.isNull())
    {
        error = std::string("Field '") + fieldName + "' must be an array";
        return false;
    }

    parameters.clear();
    parameters.reserve(array.size());
    for (JsonVariantConst entryValue : array)
    {
        const JsonObjectConst entryJson = entryValue.as<JsonObjectConst>();
        if (entryJson.isNull())
        {
            error = std::string("Field '") + fieldName + "' entries must be objects";
            return false;
        }

        RenderEffectParameterDto parameter;
        parameter.id = entryJson["id"] | "";
        if (parameter.id.empty())
        {
            error = std::string("Field '") + fieldName + "' entries require 'id'";
            return false;
        }

        parameter.value =
            MsgBus::Rendering::Detail::renderStateParameterValueFromJson(entryJson["value"].as<JsonVariantConst>());
        parameters.push_back(std::move(parameter));
    }

    return true;
}

[[nodiscard]] bool parseEffectStage(const JsonObjectConst& json, ConfiguredRenderEffectStage& stage, std::string& error)
{
    stage.requestedEffectId = json["effectId"] | "";
    if (stage.requestedEffectId.empty())
    {
        error = "Field 'effectStage.effectId' is required";
        return false;
    }

    stage.enabled = json["enabled"].isNull() ? true : static_cast<bool>(json["enabled"] | true);
    return parseNamedValueArray(json["parameters"].as<JsonVariantConst>(), stage.parameterValues, error,
                                "effectStage.parameters");
}

[[nodiscard]] ConfiguredRenderSegmentState makeDefaultConfiguredRenderSegment(const std::string_view segmentKey)
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = std::string(segmentKey);
    segment.enabled = true;
    segment.renderMode = SegmentRenderMode::Effect;
    return segment;
}

void registerDraftRenderingRoutes(HttpServerAdvanced::WebServerConfig& config, RenderingManager& renderingManager,
                                  const OutputFactory& outputFactory)
{
    config
        .on<HttpServerAdvanced::GetRequest>("/api/rendering/output-capabilities",
                                            [&outputFactory](HttpServerAdvanced::HttpContext&) -> HandlerResult
                                            {
                                                return makeJsonResult(
                                                    HttpServerAdvanced::HttpStatus::Ok(),
                                                    buildRenderingOutputCapabilitiesDocument(outputFactory));
                                            })
        .allowMethods("GET");

    config
        .on<HttpServerAdvanced::GetRequest>("/api/rendering/outputs",
                                            [&renderingManager](HttpServerAdvanced::HttpContext&) -> HandlerResult
                                            {
                                                return makeJsonResult(HttpServerAdvanced::HttpStatus::Ok(),
                                                                      buildRenderingOutputsDocument(renderingManager));
                                            })
        .allowMethods("GET");

    config
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/outputs",
            [&renderingManager, &outputFactory](HttpServerAdvanced::HttpContext& context,
                                                JsonDocument&& body) -> HandlerResult
            {
                if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
                {
                    return makeBadRequest("RENDERING_OUTPUT_INVALID_JSON", "Request body is not valid JSON");
                }

                const JsonObjectConst bodyJson = body.as<JsonObjectConst>();
                const JsonObjectConst outputJson = bodyJson["output"].as<JsonObjectConst>();
                if (outputJson.isNull())
                {
                    return makeBadRequest("RENDERING_OUTPUT_INVALID_PAYLOAD", "Field 'output' must be a JSON object");
                }

                OutputDefinition output;
                std::string error;
                if (!parseNormalizedOutput(outputJson, outputFactory, output, error))
                {
                    return makeBadRequest("RENDERING_OUTPUT_INVALID_PAYLOAD", error);
                }

                if (findOutputDefinition(renderingManager, PicoLED::outputKey(output)) != nullptr)
                {
                    return makeConflict("RENDERING_OUTPUT_EXISTS", "An output with that key already exists");
                }

                const uint32_t previousStateVersion = renderingManager.stateVersion();
                if (!renderingManager.addOutput(std::move(output)))
                {
                    return makeConflict("RENDERING_OUTPUT_ADD_FAILED", "Output add was rejected");
                }

                return makeMutationResult("created", renderingManager.stateVersion(), previousStateVersion);
            })
        .allowMethods("POST");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/outputs/?",
            [&renderingManager](HttpServerAdvanced::HttpContext&,
                                httpadv::v1::handlers::RouteParameters&& params) -> HandlerResult
            {
                if (params.empty())
                {
                    return makeNotFound("RENDERING_OUTPUT_NOT_FOUND", "Requested output was not found");
                }

                const OutputDefinition* output = findOutputDefinition(renderingManager, params.front());
                if (output == nullptr)
                {
                    return makeNotFound("RENDERING_OUTPUT_NOT_FOUND", "Requested output was not found");
                }

                return makeJsonResult(HttpServerAdvanced::HttpStatus::Ok(),
                                      buildRenderingOutputDocument(renderingManager, *output));
            })
        .allowMethods("GET");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/outputs/?",
            [&renderingManager](HttpServerAdvanced::HttpContext&,
                                httpadv::v1::handlers::RouteParameters&& params) -> HandlerResult
            {
                if (params.empty())
                {
                    return makeNotFound("RENDERING_OUTPUT_NOT_FOUND", "Requested output was not found");
                }

                const std::string_view outputKey = params.front();
                if (findOutputDefinition(renderingManager, outputKey) == nullptr)
                {
                    return makeNotFound("RENDERING_OUTPUT_NOT_FOUND", "Requested output was not found");
                }

                const uint32_t previousStateVersion = renderingManager.stateVersion();
                if (!renderingManager.removeOutput(outputKey))
                {
                    return makeConflict("RENDERING_OUTPUT_REMOVE_FAILED", "Output remove was rejected");
                }

                return makeMutationResult("deleted", renderingManager.stateVersion(), previousStateVersion);
            })
        .allowMethods("DELETE");

    config
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/segment-definitions",
            [&renderingManager](HttpServerAdvanced::HttpContext& context, JsonDocument&& body) -> HandlerResult
            {
                if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
                {
                    return makeBadRequest("RENDERING_SEGMENT_INVALID_JSON", "Request body is not valid JSON");
                }

                const JsonObjectConst bodyJson = body.as<JsonObjectConst>();
                const JsonObjectConst segmentJson = bodyJson["segment"].as<JsonObjectConst>();
                if (segmentJson.isNull())
                {
                    return makeBadRequest("RENDERING_SEGMENT_INVALID_PAYLOAD", "Field 'segment' must be a JSON object");
                }

                SegmentDefinitionConfig segment;
                segment.key = segmentJson["segmentKey"] | "";
                segment.title = segmentJson["title"] | "";
                if (segment.key.empty() || segment.title.empty())
                {
                    return makeBadRequest("RENDERING_SEGMENT_INVALID_PAYLOAD",
                                          "Fields 'segment.segmentKey' and 'segment.title' are required");
                }

                const JsonArrayConst runsJson = segmentJson["runs"].as<JsonArrayConst>();
                if (runsJson.isNull())
                {
                    return makeBadRequest("RENDERING_SEGMENT_INVALID_PAYLOAD", "Field 'segment.runs' must be an array");
                }

                segment.runs.reserve(runsJson.size());
                for (JsonVariantConst runValue : runsJson)
                {
                    const JsonObjectConst runJson = runValue.as<JsonObjectConst>();
                    if (runJson.isNull())
                    {
                        return makeBadRequest("RENDERING_SEGMENT_INVALID_PAYLOAD",
                                              "Field 'segment.runs' entries must be objects");
                    }

                    SegmentRunConfig run;
                    run.outputKey = runJson["outputKey"] | "";
                    run.physicalStart = runJson["pixelStart"] | 0U;
                    run.physicalLength = runJson["pixelLength"] | 0U;
                    if (run.outputKey.empty())
                    {
                        return makeBadRequest("RENDERING_SEGMENT_INVALID_PAYLOAD",
                                              "Field 'segment.runs[].outputKey' is required");
                    }

                    segment.runs.push_back(std::move(run));
                }

                if (findSegmentDefinition(renderingManager, segment.key) != nullptr)
                {
                    return makeConflict("RENDERING_SEGMENT_EXISTS",
                                        "A segment definition with that key already exists");
                }

                const uint32_t previousStateVersion = renderingManager.stateVersion();
                if (!renderingManager.addSegmentDefinition(std::move(segment)))
                {
                    return makeConflict("RENDERING_SEGMENT_ADD_FAILED", "Segment definition add was rejected");
                }

                return makeMutationResult("created", renderingManager.stateVersion(), previousStateVersion);
            })
        .allowMethods("POST");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segment-definitions/?",
            [&renderingManager](HttpServerAdvanced::HttpContext&,
                                httpadv::v1::handlers::RouteParameters&& params) -> HandlerResult
            {
                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_NOT_FOUND", "Requested segment definition was not found");
                }

                const SegmentDefinitionConfig* segment = findSegmentDefinition(renderingManager, params.front());
                if (segment == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_NOT_FOUND", "Requested segment definition was not found");
                }

                return makeJsonResult(HttpServerAdvanced::HttpStatus::Ok(),
                                      buildRenderingSegmentDefinitionDocument(renderingManager, *segment));
            })
        .allowMethods("GET");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segment-definitions/?",
            [&renderingManager](HttpServerAdvanced::HttpContext&,
                                httpadv::v1::handlers::RouteParameters&& params) -> HandlerResult
            {
                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_NOT_FOUND", "Requested segment definition was not found");
                }

                const std::string_view segmentKey = params.front();
                if (findSegmentDefinition(renderingManager, segmentKey) == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_NOT_FOUND", "Requested segment definition was not found");
                }

                const uint32_t previousStateVersion = renderingManager.stateVersion();
                if (!renderingManager.removeSegmentDefinition(segmentKey))
                {
                    return makeConflict("RENDERING_SEGMENT_REMOVE_FAILED", "Segment definition remove was rejected");
                }

                return makeMutationResult("deleted", renderingManager.stateVersion(), previousStateVersion);
            })
        .allowMethods("DELETE");

    config
        .on<HttpServerAdvanced::GetRequest>("/api/rendering/segment-states",
                                            [&renderingManager](HttpServerAdvanced::HttpContext&) -> HandlerResult
                                            {
                                                return makeJsonResult(
                                                    HttpServerAdvanced::HttpStatus::Ok(),
                                                    buildRenderingSegmentStatesDocument(renderingManager));
                                            })
        .allowMethods("GET");

    config
        .on<HttpServerAdvanced::GetRequest>("/api/rendering/segments/overview",
                                            [&renderingManager](HttpServerAdvanced::HttpContext&) -> HandlerResult
                                            {
                                                return makeJsonResult(
                                                    HttpServerAdvanced::HttpStatus::Ok(),
                                                    buildRenderingSegmentsOverviewDocument(renderingManager));
                                            })
        .allowMethods("GET");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segment-states/?",
            [&renderingManager](HttpServerAdvanced::HttpContext&,
                                httpadv::v1::handlers::RouteParameters&& params) -> HandlerResult
            {
                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const ConfiguredRenderSegmentState* segment =
                    findSegmentState(renderingManager.effectiveSegments(), params.front());
                if (segment == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                return makeJsonResult(HttpServerAdvanced::HttpStatus::Ok(),
                                      buildRenderingSegmentStateDocument(renderingManager, *segment));
            })
        .allowMethods("GET");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segment-states/?",
            [&renderingManager](HttpServerAdvanced::HttpContext&,
                                httpadv::v1::handlers::RouteParameters&& params) -> HandlerResult
            {
                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_NOT_FOUND", "Requested segment definition was not found");
                }

                const std::string_view segmentKey = params.front();
                if (findSegmentDefinition(renderingManager, segmentKey) == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_NOT_FOUND", "Requested segment definition was not found");
                }

                const ConfiguredRenderSegmentState* existing =
                    findSegmentState(renderingManager.effectiveSegments(), segmentKey);
                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.stageSegment(makeDefaultConfiguredRenderSegment(segmentKey)))
                {
                    return makeConflict("SEGMENT_STATE_UPSERT_FAILED", "Segment state update was rejected");
                }

                return makeMutationResult(existing == nullptr ? "created" : "noChange",
                                          renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("PUT");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segment-states/?",
            [&renderingManager](HttpServerAdvanced::HttpContext&,
                                httpadv::v1::handlers::RouteParameters&& params) -> HandlerResult
            {
                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string_view segmentKey = params.front();
                const std::span<const ConfiguredRenderSegmentState> effectiveSegments =
                    renderingManager.effectiveSegments();
                const ConfiguredRenderSegmentState* effectiveState = findSegmentState(effectiveSegments, segmentKey);
                const ConfiguredRenderSegmentState* configuredState =
                    findSegmentState(renderingManager.configuredSegments(), segmentKey);
                if (effectiveState == nullptr && configuredState == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.stageRemoveSegment(segmentKey))
                {
                    return makeConflict("SEGMENT_STATE_REMOVE_FAILED", "Segment state remove was rejected");
                }

                const std::string_view outcome = effectiveState != nullptr ? "deleted" : "noChange";
                return makeMutationResult(outcome, renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("DELETE");

    config
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/segment-states/?/render-mode",
            [&renderingManager](HttpServerAdvanced::HttpContext& context,
                                httpadv::v1::handlers::RouteParameters&& params, JsonDocument&& body) -> HandlerResult
            {
                if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
                {
                    return makeBadRequest("SEGMENT_RENDER_MODE_INVALID_JSON", "Request body is not valid JSON");
                }

                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string_view segmentKey = params.front();
                const ConfiguredRenderSegmentState* existing =
                    findSegmentState(renderingManager.effectiveSegments(), segmentKey);
                if (existing == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                SegmentRenderMode renderMode = SegmentRenderMode::Effect;
                if (!tryParseSegmentRenderMode(body["renderMode"] | "", renderMode))
                {
                    return makeBadRequest("SEGMENT_RENDER_MODE_INVALID", "Field 'renderMode' is invalid");
                }

                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.stageSegmentRenderMode(segmentKey, renderMode))
                {
                    if (existing->renderMode == renderMode)
                    {
                        return makeMutationResult("noChange", renderingManager.stagedStateVersion(),
                                                  previousStateVersion);
                    }

                    return makeConflict("SEGMENT_RENDER_MODE_SET_FAILED", "Segment render mode update was rejected");
                }

                return makeMutationResult("updated", renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("PUT");

    config
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/segment-states/?/enabled",
            [&renderingManager](HttpServerAdvanced::HttpContext& context,
                                httpadv::v1::handlers::RouteParameters&& params, JsonDocument&& body) -> HandlerResult
            {
                if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
                {
                    return makeBadRequest("SEGMENT_ENABLED_INVALID_JSON", "Request body is not valid JSON");
                }

                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string_view segmentKey = params.front();
                const ConfiguredRenderSegmentState* existing =
                    findSegmentState(renderingManager.effectiveSegments(), segmentKey);
                if (existing == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const bool enabled =
                    body["enabled"].isNull() ? existing->enabled : static_cast<bool>(body["enabled"] | false);
                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.stageSegmentEnabled(segmentKey, enabled))
                {
                    if (existing->enabled == enabled)
                    {
                        return makeMutationResult("noChange", renderingManager.stagedStateVersion(),
                                                  previousStateVersion);
                    }

                    return makeConflict("SEGMENT_ENABLED_SET_FAILED", "Segment enabled update was rejected");
                }

                return makeMutationResult("updated", renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("PUT");

    config
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/segment-states/?/palette",
            [&renderingManager](HttpServerAdvanced::HttpContext& context,
                                httpadv::v1::handlers::RouteParameters&& params, JsonDocument&& body) -> HandlerResult
            {
                if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
                {
                    return makeBadRequest("SEGMENT_PALETTE_INVALID_JSON", "Request body is not valid JSON");
                }

                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string_view segmentKey = params.front();
                const ConfiguredRenderSegmentState* existing =
                    findSegmentState(renderingManager.effectiveSegments(), segmentKey);
                if (existing == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string paletteSource = body["paletteSource"] | "";
                if (paletteSource.empty())
                {
                    return makeBadRequest("SEGMENT_PALETTE_INVALID", "Field 'paletteSource' is required");
                }

                std::vector<RenderEffectParameterDto> paletteParameters;
                std::string error;
                if (!parseNamedValueArray(body["paletteParameters"].as<JsonVariantConst>(), paletteParameters, error,
                                          "paletteParameters"))
                {
                    return makeBadRequest("SEGMENT_PALETTE_INVALID", error);
                }

                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.stageSegmentPalette(segmentKey, paletteSource, paletteParameters))
                {
                    if (existing->paletteSource == paletteSource && existing->paletteParameters == paletteParameters)
                    {
                        return makeMutationResult("noChange", renderingManager.stagedStateVersion(),
                                                  previousStateVersion);
                    }

                    return makeConflict("SEGMENT_PALETTE_SET_FAILED", "Segment palette update was rejected");
                }

                return makeMutationResult("updated", renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("PUT");

    config
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/segment-states/?/effect-stages",
            [&renderingManager](HttpServerAdvanced::HttpContext& context,
                                httpadv::v1::handlers::RouteParameters&& params, JsonDocument&& body) -> HandlerResult
            {
                if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
                {
                    return makeBadRequest("SEGMENT_EFFECT_STAGES_INVALID_JSON", "Request body is not valid JSON");
                }

                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string_view segmentKey = params.front();
                const ConfiguredRenderSegmentState* existing =
                    findSegmentState(renderingManager.effectiveSegments(), segmentKey);
                if (existing == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const JsonArrayConst stagesJson = body["effectStages"].as<JsonArrayConst>();
                if (stagesJson.isNull())
                {
                    return makeBadRequest("SEGMENT_EFFECT_STAGES_INVALID", "Field 'effectStages' must be an array");
                }

                std::vector<ConfiguredRenderEffectStage> effectStages;
                effectStages.reserve(stagesJson.size());
                for (JsonVariantConst stageValue : stagesJson)
                {
                    const JsonObjectConst stageJson = stageValue.as<JsonObjectConst>();
                    if (stageJson.isNull())
                    {
                        return makeBadRequest("SEGMENT_EFFECT_STAGES_INVALID",
                                              "Field 'effectStages' entries must be objects");
                    }

                    ConfiguredRenderEffectStage effectStage;
                    std::string error;
                    if (!parseEffectStage(stageJson, effectStage, error))
                    {
                        return makeBadRequest("SEGMENT_EFFECT_STAGES_INVALID", error);
                    }

                    effectStages.push_back(std::move(effectStage));
                }

                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.stageSegmentEffectStages(segmentKey, effectStages))
                {
                    if (existing->effectStages == effectStages)
                    {
                        return makeMutationResult("noChange", renderingManager.stagedStateVersion(),
                                                  previousStateVersion);
                    }

                    return makeConflict("SEGMENT_EFFECT_STAGES_SET_FAILED",
                                        "Segment effect stages update was rejected");
                }

                return makeMutationResult("updated", renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("PUT");

    config
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/segment-states/?/effect-stages/?",
            [&renderingManager](HttpServerAdvanced::HttpContext& context,
                                httpadv::v1::handlers::RouteParameters&& params, JsonDocument&& body) -> HandlerResult
            {
                if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
                {
                    return makeBadRequest("SEGMENT_EFFECT_STAGE_INVALID_JSON", "Request body is not valid JSON");
                }

                if (params.size() < 2U)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string_view segmentKey = params[0];
                const ConfiguredRenderSegmentState* existing =
                    findSegmentState(renderingManager.effectiveSegments(), segmentKey);
                if (existing == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                uint32_t stageIndex = 0;
                const auto parseResult =
                    std::from_chars(params[1].data(), params[1].data() + params[1].size(), stageIndex);
                if (parseResult.ec != std::errc() || parseResult.ptr != params[1].data() + params[1].size())
                {
                    return makeBadRequest("SEGMENT_EFFECT_STAGE_INVALID", "Path parameter 'stageIndex' is invalid");
                }

                const JsonObjectConst effectStageJson = body["effectStage"].as<JsonObjectConst>();
                if (effectStageJson.isNull())
                {
                    return makeBadRequest("SEGMENT_EFFECT_STAGE_INVALID", "Field 'effectStage' must be a JSON object");
                }

                ConfiguredRenderEffectStage effectStage;
                std::string error;
                if (!parseEffectStage(effectStageJson, effectStage, error))
                {
                    return makeBadRequest("SEGMENT_EFFECT_STAGE_INVALID", error);
                }

                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.stageSegmentEffectStage(segmentKey, stageIndex, effectStage))
                {
                    if (stageIndex < existing->effectStages.size() && existing->effectStages[stageIndex] == effectStage)
                    {
                        return makeMutationResult("noChange", renderingManager.stagedStateVersion(),
                                                  previousStateVersion);
                    }

                    return makeConflict("SEGMENT_EFFECT_STAGE_SET_FAILED", "Segment effect stage update was rejected");
                }

                return makeMutationResult("updated", renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("PUT");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/segment-states/?/effect-stages/?",
            [&renderingManager](HttpServerAdvanced::HttpContext&,
                                httpadv::v1::handlers::RouteParameters&& params) -> HandlerResult
            {
                if (params.size() < 2U)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string_view segmentKey = params[0];
                const ConfiguredRenderSegmentState* existing =
                    findSegmentState(renderingManager.effectiveSegments(), segmentKey);
                if (existing == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                uint32_t stageIndex = 0;
                const auto parseResult =
                    std::from_chars(params[1].data(), params[1].data() + params[1].size(), stageIndex);
                if (parseResult.ec != std::errc() || parseResult.ptr != params[1].data() + params[1].size())
                {
                    return makeBadRequest("SEGMENT_EFFECT_STAGE_INVALID", "Path parameter 'stageIndex' is invalid");
                }

                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.stageRemoveSegmentEffectStage(segmentKey, stageIndex))
                {
                    if (stageIndex >= existing->effectStages.size())
                    {
                        return makeNotFound("SEGMENT_EFFECT_STAGE_NOT_FOUND", "Requested effect stage was not found");
                    }

                    return makeConflict("SEGMENT_EFFECT_STAGE_REMOVE_FAILED",
                                        "Segment effect stage remove was rejected");
                }

                return makeMutationResult("deleted", renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("DELETE");

    config
        .on<HttpServerAdvanced::Json>(
            "/api/rendering/segment-states/?/display",
            [&renderingManager](HttpServerAdvanced::HttpContext& context,
                                httpadv::v1::handlers::RouteParameters&& params, JsonDocument&& body) -> HandlerResult
            {
                if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
                {
                    return makeBadRequest("SEGMENT_DISPLAY_INVALID_JSON", "Request body is not valid JSON");
                }

                if (params.empty())
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                const std::string_view segmentKey = params.front();
                if (findSegmentState(renderingManager.effectiveSegments(), segmentKey) == nullptr)
                {
                    return makeNotFound("RENDERING_SEGMENT_STATE_NOT_FOUND", "Requested segment state was not found");
                }

                std::vector<Color> colors;
                std::string error;
                if (!MsgBus::Rendering::Detail::decodeDisplayColors(body["colors"] | "", colors, error))
                {
                    return makeBadRequest("SEGMENT_DISPLAY_INVALID", error);
                }

                const uint32_t stateVersion = renderingManager.stateVersion();
                if (!renderingManager.setSegmentDisplay(segmentKey, std::move(colors)))
                {
                    return makeConflict("SEGMENT_DISPLAY_SET_FAILED", "Segment display update was rejected");
                }

                return makeMutationResult("updated", stateVersion, stateVersion);
            })
        .allowMethods("PUT");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/draft/apply",
            [&renderingManager](HttpServerAdvanced::HttpContext&) -> HandlerResult
            {
                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.hasStagedSegments())
                {
                    return makeMutationResult("noChange", renderingManager.stateVersion(), previousStateVersion);
                }

                if (!renderingManager.applyStagedSegments())
                {
                    return makeConflict("RENDERING_DRAFT_APPLY_FAILED", "Rendering draft apply was rejected");
                }

                return makeMutationResult("applied", renderingManager.stateVersion(), previousStateVersion);
            })
        .allowMethods("POST");

    config
        .on<HttpServerAdvanced::GetRequest>(
            "/api/rendering/draft/discard",
            [&renderingManager](HttpServerAdvanced::HttpContext&) -> HandlerResult
            {
                const uint32_t previousStateVersion = renderingManager.stagedStateVersion();
                if (!renderingManager.hasStagedSegments())
                {
                    return makeMutationResult("noChange", renderingManager.stateVersion(), previousStateVersion);
                }

                if (!renderingManager.discardStagedSegments())
                {
                    return makeConflict("RENDERING_DRAFT_DISCARD_FAILED", "Rendering draft discard was rejected");
                }

                return makeMutationResult("discarded", renderingManager.stagedStateVersion(), previousStateVersion);
            })
        .allowMethods("POST");
}

[[nodiscard]] std::optional<JsonDocument>
buildQueryPayload(const HttpServerAdvanced::HttpContext& context,
                  const PicoLED::MsgBus::Control::TransportBindingDescriptor& binding)
{
    JsonDocument document;
    JsonObject payload = document.to<JsonObject>();

    for (const PicoLED::MsgBus::Control::TransportBindingParameter& parameter : binding.parameters)
    {
        if (parameter.sourceKind != "query")
        {
            return std::nullopt;
        }

        const std::optional<std::string> value = context.uriView().queryView().get(parameter.sourceName);
        if (!value.has_value())
        {
            if (parameter.required)
            {
                return std::nullopt;
            }

            continue;
        }

        payload[parameter.payloadField.c_str()] = value->c_str();
    }

    return document;
}

[[nodiscard]] bool mergeQueryPayload(JsonDocument& payloadDocument, const HttpServerAdvanced::HttpContext& context,
                                     const PicoLED::MsgBus::Control::TransportBindingDescriptor& binding)
{
    if (binding.parameters.empty())
    {
        return true;
    }

    JsonDocument queryPayloadDocument;
    JsonObject queryPayload = queryPayloadDocument.to<JsonObject>();

    for (const PicoLED::MsgBus::Control::TransportBindingParameter& parameter : binding.parameters)
    {
        if (parameter.sourceKind != "query")
        {
            return false;
        }

        const std::optional<std::string> value = context.uriView().queryView().get(parameter.sourceName);
        if (!value.has_value())
        {
            continue;
        }

        queryPayload[parameter.payloadField.c_str()] = value->c_str();
    }

    JsonObject payload = payloadDocument.as<JsonObject>();
    if (payload.isNull())
    {
        payload = payloadDocument.to<JsonObject>();
    }

    for (JsonPairConst keyValue : queryPayloadDocument.as<JsonObjectConst>())
    {
        if (payload[keyValue.key().c_str()].isNull())
        {
            payload[keyValue.key().c_str()] = keyValue.value();
        }
    }

    return true;
}

[[nodiscard]] HandlerResult dispatchHttpBinding(MessageBus& messageBus,
                                                const PicoLED::MsgBus::MessageRegistrationDescriptor& registration,
                                                const PicoLED::MsgBus::Control::TransportBindingDescriptor& binding,
                                                JsonDocument payloadDocument)
{
    JsonDocument requestDocument;
    JsonObject requestJson = requestDocument.to<JsonObject>();
    requestJson["messageId"] = registration.messageId.c_str();

    const JsonObjectConst payload = payloadDocument.as<JsonObjectConst>();
    if (!payload.isNull())
    {
        requestJson["payload"] = payload;
    }

    const JsonDocument responseDocument =
        messageBus.dispatchToJsonDocument(requestDocument.as<JsonObjectConst>(), HttpSource);
    const JsonObjectConst responseJson = responseDocument.as<JsonObjectConst>();
    if (!(responseJson["ok"] | false))
    {
        return makeJsonResult(errorStatusForCode(responseJson["code"] | "MSG_DISPATCH_FAILED"), responseDocument);
    }

    const HttpServerAdvanced::HttpStatus status = successStatusForBinding(binding.successSemantic);
    if (status == HttpServerAdvanced::HttpStatus::NoContent())
    {
        return HttpServerAdvanced::HandlerResult::responseResult(
            HttpServerAdvanced::StringResponse::create(status, std::string_view{"text/plain"}, std::string_view{""}));
    }

    JsonDocument responseBody;
    const JsonVariantConst payloadJson = responseJson["payload"].as<JsonVariantConst>();
    if (payloadJson.isNull())
    {
        responseBody.to<JsonObject>();
    }
    else
    {
        responseBody.set(payloadJson);
    }

    return makeJsonResult(status, responseBody);
}

[[nodiscard]] bool registerHttpBinding(HttpServerAdvanced::WebServerConfig& config, MessageBus& messageBus,
                                       const PicoLED::MsgBus::MessageRegistrationDescriptor& registration,
                                       const PicoLED::MsgBus::Control::TransportBindingDescriptor& binding,
                                       Logger* logger)
{
    const std::string route = mountApiRoute(binding.addressTemplate);

    if (binding.bindingKind == "rest.GET")
    {
        const HttpServerAdvanced::GetRequest::InvocationWithoutParams handler =
            [&messageBus, registration, binding](HttpServerAdvanced::HttpContext& context) -> HandlerResult
        {
            JsonDocument emptyPayload;
            std::optional<JsonDocument> payloadDocument;
            if (!binding.parameters.empty())
            {
                payloadDocument = buildQueryPayload(context, binding);
                if (!payloadDocument.has_value())
                {
                    return makeJsonResult(HttpServerAdvanced::HttpStatus::BadRequest(),
                                          makeHttpErrorBody(MessageRequestInvalidCode,
                                                            "Required query parameters are missing or unsupported"));
                }
            }

            return dispatchHttpBinding(messageBus, registration, binding,
                                       payloadDocument.has_value() ? std::move(*payloadDocument)
                                                                   : std::move(emptyPayload));
        };

        config.on<HttpServerAdvanced::GetRequest>(route.c_str(), handler);
        return true;
    }

    if (binding.bindingKind == "rest.POST" || binding.bindingKind == "rest.PUT" || binding.bindingKind == "rest.DELETE")
    {
        const HttpServerAdvanced::Json::InvocationWithoutParams handler =
            [&messageBus, registration, binding](HttpServerAdvanced::HttpContext& context,
                                                 JsonDocument&& body) -> HandlerResult
        {
            if (HttpServerAdvanced::Json::deserializationError(context) != nullptr)
            {
                return makeJsonResult(HttpServerAdvanced::HttpStatus::BadRequest(),
                                      makeHttpErrorBody(MessageRequestInvalidCode, "Request body is not valid JSON"));
            }

            JsonObjectConst payload = body.as<JsonObjectConst>();
            if (!body.as<JsonVariantConst>().isNull() && payload.isNull())
            {
                return makeJsonResult(
                    HttpServerAdvanced::HttpStatus::BadRequest(),
                    makeHttpErrorBody(MessageRequestInvalidCode, "Request body must be a JSON object"));
            }

            if (!mergeQueryPayload(body, context, binding))
            {
                return makeJsonResult(HttpServerAdvanced::HttpStatus::BadRequest(),
                                      makeHttpErrorBody(MessageRequestInvalidCode,
                                                        "Required query parameters are missing or unsupported"));
            }

            return dispatchHttpBinding(messageBus, registration, binding, std::move(body));
        };

        config.on<HttpServerAdvanced::Json>(route.c_str(), handler);
        return true;
    }

    if (logger != nullptr)
    {
        logger->warn("HTTP module skipped unsupported transport binding kind",
                     std::string("http-binding:") + binding.bindingKind);
    }

    return false;
}

void registerGeneratedHttpRoutes(HttpServerAdvanced::WebServerConfig& config, MessageBus& messageBus, Logger* logger)
{
    for (const PicoLED::MsgBus::MessageRegistrationDescriptor& registration : messageBus.registeredMessages())
    {
        for (const PicoLED::MsgBus::Control::TransportBindingDescriptor& binding : registration.transportBindings)
        {
            if (binding.addressTemplate.starts_with("/rendering"))
            {
                continue;
            }

            if (binding.transportId != "http")
            {
                continue;
            }

            const bool registered = registerHttpBinding(config, messageBus, registration, binding, logger);
            (void)registered;
        }
    }
}

} // namespace

HttpModule::HttpModule() : Module(ModuleName, HttpModuleRank, false)
{
}

HttpModule::~HttpModule() = default;

bool HttpModule::initialize(ServiceRegistry& services)
{
    logger_ = services.find<Logger>(ServiceRegistry::LoggerServiceTag);
    transportFactory_ = services.find<ITransportFactory>(ServiceRegistry::NetworkTransportFactoryServiceTag);
    messageBus_ = services.find<MessageBus>(ServiceRegistry::MessageBusServiceTag);
    renderingManager_ = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    outputFactory_ = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    listenPort_ = services.find<uint16_t>(ServiceRegistry::HttpListenPortServiceTag);
    return true;
}

bool HttpModule::configure(ServiceRegistry& services)
{
    if (server_ != nullptr)
    {
        publishServices(services);
        return true;
    }

    if (transportFactory_ == nullptr)
    {
        transportFactory_ = services.find<ITransportFactory>(ServiceRegistry::NetworkTransportFactoryServiceTag);
    }

    if (messageBus_ == nullptr)
    {
        messageBus_ = services.find<MessageBus>(ServiceRegistry::MessageBusServiceTag);
    }

    if (renderingManager_ == nullptr)
    {
        renderingManager_ = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    }

    if (outputFactory_ == nullptr)
    {
        outputFactory_ = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    }

    if (tasks_ == nullptr)
    {
        tasks_ = services.find<Tasks>(ServiceRegistry::TasksServiceTag);
    }

    if (listenPort_ == nullptr)
    {
        listenPort_ = services.find<uint16_t>(ServiceRegistry::HttpListenPortServiceTag);
    }

    if (transportFactory_ == nullptr)
    {
        return false;
    }

    if (messageBus_ != nullptr)
    {
        const bool attached = messageBus_->appendTransportBindings(MsgBus::Control::GetControlCatalogMessage::MessageId,
                                                                   ControlCatalogHttpBindings);
        if (!attached)
        {
            return false;
        }
    }

    const uint16_t listenPort = (listenPort_ != nullptr && *listenPort_ != 0) ? *listenPort_ : DefaultHttpPort;
    std::unique_ptr<HttpServerAdvanced::IServer> listener = transportFactory_->createServer(listenPort);
    if (listener == nullptr)
    {
        if (logger_ != nullptr)
        {
            logger_->warn("HTTP module could not create transport listener",
                          std::string("module:") + std::string(ModuleName) + ":port=" + std::to_string(listenPort));
        }
        return false;
    }

    auto server = std::make_unique<FriendlyHttpServer>(std::move(listener));
    if (!server)
    {
        return false;
    }

    server_ = std::move(server);
    publishServices(services);

    if (!configureRoutes())
    {
        server_.reset();
        return false;
    }

    return true;
}

bool HttpModule::start(ServiceRegistry& services)
{
    publishServices(services);

    if (server_ == nullptr || started_)
    {
        return true;
    }

    server_->begin();
    started_ = true;

    if (!taskRegistered_)
    {
        if (!registerHttpTask())
        {
            server_->end();
            started_ = false;
            return false;
        }

        taskRegistered_ = true;
    }

    if (logger_ != nullptr)
    {
        const uint16_t listenPort = (listenPort_ != nullptr && *listenPort_ != 0) ? *listenPort_ : DefaultHttpPort;
        logger_->info("HTTP module listener started",
                      std::string("module:") + std::string(ModuleName) + ":port=" + std::to_string(listenPort));
#if PICOLED_PLATFORM_NATIVE
        logger_->info(std::string("Native app ready at ") + buildLocalRuntimeUrl(listenPort),
                      std::string("module:") + std::string(ModuleName) + ":url");
#endif
    }

    return true;
}

void HttpModule::shutdown(ServiceRegistry& services)
{
    publishServices(services);

    if (server_ == nullptr || !started_)
    {
        return;
    }

    server_->end();
    started_ = false;
}

bool HttpModule::registerHttpTask()
{
    if (tasks_ == nullptr || taskRegistered_)
    {
        return tasks_ != nullptr;
    }

    return tasks_->registerTask(
        std::string(HttpTaskName), std::string(HttpTaskOwner),
        [this](std::stop_token stopToken)
        {
            while (!stopToken.stop_requested())
            {
                if (server_ != nullptr && started_)
                {
                    server_->handleClient();
                }

                pauseHttpTask();
            }
        },
        HttpTaskStackSize, HttpTaskPriority, KernelTaskCore::Core0);
}

bool HttpModule::configureRoutes()
{
    auto* webServer = dynamic_cast<FriendlyHttpServer*>(server_.get());
    if (webServer == nullptr)
    {
        return false;
    }

    HttpServerAdvanced::WebServerConfig& config = webServer->cfg();

    const HttpServerAdvanced::GetRequest::InvocationWithoutParams healthHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"text/plain"}, std::string_view{"ok"}));
    };
    config.on<HttpServerAdvanced::GetRequest>("/api/health", healthHandler);

    const HttpServerAdvanced::GetRequest::InvocationWithoutParams rootHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"text/plain"},
            std::string_view{"PicoLED HTTP module online"}));
    };
    config.on<HttpServerAdvanced::GetRequest>("/api/", rootHandler);

    if (messageBus_ != nullptr)
    {
        registerGeneratedHttpRoutes(config, *messageBus_, logger_);
    }

    if (renderingManager_ != nullptr && outputFactory_ != nullptr)
    {
        registerDraftRenderingRoutes(config, *renderingManager_, *outputFactory_);
    }

    const HttpServerAdvanced::IHttpHandler::InvocationCallback notFoundHandler =
        [](HttpServerAdvanced::HttpContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::NotFound(), std::string_view{"text/plain"}, std::string_view{"Not Found"}));
    };
    config.onNotFound(notFoundHandler);
    return true;
}

void HttpModule::publishServices(ServiceRegistry& services)
{
    services.set(ServiceRegistry::HttpServerServiceTag, server_.get());

    auto* webServer = dynamic_cast<FriendlyHttpServer*>(server_.get());
    if (webServer != nullptr)
    {
        services.set(ServiceRegistry::HttpServerConfigServiceTag, &webServer->cfg());
    }
}

} // namespace PicoLED
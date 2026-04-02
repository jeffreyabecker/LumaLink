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
#include "kernel/Tasks.h"
#include "observability/Logger.h"
#include "platform/ITransportFactory.h"
#include "render/OutputFactory.h"
#include "render/RenderingJsonSupport.h"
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
constexpr std::string_view ApiPrefix = "/api";
constexpr std::string_view HttpTaskName = "http.loop";
constexpr std::string_view HttpTaskOwner = "http";
constexpr uint32_t HttpApiSchemaVersion = 1;

[[nodiscard]] std::string buildLocalRuntimeUrl(const uint16_t listenPort)
{
    return std::string("http://localhost:") + std::to_string(listenPort) + '/';
}

using HandlerResult = HttpServerAdvanced::IHttpHandler::HandlerResult;

void pauseHttpTask()
{
#if PICOLED_PLATFORM_ARDUINO
    vTaskDelay(pdMS_TO_TICKS(1));
#elif PICOLED_PLATFORM_NATIVE
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
#endif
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
    if (!source[RenderingJson::Detail::OutputJsonKeys::Type].isNull())
    {
        type = source[RenderingJson::Detail::OutputJsonKeys::Type].as<std::string>();
    }
    else if (!source[RenderingJson::Detail::OutputJsonKeys::Driver].isNull())
    {
        type = source[RenderingJson::Detail::OutputJsonKeys::Driver].as<std::string>();
    }

    json["type"] = type;
    json["length"] = source[RenderingJson::Detail::OutputJsonKeys::Length] | 0U;

    JsonObject configJson = json["config"].to<JsonObject>();
    for (JsonPairConst keyValue : source)
    {
        const std::string_view key = keyValue.key().c_str();
        if (key == RenderingJson::Detail::OutputJsonKeys::Key ||
            key == RenderingJson::Detail::OutputJsonKeys::Type ||
            key == RenderingJson::Detail::OutputJsonKeys::Driver ||
            key == RenderingJson::Detail::OutputJsonKeys::Length)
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

void registerDraftRenderingRoutes(HttpServerAdvanced::WebServerConfig& config, RenderingManager& renderingManager,
                                  const OutputFactory& outputFactory)
{

    (void)config;
    (void)renderingManager;
    (void)outputFactory;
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
    renderingManager_ = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    outputFactory_ = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    tasks_ = services.find<Tasks>(ServiceRegistry::TasksServiceTag);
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
        [](httpadv::v1::core::HttpRequestContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"text/plain"}, std::string_view{"ok"}));
    };
    config.on<HttpServerAdvanced::GetRequest>("/api/health", healthHandler);

    const HttpServerAdvanced::GetRequest::InvocationWithoutParams rootHandler =
        [](httpadv::v1::core::HttpRequestContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
    {
        return HttpServerAdvanced::HandlerResult::responseResult(HttpServerAdvanced::StringResponse::create(
            HttpServerAdvanced::HttpStatus::Ok(), std::string_view{"text/plain"},
            std::string_view{"PicoLED HTTP module online"}));
    };
    config.on<HttpServerAdvanced::GetRequest>("/api/", rootHandler);

    if (renderingManager_ != nullptr && outputFactory_ != nullptr)
    {
        registerDraftRenderingRoutes(config, *renderingManager_, *outputFactory_);
    }

    const HttpServerAdvanced::IHttpHandler::InvocationCallback notFoundHandler =
        [](httpadv::v1::core::HttpRequestContext&) -> HttpServerAdvanced::IHttpHandler::HandlerResult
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

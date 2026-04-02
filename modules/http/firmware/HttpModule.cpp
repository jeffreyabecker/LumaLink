#include "modules/http/firmware/HttpModule.h"

#include "platform/HttpServerAdvancedCompat.h"

#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <stop_token>

#include "PicoLedBuild.h"

#include "msgbus/MessageBus.h"
#include "kernel/Tasks.h"
#include "observability/Logger.h"
#include "platform/ITransportFactory.h"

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
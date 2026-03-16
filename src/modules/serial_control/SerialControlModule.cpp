#include "modules/serial_control/SerialControlModule.h"

#include <array>
#include <optional>
#include <utility>

#include "control/ControlCatalogProvider.h"
#include "control/QueryBus.h"
#include "kernel/Kernel.h"
#include "modules/serial_control/queries/GetSerialControlDiscoveryQuery.h"
#include "modules/serial_control/queries/GetSerialControlStatusQuery.h"
#include "modules/serial_control/readmodels/SerialControlDiscoveryReadModel.h"
#include "modules/serial_control/readmodels/SerialControlStatusReadModel.h"
#include "observability/Logger.h"

#ifndef NATIVE_BUILD
#include <Arduino.h>
#include "util/FreeRTOS.h"
#include <task.h>
#endif

namespace PicoLED
{

namespace
{

#ifndef PICOLED_SERIAL_CONTROL_TASK_STACK_SIZE
#define PICOLED_SERIAL_CONTROL_TASK_STACK_SIZE (4096)
#endif
static constexpr uint32_t SerialControlTaskStackSize = PICOLED_SERIAL_CONTROL_TASK_STACK_SIZE;

#ifndef PICOLED_SERIAL_CONTROL_TASK_PRIORITY
#define PICOLED_SERIAL_CONTROL_TASK_PRIORITY (1)
#endif
static constexpr uint32_t SerialControlTaskPriority = PICOLED_SERIAL_CONTROL_TASK_PRIORITY;

#ifndef PICOLED_SERIAL_CONTROL_MAX_FRAME_BYTES
#define PICOLED_SERIAL_CONTROL_MAX_FRAME_BYTES (512)
#endif
static constexpr std::size_t SerialControlMaxFrameBytes = PICOLED_SERIAL_CONTROL_MAX_FRAME_BYTES;

static constexpr std::string_view SerialControlModuleName = "serial.control";
static constexpr std::string_view SerialControlAdapterId = "serial";
static constexpr std::string_view SerialControlBoundInterface = "Serial";
static constexpr std::string_view SerialControlTransport = "arduino.serial";

[[nodiscard]] uint32_t serialControlStateVersion(Kernel& kernel)
{
    const uint32_t controlCatalogGeneration = kernel.controlCatalog().catalogGeneration();
    const uint32_t moduleCatalogGeneration = kernel.modules().catalogGeneration();
    return controlCatalogGeneration > moduleCatalogGeneration ? controlCatalogGeneration : moduleCatalogGeneration;
}

[[nodiscard]] bool serialControlHealthy(Kernel& kernel)
{
    Module* module = kernel.modules().find(SerialControlModuleName);
    return module != nullptr && module->isEnabled();
}

[[nodiscard]] std::string serialControlModuleStatus(Kernel& kernel)
{
    return serialControlHealthy(kernel) ? std::string("healthy") : std::string("disabled");
}

[[maybe_unused]] void logSerialTransportFailure(Kernel* kernel, std::string_view code, std::string_view message,
                                                uint32_t correlationId)
{
    if (kernel == nullptr)
    {
        return;
    }

    std::string formattedMessage = "Serial control transport failure: code=";
    formattedMessage += code;
    formattedMessage += ", message=";
    formattedMessage += message;
    kernel->logger().warn(std::move(formattedMessage), std::string("module:serial.control"), correlationId);
}

[[nodiscard]] CommandContext makeSerialContext(const ControlRequestEnvelope& request)
{
    return CommandContext{
        .source = ControlSource::Serial,
        .correlationId = request.correlationId,
        .timestampMs = currentTimeMs(),
        .actor = request.actor.empty() ? std::string(SerialControlModuleName) : request.actor,
    };
}

void logSerialFailure(Kernel& kernel, const ControlResponseEnvelope& response, std::string_view stage,
                      std::string_view requestId = {}, const std::optional<ControlContractKind> kind = std::nullopt)
{
    std::string message = "Serial control failure: stage=";
    message += stage;
    message += ", code=";
    message += response.code;

    if (kind.has_value())
    {
        message += ", kind=";
        message += controlContractKindName(*kind);
    }

    if (!requestId.empty())
    {
        message += ", id=";
        message += requestId;
    }

    if (!response.message.empty())
    {
        message += ", message=";
        message += response.message;
    }

    kernel.logger().warn(std::move(message), std::string("module:serial.control"), response.correlationId);
}

} // namespace

using namespace SerialControl;

class SerialControlModule::StatusQueryHandler
    : public IQueryHandler<GetSerialControlStatusQuery, SerialControlStatusReadModel>
{
  public:
    void bind(Kernel& kernel) { kernel_ = &kernel; }

    QueryResult<SerialControlStatusReadModel> execute(const GetSerialControlStatusQuery&,
                                                      const QueryContext& context) override
    {
        SerialControlStatusReadModel model;
        if (kernel_ != nullptr)
        {
            model.stateVersion = serialControlStateVersion(*kernel_);
            model.healthy = serialControlHealthy(*kernel_);
            model.adapterId = std::string(SerialControlAdapterId);
            model.boundInterface = std::string(SerialControlBoundInterface);
            model.moduleStatus = serialControlModuleStatus(*kernel_);
        }

        return QueryResult<SerialControlStatusReadModel>::success(model, context.correlationId,
                                                                  "Serial control status");
    }

  private:
    Kernel* kernel_ = nullptr;
};

class SerialControlModule::DiscoveryQueryHandler
    : public IQueryHandler<GetSerialControlDiscoveryQuery, SerialControlDiscoveryReadModel>
{
  public:
    void bind(Kernel& kernel) { kernel_ = &kernel; }

    QueryResult<SerialControlDiscoveryReadModel> execute(const GetSerialControlDiscoveryQuery&,
                                                         const QueryContext& context) override
    {
        if (kernel_ == nullptr)
        {
            return QueryResult<SerialControlDiscoveryReadModel>::failure(
                context.correlationId, "SERIAL_CONTROL_UNAVAILABLE", "Serial control discovery is not initialized");
        }

        SerialControlDiscoveryReadModel model;
        model.stateVersion = serialControlStateVersion(*kernel_);
        model.healthy = serialControlHealthy(*kernel_);
        model.adapterId = std::string(SerialControlAdapterId);
        model.moduleName = std::string(SerialControlModuleName);
        model.boundInterface = std::string(SerialControlBoundInterface);
        model.transport = std::string(SerialControlTransport);
        model.moduleStatus = serialControlModuleStatus(*kernel_);
        model.controlCatalogGeneration = kernel_->controlCatalog().catalogGeneration();
        model.moduleCatalogGeneration = kernel_->modules().catalogGeneration();
        model.capabilities = {
            "dispatch.command", "dispatch.query",  "catalog.query",
            "status.query",     "discovery.query", "line-delimited-json",
        };
        model.commands = kernel_->commands().registeredTypeKeysForOwner(SerialControlModuleName);
        model.queries = kernel_->queries().registeredTypeKeysForOwner(SerialControlModuleName);

        return QueryResult<SerialControlDiscoveryReadModel>::success(model, context.correlationId,
                                                                     "Serial control discovery");
    }

  private:
    Kernel* kernel_ = nullptr;
};

class SerialControlModule::State
{
  public:
    void bind(Kernel& kernel) { kernel_ = &kernel; }

    bool registerIoTask(Kernel& kernel, std::string_view owner)
    {
        bind(kernel);

        KernelTaskRegistration task;
        task.name = std::string(owner) + ".io";
        task.owner = std::string(owner);
        task.stackSizeWords = SerialControlTaskStackSize;
        task.priority = SerialControlTaskPriority;
        task.coreAffinity = KernelTaskCore::Core0;
        task.entryPoint = &State::taskEntryPoint;
        task.context = this;
        return kernel.registerTask(std::move(task));
    }

    static void taskEntryPoint(void* context)
    {
#ifdef NATIVE_BUILD
        (void)context;
#else
        auto* state = static_cast<State*>(context);
        if (state == nullptr)
        {
            vTaskDelete(nullptr);
            return;
        }

        for (;;)
        {
            state->pollSerialIo();
            vTaskDelay(pdMS_TO_TICKS(1));
        }
#endif
    }

  private:
#ifndef NATIVE_BUILD
    void pollSerialIo()
    {
        while (Serial.available() > 0)
        {
            const int value = Serial.read();
            if (value < 0)
            {
                return;
            }

            const char character = static_cast<char>(value);
            if (droppingFrame_)
            {
                if (character == '\n')
                {
                    droppingFrame_ = false;
                }
                continue;
            }

            if (character == '\r')
            {
                continue;
            }

            if (character == '\n')
            {
                processBufferedFrame();
                continue;
            }

            if (buffer_.size() >= SerialControlMaxFrameBytes)
            {
                buffer_.clear();
                droppingFrame_ = true;
                const ControlResponseEnvelope response = makeErrorResponseEnvelope(
                    0, "CTL_FRAME_TOO_LARGE", "Serial control frame exceeded the configured maximum size",
                    kernel_ != nullptr ? std::optional<uint32_t>(kernel_->controlCatalog().catalogGeneration())
                                       : std::nullopt);
                logSerialTransportFailure(kernel_, response.code, response.message, response.correlationId);
                writeResponse(response);
                continue;
            }

            buffer_.push_back(character);
        }
    }

    void processBufferedFrame()
    {
        if (buffer_.empty() || kernel_ == nullptr)
        {
            buffer_.clear();
            return;
        }

        const std::string request = std::move(buffer_);
        buffer_.clear();

        const std::string response = SerialControlModule::handleJsonRequestAsJson(*kernel_, request);
        Serial.println(response.c_str());
    }

    void writeResponse(const ControlResponseEnvelope& envelope)
    {
        const JsonDocument document = toJsonDocument(envelope);
        std::string responseJson;
        serializeJson(document, responseJson);
        Serial.println(responseJson.c_str());
    }

    std::string buffer_;
    bool droppingFrame_ = false;
#endif

    Kernel* kernel_ = nullptr;
};

ControlResponseEnvelope SerialControlModule::handleRequest(Kernel& kernel, const ControlRequestEnvelope& request)
{
    if (request.kind == ControlContractKind::Event)
    {
        const ControlResponseEnvelope response = makeErrorResponseEnvelope(
            request.correlationId, "CTL_NOT_SUPPORTED", "Event dispatch is not supported by serial control",
            kernel.controlCatalog().catalogGeneration());
        logSerialFailure(kernel, response, "dispatch", request.id, request.kind);
        return response;
    }

    const ControlResponseEnvelope response = kernel.controlDispatcher().dispatch(request, makeSerialContext(request));
    if (!response.ok)
    {
        logSerialFailure(kernel, response, "dispatch", request.id, request.kind);
    }

    return response;
}

ControlResponseEnvelope SerialControlModule::handleJsonRequest(Kernel& kernel, const std::string_view requestJson)
{
    JsonDocument requestDocument;
    if (deserializeJson(requestDocument, requestJson) != DeserializationError::Ok)
    {
        const ControlResponseEnvelope response = makeErrorResponseEnvelope(
            0, "CTL_PARSE_FAILED", "Request JSON could not be parsed", kernel.controlCatalog().catalogGeneration());
        logSerialFailure(kernel, response, "parse");
        return response;
    }

    const ControlRequestParseResult parseResult = parseControlRequestEnvelope(requestDocument);
    if (!parseResult.envelope.has_value())
    {
        const ControlResponseEnvelope response = makeErrorResponseEnvelope(
            0, parseResult.code.empty() ? std::string("CTL_REQUEST_INVALID") : parseResult.code,
            parseResult.message.empty() ? std::string("Request envelope is invalid") : parseResult.message,
            kernel.controlCatalog().catalogGeneration());
        logSerialFailure(kernel, response, "envelope");
        return response;
    }

    return handleRequest(kernel, *parseResult.envelope);
}

std::string SerialControlModule::handleJsonRequestAsJson(Kernel& kernel, const std::string_view requestJson)
{
    const ControlResponseEnvelope response = handleJsonRequest(kernel, requestJson);
    const JsonDocument responseDocument = toJsonDocument(response);
    std::string responseJson;
    serializeJson(responseDocument, responseJson);
    return responseJson;
}

SerialControlModule::SerialControlModule() : Module("serial.control", 0, false, true), state_(std::make_unique<State>())
{
    static StatusQueryHandler statusHandler;
    static DiscoveryQueryHandler discoveryHandler;
    statusHandler_ = &statusHandler;
    discoveryHandler_ = &discoveryHandler;
}

SerialControlModule::~SerialControlModule() = default;

bool SerialControlModule::setup(Kernel& kernel)
{
    statusHandler_->bind(kernel);
    discoveryHandler_->bind(kernel);

    return kernel.queries().registerHandler<GetSerialControlStatusQuery, SerialControlStatusReadModel>(
               name(), *statusHandler_) &&
           kernel.queries().registerHandler<GetSerialControlDiscoveryQuery, SerialControlDiscoveryReadModel>(
               name(), *discoveryHandler_) &&
           kernel.controlDispatcher().registerQuery<GetSerialControlStatusQuery, SerialControlStatusReadModel>(
               name()) &&
           kernel.controlDispatcher().registerQuery<GetSerialControlDiscoveryQuery, SerialControlDiscoveryReadModel>(
               name()) &&
           kernel.controlCatalog().registerQueryContract<GetSerialControlStatusQuery, SerialControlStatusReadModel>(
               name()) &&
           kernel.controlCatalog()
               .registerQueryContract<GetSerialControlDiscoveryQuery, SerialControlDiscoveryReadModel>(name());
}

bool SerialControlModule::begin(Kernel& kernel)
{
    return state_ != nullptr && state_->registerIoTask(kernel, name());
}

} // namespace PicoLED
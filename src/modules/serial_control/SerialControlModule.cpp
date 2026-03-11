#include "modules/serial_control/SerialControlModule.h"

#include <utility>

#include "control/support/ControlSupport.h"
#include "control/ControlCatalogProvider.h"
#include "control/QueryBus.h"
#include "kernel/Kernel.h"
#include "modules/serial_control/SerialControlAdapter.h"
#include "modules/serial_control/SerialControlContracts.h"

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

} // namespace

using namespace SerialControl;

class SerialControlModule::StatusQueryHandler
    : public IQueryHandler<GetSerialControlStatusQuery, SerialControlStatusReadModel>
{
  public:
    QueryResult<SerialControlStatusReadModel> execute(const GetSerialControlStatusQuery&,
                                                      const QueryContext& context) override
    {
        SerialControlStatusReadModel model;
        return QueryResult<SerialControlStatusReadModel>::success(model, context.correlationId,
                                                                  "Serial control status");
    }
};

class SerialControlModule::State
{
  public:
    void bind(Kernel& kernel)
    {
        if (adapter_ == nullptr)
        {
            adapter_ = std::make_unique<SerialControlAdapter>(kernel);
        }

        kernel_ = &kernel;
    }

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
                writeResponse(makeErrorResponseEnvelope(
                    0, "CTL_FRAME_TOO_LARGE", "Serial control frame exceeded the configured maximum size",
                    kernel_ != nullptr ? std::optional<uint32_t>(kernel_->controlCatalog().catalogGeneration())
                                       : std::nullopt));
                continue;
            }

            buffer_.push_back(character);
        }
    }

    void processBufferedFrame()
    {
        if (buffer_.empty() || adapter_ == nullptr)
        {
            buffer_.clear();
            return;
        }

        const std::string request = std::move(buffer_);
        buffer_.clear();

        const std::string response = adapter_->handleJsonRequestAsJson(request);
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
    std::unique_ptr<SerialControlAdapter> adapter_;
};

SerialControlModule::SerialControlModule() : Module("serial.control", 0, false, true), state_(std::make_unique<State>())
{
    static StatusQueryHandler handler;
    handler_ = &handler;
}

SerialControlModule::~SerialControlModule() = default;

bool SerialControlModule::setup(Kernel& kernel)
{
    return kernel.queries().registerHandler<GetSerialControlStatusQuery, SerialControlStatusReadModel>(name(),
                                                                                                       *handler_) &&
           kernel.controlDispatcher().registerQuery<GetSerialControlStatusQuery, SerialControlStatusReadModel>(
               name()) &&
           kernel.controlCatalog().registerQueryContract<GetSerialControlStatusQuery, SerialControlStatusReadModel>(
               name());
}

bool SerialControlModule::begin(Kernel& kernel)
{
    return state_ != nullptr && state_->registerIoTask(kernel, name());
}

} // namespace PicoLED
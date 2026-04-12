#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include "platform/RuntimeBootstrap.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <LumaLinkPlatform.h>
#include <lumalink/platform/TransportFactory.h>
#include <lumalink/platform/buffers/Availability.h>
#include <lumalink/platform/filesystem/FileSystem.h>

namespace lumalink::platform::arduino
{
using lumalink::platform::buffers::AvailableBytes;
using lumalink::platform::buffers::AvailableResult;
using lumalink::platform::buffers::ErrorResult;
using lumalink::platform::buffers::ExhaustedResult;
using lumalink::platform::buffers::TemporarilyUnavailableResult;
using lumalink::platform::filesystem::DirectoryEntry;
using lumalink::platform::filesystem::DirectoryEntryCallback;
using lumalink::platform::filesystem::FileHandle;
using lumalink::platform::filesystem::FileOpenMode;
using lumalink::platform::filesystem::IFile;
using lumalink::platform::filesystem::IFileSystem;
} // namespace lumalink::platform::arduino

#include <lumalink/platform/arduino/ArduinoFileAdapter.h>

#include "App.h"
#include "observability/BootLog.h"
#include "ArduinoBoardIndicator.h"
#include "FreeRTOSTaskRuntime.h"
#include "platform/IRuntimeServices.h"
#include "platform/arduino/FreeRTOSRenderCommandQueue.h"

namespace
{

void serialBootLogSink(const lumalink::LogEvent& event)
{
    JsonDocument logDocument;
    logDocument["v"] = 1;
    logDocument["correlationId"] = event.correlationId;
    logDocument["ts"] = event.tsMs;
    logDocument["level"] = logLevelName(event.level);
    logDocument["message"] = event.message.c_str();

    if (event.scope.has_value())
    {
        logDocument["scope"] = event.scope->c_str();
    }

    serializeJson(logDocument, ::Serial);
    ::Serial.println();
}

lumalink::platform::arduino::ArduinoFS DefaultFileSystem(LittleFS);
lumalink::platform::MonotonicClock DefaultMonotonicClock;
lumalink::Logger DefaultLogger([]() { return static_cast<uint32_t>(DefaultMonotonicClock.monotonicNow().value); });
lumalink::ArduinoBoardIndicator DefaultBoardIndicator;
lumalink::FreeRTOSTaskRuntime DefaultTaskRuntime;
lumalink::platform::TransportFactory DefaultTransportFactory;
uint16_t DefaultHttpListenPort = 80;

class ArduinoRuntimeServices final : public lumalink::IRuntimeServices
{
  public:
    lumalink::ITaskRuntime* taskRuntime() override
    {
        return &DefaultTaskRuntime;
    }

    lumalink::IRuntimeControlSurface* runtimeControl() override
    {
        return nullptr;
    }

    std::unique_ptr<lumalink::IRenderCommandQueue> createRenderCommandQueue() override
    {
        return std::make_unique<lumalink::FreeRTOSRenderCommandQueue>();
    }
};

ArduinoRuntimeServices DefaultRuntimeServices;
ServiceRegistry DefaultServices = []()
{
    ServiceRegistry services;
    services.set(ServiceRegistry::FileSystemServiceTag,
                 static_cast<lumalink::platform::filesystem::IFileSystem&>(DefaultFileSystem));
    services.set(ServiceRegistry::RuntimeServicesServiceTag, static_cast<lumalink::IRuntimeServices*>(&DefaultRuntimeServices));
    services.set(ServiceRegistry::NetworkTransportFactoryServiceTag,
                 static_cast<lumalink::platform::transport::ITransportFactory&>(DefaultTransportFactory));
    services.set<uint16_t>(ServiceRegistry::HttpListenPortServiceTag, DefaultHttpListenPort);
    return services;
}();

} // namespace

namespace lumalink
{

App app(AppDependencies{.logger = DefaultLogger,
                        .services = DefaultServices,
                        .configPath = "/config"});

namespace platform_bootstrap
{

void prepareAppStartup(Logger& logger)
{
    Serial.begin(115200);
    installBootLogSink(logger, serialBootLogSink);

    (void)LittleFS.begin();

    DefaultBoardIndicator.begin();
    DefaultBoardIndicator.setActive(true);
}

} // namespace platform_bootstrap

} // namespace lumalink

#endif
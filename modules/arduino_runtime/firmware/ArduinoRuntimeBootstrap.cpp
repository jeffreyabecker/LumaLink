#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include <Arduino.h>
#include <LittleFS.h>
#include <LumaLinkPlatform.h>
#include <lumalink/platform/TransportFactory.h>
#include <lumalink/platform/buffers/Availability.h>
#include <lumalink/platform/filesystem/FileSystem.h>

#include "modules/http/firmware/ServiceTags.h"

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
#include "LoggerFactory.h"
#include "module/ServiceRegistry.h"
#include "FreeRTOSTaskRuntime.h"

namespace
{

lumalink::platform::arduino::ArduinoFS DefaultFileSystem(LittleFS);
lumalink::platform::MonotonicClock DefaultMonotonicClock;
lumalink::LoggerFactory DefaultLoggerFactory([]() { return DefaultMonotonicClock.monotonicNow(); });
lumalink::Logger DefaultLogger = DefaultLoggerFactory.create("core.app");
lumalink::FreeRTOSTaskRuntime DefaultTaskRuntime;
lumalink::platform::TransportFactory DefaultTransportFactory;
uint16_t DefaultHttpListenPort = 80;
std::string DefaultConfigPath = "/config";
lumalink::ServiceRegistry DefaultServices = []()
{
    lumalink::ServiceRegistry services;
    services.set(lumalink::service_tags::FileSystem,
                 static_cast<lumalink::platform::filesystem::IFileSystem&>(DefaultFileSystem));
    services.set(lumalink::service_tags::Runtime, static_cast<lumalink::IRuntime*>(&DefaultTaskRuntime));
    services.set(lumalink::service_tags::NetworkTransportFactory,
                 static_cast<lumalink::platform::transport::ITransportFactory&>(DefaultTransportFactory));
    services.set<uint16_t>(lumalink::service_tags::HttpListenPort, DefaultHttpListenPort);
    services.set(lumalink::service_tags::LoggerFactory, DefaultLoggerFactory);
    services.set(lumalink::service_tags::Logger, DefaultLogger);
    services.set(lumalink::service_tags::ConfigPath, DefaultConfigPath);
    return services;
}();

} // namespace

namespace lumalink
{

App app(DefaultServices);

} // namespace lumalink

#endif
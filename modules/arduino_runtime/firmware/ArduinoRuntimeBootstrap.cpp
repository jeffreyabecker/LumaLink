#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_ARDUINO

#include <Arduino.h>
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
#include "module/ServiceRegistry.h"
#include "FreeRTOSTaskRuntime.h"

namespace
{

lumalink::platform::arduino::ArduinoFS DefaultFileSystem(LittleFS);
lumalink::platform::MonotonicClock DefaultMonotonicClock;
lumalink::Logger DefaultLogger([]() { return static_cast<uint32_t>(DefaultMonotonicClock.monotonicNow().value); });
lumalink::FreeRTOSTaskRuntime DefaultTaskRuntime;
lumalink::platform::TransportFactory DefaultTransportFactory;
uint16_t DefaultHttpListenPort = 80;
lumalink::ServiceRegistry DefaultServices = []()
{
    lumalink::ServiceRegistry services;
    services.set(lumalink::ServiceRegistry::FileSystemServiceTag,
                 static_cast<lumalink::platform::filesystem::IFileSystem&>(DefaultFileSystem));
    services.set(lumalink::ServiceRegistry::RuntimeServiceTag, static_cast<lumalink::IRuntime*>(&DefaultTaskRuntime));
    services.set(lumalink::ServiceRegistry::NetworkTransportFactoryServiceTag,
                 static_cast<lumalink::platform::transport::ITransportFactory&>(DefaultTransportFactory));
    services.set<uint16_t>(lumalink::ServiceRegistry::HttpListenPortServiceTag, DefaultHttpListenPort);
    return services;
}();

} // namespace

namespace lumalink
{

App app(AppDependencies{.logger = DefaultLogger,
                        .services = DefaultServices,
                        .configPath = "/config"});

} // namespace lumalink

#endif
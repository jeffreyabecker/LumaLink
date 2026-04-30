#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include <LumaLinkPlatform.h>

#if defined(_WIN32)
#include <lumalink/platform/windows/WindowsFileAdapter.h>
#else
#include <lumalink/platform/posix/PosixFileAdapter.h>
#endif
#include <lumalink/platform/TransportFactory.h>

#include "App.h"
#include "IRuntime.h"
#include "NativeTaskRuntime.h"
#include "module/ServiceRegistry.h"
#include "NativeRuntime.h"
#include "logging/LoggerFactory.h"
#include "modules/native_runtime/firmware/logging/NativeLoggerRegistry.h"

namespace lumalink
{

class NativeRuntimeHost : public IRuntime
{
  public:
    explicit NativeRuntimeHost(NativeAppOptions options);

    NativeRuntimeReport start();
    NativeRuntimeReport run();
    NativeRuntimeReport stop();

    void requestStop() override;
    App& app();
    Logger& logger();
    const NativePathPolicy& paths() const;

    bool start(KernelTaskRegistration& task) override;
    TickCount currentTickCount() const override;
    TickCount millisecondsToTicks(uint32_t milliseconds) const override;
    void delay(TickCount ticks) const override;
    void yield() const override;
    void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const override;
    void join() override;
    void abort(std::string_view reason) override;
    RuntimeControlSnapshot getRuntimeControlSnapshot() const override;
    bool requestOrderlyShutdown() override;
    bool requestReboot() override;
    std::unique_ptr<ThreadSafeQueue<RenderCommandBatch>> createRenderCommandQueue() override;

  private:
    NativePathPolicy resolvePaths(const std::filesystem::path& dataRoot) const;
    NativeRuntimeReport makeReport(NativeRuntimeOutcome outcome) const;
    bool ensureDataDirectories();
    void installLogSink();
    static std::unique_ptr<lumalink::platform::filesystem::IFileSystem> createPlatformFilesystem();
    static std::unique_ptr<lumalink::platform::filesystem::IFileSystem>
    createScopedFilesystem(lumalink::platform::filesystem::IFileSystem& filesystem, std::string_view dataRoot);

    NativeAppOptions options_{};
    NativePathPolicy paths_{};
    std::unique_ptr<lumalink::platform::filesystem::IFileSystem> platformFilesystem_{};
    std::unique_ptr<lumalink::platform::filesystem::IFileSystem> filesystem_{};
    NativeTaskRuntime taskRuntime_{};
    lumalink::platform::MonotonicClock clock_{};
    lumalink::platform::TransportFactory transportFactory_{};
    ServiceRegistry services_{};
    std::unique_ptr<native_runtime::logging::NativeLoggerRegistry> loggerRegistry_{};
    logging::LoggerFactory loggerFactory_{};
    std::unique_ptr<App> app_{};
    std::atomic<NativeLifecycleState> state_{NativeLifecycleState::Constructed};
    std::atomic<bool> stopRequested_{false};
};

} // namespace lumalink

#endif
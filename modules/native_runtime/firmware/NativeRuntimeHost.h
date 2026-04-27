#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <atomic>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <LumaLinkPlatform.h>

#if defined(_WIN32)
#include <lumalink/platform/windows/WindowsFileAdapter.h>
#else
#include <lumalink/platform/posix/PosixFileAdapter.h>
#endif
#include <lumalink/platform/TransportFactory.h>

#include "App.h"
#include "IRuntime.h"
#include "NativeLoggerFactory.h"
#include "NativeTaskRuntime.h"
#include "module/ServiceRegistry.h"
#include "NativeRuntime.h"

namespace lumalink
{

class NativeRuntimeHost : public IRuntime
{
  public:
    static std::expected<NativeAppOptions, std::string> parseOptions(int argc, char** argv);
    static std::string helpText(const char* programName);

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
    bool ensureDataDirectories(std::vector<std::string>& diagnostics);
    void installLogSink();
    void logDiagnostics(std::string_view stage, const std::vector<std::string>& diagnostics,
                        LogLevel level = LogLevel::Warn);
    void logReportSummary(const NativeRuntimeReport& report, std::string_view stage);
    void emitReport(const NativeRuntimeReport& report, const char* stage) const;
    void rememberDiagnostics(const std::vector<std::string>& diagnostics);

    NativeAppOptions options_{};
    NativePathPolicy paths_{};
#if defined(_WIN32)
    lumalink::platform::windows::WindowsFs filesystem_{};
#else
    lumalink::platform::posix::PosixFS filesystem_{};
#endif
    NativeTaskRuntime taskRuntime_{};
    lumalink::platform::MonotonicClock monotonicClock_{};
    native_runtime::logging::NativeLoggerFactory loggerConfigurator_{{}};
    Logger logger_{"core.app", [](LogEvent&) {}};

    std::string configPath_{};
    lumalink::platform::TransportFactory transportFactory_{};
    ServiceRegistry services_{};
    std::unique_ptr<App> app_{};
    std::atomic<NativeLifecycleState> state_{NativeLifecycleState::Constructed};
    std::atomic<bool> stopRequested_{false};
    mutable std::mutex diagnosticsMutex_{};
    std::vector<std::string> latestDiagnostics_{};
};

} // namespace lumalink

#endif
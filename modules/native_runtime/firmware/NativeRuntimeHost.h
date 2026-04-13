#pragma once

#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include <atomic>
#include <cstdint>
#include <expected>
#include <filesystem>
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
#include "module/ServiceRegistry.h"
#include "kernel/Logger.h"
#include "kernel/IRuntime.h"
#include "NativeTaskRuntime.h"

namespace lumalink
{

enum class NativeRunMode : uint8_t
{
    Foreground,
    Service,
};

enum class NativeLifecycleState : uint8_t
{
    Constructed,
    Configuring,
    SettingUp,
    Starting,
    Running,
    Degraded,
    Stopping,
    Stopped,
    Faulted,
};

enum class NativeRuntimeOutcome : uint8_t
{
    InvalidCli,
    BootstrapPathFailure,
    StartupDependencyFailure,
    DegradedButRunning,
    Running,
    RuntimeFatalFault,
    CleanStop,
};

enum class NativeExitCode : int
{
    Success = 0,
    InvalidCli = 2,
    BootstrapPathFailure = 3,
    StartupDependencyFailure = 4,
    RuntimeFatalFault = 5,
};

struct NativeAppOptions
{
    std::filesystem::path dataRoot;
    NativeRunMode mode = NativeRunMode::Foreground;
    uint16_t httpListenPort = 80;
    bool showHelp = false;
};

struct NativePathPolicy
{
    std::filesystem::path dataRoot;
    std::filesystem::path configRoot;
    std::filesystem::path assetRoot;
    std::filesystem::path logsRoot;
    std::filesystem::path cacheRoot;
    std::filesystem::path runtimeRoot;
};

struct NativeRuntimeReport
{
    NativeRuntimeOutcome outcome = NativeRuntimeOutcome::StartupDependencyFailure;
    NativeLifecycleState state = NativeLifecycleState::Constructed;
    NativeExitCode exitCode = NativeExitCode::Success;
    std::vector<std::string> diagnostics{};
};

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
     RuntimeControlSnapshot getRuntimeControlSnapshot() const override;
    bool requestOrderlyShutdown() override;
    bool requestReboot() override;
    std::unique_ptr<ThreadSafeQueue<RenderCommandBatch>> createRenderCommandQueue() override;

  private:
     NativePathPolicy resolvePaths(const std::filesystem::path& dataRoot) const;
     NativeRuntimeReport makeReport(NativeRuntimeOutcome outcome, NativeLifecycleState state,
                                                 std::vector<std::string> diagnostics = {}) const;
     bool ensureDataDirectories(std::vector<std::string>& diagnostics);
    void installLogSink();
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
    Logger logger_{};
    std::string configPath_{};
    lumalink::platform::TransportFactory transportFactory_{};
    ServiceRegistry services_{};
    App app_;
    std::atomic<NativeLifecycleState> state_{NativeLifecycleState::Constructed};
    std::atomic<bool> stopRequested_{false};
    mutable std::mutex diagnosticsMutex_{};
    std::vector<std::string> latestDiagnostics_{};
};

} // namespace lumalink

#endif
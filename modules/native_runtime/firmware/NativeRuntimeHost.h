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
#include <LumaLinkJson.h>

#if defined(_WIN32)
#include <lumalink/platform/windows/WindowsFileAdapter.h>
#else
#include <lumalink/platform/posix/PosixFileAdapter.h>
#endif
#include <lumalink/platform/TransportFactory.h>

#include "App.h"
#include "module/ServiceRegistry.h"
#include "Logger.h"
#include "IRuntime.h"
#include "NativeTaskRuntime.h"

namespace lumalink
{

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

using NativeLifecycleStateSpec = json::spec::enum_string<
    NativeLifecycleState,
    json::spec::enum_values<
        json::spec::enum_value<
            NativeLifecycleState::Constructed,
            "Constructed",
            json::schema_meta::title<"Constructed">>,
        json::spec::enum_value<
            NativeLifecycleState::Configuring,
            "Configuring",
            json::schema_meta::title<"Configuring">>,
        json::spec::enum_value<
            NativeLifecycleState::SettingUp,
            "SettingUp",
            json::schema_meta::title<"Setting Up">>,
        json::spec::enum_value<
            NativeLifecycleState::Starting,
            "Starting",
            json::schema_meta::title<"Starting">>,
        json::spec::enum_value<
            NativeLifecycleState::Running,
            "Running",
            json::schema_meta::title<"Running">>,
        json::spec::enum_value<
            NativeLifecycleState::Degraded,
            "Degraded",
            json::schema_meta::title<"Degraded">>,
        json::spec::enum_value<
            NativeLifecycleState::Stopping,
            "Stopping",
            json::schema_meta::title<"Stopping">>,
        json::spec::enum_value<
            NativeLifecycleState::Stopped,
            "Stopped",
            json::schema_meta::title<"Stopped">>,
        json::spec::enum_value<
            NativeLifecycleState::Faulted,
            "Faulted",
            json::schema_meta::title<"Faulted">>>>;

using NativeRuntimeOutcomeSpec = json::spec::enum_string<
    NativeRuntimeOutcome,
    json::spec::enum_values<
        json::spec::enum_value<
            NativeRuntimeOutcome::InvalidCli,
            "invalid-cli",
            json::schema_meta::title<"Invalid CLI">>,
        json::spec::enum_value<
            NativeRuntimeOutcome::BootstrapPathFailure,
            "bootstrap-path-failure",
            json::schema_meta::title<"Bootstrap Path Failure">>,
        json::spec::enum_value<
            NativeRuntimeOutcome::StartupDependencyFailure,
            "startup-dependency-failure",
            json::schema_meta::title<"Startup Dependency Failure">>,
        json::spec::enum_value<
            NativeRuntimeOutcome::DegradedButRunning,
            "degraded-but-running",
            json::schema_meta::title<"Degraded But Running">>,
        json::spec::enum_value<
            NativeRuntimeOutcome::Running,
            "running",
            json::schema_meta::title<"Running">>,
        json::spec::enum_value<
            NativeRuntimeOutcome::RuntimeFatalFault,
            "runtime-fatal-fault",
            json::schema_meta::title<"Runtime Fatal Fault">>,
        json::spec::enum_value<
            NativeRuntimeOutcome::CleanStop,
            "clean-stop",
            json::schema_meta::title<"Clean Stop">>>>;

using NativeExitCodeSpec = json::spec::enum_string<
    NativeExitCode,
    json::spec::enum_values<
        json::spec::enum_value<NativeExitCode::Success, "success", json::schema_meta::title<"Success">>,
        json::spec::enum_value<NativeExitCode::InvalidCli, "invalid-cli", json::schema_meta::title<"Invalid CLI">>,
        json::spec::enum_value<
            NativeExitCode::BootstrapPathFailure,
            "bootstrap-path-failure",
            json::schema_meta::title<"Bootstrap Path Failure">>,
        json::spec::enum_value<
            NativeExitCode::StartupDependencyFailure,
            "startup-dependency-failure",
            json::schema_meta::title<"Startup Dependency Failure">>,
        json::spec::enum_value<
            NativeExitCode::RuntimeFatalFault,
            "runtime-fatal-fault",
            json::schema_meta::title<"Runtime Fatal Fault">>>>;

inline constexpr std::string_view nativeLifecycleStateToken(const NativeLifecycleState value)
{
    switch (value)
    {
        case NativeLifecycleState::Constructed:
            return "Constructed";

        case NativeLifecycleState::Configuring:
            return "Configuring";

        case NativeLifecycleState::SettingUp:
            return "SettingUp";

        case NativeLifecycleState::Starting:
            return "Starting";

        case NativeLifecycleState::Running:
            return "Running";

        case NativeLifecycleState::Degraded:
            return "Degraded";

        case NativeLifecycleState::Stopping:
            return "Stopping";

        case NativeLifecycleState::Stopped:
            return "Stopped";

        case NativeLifecycleState::Faulted:
            return "Faulted";
    }

    return "Constructed";
}

using NativeRuntimeReportSpec =
    json::spec::object<json::spec::field<"outcome", NativeRuntimeOutcomeSpec>,
                       json::spec::field<"state", NativeLifecycleStateSpec>,
                       json::spec::field<"exitCode", NativeExitCodeSpec>,
                       json::spec::field<"diagnostics", json::spec::array_of<json::spec::string<>>>>;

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
#pragma once

#include <cstdint>
#include <filesystem>
#include <expected>
#include <string>

#include <string_view>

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
    NativeExitCode exitCode = NativeExitCode::Success;
};

std::expected<NativeAppOptions, std::string> parseOptions(int argc, char** argv);
std::string helpText(const char* programName);
}
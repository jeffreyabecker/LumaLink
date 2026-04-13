#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "NativeRuntimeHost.h"

#include <array>
#include <charconv>
#include <chrono>
#include <csignal>
#include <memory>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <sstream>
#include <system_error>
#include <thread>
#include <cstdlib>

#include "kernel/RuntimeBootstrap.h"
#include "NativeThreadSafeQueue.h"

namespace
{

constexpr uint16_t DefaultHttpListenPort = 80;

std::atomic<bool>* g_stopRequested = nullptr;
std::mutex g_consoleMutex;

void nativeSignalHandler(int)
{
    if (g_stopRequested != nullptr)
    {
        g_stopRequested->store(true);
    }
}

const char* runModeName(const lumalink::NativeRunMode mode)
{
    switch (mode)
    {
        case lumalink::NativeRunMode::Foreground:
            return "foreground";
        case lumalink::NativeRunMode::Service:
            return "service";
    }

    return "foreground";
}

const char* lifecycleStateName(const lumalink::NativeLifecycleState state)
{
    switch (state)
    {
        case lumalink::NativeLifecycleState::Constructed:
            return "Constructed";
        case lumalink::NativeLifecycleState::Configuring:
            return "Configuring";
        case lumalink::NativeLifecycleState::SettingUp:
            return "SettingUp";
        case lumalink::NativeLifecycleState::Starting:
            return "Starting";
        case lumalink::NativeLifecycleState::Running:
            return "Running";
        case lumalink::NativeLifecycleState::Degraded:
            return "Degraded";
        case lumalink::NativeLifecycleState::Stopping:
            return "Stopping";
        case lumalink::NativeLifecycleState::Stopped:
            return "Stopped";
        case lumalink::NativeLifecycleState::Faulted:
            return "Faulted";
    }

    return "Constructed";
}

const char* outcomeName(const lumalink::NativeRuntimeOutcome outcome)
{
    switch (outcome)
    {
        case lumalink::NativeRuntimeOutcome::InvalidCli:
            return "invalid-cli";
        case lumalink::NativeRuntimeOutcome::BootstrapPathFailure:
            return "bootstrap-path-failure";
        case lumalink::NativeRuntimeOutcome::StartupDependencyFailure:
            return "startup-dependency-failure";
        case lumalink::NativeRuntimeOutcome::DegradedButRunning:
            return "degraded-but-running";
        case lumalink::NativeRuntimeOutcome::Running:
            return "running";
        case lumalink::NativeRuntimeOutcome::RuntimeFatalFault:
            return "runtime-fatal-fault";
        case lumalink::NativeRuntimeOutcome::CleanStop:
            return "clean-stop";
    }

    return "startup-dependency-failure";
}

int exitCodeValue(const lumalink::NativeRuntimeOutcome outcome)
{
    switch (outcome)
    {
        case lumalink::NativeRuntimeOutcome::InvalidCli:
            return static_cast<int>(lumalink::NativeExitCode::InvalidCli);
        case lumalink::NativeRuntimeOutcome::BootstrapPathFailure:
            return static_cast<int>(lumalink::NativeExitCode::BootstrapPathFailure);
        case lumalink::NativeRuntimeOutcome::StartupDependencyFailure:
            return static_cast<int>(lumalink::NativeExitCode::StartupDependencyFailure);
        case lumalink::NativeRuntimeOutcome::RuntimeFatalFault:
            return static_cast<int>(lumalink::NativeExitCode::RuntimeFatalFault);
        case lumalink::NativeRuntimeOutcome::DegradedButRunning:
        case lumalink::NativeRuntimeOutcome::Running:
        case lumalink::NativeRuntimeOutcome::CleanStop:
            return static_cast<int>(lumalink::NativeExitCode::Success);
    }

    return static_cast<int>(lumalink::NativeExitCode::StartupDependencyFailure);
}

std::filesystem::path defaultDataRootForMode(const lumalink::NativeRunMode mode)
{
    if (mode == lumalink::NativeRunMode::Service)
    {
#if defined(_WIN32)
        const char* progData = std::getenv("PROGRAMDATA");
        if (progData && *progData)
        {
            return std::filesystem::path(progData) / "LumaLink" / ".app_runtime_data";
        }
        return std::filesystem::path("C:/ProgramData") / "LumaLink" / ".app_runtime_data";
#elif defined(__APPLE__)
        return std::filesystem::path("/Library/Application Support/LumaLink/.app_runtime_data");
#else
        return std::filesystem::path("/var/lib/lumalink/.app_runtime_data");
#endif
    }

    return std::filesystem::current_path() / ".app_runtime_data";
}

std::string jsonEscape(const std::string& value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (const char ch : value)
    {
        switch (ch)
        {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += ch;
                break;
        }
    }

    return escaped;
}

} // namespace

namespace lumalink
{

std::expected<NativeAppOptions, std::string> NativeRuntimeHost::parseOptions(int argc, char** argv)
{
    NativeAppOptions options;
    bool dataRootProvided = false;

    for (int index = 1; index < argc; ++index)
    {
        const std::string_view argument = argv[index];
        if (argument == "--help")
        {
            options.showHelp = true;
            continue;
        }

        if (argument == "--data-root")
        {
            if ((index + 1) >= argc)
            {
                return std::unexpected("Missing value for --data-root");
            }

            options.dataRoot = argv[++index];
            dataRootProvided = true;
            continue;
        }

        if (argument == "--mode")
        {
            if ((index + 1) >= argc)
            {
                return std::unexpected("Missing value for --mode");
            }

            const std::string_view value = argv[++index];
            if (value == "foreground")
            {
                options.mode = NativeRunMode::Foreground;
                continue;
            }

            if (value == "service")
            {
                options.mode = NativeRunMode::Service;
                continue;
            }

            return std::unexpected("Unsupported value for --mode: " + std::string(value));
        }

        if (argument == "--http-port")
        {
            if ((index + 1) >= argc)
            {
                return std::unexpected("Missing value for --http-port");
            }

            const std::string_view value = argv[++index];
            uint32_t parsedPort = 0;
            const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), parsedPort);
            if (ec != std::errc{} || ptr != (value.data() + value.size()) || parsedPort == 0 || parsedPort > 65535)
            {
                return std::unexpected("Unsupported value for --http-port: " + std::string(value));
            }

            options.httpListenPort = static_cast<uint16_t>(parsedPort);
            continue;
        }

        return std::unexpected("Unknown argument: " + std::string(argument));
    }

    if (!dataRootProvided)
    {
        options.dataRoot = defaultDataRootForMode(options.mode);
    }

    return options;
}

std::string NativeRuntimeHost::helpText(const char* programName)
{
    std::ostringstream stream;
    stream << "Usage: " << (programName == nullptr ? "native_app" : programName)
           << " [--data-root <path>] [--mode <foreground|service>] [--http-port <1-65535>] [--help]\n";
    stream << "  --data-root  Root directory for config, logs, cache, runtime data, and web assets\n";
    stream << "               If omitted: for foreground runs defaults to ./.app_runtime_data under the current "
              "working directory; for service runs defaults to a system data folder.\n";
    stream << "  --mode       Lifecycle label for the host process. Default: foreground\n";
    stream << "  --http-port  HTTP listen port for the hosted control surface. Default: " << DefaultHttpListenPort
           << "\n";
    stream << "  --help       Print this usage text and exit\n";
    return stream.str();
}

NativeRuntimeHost::NativeRuntimeHost(NativeAppOptions options)
    : options_(std::move(options)), paths_(resolvePaths(options_.dataRoot)),
      filesystem_(paths_.dataRoot.generic_string()),
      logger_([this]() { return static_cast<uint32_t>(monotonicClock_.monotonicNow().value); }), configPath_("/config"),
      services_([this]()
                {
                    ServiceRegistry services;
                    services.set(ServiceRegistry::FileSystemServiceTag,
                                 static_cast<lumalink::platform::filesystem::IFileSystem&>(filesystem_));
                    services.set(ServiceRegistry::RuntimeServiceTag, static_cast<IRuntime*>(this));
                    services.set(ServiceRegistry::NetworkTransportFactoryServiceTag,
                                 static_cast<lumalink::platform::transport::ITransportFactory&>(transportFactory_));
                    services.set<uint16_t>(ServiceRegistry::HttpListenPortServiceTag, options_.httpListenPort);
                    return services;
                }()),
      app_(AppDependencies{.logger = logger_, .services = services_, .configPath = configPath_.c_str()})
{
}

bool NativeRuntimeHost::start(KernelTaskRegistration& task)
{
    return taskRuntime_.start(task);
}

NativeRuntimeHost::TickCount NativeRuntimeHost::currentTickCount() const
{
    return taskRuntime_.currentTickCount();
}

NativeRuntimeHost::TickCount NativeRuntimeHost::millisecondsToTicks(const uint32_t milliseconds) const
{
    return taskRuntime_.millisecondsToTicks(milliseconds);
}

void NativeRuntimeHost::delay(const TickCount ticks) const
{
    taskRuntime_.delay(ticks);
}

void NativeRuntimeHost::yield() const
{
    taskRuntime_.yield();
}

void NativeRuntimeHost::delayUntil(TickCount& lastWakeTime, const TickCount periodTicks) const
{
    taskRuntime_.delayUntil(lastWakeTime, periodTicks);
}

std::unique_ptr<ThreadSafeQueue<RenderCommandBatch>> NativeRuntimeHost::createRenderCommandQueue()
{
    return std::make_unique<NativeThreadSafeQueue<RenderCommandBatch>>(RenderCommandQueueDepth);
}

NativeRuntimeReport NativeRuntimeHost::start()
{
    state_.store(NativeLifecycleState::Configuring);
    installLogSink();

    std::vector<std::string> diagnostics;
    if (!ensureDataDirectories(diagnostics))
    {
        state_.store(NativeLifecycleState::Faulted);
        NativeRuntimeReport report = makeReport(NativeRuntimeOutcome::BootstrapPathFailure,
                                                NativeLifecycleState::Faulted, std::move(diagnostics));
        rememberDiagnostics(report.diagnostics);
        emitReport(report, "startup");
        return report;
    }

    if (!std::filesystem::exists(paths_.assetRoot))
    {
        diagnostics.push_back("Asset root is missing: " + paths_.assetRoot.generic_string());
    }

    state_.store(NativeLifecycleState::SettingUp);

    app_.setUp();

    state_.store(NativeLifecycleState::Starting);

    if (!app_.start())
    {
        diagnostics.push_back("App start failed to realize registered tasks");
        state_.store(NativeLifecycleState::Faulted);
        NativeRuntimeReport report = makeReport(NativeRuntimeOutcome::StartupDependencyFailure,
                                                NativeLifecycleState::Faulted, std::move(diagnostics));
        rememberDiagnostics(report.diagnostics);
        emitReport(report, "startup");
        return report;
    }

    const bool degraded = !diagnostics.empty();
    state_.store(degraded ? NativeLifecycleState::Degraded : NativeLifecycleState::Running);
    NativeRuntimeReport report =
        makeReport(degraded ? NativeRuntimeOutcome::DegradedButRunning : NativeRuntimeOutcome::Running, state_.load(),
                   std::move(diagnostics));
    rememberDiagnostics(report.diagnostics);
    emitReport(report, "startup");
    return report;
}

NativeRuntimeReport NativeRuntimeHost::run()
{
    g_stopRequested = &stopRequested_;
    std::signal(SIGINT, nativeSignalHandler);
    std::signal(SIGTERM, nativeSignalHandler);

    while (!stopRequested_.load())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    return stop();
}

NativeRuntimeReport NativeRuntimeHost::stop()
{
    state_.store(NativeLifecycleState::Stopping);
    stopRequested_.store(true);
    app_.requestStop();
    app_.join();
    state_.store(NativeLifecycleState::Stopped);

    NativeRuntimeReport report = makeReport(NativeRuntimeOutcome::CleanStop, NativeLifecycleState::Stopped);
    rememberDiagnostics(report.diagnostics);
    emitReport(report, "shutdown");
    return report;
}

void NativeRuntimeHost::requestStop()
{
    stopRequested_.store(true);
    taskRuntime_.requestStop();
}

void NativeRuntimeHost::join()
{
    taskRuntime_.join();
}

RuntimeControlSnapshot NativeRuntimeHost::getRuntimeControlSnapshot() const
{
    RuntimeControlSnapshot snapshot;
    snapshot.lifecycleState = lifecycleStateName(state_.load());
    snapshot.ready =
        (state_.load() == NativeLifecycleState::Running || state_.load() == NativeLifecycleState::Degraded);
    snapshot.degraded =
        (state_.load() == NativeLifecycleState::Degraded || state_.load() == NativeLifecycleState::Faulted);
    snapshot.millisecondsPerTick = render::RenderTickPeriodMs;

    {
        std::scoped_lock lock(diagnosticsMutex_);
        snapshot.degradedReasons = latestDiagnostics_;
    }

    return snapshot;
}

bool NativeRuntimeHost::requestOrderlyShutdown()
{
    requestStop();
    return true;
}

bool NativeRuntimeHost::requestReboot()
{
    requestStop();
    return true;
}

App& NativeRuntimeHost::app()
{
    return app_;
}

Logger& NativeRuntimeHost::logger()
{
    return logger_;
}

const NativePathPolicy& NativeRuntimeHost::paths() const
{
    return paths_;
}

NativePathPolicy NativeRuntimeHost::resolvePaths(const std::filesystem::path& dataRoot) const
{
    const std::filesystem::path normalizedDataRoot =
        dataRoot.is_absolute() ? dataRoot : std::filesystem::absolute(dataRoot);

    return NativePathPolicy{
        .dataRoot = normalizedDataRoot,
        .configRoot = normalizedDataRoot / "config",
        .assetRoot = normalizedDataRoot / "www",
        .logsRoot = normalizedDataRoot / "logs",
        .cacheRoot = normalizedDataRoot / "cache",
        .runtimeRoot = normalizedDataRoot / "runtime",
    };
}

NativeRuntimeReport NativeRuntimeHost::makeReport(const NativeRuntimeOutcome outcome, const NativeLifecycleState state,
                                                  std::vector<std::string> diagnostics) const
{
    return NativeRuntimeReport{
        .outcome = outcome,
        .state = state,
        .exitCode = static_cast<NativeExitCode>(exitCodeValue(outcome)),
        .diagnostics = std::move(diagnostics),
    };
}

bool NativeRuntimeHost::ensureDataDirectories(std::vector<std::string>& diagnostics)
{
    constexpr std::array<const std::filesystem::path NativePathPolicy::*, 5> MutablePaths = {
        &NativePathPolicy::dataRoot,  &NativePathPolicy::configRoot,  &NativePathPolicy::logsRoot,
        &NativePathPolicy::cacheRoot, &NativePathPolicy::runtimeRoot,
    };

    for (const auto member : MutablePaths)
    {
        const std::filesystem::path& path = paths_.*member;
        if (!std::filesystem::exists(path))
        {
            diagnostics.push_back("Missing required data directory: " + path.generic_string());
            return false;
        }
    }

    return true;
}

void NativeRuntimeHost::installLogSink()
{
    logger_.setSink(
        [this](const LogEvent& event)
        {
            std::scoped_lock lock(g_consoleMutex);
            std::cerr << "{\"type\":\"log\",\"tsMs\":" << event.tsMs << ",\"level\":\"" << logLevelName(event.level)
                      << "\",\"scope\":";

            if (!event.scope.empty())
            {
                std::cerr << "[";
                for (std::size_t i = 0; i < event.scope.size(); ++i)
                {
                    if (i > 0) std::cerr << ",";
                    std::cerr << "\"" << jsonEscape(event.scope[i]) << "\"";
                }
                std::cerr << "]";
            }
            else
            {
                std::cerr << "null";
            }

            std::cerr << ",\"message\":\"" << jsonEscape(event.message) << "\"}" << std::endl;
        });
}

void NativeRuntimeHost::emitReport(const NativeRuntimeReport& report, const char* stage) const
{
    std::scoped_lock lock(g_consoleMutex);
    std::cout << "{\"type\":\"native-runtime-report\",\"stage\":\"" << stage << "\",\"outcome\":\""
              << outcomeName(report.outcome) << "\",\"state\":\"" << lifecycleStateName(report.state)
              << "\",\"exitCode\":" << static_cast<int>(report.exitCode) << ",\"mode\":\"" << runModeName(options_.mode)
              << "\",\"dataRoot\":\"" << jsonEscape(paths_.dataRoot.generic_string()) << "\",\"configRoot\":\""
              << jsonEscape(paths_.configRoot.generic_string()) << "\",\"assetRoot\":\""
              << jsonEscape(paths_.assetRoot.generic_string()) << "\",\"diagnostics\":[";

    for (std::size_t index = 0; index < report.diagnostics.size(); ++index)
    {
        if (index > 0)
        {
            std::cout << ',';
        }

        std::cout << "\"" << jsonEscape(report.diagnostics[index]) << "\"";
    }

    std::cout << "]}" << std::endl;
}

void NativeRuntimeHost::rememberDiagnostics(const std::vector<std::string>& diagnostics)
{
    std::scoped_lock lock(diagnosticsMutex_);
    latestDiagnostics_ = diagnostics;
}

} // namespace lumalink

#endif
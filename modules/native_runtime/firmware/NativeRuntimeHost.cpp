#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "NativeRuntimeHost.h"
#include "LumaLinkConfig.h"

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

#include "NativeThreadSafeQueue.h"
#include "modules/http/firmware/ServiceTags.h"

namespace
{

constexpr uint16_t DefaultHttpListenPort = 80;

std::atomic<bool>* g_stopRequested = nullptr;
std::mutex g_consoleMutex;

constexpr std::string_view logLevelToken(const lumalink::LogLevel value)
{
    switch (value)
    {
        case lumalink::LogLevel::Trace:
            return "trace";

        case lumalink::LogLevel::Debug:
            return "debug";

        case lumalink::LogLevel::Info:
            return "info";

        case lumalink::LogLevel::Warn:
            return "warn";

        case lumalink::LogLevel::Error:
            return "error";

        case lumalink::LogLevel::Critical:
            return "critical";
    }

    return "info";
}

void nativeSignalHandler(int)
{
    if (g_stopRequested != nullptr)
    {
        g_stopRequested->store(true);
    }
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

std::filesystem::path defaultDataRoot()
{
#if defined(_WIN32)
    const char* localAppData = std::getenv("LOCALAPPDATA");
    const std::string base = (localAppData && *localAppData) ? localAppData : "C:/Users/Default/AppData/Local";
    return std::filesystem::path(base) / AppRuntimeDataDir;
#else
    const char* home = std::getenv("HOME");
    const std::filesystem::path base = (home && *home) ? home : std::filesystem::current_path();
    return base / AppRuntimeDataDir;
#endif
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
        options.dataRoot = defaultDataRoot();
    }

    return options;
}

std::string NativeRuntimeHost::helpText(const char* programName)
{
    std::ostringstream stream;
    stream << "Usage: " << (programName == nullptr ? "native_app" : programName)
           << " [--data-root <path>] [--http-port <1-65535>] [--help]\n";
    stream << "  --data-root  Root directory for config, logs, cache, runtime data, and web assets\n";
    stream << "               If omitted: defaults to %LOCALAPPDATA%/" << AppRuntimeDataDir << " on Windows or ~/"
           << AppRuntimeDataDir << " on macOS/Linux.\n";
    stream << "  --http-port  HTTP listen port for the hosted control surface. Default: " << DefaultHttpListenPort
           << "\n";
    stream << "  --help       Print this usage text and exit\n";
    return stream.str();
}

NativeRuntimeHost::NativeRuntimeHost(NativeAppOptions options)
    : options_(std::move(options)), paths_(resolvePaths(options_.dataRoot)),
            filesystem_(paths_.dataRoot.generic_string()),
            loggerFactory_([this]() { return monotonicClock_.monotonicNow(); }), logger_(loggerFactory_.create("core.app")),
            retainedLogSink_(loggerFactory_.createRetainedSink()),
      configPath_("/config"),
      services_(
          [this]()
          {
              ServiceRegistry services;
              services.set(service_tags::FileSystem,
                           static_cast<lumalink::platform::filesystem::IFileSystem&>(filesystem_));
              services.set(service_tags::Runtime, static_cast<IRuntime*>(this));
              services.set(service_tags::NetworkTransportFactory,
                           static_cast<lumalink::platform::transport::ITransportFactory&>(transportFactory_));
              services.set<uint16_t>(service_tags::HttpListenPort, options_.httpListenPort);
              services.set(service_tags::LoggerFactory, loggerFactory_);
              services.set(service_tags::Logger, logger_);
              services.set(service_tags::ConfigPath, configPath_);
              return services;
          }()),
      app_(services_)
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

void NativeRuntimeHost::abort(const std::string_view reason)
{
    stopRequested_.store(true);
    state_.store(NativeLifecycleState::Faulted);

    std::vector<std::string> diagnostics;
    diagnostics.emplace_back("Unrecoverable runtime abort requested: " + std::string(reason));
    rememberDiagnostics(diagnostics);

    NativeRuntimeReport report =
        makeReport(NativeRuntimeOutcome::RuntimeFatalFault, NativeLifecycleState::Faulted, std::move(diagnostics));
    emitReport(report, "abort");

    std::abort();
}

RuntimeControlSnapshot NativeRuntimeHost::getRuntimeControlSnapshot() const
{
    RuntimeControlSnapshot snapshot;
    snapshot.lifecycleState = std::string(nativeLifecycleStateToken(state_.load()));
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
    loggerFactory_.clearSinks();
    loggerFactory_.addRetainedSink(retainedLogSink_, "native.retained");
    loggerFactory_.addSink(LoggerSinkRegistration{
        .name = "native.console",
        .sink = [this](const LogEvent& event)
                {
                    std::scoped_lock lock(g_consoleMutex);
                    std::string level(logLevelToken(event.level));
                    std::cerr << level << ": " << event.message;
                    std::cerr << std::endl;
                },
    });
}

void NativeRuntimeHost::emitReport(const NativeRuntimeReport& report, const char* stage) const
{
    JsonDocument doc;
    json::serialize<NativeRuntimeReportSpec>(report, doc);
    doc["type"] = "native-runtime-report";
    doc["stage"] = stage;
    doc["dataRoot"] = paths_.dataRoot.generic_string();
    doc["configRoot"] = paths_.configRoot.generic_string();
    doc["assetRoot"] = paths_.assetRoot.generic_string();

    std::scoped_lock lock(g_consoleMutex);
    serializeJsonPretty(doc, std::cout);
    std::cout << std::endl;
}

void NativeRuntimeHost::rememberDiagnostics(const std::vector<std::string>& diagnostics)
{
    std::scoped_lock lock(diagnosticsMutex_);
    latestDiagnostics_ = diagnostics;
}

} // namespace lumalink

#endif
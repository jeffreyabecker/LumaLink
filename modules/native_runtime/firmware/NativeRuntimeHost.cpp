#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "NativeRuntimeHost.h"
#include "LumaLinkConfig.h"
#include "NativeLoggerFactory.h"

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

std::atomic<bool>* g_stopRequested = nullptr;
std::mutex g_consoleMutex;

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

std::string_view nativeRuntimeOutcomeToken(const lumalink::NativeRuntimeOutcome outcome)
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

std::string_view nativeLifecycleStateToken(const lumalink::NativeLifecycleState value)
{
    switch (value)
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

} // namespace

namespace lumalink
{

NativeRuntimeHost::NativeRuntimeHost(NativeAppOptions options)
    : options_(std::move(options)), paths_(resolvePaths(options_.dataRoot)),
            filesystem_(paths_.dataRoot.generic_string()),
            logging_([this]() { return clock_.monotonicNow(); }),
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
              services.set<ILoggerFactory>(service_tags::LoggerFactory,
                                           static_cast<ILoggerFactory&>(logging_));
              services.set(service_tags::ConfigPath, configPath_);
              return services;
          }()),
      app_(std::make_unique<App>(services_))
{
    logging_.setLogsRoot(paths_.logsRoot);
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
        rememberDiagnostics(diagnostics);
        logDiagnostics("startup", diagnostics, LogLevel::Error);
        NativeRuntimeReport report = makeReport(NativeRuntimeOutcome::BootstrapPathFailure);
        logReportSummary(report, "startup");
        emitReport(report, "startup");
        return report;
    }

    if (!std::filesystem::exists(paths_.assetRoot))
    {
        diagnostics.push_back("Asset root is missing: " + paths_.assetRoot.generic_string());
    }

    state_.store(NativeLifecycleState::SettingUp);
    app_ = std::make_unique<App>(services_);

    app_->setUp();

    state_.store(NativeLifecycleState::Starting);

    if (!app_->start())
    {
        diagnostics.push_back("App start failed to realize registered tasks");
        state_.store(NativeLifecycleState::Faulted);
        rememberDiagnostics(diagnostics);
        logDiagnostics("startup", diagnostics, LogLevel::Error);
        NativeRuntimeReport report = makeReport(NativeRuntimeOutcome::StartupDependencyFailure);
        logReportSummary(report, "startup");
        emitReport(report, "startup");
        return report;
    }

    const bool degraded = !diagnostics.empty();
    state_.store(degraded ? NativeLifecycleState::Degraded : NativeLifecycleState::Running);
    rememberDiagnostics(diagnostics);
    logDiagnostics("startup", diagnostics, LogLevel::Warn);
    NativeRuntimeReport report =
        makeReport(degraded ? NativeRuntimeOutcome::DegradedButRunning : NativeRuntimeOutcome::Running);
    logReportSummary(report, "startup");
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
    app_->requestStop();
    app_->join();
    state_.store(NativeLifecycleState::Stopped);

    rememberDiagnostics({});
    NativeRuntimeReport report = makeReport(NativeRuntimeOutcome::CleanStop);
    logReportSummary(report, "shutdown");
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
    logDiagnostics("abort", diagnostics, LogLevel::Critical);

    NativeRuntimeReport report = makeReport(NativeRuntimeOutcome::RuntimeFatalFault);
    logReportSummary(report, "abort");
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
    return *app_;
}

Logger& NativeRuntimeHost::logger()
{
    return logging_.systemLogger();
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

NativeRuntimeReport NativeRuntimeHost::makeReport(const NativeRuntimeOutcome outcome) const
{
    return NativeRuntimeReport{
        .outcome = outcome,
        .exitCode = static_cast<NativeExitCode>(exitCodeValue(outcome)),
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
    std::vector<std::string> diagnostics;
    const std::filesystem::path configFile = paths_.configRoot / "native_runtime" / "logger.json";

    (void)logging_.installFromFile(configFile, diagnostics);

    if (!diagnostics.empty())
    {
        rememberDiagnostics(diagnostics);
        logDiagnostics("logging", diagnostics, LogLevel::Warn);
    }
}

void NativeRuntimeHost::logDiagnostics(const std::string_view stage, const std::vector<std::string>& diagnostics,
                                       const LogLevel level)
{
    for (const std::string& diagnostic : diagnostics)
    {
        switch (level)
        {
            case LogLevel::Trace:
                logging_.systemLogger().log<LogLevel::Trace>("[native-runtime.{}] {}", stage, diagnostic);
                break;

            case LogLevel::Debug:
                logging_.systemLogger().log<LogLevel::Debug>("[native-runtime.{}] {}", stage, diagnostic);
                break;

            case LogLevel::Info:
                logging_.systemLogger().log<LogLevel::Info>("[native-runtime.{}] {}", stage, diagnostic);
                break;

            case LogLevel::Warn:
                logging_.systemLogger().log<LogLevel::Warn>("[native-runtime.{}] {}", stage, diagnostic);
                break;

            case LogLevel::Error:
                logging_.systemLogger().log<LogLevel::Error>("[native-runtime.{}] {}", stage, diagnostic);
                break;

            case LogLevel::Critical:
                logging_.systemLogger().log<LogLevel::Critical>("[native-runtime.{}] {}", stage, diagnostic);
                break;
        }
    }
}

void NativeRuntimeHost::logReportSummary(const NativeRuntimeReport& report, const std::string_view stage)
{
    std::size_t diagnosticsCount = 0;
    {
        std::scoped_lock lock(diagnosticsMutex_);
        diagnosticsCount = latestDiagnostics_.size();
    }

    logging_.systemLogger().log<LogLevel::Info>("[native-runtime.{}] outcome={} state={} diagnostics={}", stage,
                                                           nativeRuntimeOutcomeToken(report.outcome), nativeLifecycleStateToken(state_.load()),
                                                           diagnosticsCount);
}

void NativeRuntimeHost::emitReport(const NativeRuntimeReport& report, const char* stage) const
{
    std::ostringstream stream;
    stream << "native-runtime-report"
           << " stage=" << (stage == nullptr ? "unspecified" : stage)
           << " outcome=" << nativeRuntimeOutcomeToken(report.outcome)
           << " state=" << nativeLifecycleStateToken(state_.load())
           << " exitCode=";

    switch (report.exitCode)
    {
        case NativeExitCode::Success:
            stream << "success";
            break;

        case NativeExitCode::InvalidCli:
            stream << "invalid-cli";
            break;

        case NativeExitCode::BootstrapPathFailure:
            stream << "bootstrap-path-failure";
            break;

        case NativeExitCode::StartupDependencyFailure:
            stream << "startup-dependency-failure";
            break;

        case NativeExitCode::RuntimeFatalFault:
            stream << "runtime-fatal-fault";
            break;
    }

    stream
           << " dataRoot=" << paths_.dataRoot.generic_string()
           << " configRoot=" << paths_.configRoot.generic_string()
           << " assetRoot=" << paths_.assetRoot.generic_string();

    {
        std::scoped_lock lock(diagnosticsMutex_);
        if (!latestDiagnostics_.empty())
        {
            stream << " diagnostics=";
            for (std::size_t index = 0; index < latestDiagnostics_.size(); ++index)
            {
                if (index > 0)
                {
                    stream << " | ";
                }
                stream << latestDiagnostics_[index];
            }
        }
    }

    std::scoped_lock lock(g_consoleMutex);
    std::cout << stream.str() << std::endl;
}

void NativeRuntimeHost::rememberDiagnostics(const std::vector<std::string>& diagnostics)
{
    std::scoped_lock lock(diagnosticsMutex_);
    latestDiagnostics_ = diagnostics;
}

} // namespace lumalink

#endif
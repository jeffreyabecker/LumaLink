#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "NativeRuntimeHost.h"
#include "LumaLinkConfig.h"

#include <chrono>
#include <csignal>
#include <memory>
#include <cstdint>
#include <iostream>
#include <system_error>
#include <thread>
#include <cstdlib>

#include "NativeThreadSafeQueue.h"
#include "modules/http/firmware/ServiceTags.h"

namespace
{
std::atomic<bool>* g_stopRequested = nullptr;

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

std::unique_ptr<lumalink::platform::filesystem::IFileSystem> NativeRuntimeHost::createPlatformFilesystem()
{
#if defined(_WIN32)
    return std::make_unique<lumalink::platform::windows::WindowsFs>();
#else
    return std::make_unique<lumalink::platform::posix::PosixFS>();
#endif
}

std::unique_ptr<lumalink::platform::filesystem::IFileSystem>
NativeRuntimeHost::createScopedFilesystem(lumalink::platform::filesystem::IFileSystem& filesystem,
                                          const std::string_view dataRoot)
{
    const std::string normalizedRoot = filesystem.normalizePath(dataRoot);
    if (!filesystem.exists(normalizedRoot))
    {
        (void)filesystem.mkdir(normalizedRoot);
    }

    return filesystem.getScoped(normalizedRoot);
}

NativeRuntimeHost::NativeRuntimeHost(NativeAppOptions options)
    : options_(std::move(options)), paths_(resolvePaths(options_.dataRoot)),
      platformFilesystem_(createPlatformFilesystem()),
      filesystem_(createScopedFilesystem(*platformFilesystem_, paths_.dataRoot)),
      services_(
          [this]()
          {
              ServiceRegistry services;
              services.set(service_tags::FileSystem,
                           static_cast<lumalink::platform::filesystem::IFileSystem&>(*filesystem_));
              services.set(service_tags::Runtime, static_cast<IRuntime*>(this));
              services.set(service_tags::NetworkTransportFactory,
                           static_cast<lumalink::platform::transport::ITransportFactory&>(transportFactory_));
              services.set<uint16_t>(service_tags::HttpListenPort, options_.httpListenPort);
              return services;
          }()),
      app_(std::make_unique<App>(services_))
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

    if (!ensureDataDirectories())
    {
        state_.store(NativeLifecycleState::Faulted);
        return makeReport(NativeRuntimeOutcome::BootstrapPathFailure);
    }

    if (!std::filesystem::exists(paths_.assetRoot))
    {
    }

    state_.store(NativeLifecycleState::SettingUp);
    app_ = std::make_unique<App>(services_);

    app_->setUp();

    state_.store(NativeLifecycleState::Starting);

    if (!app_->start())
    {
        state_.store(NativeLifecycleState::Faulted);
        return makeReport(NativeRuntimeOutcome::StartupDependencyFailure);
    }

    state_.store(NativeLifecycleState::Running);
    return makeReport(NativeRuntimeOutcome::Running);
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

    return makeReport(NativeRuntimeOutcome::CleanStop);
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

const NativePathPolicy& NativeRuntimeHost::paths() const
{
    return paths_;
}

NativePathPolicy NativeRuntimeHost::resolvePaths(const std::filesystem::path& dataRoot) const
{
    const std::filesystem::path normalizedDataRoot =
        dataRoot.is_absolute() ? dataRoot : std::filesystem::absolute(dataRoot);

    return NativePathPolicy{
        .dataRoot = normalizedDataRoot.string(),
        .configRoot = (normalizedDataRoot / "config").string(),
        .assetRoot = (normalizedDataRoot / "www").string(),
        .logsRoot = (normalizedDataRoot / "logs").string(),
    };
}

NativeRuntimeReport NativeRuntimeHost::makeReport(const NativeRuntimeOutcome outcome) const
{
    return NativeRuntimeReport{
        .outcome = outcome,
        .exitCode = static_cast<NativeExitCode>(exitCodeValue(outcome)),
    };
}

bool NativeRuntimeHost::ensureDataDirectories()
{
    constexpr std::array<const std::string NativePathPolicy::*, 3> RequiredPaths = {
        &NativePathPolicy::dataRoot,
        &NativePathPolicy::configRoot,
        &NativePathPolicy::logsRoot,
    };

    for (const auto member : RequiredPaths)
    {
        const std::string& path = paths_.*member;
        std::error_code errorCode;
        const std::filesystem::path directoryPath(path);
        const bool exists = std::filesystem::exists(directoryPath, errorCode);
        if (errorCode)
        {
            return false;
        }

        if (exists)
        {
            if (!std::filesystem::is_directory(directoryPath, errorCode))
            {
                return false;
            }

            if (errorCode)
            {
                return false;
            }

            continue;
        }

        if (!std::filesystem::create_directories(directoryPath, errorCode) && errorCode)
        {
            return false;
        }
    }

    return true;
}

void NativeRuntimeHost::installLogSink()
{
}

} // namespace lumalink

#endif
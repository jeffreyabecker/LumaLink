#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <LumaLinkHttp.h>
#include <LumaLinkPlatform.h>

#include "App.h"
#include "HostFsFixture.h"
#include "observability/Logger.h"
#include "platform/IRuntimeServices.h"
#include "platform/native/NativeThreadSafeQueue.h"

using lumalink::App;
using lumalink::AppDependencies;
using lumalink::ITaskRuntime;
using lumalink::KernelTaskRegistration;
using lumalink::Logger;
using lumalink::RuntimeControlSnapshot;
using lumalink::test::HostFsFixture;

namespace
{

constexpr std::string_view HttpServerTaskName = "http.server";
constexpr std::string_view RenderLoopTaskName = "render.loop";
constexpr std::string_view RenderStreamTaskName = "render-stream.broadcast";

class FakeServer final : public lumalink::platform::transport::IServer
{
  public:
    explicit FakeServer(const std::uint16_t port) : port_(port)
    {
    }

    std::unique_ptr<lumalink::platform::transport::IClient> accept() override
    {
        return nullptr;
    }

    void begin() override
    {
        ++beginCount;
    }

    std::uint16_t port() const override
    {
        return port_;
    }

    std::string_view localAddress() const override
    {
        return localAddress_;
    }

    void end() override
    {
        ++endCount;
    }

    int beginCount = 0;
    int endCount = 0;

  private:
    std::uint16_t port_ = 0;
    std::string localAddress_ = "127.0.0.1";
};

class FakeTransportFactory final : public lumalink::platform::transport::ITransportFactory
{
  public:
    std::unique_ptr<lumalink::platform::transport::IServer> createServer(const std::uint16_t port) override
    {
        ++createServerCallCount;
        auto server = std::make_unique<FakeServer>(port);
        lastServer = server.get();
        return server;
    }

    std::unique_ptr<lumalink::platform::transport::IClient> createClient(std::string_view, std::uint16_t) override
    {
        return nullptr;
    }

    std::unique_ptr<lumalink::platform::transport::IPeer> createPeer() override
    {
        return nullptr;
    }

    std::string getHostByName(std::string_view hostName) override
    {
        return std::string(hostName);
    }

    int createServerCallCount = 0;
    FakeServer* lastServer = nullptr;
};

class RuntimeControlStub final : public lumalink::IRuntimeControlSurface
{
  public:
    RuntimeControlSnapshot getRuntimeControlSnapshot() const override
    {
        return snapshot_;
    }

    bool requestOrderlyShutdown() override
    {
        orderlyShutdownRequested = true;
        return true;
    }

    bool requestReboot() override
    {
        rebootRequested = true;
        return true;
    }

    RuntimeControlSnapshot snapshot_{};
    bool orderlyShutdownRequested = false;
    bool rebootRequested = false;
};

class RecordingTaskRuntime final : public ITaskRuntime
{
  public:
    bool start(KernelTaskRegistration& task) override
    {
        startedTaskNames.push_back(task.name);
        task.started = true;
        task.nativeHandle = this;
        return true;
    }

    TickCount currentTickCount() const override
    {
        return 0;
    }

    TickCount millisecondsToTicks(const uint32_t milliseconds) const override
    {
        return milliseconds;
    }

    void delay(TickCount) const override
    {
    }

    void yield() const override
    {
    }

    void delayUntil(TickCount& lastWakeTime, TickCount periodTicks) const override
    {
        lastWakeTime += periodTicks;
    }

    void requestStop() override
    {
        stopRequested = true;
    }

    void join() override
    {
        joinCalled = true;
    }

    std::vector<std::string> startedTaskNames{};
    bool stopRequested = false;
    bool joinCalled = false;
};

class RuntimeServicesStub final : public lumalink::IRuntimeServices
{
  public:
    RuntimeServicesStub(ITaskRuntime& taskRuntime, lumalink::IRuntimeControlSurface& runtimeControl)
        : taskRuntime_(&taskRuntime), runtimeControl_(&runtimeControl)
    {
    }

    ITaskRuntime* taskRuntime() override
    {
        return taskRuntime_;
    }

    lumalink::IRuntimeControlSurface* runtimeControl() override
    {
        return runtimeControl_;
    }

    std::unique_ptr<lumalink::IRenderCommandQueue> createRenderCommandQueue() override
    {
        ++queueCreateCount;
        return std::make_unique<lumalink::NativeThreadSafeQueue<lumalink::RenderCommandBatch>>(
            lumalink::RenderCommandQueueDepth);
    }

    int queueCreateCount = 0;

  private:
    ITaskRuntime* taskRuntime_ = nullptr;
    lumalink::IRuntimeControlSurface* runtimeControl_ = nullptr;
};

class AppStartupFixture
{
  public:
    AppStartupFixture()
        : logger_(),
          services_([this]()
                    {
                        lumalink::ServiceRegistry services;
                        services.set(lumalink::ServiceRegistry::FileSystemServiceTag, hostFs_.filesystem());
                        services.set(lumalink::ServiceRegistry::RuntimeServicesServiceTag,
                                     static_cast<lumalink::IRuntimeServices*>(&runtimeServices_));
                        services.set(lumalink::ServiceRegistry::NetworkTransportFactoryServiceTag,
                                     static_cast<lumalink::platform::transport::ITransportFactory&>(transportFactory_));
                        services.set<uint16_t>(lumalink::ServiceRegistry::HttpListenPortServiceTag, httpListenPort_);
                        return services;
                    }()),
          app_(AppDependencies{.logger = logger_, .services = services_, .configPath = hostFs_.configRoot().c_str()})
    {
        logger_.setSink(lumalink::nilLogSink);
        runtimeControl_.snapshot_.millisecondsPerTick = 25;
    }

    void setUp()
    {
        TEST_ASSERT_TRUE(hostFs_.filesystem().mkdir(hostFs_.configRoot()));
        app_.setUp();
    }

    Logger logger_;
    HostFsFixture hostFs_;
    FakeTransportFactory transportFactory_{};
    std::uint16_t httpListenPort_ = 18123;
    lumalink::ServiceRegistry services_{};
    RecordingTaskRuntime taskRuntime_{};
    RuntimeControlStub runtimeControl_{};
    RuntimeServicesStub runtimeServices_{taskRuntime_, runtimeControl_};
    App app_;
};

std::unique_ptr<AppStartupFixture> ActiveFixture;

bool containsTaskName(const std::vector<std::string>& taskNames, const std::string_view taskName)
{
    return std::any_of(taskNames.begin(), taskNames.end(), [taskName](const std::string& candidate)
                       { return candidate == taskName; });
}

static void localSetUp()
{
    ActiveFixture = std::make_unique<AppStartupFixture>();
    ActiveFixture->setUp();
}

static void localTearDown()
{
    ActiveFixture.reset();
}

void test_app_setup_uses_bootstrap_platform_services_without_globals()
{
    auto* runtimeServices =
        ActiveFixture->services_.find<lumalink::IRuntimeServices>(lumalink::ServiceRegistry::RuntimeServicesServiceTag);
    auto* filesystem = ActiveFixture->services_.find<lumalink::platform::filesystem::IFileSystem>(
        lumalink::ServiceRegistry::FileSystemServiceTag);
    auto* transportFactory = ActiveFixture->services_.find<lumalink::platform::transport::ITransportFactory>(
        lumalink::ServiceRegistry::NetworkTransportFactoryServiceTag);
    auto* httpServer =
        ActiveFixture->services_.find<lumalink::http::server::HttpServerBase>(lumalink::ServiceRegistry::HttpServerServiceTag);
    auto* httpConfig = ActiveFixture->services_.find<lumalink::http::server::WebServerConfig>(
        lumalink::ServiceRegistry::HttpServerConfigServiceTag);

    TEST_ASSERT_EQUAL_PTR(&ActiveFixture->runtimeServices_, runtimeServices);
    TEST_ASSERT_EQUAL_PTR(&ActiveFixture->transportFactory_, transportFactory);
    TEST_ASSERT_NOT_NULL(filesystem);
    TEST_ASSERT_NOT_NULL(httpServer);
    TEST_ASSERT_NOT_NULL(httpConfig);
    TEST_ASSERT_EQUAL_INT(1, ActiveFixture->transportFactory_.createServerCallCount);
    TEST_ASSERT_NOT_NULL(ActiveFixture->transportFactory_.lastServer);
    TEST_ASSERT_EQUAL_INT(0, ActiveFixture->transportFactory_.lastServer->beginCount);
    TEST_ASSERT_EQUAL_INT(1, ActiveFixture->runtimeServices_.queueCreateCount);
    TEST_ASSERT_TRUE(ActiveFixture->app_.tasks().hasTask(RenderLoopTaskName));
    TEST_ASSERT_FALSE(ActiveFixture->app_.tasks().isTaskStarted(RenderLoopTaskName));
}

void test_app_start_registers_module_tasks_before_runtime_start_all()
{
    TEST_ASSERT_TRUE(ActiveFixture->app_.start());

    auto* renderPipeline =
        ActiveFixture->services_.find<lumalink::RenderPipeline>(lumalink::ServiceRegistry::RenderPipelineServiceTag);

    TEST_ASSERT_NOT_NULL(renderPipeline);
    TEST_ASSERT_TRUE(ActiveFixture->app_.tasks().hasTask(RenderLoopTaskName));
    TEST_ASSERT_TRUE(ActiveFixture->app_.tasks().hasTask(HttpServerTaskName));
    TEST_ASSERT_TRUE(ActiveFixture->app_.tasks().hasTask(RenderStreamTaskName));
    TEST_ASSERT_TRUE(ActiveFixture->app_.tasks().isTaskStarted(RenderLoopTaskName));
    TEST_ASSERT_TRUE(ActiveFixture->app_.tasks().isTaskStarted(HttpServerTaskName));
    TEST_ASSERT_TRUE(ActiveFixture->app_.tasks().isTaskStarted(RenderStreamTaskName));
    TEST_ASSERT_TRUE(containsTaskName(ActiveFixture->taskRuntime_.startedTaskNames, RenderLoopTaskName));
    TEST_ASSERT_TRUE(containsTaskName(ActiveFixture->taskRuntime_.startedTaskNames, HttpServerTaskName));
    TEST_ASSERT_TRUE(containsTaskName(ActiveFixture->taskRuntime_.startedTaskNames, RenderStreamTaskName));
    TEST_ASSERT_NOT_NULL(ActiveFixture->transportFactory_.lastServer);
    TEST_ASSERT_EQUAL_INT(1, ActiveFixture->transportFactory_.lastServer->beginCount);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_app_setup_uses_bootstrap_platform_services_without_globals);
    RUN_TEST(test_app_start_registers_module_tasks_before_runtime_start_all);
    return UNITY_END();
}

} // namespace

int run_test_a5_app_runtime_startup()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
#include "ConsolidatedNativeSuite.h"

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
#include "Logger.h"
#include "LoggerFactory.h"
#include "IRuntime.h"
#include "NativeThreadSafeQueue.h"
#include "Tasks.h"
#include "modules/http/firmware/OpenApiBuilder.h"
#include "modules/http/firmware/ServiceTags.h"
#include "render/RenderPipeline.h"

using lumalink::App;
using lumalink::IRuntime;
using lumalink::KernelTaskRegistration;
using lumalink::Logger;
using lumalink::LoggerFactory;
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

class RuntimeStub final : public IRuntime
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

    void abort(std::string_view) override
    {
        abortCalled = true;
    }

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

    std::unique_ptr<lumalink::ThreadSafeQueue<lumalink::RenderCommandBatch>> createRenderCommandQueue() override
    {
        ++queueCreateCount;
        return std::make_unique<lumalink::NativeThreadSafeQueue<lumalink::RenderCommandBatch>>(
            lumalink::RenderCommandQueueDepth);
    }

    std::vector<std::string> startedTaskNames{};
    bool stopRequested = false;
    bool joinCalled = false;
    bool abortCalled = false;
    RuntimeControlSnapshot snapshot_{};
    bool orderlyShutdownRequested = false;
    bool rebootRequested = false;
    int queueCreateCount = 0;
};

class AppStartupFixture
{
  public:
    AppStartupFixture()
                : loggerFactory_(),
                                        logger_(loggerFactory_.createLogger("test.app.startup")),
                    configPath_(hostFs_.configRoot()),
          services_([this]()
                    {
                        lumalink::ServiceRegistry services;
                        services.set(lumalink::service_tags::FileSystem, hostFs_.filesystem());
                        services.set(lumalink::service_tags::Runtime,
                                     static_cast<lumalink::IRuntime*>(&runtime_));
                        services.set(lumalink::service_tags::NetworkTransportFactory,
                                     static_cast<lumalink::platform::transport::ITransportFactory&>(transportFactory_));
                        services.set<uint16_t>(lumalink::service_tags::HttpListenPort, httpListenPort_);
                        services.set<lumalink::ILoggerFactory>(lumalink::service_tags::LoggerFactory,
                                                               static_cast<lumalink::ILoggerFactory&>(loggerFactory_));
                        services.set<std::string>(lumalink::service_tags::ConfigPath, configPath_);
                        return services;
                    }()),
          app_(services_)
    {
        runtime_.snapshot_.millisecondsPerTick = 25;
    }

    void setUp()
    {
        TEST_ASSERT_TRUE(hostFs_.filesystem().mkdir(hostFs_.configRoot()));
        app_.setUp();
    }

    LoggerFactory loggerFactory_;
    Logger logger_;
    HostFsFixture hostFs_;
    std::string configPath_;
    FakeTransportFactory transportFactory_{};
    std::uint16_t httpListenPort_ = 18123;
    lumalink::ServiceRegistry services_{};
    RuntimeStub runtime_{};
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
    auto* runtime = ActiveFixture->services_.find<lumalink::IRuntime>(
        lumalink::service_tags::Runtime);
    auto* filesystem = ActiveFixture->services_.find<lumalink::platform::filesystem::IFileSystem>(
        lumalink::service_tags::FileSystem);
    auto* transportFactory = ActiveFixture->services_.find<lumalink::platform::transport::ITransportFactory>(
        lumalink::service_tags::NetworkTransportFactory);
    auto* httpServer =
        ActiveFixture->services_.find<lumalink::http::server::HttpServerBase>(
            lumalink::service_tags::HttpServerBase);
    auto* httpConfig = ActiveFixture->services_.find<lumalink::http::server::WebServerConfig>(
        lumalink::service_tags::HttpServerConfig);

    TEST_ASSERT_EQUAL_PTR(&ActiveFixture->runtime_, runtime);
    TEST_ASSERT_EQUAL_PTR(&ActiveFixture->transportFactory_, transportFactory);
    TEST_ASSERT_NOT_NULL(filesystem);
    TEST_ASSERT_NOT_NULL(httpServer);
    TEST_ASSERT_NOT_NULL(httpConfig);
    TEST_ASSERT_EQUAL_INT(1, ActiveFixture->transportFactory_.createServerCallCount);
    TEST_ASSERT_NOT_NULL(ActiveFixture->transportFactory_.lastServer);
    TEST_ASSERT_EQUAL_INT(0, ActiveFixture->transportFactory_.lastServer->beginCount);
    TEST_ASSERT_EQUAL_INT(1, ActiveFixture->runtime_.queueCreateCount);
    auto* tasks = ActiveFixture->services_.find<lumalink::Tasks>(lumalink::service_tags::Tasks);
    TEST_ASSERT_NOT_NULL(tasks);
    TEST_ASSERT_TRUE(tasks->hasTask(RenderLoopTaskName));
    TEST_ASSERT_FALSE(tasks->isTaskStarted(RenderLoopTaskName));
    TEST_ASSERT_FALSE(ActiveFixture->runtime_.abortCalled);
}

void test_app_setup_materializes_http_openapi_builder()
{
    auto* openApiBuilder = ActiveFixture->services_.find<lumalink::module::http::openapi::OpenApiBuilder>(
        lumalink::service_tags::HttpOpenApi);

    TEST_ASSERT_FALSE(ActiveFixture->runtime_.abortCalled);
    TEST_ASSERT_NOT_NULL(openApiBuilder);

    const std::string_view document = openApiBuilder->getOpenApiDocument();
    TEST_ASSERT_NOT_EQUAL(0, document.size());
    TEST_ASSERT_NOT_NULL(strstr(document.data(), "/api/openapi.json"));
}

void test_app_start_registers_module_tasks_before_runtime_start_all()
{
    TEST_ASSERT_TRUE(ActiveFixture->app_.start());

    auto* renderPipeline =
        ActiveFixture->services_.find<lumalink::RenderPipeline>(lumalink::service_tags::RenderPipeline);
    auto* tasks = ActiveFixture->services_.find<lumalink::Tasks>(lumalink::service_tags::Tasks);

    TEST_ASSERT_NOT_NULL(renderPipeline);
    TEST_ASSERT_NOT_NULL(tasks);
    TEST_ASSERT_TRUE(tasks->hasTask(RenderLoopTaskName));
    TEST_ASSERT_TRUE(tasks->hasTask(HttpServerTaskName));
    TEST_ASSERT_TRUE(tasks->hasTask(RenderStreamTaskName));
    TEST_ASSERT_TRUE(tasks->isTaskStarted(RenderLoopTaskName));
    TEST_ASSERT_TRUE(tasks->isTaskStarted(HttpServerTaskName));
    TEST_ASSERT_TRUE(tasks->isTaskStarted(RenderStreamTaskName));
    TEST_ASSERT_TRUE(containsTaskName(ActiveFixture->runtime_.startedTaskNames, RenderLoopTaskName));
    TEST_ASSERT_TRUE(containsTaskName(ActiveFixture->runtime_.startedTaskNames, HttpServerTaskName));
    TEST_ASSERT_TRUE(containsTaskName(ActiveFixture->runtime_.startedTaskNames, RenderStreamTaskName));
    TEST_ASSERT_NOT_NULL(ActiveFixture->transportFactory_.lastServer);
    TEST_ASSERT_EQUAL_INT(1, ActiveFixture->transportFactory_.lastServer->beginCount);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_app_setup_uses_bootstrap_platform_services_without_globals);
    RUN_TEST(test_app_setup_materializes_http_openapi_builder);
    RUN_TEST(test_app_start_registers_module_tasks_before_runtime_start_all);
    return UNITY_END();
}

} // namespace

int run_test_a5_app_runtime_startup()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
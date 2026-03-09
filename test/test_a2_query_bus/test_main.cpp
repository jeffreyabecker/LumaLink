#include <unity.h>

#include "control/QueryBus.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "module/Module.h"
#include "module/ModuleManager.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::ControlSource;
using PicoLED::HardwareManager;
using PicoLED::IQueryHandler;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::Module;
using PicoLED::ModuleManager;
using PicoLED::QueryBus;
using PicoLED::QueryContext;
using PicoLED::QueryResult;
using PicoLED::SimpleQueryHandler;
using PicoLED::Test::HostFsFixture;

namespace
{

struct GetBrightnessQuery
{
    static constexpr std::string_view TypeKey = "query.get-brightness";

    [[nodiscard]] static GetBrightnessQuery fromJsonObject(const JsonObject& json)
    {
        (void)json;
        return GetBrightnessQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct BrightnessReadModel
{
    uint8_t brightness = 0;
    uint32_t stateVersion = 0;
};

struct GetPowerQuery
{
    static constexpr std::string_view TypeKey = "query.get-power";

    [[nodiscard]] static GetPowerQuery fromJsonObject(const JsonObject& json)
    {
        (void)json;
        return GetPowerQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct PowerReadModel
{
    bool enabled = false;
    uint32_t stateVersion = 0;
};

uint32_t testNow()
{
    return 300;
}

class BrightnessQueryHandler : public IQueryHandler<GetBrightnessQuery, BrightnessReadModel>
{
  public:
    QueryResult<BrightnessReadModel> execute(const GetBrightnessQuery&, const QueryContext& context) override
    {
        executions += 1;
        lastCorrelationId = context.correlationId;
        return QueryResult<BrightnessReadModel>::success(BrightnessReadModel{.brightness = 128, .stateVersion = 12},
                                                         context.correlationId, "Brightness snapshot");
    }

    int executions = 0;
    uint32_t lastCorrelationId = 0;
};

class DuplicateBrightnessQueryHandler : public IQueryHandler<GetBrightnessQuery, BrightnessReadModel>
{
  public:
    QueryResult<BrightnessReadModel> execute(const GetBrightnessQuery&, const QueryContext& context) override
    {
        return QueryResult<BrightnessReadModel>::success(BrightnessReadModel{}, context.correlationId);
    }
};

class ModulePowerQueryHandler : public IQueryHandler<GetPowerQuery, PowerReadModel>
{
  public:
    QueryResult<PowerReadModel> execute(const GetPowerQuery&, const QueryContext& context) override
    {
        executions += 1;
        return QueryResult<PowerReadModel>::success(PowerReadModel{.enabled = true, .stateVersion = 21},
                                                    context.correlationId, "Power snapshot");
    }

    int executions = 0;
};

class QueryModule : public Module
{
  public:
    explicit QueryModule(std::string_view name) : Module(name) {}

    bool registerQueryHandlers(PicoLED::QueryBus& queries) override
    {
        registrationCalls += 1;
        return queries.registerHandler<GetPowerQuery, PowerReadModel>(name(), handler_);
    }

    int registrationCalls = 0;
    ModulePowerQueryHandler handler_;
};

class DuplicateQueryRegistrationModule : public Module
{
  public:
    explicit DuplicateQueryRegistrationModule(std::string_view name, bool critical) : Module(name, 100, critical) {}

    bool registerQueryHandlers(PicoLED::QueryBus& queries) override
    {
        registrationCalls += 1;
        return queries.registerHandler<GetPowerQuery, PowerReadModel>(name(), handler_);
    }

    int registrationCalls = 0;
    ModulePowerQueryHandler handler_;
};

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_query_bus_registers_and_executes_typed_handler()
{
    QueryBus bus;
    BrightnessQueryHandler handler;
    DuplicateBrightnessQueryHandler duplicateHandler;
    const QueryContext context{
        .source = ControlSource::Serial,
        .correlationId = 52,
        .timestampMs = 1234,
        .actor = "serial:test",
    };
    const bool registered = bus.registerHandler<GetBrightnessQuery, BrightnessReadModel>("brightness", handler);
    const bool duplicateRegistered =
        bus.registerHandler<GetBrightnessQuery, BrightnessReadModel>("brightness-duplicate", duplicateHandler);
    const bool hasHandler = bus.hasHandler<GetBrightnessQuery, BrightnessReadModel>();

    TEST_ASSERT_TRUE(registered);
    TEST_ASSERT_FALSE(duplicateRegistered);
    TEST_ASSERT_TRUE(hasHandler);
    TEST_ASSERT_EQUAL_UINT32(1, bus.handlerCount());

    const QueryResult<BrightnessReadModel> result =
        bus.execute<GetBrightnessQuery, BrightnessReadModel>(GetBrightnessQuery{}, context);

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", result.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Brightness snapshot", result.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(52, result.correlationId);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT8(128, result.response->brightness);
    TEST_ASSERT_EQUAL_UINT32(12, result.response->stateVersion);
    TEST_ASSERT_EQUAL_INT(1, handler.executions);
    TEST_ASSERT_EQUAL_UINT32(52, handler.lastCorrelationId);
}

void test_query_bus_returns_stable_code_for_unknown_query()
{
    QueryBus bus;
    const QueryContext context{
        .source = ControlSource::Http,
        .correlationId = 88,
        .timestampMs = 2000,
        .actor = "http:test",
    };

    const QueryResult<BrightnessReadModel> result =
        bus.execute<GetBrightnessQuery, BrightnessReadModel>(GetBrightnessQuery{}, context);

    TEST_ASSERT_FALSE(result.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_NOT_SUPPORTED", result.code.c_str());
    TEST_ASSERT_EQUAL_STRING("No handler registered for query", result.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(88, result.correlationId);
    TEST_ASSERT_FALSE(result.response.has_value());
}

void test_simple_query_handler_returns_referenced_value()
{
    QueryBus bus;
    const BrightnessReadModel brightnessReadModel{
        .brightness = 77,
        .stateVersion = 33,
    };
    SimpleQueryHandler<GetBrightnessQuery, BrightnessReadModel> handler(brightnessReadModel);
    const QueryContext context{
        .source = ControlSource::Module,
        .correlationId = 123,
        .timestampMs = 5000,
        .actor = "module:test",
    };

    const bool registered = bus.registerHandler<GetBrightnessQuery, std::reference_wrapper<const BrightnessReadModel>>(
        "simple.query", handler);
    TEST_ASSERT_TRUE(registered);

    const QueryResult<std::reference_wrapper<const BrightnessReadModel>> result =
        bus.execute<GetBrightnessQuery, std::reference_wrapper<const BrightnessReadModel>>(GetBrightnessQuery{},
                                                                                           context);

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", result.code.c_str());
    TEST_ASSERT_EQUAL_STRING("Query executed", result.message.c_str());
    TEST_ASSERT_EQUAL_UINT32(123, result.correlationId);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT8(77, result.response->get().brightness);
    TEST_ASSERT_EQUAL_UINT32(33, result.response->get().stateVersion);
    TEST_ASSERT_EQUAL_PTR(&brightnessReadModel, &result.response->get());
}

void test_kernel_registers_module_query_handlers_during_setup()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    QueryModule queryModule("query.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, moduleManager, logger);
    const QueryContext context{
        .source = ControlSource::Module,
        .correlationId = 101,
        .timestampMs = 4000,
        .actor = "module:test",
    };

    TEST_ASSERT_TRUE(moduleManager.registerModule(queryModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    const bool hasQueryHandler = kernel.queries().hasHandler<GetPowerQuery, PowerReadModel>();

    TEST_ASSERT_TRUE(hasQueryHandler);
    TEST_ASSERT_EQUAL_INT(1, queryModule.registrationCalls);

    const QueryResult<PowerReadModel> result =
        kernel.queries().execute<GetPowerQuery, PowerReadModel>(GetPowerQuery{}, context);

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_UINT32(101, result.correlationId);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_TRUE(result.response->enabled);
    TEST_ASSERT_EQUAL_UINT32(21, result.response->stateVersion);
    TEST_ASSERT_EQUAL_INT(1, queryModule.handler_.executions);
}

void test_optional_module_query_registration_failure_degrades_and_unregisters_handlers()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    QueryModule firstModule("first.module");
    DuplicateQueryRegistrationModule secondModule("second.module", false);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(firstModule));
    TEST_ASSERT_TRUE(moduleManager.registerModule(secondModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.begin());

    TEST_ASSERT_TRUE(kernel.isDegraded());
    TEST_ASSERT_FALSE(kernel.isFaulted());
    TEST_ASSERT_TRUE(firstModule.isEnabled());
    TEST_ASSERT_FALSE(secondModule.isEnabled());
    const bool hasQueryHandler = kernel.queries().hasHandler<GetPowerQuery, PowerReadModel>();

    TEST_ASSERT_TRUE(hasQueryHandler);
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());
    TEST_ASSERT_EQUAL_STRING("MODULE_QUERY_REGISTRATION_FAILED", kernel.startupIssues().front().code.data());
    TEST_ASSERT_FALSE(kernel.startupIssues().front().isCritical);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_query_bus_registers_and_executes_typed_handler);
    RUN_TEST(test_query_bus_returns_stable_code_for_unknown_query);
    RUN_TEST(test_simple_query_handler_returns_referenced_value);
    RUN_TEST(test_kernel_registers_module_query_handlers_during_setup);
    RUN_TEST(test_optional_module_query_registration_failure_degrades_and_unregisters_handlers);
    return UNITY_END();
}
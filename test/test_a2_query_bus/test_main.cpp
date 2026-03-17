#include <fstream>

#include <unity.h>

#include "control/QueryBus.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "module/Module.h"
#include "module/ModuleManager.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"
#include "TestPaletteFactories.h"

using PicoLED::ConfigurationManager;
using PicoLED::ControlSource;
using PicoLED::HardwareManager;
using PicoLED::IQueryHandler;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::Module;
using PicoLED::ModuleManager;
using PicoLED::PaletteCatalogStore;
using PicoLED::QueryBus;
using PicoLED::QueryContext;
using PicoLED::QueryResult;
using PicoLED::SimpleQueryHandler;
using PicoLED::Test::HostFsFixture;

namespace
{

void writeDefaultPalettes(HostFsFixture& fixture)
{
    std::filesystem::create_directories(fixture.rootPath() / "config");
    const std::string palettePath = (fixture.rootPath() / "config" / "default-palettes.json").string();
    std::ofstream file(palettePath, std::ios::binary | std::ios::trunc);
    file << std::string(R"({
    "version": 1,
    "palettes": [
        {
            "id": "sunset",
            "displayName": "Sunset",
            "sortOrder": 10.0,
            "source": {
                "stops": ")") +
                PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF") +
                R"("
            }
        }
    ]
})";
}

struct GetBrightnessQuery
{
    static constexpr std::string_view TypeKey = "query.get-brightness";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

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
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","brightness","stateVersion"],"properties":{"schemaVersion":{"type":"integer"},"brightness":{"type":"integer"},"stateVersion":{"type":"integer"}}})json";

    uint32_t schemaVersion = 1;
    uint8_t brightness = 0;
    uint32_t stateVersion = 0;

    [[nodiscard]] static BrightnessReadModel fromJsonObject(const JsonObject& json)
    {
        BrightnessReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.brightness = json["brightness"] | 0;
        model.stateVersion = json["stateVersion"] | 0;
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["brightness"] = brightness;
        json["stateVersion"] = stateVersion;
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetPowerQuery
{
    static constexpr std::string_view TypeKey = "query.get-power";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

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
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","enabled","stateVersion"],"properties":{"schemaVersion":{"type":"integer"},"enabled":{"type":"boolean"},"stateVersion":{"type":"integer"}}})json";

    uint32_t schemaVersion = 1;
    bool enabled = false;
    uint32_t stateVersion = 0;

    [[nodiscard]] static PowerReadModel fromJsonObject(const JsonObject& json)
    {
        PowerReadModel model;
        model.schemaVersion = json["schemaVersion"] | 1;
        model.enabled = json["enabled"] | false;
        model.stateVersion = json["stateVersion"] | 0;
        return model;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["schemaVersion"] = schemaVersion;
        json["enabled"] = enabled;
        json["stateVersion"] = stateVersion;
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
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

        BrightnessReadModel readModel;
        readModel.brightness = 128;
        readModel.stateVersion = 12;

        return QueryResult<BrightnessReadModel>::success(readModel, context.correlationId, "Brightness snapshot");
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

        PowerReadModel readModel;
        readModel.enabled = true;
        readModel.stateVersion = 21;

        return QueryResult<PowerReadModel>::success(readModel, context.correlationId, "Power snapshot");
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

struct QueryState
{
    uint32_t mutationCount = 0;
    uint32_t stateVersion = 0;
    uint8_t brightness = 0;
};

class NonMutatingBrightnessQueryHandler : public IQueryHandler<GetBrightnessQuery, BrightnessReadModel>
{
  public:
    explicit NonMutatingBrightnessQueryHandler(QueryState& state) : state_(state) {}

    QueryResult<BrightnessReadModel> execute(const GetBrightnessQuery&, const QueryContext& context) override
    {
        executionCount += 1;

        BrightnessReadModel readModel;
        readModel.brightness = state_.brightness;
        readModel.stateVersion = state_.stateVersion;

        return QueryResult<BrightnessReadModel>::success(readModel, context.correlationId, "Brightness read");
    }

    int executionCount = 0;

  private:
    QueryState& state_;
};

} // namespace

static_assert(PicoLED::IsCommandContract<GetBrightnessQuery>);
static_assert(PicoLED::IsCommandContract<GetPowerQuery>);
static_assert(PicoLED::IsReadModelContract<BrightnessReadModel>);
static_assert(PicoLED::IsReadModelContract<PowerReadModel>);
static_assert(PicoLED::IsQueryResponseContract<BrightnessReadModel>);
static_assert(PicoLED::IsQueryResponseContract<std::reference_wrapper<const BrightnessReadModel>>);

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
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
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
    BrightnessReadModel brightnessReadModel;
    brightnessReadModel.brightness = 77;
    brightnessReadModel.stateVersion = 33;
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
    TEST_ASSERT_EQUAL_UINT32(1, result.response->get().schemaVersion);
    TEST_ASSERT_EQUAL_UINT8(77, result.response->get().brightness);
    TEST_ASSERT_EQUAL_UINT32(33, result.response->get().stateVersion);
    TEST_ASSERT_EQUAL_PTR(&brightnessReadModel, &result.response->get());
}

void test_kernel_registers_module_query_handlers_during_setup()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    QueryModule queryModule("query.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);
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
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
    TEST_ASSERT_TRUE(result.response->enabled);
    TEST_ASSERT_EQUAL_UINT32(21, result.response->stateVersion);
    TEST_ASSERT_EQUAL_INT(1, queryModule.handler_.executions);
}

void test_optional_module_query_registration_failure_degrades_and_unregisters_handlers()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    QueryModule firstModule("first.module");
    DuplicateQueryRegistrationModule secondModule("second.module", false);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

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

void test_query_bus_execution_does_not_mutate_backing_state()
{
    QueryBus bus;
    QueryState state{
        .mutationCount = 4,
        .stateVersion = 33,
        .brightness = 91,
    };
    NonMutatingBrightnessQueryHandler handler(state);
    const QueryContext context{
        .source = ControlSource::Http,
        .correlationId = 144,
        .timestampMs = 6000,
        .actor = "http:test",
    };

    const bool registered = bus.registerHandler<GetBrightnessQuery, BrightnessReadModel>("brightness", handler);
    TEST_ASSERT_TRUE(registered);

    const QueryResult<BrightnessReadModel> result =
        bus.execute<GetBrightnessQuery, BrightnessReadModel>(GetBrightnessQuery{}, context);

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_UINT32(4, state.mutationCount);
    TEST_ASSERT_EQUAL_UINT32(33, state.stateVersion);
    TEST_ASSERT_EQUAL_UINT8(91, state.brightness);
    TEST_ASSERT_EQUAL_INT(1, handler.executionCount);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT8(91, result.response->brightness);
    TEST_ASSERT_EQUAL_UINT32(33, result.response->stateVersion);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_query_bus_registers_and_executes_typed_handler);
    RUN_TEST(test_query_bus_returns_stable_code_for_unknown_query);
    RUN_TEST(test_simple_query_handler_returns_referenced_value);
    RUN_TEST(test_kernel_registers_module_query_handlers_during_setup);
    RUN_TEST(test_optional_module_query_registration_failure_degrades_and_unregisters_handlers);
    RUN_TEST(test_query_bus_execution_does_not_mutate_backing_state);
    return UNITY_END();
}
#include <string>

#include <unity.h>

#include "control/CommandBus.h"
#include "control/QueryBus.h"

using PicoLED::CommandBus;
using PicoLED::CommandContext;
using PicoLED::CommandResult;
using PicoLED::ControlSource;
using PicoLED::ICommandHandler;
using PicoLED::IQueryHandler;
using PicoLED::QueryBus;
using PicoLED::QueryContext;
using PicoLED::QueryResult;

namespace
{

struct ApplyPowerCommand
{
    static constexpr std::string_view TypeKey = "command.apply-power";
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["enabled"],"properties":{"enabled":{"type":"boolean"}}})json";

    bool enabled = false;

    [[nodiscard]] static ApplyPowerCommand fromJsonObject(const JsonObject& json)
    {
        ApplyPowerCommand command;
        command.enabled = json["enabled"] | false;
        return command;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["enabled"] = enabled;
        return json;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct GetPowerStateQuery
{
    static constexpr std::string_view TypeKey = "query.get-power-state";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetPowerStateQuery fromJsonObject(const JsonObject& json)
    {
        (void)json;
        return GetPowerStateQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

struct PowerStateReadModel
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","enabled","stateVersion"],"properties":{"schemaVersion":{"type":"integer"},"enabled":{"type":"boolean"},"stateVersion":{"type":"integer"}}})json";

    uint32_t schemaVersion = 1;
    bool enabled = false;
    uint32_t stateVersion = 0;

    [[nodiscard]] static PowerStateReadModel fromJsonObject(const JsonObject& json)
    {
        PowerStateReadModel model;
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

struct PowerState
{
    bool enabled = false;
    uint32_t stateVersion = 7;
};

class ApplyPowerHandler : public ICommandHandler<ApplyPowerCommand>
{
  public:
    explicit ApplyPowerHandler(PowerState& state) : state_(state) {}

    CommandResult execute(const ApplyPowerCommand& command, const CommandContext& context) override
    {
        const uint32_t previousStateVersion = state_.stateVersion;
        state_.enabled = command.enabled;
        state_.stateVersion += 1;
        executionCount += 1;
        lastSource = context.source;

        return CommandResult::success(context.correlationId, previousStateVersion, state_.stateVersion,
                                      "Power applied");
    }

    int executionCount = 0;
    ControlSource lastSource = ControlSource::Module;

  private:
    PowerState& state_;
};

class PowerStateQueryHandler : public IQueryHandler<GetPowerStateQuery, PowerStateReadModel>
{
  public:
    explicit PowerStateQueryHandler(const PowerState& state) : state_(state) {}

    QueryResult<PowerStateReadModel> execute(const GetPowerStateQuery&, const QueryContext& context) override
    {
        executionCount += 1;

        PowerStateReadModel model;
        model.enabled = state_.enabled;
        model.stateVersion = state_.stateVersion;

        return QueryResult<PowerStateReadModel>::success(model, context.correlationId, "Power snapshot");
    }

    int executionCount = 0;

  private:
    const PowerState& state_;
};

class ControlParityScaffoldFixture
{
  public:
    ControlParityScaffoldFixture()
    {
        const bool commandRegistered = commands.registerHandler<ApplyPowerCommand>("test.scaffold", commandHandler);
        const bool queryRegistered =
            queries.registerHandler<GetPowerStateQuery, PowerStateReadModel>("test.scaffold", queryHandler);

        TEST_ASSERT_TRUE(commandRegistered);
        TEST_ASSERT_TRUE(queryRegistered);
    }

    [[nodiscard]] static CommandContext makeContext(const ControlSource source, const uint32_t correlationId)
    {
        return CommandContext{
            .source = source,
            .correlationId = correlationId,
            .timestampMs = 1234,
            .actor = "parity-scaffold",
        };
    }

    PowerState state;
    ApplyPowerHandler commandHandler{state};
    PowerStateQueryHandler queryHandler{state};
    CommandBus commands;
    QueryBus queries;
};

void ignore_placeholder(const char* adapterName, const char* contractName)
{
    std::string message = std::string("P0-09 scaffold only: ") + adapterName + " parity for " + contractName +
                          " is deferred until A5 adapter implementation";
    TEST_IGNORE_MESSAGE(message.c_str());
}

} // namespace

static_assert(PicoLED::IsCommandContract<ApplyPowerCommand>);
static_assert(PicoLED::IsCommandContract<GetPowerStateQuery>);
static_assert(PicoLED::IsReadModelContract<PowerStateReadModel>);

void setUp()
{
}

void tearDown()
{
}

void test_parity_scaffold_direct_command_baseline_executes_through_command_bus()
{
    ControlParityScaffoldFixture fixture;
    ApplyPowerCommand command;
    command.enabled = true;

    const CommandResult result =
        fixture.commands.execute(command, ControlParityScaffoldFixture::makeContext(ControlSource::Serial, 41));

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", result.code.c_str());
    TEST_ASSERT_EQUAL(41, result.correlationId);
    TEST_ASSERT_TRUE(fixture.state.enabled);
    TEST_ASSERT_EQUAL(8, fixture.state.stateVersion);
    TEST_ASSERT_EQUAL(1, fixture.commandHandler.executionCount);
    TEST_ASSERT_EQUAL(static_cast<int>(ControlSource::Serial), static_cast<int>(fixture.commandHandler.lastSource));
}

void test_parity_scaffold_direct_query_baseline_executes_through_query_bus()
{
    ControlParityScaffoldFixture fixture;
    fixture.state.enabled = true;
    fixture.state.stateVersion = 22;

    const QueryResult<PowerStateReadModel> result = fixture.queries.execute<GetPowerStateQuery, PowerStateReadModel>(
        GetPowerStateQuery{}, ControlParityScaffoldFixture::makeContext(ControlSource::Http, 73));

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", result.code.c_str());
    TEST_ASSERT_EQUAL(73, result.correlationId);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_TRUE(result.response->enabled);
    TEST_ASSERT_EQUAL(22, result.response->stateVersion);
    TEST_ASSERT_EQUAL(1, fixture.queryHandler.executionCount);
}

void test_parity_scaffold_serial_command_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("Serial", "command.apply-power");
}

void test_parity_scaffold_http_command_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("HTTP", "command.apply-power");
}

void test_parity_scaffold_ddp_command_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("DDP", "command.apply-power");
}

void test_parity_scaffold_serial_query_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("Serial", "query.get-power-state");
}

void test_parity_scaffold_http_query_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("HTTP", "query.get-power-state");
}

void test_parity_scaffold_ddp_query_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("DDP", "query.get-power-state");
}

int main()
{
    UNITY_BEGIN();

    RUN_TEST(test_parity_scaffold_direct_command_baseline_executes_through_command_bus);
    RUN_TEST(test_parity_scaffold_direct_query_baseline_executes_through_query_bus);
    RUN_TEST(test_parity_scaffold_serial_command_case_is_placeholder_until_adapter_exists);
    RUN_TEST(test_parity_scaffold_http_command_case_is_placeholder_until_adapter_exists);
    RUN_TEST(test_parity_scaffold_ddp_command_case_is_placeholder_until_adapter_exists);
    RUN_TEST(test_parity_scaffold_serial_query_case_is_placeholder_until_adapter_exists);
    RUN_TEST(test_parity_scaffold_http_query_case_is_placeholder_until_adapter_exists);
    RUN_TEST(test_parity_scaffold_ddp_query_case_is_placeholder_until_adapter_exists);

    return UNITY_END();
}
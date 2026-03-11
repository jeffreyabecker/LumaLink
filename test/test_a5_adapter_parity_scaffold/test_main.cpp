#include <string>

#include <unity.h>

#include "control/CommandBus.h"
#include "control/QueryBus.h"
#include "control/SystemControlService.h"

using PicoLED::ApplySystemStateCommand;
using PicoLED::ApplySystemStateCommandHandler;
using PicoLED::CommandBus;
using PicoLED::CommandContext;
using PicoLED::CommandResult;
using PicoLED::ControlSource;
using PicoLED::GetSystemStateQuery;
using PicoLED::GetSystemStateQueryHandler;
using PicoLED::ICommandHandler;
using PicoLED::IQueryHandler;
using PicoLED::QueryBus;
using PicoLED::QueryContext;
using PicoLED::QueryResult;
using PicoLED::SystemControlService;
using PicoLED::SystemStateReadModel;

namespace
{

class ControlParityScaffoldFixture
{
  public:
    ControlParityScaffoldFixture()
    {
        commandHandler.bind(service);
        queryHandler.bind(service);

        const bool commandRegistered =
            commands.registerHandler<ApplySystemStateCommand>("test.scaffold", commandHandler);
        const bool validatorRegistered =
            commands.registerValidator<ApplySystemStateCommand>("test.scaffold", commandHandler);
        const bool queryRegistered =
            queries.registerHandler<GetSystemStateQuery, SystemStateReadModel>("test.scaffold", queryHandler);

        TEST_ASSERT_TRUE(commandRegistered);
        TEST_ASSERT_TRUE(validatorRegistered);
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

    SystemControlService service;
    ApplySystemStateCommandHandler commandHandler;
    GetSystemStateQueryHandler queryHandler;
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

static_assert(PicoLED::IsCommandContract<ApplySystemStateCommand>);
static_assert(PicoLED::IsCommandContract<GetSystemStateQuery>);
static_assert(PicoLED::IsReadModelContract<SystemStateReadModel>);

void setUp()
{
}

void tearDown()
{
}

void test_parity_scaffold_direct_command_baseline_executes_through_command_bus()
{
    ControlParityScaffoldFixture fixture;
    ApplySystemStateCommand command;
    command.powerEnabled = true;
    command.brightness = 128;

    const CommandResult result =
        fixture.commands.execute(command, ControlParityScaffoldFixture::makeContext(ControlSource::Serial, 41));

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", result.code.c_str());
    TEST_ASSERT_EQUAL(41, result.correlationId);
    TEST_ASSERT_TRUE(fixture.service.powerEnabled());
    TEST_ASSERT_EQUAL(128, fixture.service.brightness());
    TEST_ASSERT_EQUAL(1, fixture.service.stateVersion());
}

void test_parity_scaffold_direct_query_baseline_executes_through_query_bus()
{
    ControlParityScaffoldFixture fixture;
    ApplySystemStateCommand command;
    command.powerEnabled = false;
    command.brightness = 22;
    TEST_ASSERT_TRUE(
        fixture.commands.execute(command, ControlParityScaffoldFixture::makeContext(ControlSource::Module, 72)).ok);

    const QueryResult<SystemStateReadModel> result = fixture.queries.execute<GetSystemStateQuery, SystemStateReadModel>(
        GetSystemStateQuery{}, ControlParityScaffoldFixture::makeContext(ControlSource::Http, 73));

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", result.code.c_str());
    TEST_ASSERT_EQUAL(73, result.correlationId);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_FALSE(result.response->powerEnabled);
    TEST_ASSERT_EQUAL(22, result.response->brightness);
    TEST_ASSERT_EQUAL(1, result.response->stateVersion);
}

void test_parity_scaffold_serial_command_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("Serial", "command.system.state.apply");
}

void test_parity_scaffold_http_command_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("HTTP", "command.system.state.apply");
}

void test_parity_scaffold_ddp_command_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("DDP", "command.system.state.apply");
}

void test_parity_scaffold_serial_query_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("Serial", "query.system.state");
}

void test_parity_scaffold_http_query_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("HTTP", "query.system.state");
}

void test_parity_scaffold_ddp_query_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("DDP", "query.system.state");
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
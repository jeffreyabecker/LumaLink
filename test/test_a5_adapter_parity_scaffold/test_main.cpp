#include <fstream>
#include <string>

#include <unity.h>

#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "control/CommandBus.h"
#include "control/QueryBus.h"
#include "control/services/SystemControlService.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "module/ModuleManager.h"
#include "modules/serial_control/SerialControlAdapter.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::ApplySystemStateCommand;
using PicoLED::ApplySystemStateCommandHandler;
using PicoLED::CommandBus;
using PicoLED::CommandContext;
using PicoLED::CommandResult;
using PicoLED::ConfigurationManager;
using PicoLED::ControlCatalogReadModel;
using PicoLED::ControlSource;
using PicoLED::GetControlCatalogQuery;
using PicoLED::GetSystemStateQuery;
using PicoLED::GetSystemStateQueryHandler;
using PicoLED::HardwareManager;
using PicoLED::ICommandHandler;
using PicoLED::IQueryHandler;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::ModuleManager;
using PicoLED::PaletteCatalogStore;
using PicoLED::QueryBus;
using PicoLED::QueryContext;
using PicoLED::QueryResult;
using PicoLED::SerialControlAdapter;
using PicoLED::SystemControlService;
using PicoLED::SystemStateReadModel;
using PicoLED::Test::HostFsFixture;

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

void writeDefaultPalettes(HostFsFixture& fixture)
{
    std::filesystem::create_directories(fixture.rootPath() / "config");
    const std::string palettePath = (fixture.rootPath() / "config" / "default-palettes.json").string();
    std::ofstream file(palettePath, std::ios::binary | std::ios::trunc);
    file << R"({
    "$schema": "./default-palettes.schema.json",
    "version": 1,
    "palettes": [
        {
            "id": "fallback",
            "displayName": "Fallback",
            "sortOrder": 20.0,
            "source": {
                "stops": "0,000000|255,FFFFFF"
            }
        }
    ]
})";
}

uint32_t testNow()
{
    return 1234;
}

class SerialParityScaffoldFixture
{
  public:
    SerialParityScaffoldFixture()
        : configurationManager(hostFs.filesystem(), "/config"), hardwareManager(configurationManager),
          paletteManager(configurationManager), moduleManager(configurationManager), logger(testNow, 8),
          kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger), adapter(kernel)
    {
        writeDefaultPalettes(hostFs);
        TEST_ASSERT_TRUE(kernel.configure());
        TEST_ASSERT_TRUE(kernel.setup());
    }

    HostFsFixture hostFs;
    ConfigurationManager configurationManager;
    HardwareManager hardwareManager;
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager;
    Logger logger;
    Kernel kernel;
    SerialControlAdapter adapter;
};

void ignore_placeholder(const char* adapterName, const char* contractName)
{
    std::string message = std::string("P0-09 scaffold only: ") + adapterName + " parity for " + contractName +
                          " is deferred until A5 adapter implementation";
    TEST_IGNORE_MESSAGE(message.c_str());
}

[[nodiscard]] SystemStateReadModel parseSystemStatePayload(const std::string& payloadJson)
{
    JsonDocument document;
    const auto error = deserializeJson(document, payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<SystemStateReadModel>(document.as<JsonObjectConst>());
}

[[nodiscard]] ControlCatalogReadModel parseControlCatalogPayload(const std::string& payloadJson)
{
    JsonDocument document;
    const auto error = deserializeJson(document, payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<ControlCatalogReadModel>(document.as<JsonObjectConst>());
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

void test_parity_scaffold_serial_command_case_executes_through_serial_adapter()
{
    SerialParityScaffoldFixture fixture;

    const auto commandResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.system.state.apply","correlationId":81,"payload":{"powerEnabled":false,"brightness":64}})json");

    TEST_ASSERT_TRUE(commandResponse.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", commandResponse.code.c_str());
    TEST_ASSERT_TRUE(commandResponse.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, *commandResponse.stateVersion);
}

void test_parity_scaffold_serial_command_matches_direct_command_execution()
{
    ControlParityScaffoldFixture directFixture;
    SerialParityScaffoldFixture serialFixture;

    ApplySystemStateCommand directCommand;
    directCommand.powerEnabled = false;
    directCommand.brightness = 64;

    const CommandResult directResult = directFixture.commands.execute(
        directCommand, ControlParityScaffoldFixture::makeContext(ControlSource::Serial, 181));

    const auto serialResponse = serialFixture.adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.system.state.apply","correlationId":181,"payload":{"powerEnabled":false,"brightness":64}})json");

    TEST_ASSERT_EQUAL(directResult.ok, serialResponse.ok);
    TEST_ASSERT_EQUAL_STRING(directResult.code.c_str(), serialResponse.code.c_str());
    TEST_ASSERT_EQUAL_UINT32(directResult.correlationId, serialResponse.correlationId);
    TEST_ASSERT_TRUE(directResult.newStateVersion.has_value());
    TEST_ASSERT_TRUE(serialResponse.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(*directResult.newStateVersion, *serialResponse.stateVersion);
}

void test_parity_scaffold_http_command_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("HTTP", "command.system.state.apply");
}

void test_parity_scaffold_ddp_command_case_is_placeholder_until_adapter_exists()
{
    ignore_placeholder("DDP", "command.system.state.apply");
}

void test_parity_scaffold_serial_query_case_executes_through_serial_adapter()
{
    SerialParityScaffoldFixture fixture;

    TEST_ASSERT_TRUE(
        fixture.adapter
            .handleJsonRequest(
                R"json({"kind":"command","id":"command.system.state.apply","correlationId":82,"payload":{"powerEnabled":false,"brightness":19}})json")
            .ok);

    const auto queryResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.system.state","correlationId":83,"payload":{}})json");

    TEST_ASSERT_TRUE(queryResponse.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", queryResponse.code.c_str());
    TEST_ASSERT_EQUAL_UINT32(83, queryResponse.correlationId);
    TEST_ASSERT_NOT_NULL(strstr(queryResponse.payloadJson.c_str(), "\"powerEnabled\":false"));
    TEST_ASSERT_NOT_NULL(strstr(queryResponse.payloadJson.c_str(), "\"brightness\":19"));
}

void test_parity_scaffold_serial_query_matches_direct_query_execution()
{
    ControlParityScaffoldFixture directFixture;
    SerialParityScaffoldFixture serialFixture;

    ApplySystemStateCommand directCommand;
    directCommand.powerEnabled = false;
    directCommand.brightness = 19;
    TEST_ASSERT_TRUE(directFixture.commands
                         .execute(directCommand, ControlParityScaffoldFixture::makeContext(ControlSource::Serial, 182))
                         .ok);

    TEST_ASSERT_TRUE(
        serialFixture.adapter
            .handleJsonRequest(
                R"json({"kind":"command","id":"command.system.state.apply","correlationId":182,"payload":{"powerEnabled":false,"brightness":19}})json")
            .ok);

    const QueryResult<SystemStateReadModel> directQuery =
        directFixture.queries.execute<GetSystemStateQuery, SystemStateReadModel>(
            GetSystemStateQuery{}, ControlParityScaffoldFixture::makeContext(ControlSource::Serial, 183));
    const auto serialQuery = serialFixture.adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.system.state","correlationId":183,"payload":{}})json");

    TEST_ASSERT_TRUE(directQuery.ok);
    TEST_ASSERT_TRUE(directQuery.response.has_value());
    TEST_ASSERT_TRUE(serialQuery.ok);
    const SystemStateReadModel serialModel = parseSystemStatePayload(serialQuery.payloadJson);

    TEST_ASSERT_EQUAL(directQuery.response->powerEnabled, serialModel.powerEnabled);
    TEST_ASSERT_EQUAL(directQuery.response->brightness, serialModel.brightness);
    TEST_ASSERT_EQUAL_UINT32(directQuery.response->stateVersion, serialModel.stateVersion);
}

void test_parity_scaffold_serial_catalog_query_matches_direct_query_execution()
{
    SerialParityScaffoldFixture serialFixture;

    const QueryResult<ControlCatalogReadModel> directQuery =
        serialFixture.kernel.queries().execute<GetControlCatalogQuery, ControlCatalogReadModel>(
            GetControlCatalogQuery{}, QueryContext{
                                          .source = ControlSource::Serial,
                                          .correlationId = 184,
                                          .timestampMs = 1234,
                                          .actor = "parity-scaffold",
                                      });
    const auto serialQuery = serialFixture.adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.control.catalog","correlationId":184,"payload":{}})json");

    TEST_ASSERT_TRUE(directQuery.ok);
    TEST_ASSERT_TRUE(directQuery.response.has_value());
    TEST_ASSERT_TRUE(serialQuery.ok);
    const ControlCatalogReadModel serialModel = parseControlCatalogPayload(serialQuery.payloadJson);

    TEST_ASSERT_EQUAL_UINT32(directQuery.response->catalogGeneration, serialModel.catalogGeneration);
    TEST_ASSERT_EQUAL_UINT32(directQuery.response->contracts.size(), serialModel.contracts.size());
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
    RUN_TEST(test_parity_scaffold_serial_command_case_executes_through_serial_adapter);
    RUN_TEST(test_parity_scaffold_serial_command_matches_direct_command_execution);
    RUN_TEST(test_parity_scaffold_http_command_case_is_placeholder_until_adapter_exists);
    RUN_TEST(test_parity_scaffold_ddp_command_case_is_placeholder_until_adapter_exists);
    RUN_TEST(test_parity_scaffold_serial_query_case_executes_through_serial_adapter);
    RUN_TEST(test_parity_scaffold_serial_query_matches_direct_query_execution);
    RUN_TEST(test_parity_scaffold_serial_catalog_query_matches_direct_query_execution);
    RUN_TEST(test_parity_scaffold_http_query_case_is_placeholder_until_adapter_exists);
    RUN_TEST(test_parity_scaffold_ddp_query_case_is_placeholder_until_adapter_exists);

    return UNITY_END();
}
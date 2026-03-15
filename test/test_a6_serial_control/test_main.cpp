#include <fstream>
#include <array>

#include <unity.h>

#include "control/ControlCatalogProvider.h"
#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "control/contracts/system/SystemControlContracts.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "module/ModuleCatalogContracts.h"
#include "module/ModuleManager.h"
#include "modules/serial_control/SerialControlAdapter.h"
#include "modules/serial_control/SerialControlContracts.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::ControlCatalogReadModel;
using PicoLED::ControlRequestEnvelope;
using PicoLED::ControlResponseEnvelope;
using PicoLED::ControlSource;
using PicoLED::GetControlCatalogQuery;
using PicoLED::GetModuleCatalogQuery;
using PicoLED::GetSystemStateQuery;
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::KernelTaskCore;
using PicoLED::LogEvent;
using PicoLED::Logger;
using PicoLED::ModuleCatalogReadModel;
using PicoLED::ModuleManager;
using PicoLED::PaletteCatalogStore;
using PicoLED::QueryContext;
using PicoLED::SerialControlAdapter;
using PicoLED::SystemStateReadModel;
using PicoLED::SerialControl::GetSerialControlDiscoveryQuery;
using PicoLED::SerialControl::GetSerialControlStatusQuery;
using PicoLED::SerialControl::SerialControlDiscoveryReadModel;
using PicoLED::SerialControl::SerialControlStatusReadModel;
using PicoLED::Test::HostFsFixture;

namespace
{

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
    return 610;
}

[[nodiscard]] QueryContext serialQueryContext(const uint32_t correlationId = 610)
{
    return QueryContext{
        .source = ControlSource::Serial,
        .correlationId = correlationId,
        .timestampMs = testNow(),
        .actor = "serial-test",
    };
}

[[nodiscard]] const PicoLED::ControlContractDescriptor* findContract(const ControlCatalogReadModel& catalog,
                                                                     const char* id)
{
    for (const auto& contract : catalog.contracts)
    {
        if (contract.id == id)
        {
            return &contract;
        }
    }

    return nullptr;
}

[[nodiscard]] bool containsString(const std::vector<std::string>& values, const char* expected)
{
    for (const std::string& value : values)
    {
        if (value == expected)
        {
            return true;
        }
    }

    return false;
}

[[nodiscard]] bool hasLogEventContaining(const Logger& logger, const char* needle, const uint32_t correlationId)
{
    std::array<LogEvent, 16> events{};
    const std::size_t count = logger.snapshot(events);
    for (std::size_t index = 0; index < count && index < events.size(); ++index)
    {
        if (events[index].correlationId == correlationId && events[index].message.find(needle) != std::string::npos)
        {
            return true;
        }
    }

    return false;
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_serial_control_module_registers_status_query_and_returns_healthy_snapshot()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE((kernel.queries().hasHandler<GetSerialControlStatusQuery, SerialControlStatusReadModel>()));

    const auto result = kernel.queries().execute<GetSerialControlStatusQuery, SerialControlStatusReadModel>(
        GetSerialControlStatusQuery{}, serialQueryContext());

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_TRUE(result.response->healthy);
    TEST_ASSERT_EQUAL_STRING("serial", result.response->adapterId.c_str());
    TEST_ASSERT_EQUAL_STRING("Serial", result.response->boundInterface.c_str());
    TEST_ASSERT_EQUAL_STRING("healthy", result.response->moduleStatus.c_str());
    TEST_ASSERT_TRUE(result.response->stateVersion > 0);
}

void test_serial_control_module_is_visible_in_module_and_control_catalogs()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    const auto moduleCatalog = kernel.queries().execute<GetModuleCatalogQuery, ModuleCatalogReadModel>(
        GetModuleCatalogQuery{}, serialQueryContext(611));
    TEST_ASSERT_TRUE(moduleCatalog.ok);
    TEST_ASSERT_TRUE(moduleCatalog.response.has_value());
    TEST_ASSERT_EQUAL_STRING("serial.control", moduleCatalog.response->modules[0].name.c_str());

    const auto controlCatalog = kernel.queries().execute<GetControlCatalogQuery, ControlCatalogReadModel>(
        GetControlCatalogQuery{}, serialQueryContext(612));
    TEST_ASSERT_TRUE(controlCatalog.ok);
    TEST_ASSERT_TRUE(controlCatalog.response.has_value());
    TEST_ASSERT_NOT_NULL(findContract(*controlCatalog.response, "query.serial.control.status"));
    TEST_ASSERT_NOT_NULL(findContract(*controlCatalog.response, "query.serial.control.discovery"));
}

void test_serial_control_module_registers_discovery_query_and_returns_metadata_snapshot()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    const auto result = kernel.queries().execute<GetSerialControlDiscoveryQuery, SerialControlDiscoveryReadModel>(
        GetSerialControlDiscoveryQuery{}, serialQueryContext(613));

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_TRUE(result.response->healthy);
    TEST_ASSERT_EQUAL_STRING("serial", result.response->adapterId.c_str());
    TEST_ASSERT_EQUAL_STRING("serial.control", result.response->moduleName.c_str());
    TEST_ASSERT_EQUAL_STRING("Serial", result.response->boundInterface.c_str());
    TEST_ASSERT_EQUAL_STRING("arduino.serial", result.response->transport.c_str());
    TEST_ASSERT_TRUE(result.response->controlCatalogGeneration > 0);
    TEST_ASSERT_TRUE(result.response->moduleCatalogGeneration > 0);
    TEST_ASSERT_TRUE(containsString(result.response->capabilities, "discovery.query"));
    TEST_ASSERT_TRUE(containsString(result.response->queries, "query.serial.control.discovery"));
    TEST_ASSERT_TRUE(containsString(result.response->queries, "query.serial.control.status"));
}

void test_serial_control_adapter_dispatches_system_state_query_request()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    SerialControlAdapter adapter(kernel);
    const ControlResponseEnvelope response = adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.system.state","correlationId":701,"payload":{}})json");

    TEST_ASSERT_TRUE(response.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", response.code.c_str());
    TEST_ASSERT_EQUAL_UINT32(701, response.correlationId);
    TEST_ASSERT_FALSE(response.payloadJson.empty());
    TEST_ASSERT_NOT_NULL(strstr(response.payloadJson.c_str(), "\"powerEnabled\":true"));
    TEST_ASSERT_NOT_NULL(strstr(response.payloadJson.c_str(), "\"brightness\":255"));
}

void test_serial_control_adapter_dispatches_system_state_command_and_followup_query()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    SerialControlAdapter adapter(kernel);
    const ControlResponseEnvelope commandResponse = adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.system.state.apply","correlationId":702,"actor":"host-cli","payload":{"powerEnabled":false,"brightness":21}})json");

    TEST_ASSERT_TRUE(commandResponse.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", commandResponse.code.c_str());
    TEST_ASSERT_TRUE(commandResponse.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, *commandResponse.stateVersion);

    const auto queryResult = kernel.queries().execute<GetSystemStateQuery, SystemStateReadModel>(
        GetSystemStateQuery{}, serialQueryContext(703));
    TEST_ASSERT_TRUE(queryResult.ok);
    TEST_ASSERT_TRUE(queryResult.response.has_value());
    TEST_ASSERT_FALSE(queryResult.response->powerEnabled);
    TEST_ASSERT_EQUAL_UINT8(21, queryResult.response->brightness);
}

void test_serial_control_adapter_reports_parse_failure_with_stable_code()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    SerialControlAdapter adapter(kernel);
    const ControlResponseEnvelope response = adapter.handleJsonRequest("{not-json}");

    TEST_ASSERT_FALSE(response.ok);
    TEST_ASSERT_EQUAL_STRING("CTL_PARSE_FAILED", response.code.c_str());
    TEST_ASSERT_TRUE(hasLogEventContaining(logger, "CTL_PARSE_FAILED", 0));
}

void test_serial_control_adapter_rejects_invalid_request_envelope_shape()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    SerialControlAdapter adapter(kernel);
    const ControlResponseEnvelope response =
        adapter.handleJsonRequest(R"json({"kind":"query","id":99,"correlationId":704,"payload":{}})json");

    TEST_ASSERT_FALSE(response.ok);
    TEST_ASSERT_EQUAL_STRING("CTL_REQUEST_INVALID", response.code.c_str());
    TEST_ASSERT_TRUE(hasLogEventContaining(logger, "CTL_REQUEST_INVALID", 0));
}

void test_serial_control_adapter_rejects_structurally_invalid_system_payload_without_mutation()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    SerialControlAdapter adapter(kernel);
    const ControlResponseEnvelope commandResponse = adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.system.state.apply","correlationId":705,"payload":{"brightness":"high"}})json");

    TEST_ASSERT_FALSE(commandResponse.ok);
    TEST_ASSERT_EQUAL_STRING("CTL_PAYLOAD_INVALID", commandResponse.code.c_str());
    TEST_ASSERT_TRUE(hasLogEventContaining(logger, "CTL_PAYLOAD_INVALID", 705));

    const auto queryResult = kernel.queries().execute<GetSystemStateQuery, SystemStateReadModel>(
        GetSystemStateQuery{}, serialQueryContext(706));
    TEST_ASSERT_TRUE(queryResult.ok);
    TEST_ASSERT_TRUE(queryResult.response.has_value());
    TEST_ASSERT_TRUE(queryResult.response->powerEnabled);
    TEST_ASSERT_EQUAL_UINT8(255, queryResult.response->brightness);
}

void test_serial_control_adapter_dispatches_control_catalog_query_request()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    SerialControlAdapter adapter(kernel);
    const ControlResponseEnvelope response = adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.control.catalog","correlationId":707,"payload":{}})json");

    TEST_ASSERT_TRUE(response.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", response.code.c_str());
    TEST_ASSERT_FALSE(response.payloadJson.empty());
    TEST_ASSERT_NOT_NULL(strstr(response.payloadJson.c_str(), "\"query.palette.get\""));
    TEST_ASSERT_NOT_NULL(strstr(response.payloadJson.c_str(), "\"catalogGeneration\":"));
}

void test_serial_control_adapter_dispatches_discovery_query_request()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    SerialControlAdapter adapter(kernel);
    const ControlResponseEnvelope response = adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.serial.control.discovery","correlationId":708,"payload":{}})json");

    TEST_ASSERT_TRUE(response.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", response.code.c_str());
    TEST_ASSERT_FALSE(response.payloadJson.empty());
    TEST_ASSERT_NOT_NULL(strstr(response.payloadJson.c_str(), "\"adapterId\":\"serial\""));
    TEST_ASSERT_NOT_NULL(strstr(response.payloadJson.c_str(), "\"moduleName\":\"serial.control\""));
    TEST_ASSERT_NOT_NULL(strstr(response.payloadJson.c_str(), "\"controlCatalogGeneration\":"));
}

void test_serial_control_adapter_rejects_event_dispatch_with_diagnostics_log()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    SerialControlAdapter adapter(kernel);
    const ControlResponseEnvelope response = adapter.handleJsonRequest(
        R"json({"kind":"event","id":"event.serial.ignored","correlationId":709,"payload":{}})json");

    TEST_ASSERT_FALSE(response.ok);
    TEST_ASSERT_EQUAL_STRING("CTL_NOT_SUPPORTED", response.code.c_str());
    TEST_ASSERT_TRUE(hasLogEventContaining(logger, "CTL_NOT_SUPPORTED", 709));
}

void test_serial_control_module_registers_serial_io_task_during_begin()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.begin());
    TEST_ASSERT_TRUE(kernel.hasTask("serial.control.io"));
    TEST_ASSERT_TRUE(kernel.isTaskStarted("serial.control.io"));

    const auto tasks = kernel.tasks();
    TEST_ASSERT_EQUAL_UINT32(1, tasks.size());
    TEST_ASSERT_EQUAL_STRING("serial.control.io", tasks[0].name.c_str());
    TEST_ASSERT_EQUAL(static_cast<int>(KernelTaskCore::Core0), static_cast<int>(tasks[0].coreAffinity));
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_serial_control_module_registers_status_query_and_returns_healthy_snapshot);
    RUN_TEST(test_serial_control_module_is_visible_in_module_and_control_catalogs);
    RUN_TEST(test_serial_control_module_registers_discovery_query_and_returns_metadata_snapshot);
    RUN_TEST(test_serial_control_adapter_dispatches_system_state_query_request);
    RUN_TEST(test_serial_control_adapter_dispatches_system_state_command_and_followup_query);
    RUN_TEST(test_serial_control_adapter_reports_parse_failure_with_stable_code);
    RUN_TEST(test_serial_control_adapter_rejects_invalid_request_envelope_shape);
    RUN_TEST(test_serial_control_adapter_rejects_structurally_invalid_system_payload_without_mutation);
    RUN_TEST(test_serial_control_adapter_dispatches_control_catalog_query_request);
    RUN_TEST(test_serial_control_adapter_dispatches_discovery_query_request);
    RUN_TEST(test_serial_control_adapter_rejects_event_dispatch_with_diagnostics_log);
    RUN_TEST(test_serial_control_module_registers_serial_io_task_during_begin);
    return UNITY_END();
}
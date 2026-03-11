#include <fstream>

#include <unity.h>

#include "control/ControlCatalogProvider.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteManager.h"
#include "module/ModuleCatalogContracts.h"
#include "module/ModuleManager.h"
#include "modules/serial_control/SerialControlContracts.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::ControlCatalogReadModel;
using PicoLED::ControlSource;
using PicoLED::GetControlCatalogQuery;
using PicoLED::GetModuleCatalogQuery;
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::ModuleCatalogReadModel;
using PicoLED::ModuleManager;
using PicoLED::PaletteManager;
using PicoLED::QueryContext;
using PicoLED::SerialControl::GetSerialControlStatusQuery;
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
    PaletteManager paletteManager(configurationManager);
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
}

void test_serial_control_module_is_visible_in_module_and_control_catalogs()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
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
    TEST_ASSERT_EQUAL_STRING("query.serial.control.status", controlCatalog.response->contracts[8].id.c_str());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_serial_control_module_registers_status_query_and_returns_healthy_snapshot);
    RUN_TEST(test_serial_control_module_is_visible_in_module_and_control_catalogs);
    return UNITY_END();
}
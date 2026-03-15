#include <fstream>

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "module/Module.h"
#include "module/ModuleCatalogContracts.h"
#include "module/ModuleManager.h"
#include "modules/serial_control/SerialControlContracts.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::ControlSource;
using PicoLED::GetModuleCatalogQuery;
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::Module;
using PicoLED::ModuleCatalogReadModel;
using PicoLED::ModuleManager;
using PicoLED::PaletteCatalogStore;
using PicoLED::QueryContext;
using PicoLED::SerialControl::GetSerialControlStatusQuery;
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
    return 500;
}

class DisabledQueryModule : public Module
{
  public:
    DisabledQueryModule() : Module("disabled.query", 20, false, true) {}

    bool setup(Kernel&) override
    {
        setEnabled(false);
        return true;
    }
};

[[nodiscard]] QueryContext serialQueryContext(const uint32_t correlationId = 200)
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

void test_module_catalog_query_lists_registered_modules_and_runtime_contracts()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    DisabledQueryModule disabledModule;
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(disabledModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    const auto result = kernel.queries().execute<GetModuleCatalogQuery, ModuleCatalogReadModel>(GetModuleCatalogQuery{},
                                                                                                serialQueryContext());

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
    TEST_ASSERT_TRUE(result.response->stateVersion >= 1);
    TEST_ASSERT_EQUAL_UINT32(3, result.response->modules.size());
    TEST_ASSERT_EQUAL_STRING("serial.control", result.response->modules[0].name.c_str());
    TEST_ASSERT_EQUAL_STRING("disabled.query", result.response->modules[1].name.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", result.response->modules[2].name.c_str());

    const auto* serialEntry = &result.response->modules[0];
    const auto* disabledEntry = &result.response->modules[0];
    const auto* effectsCoreEntry = &result.response->modules[0];

    for (const auto& module : result.response->modules)
    {
        if (module.name == "serial.control")
        {
            serialEntry = &module;
        }
        else if (module.name == "disabled.query")
        {
            disabledEntry = &module;
        }
        else if (module.name == "effects.core")
        {
            effectsCoreEntry = &module;
        }
    }

    TEST_ASSERT_EQUAL_STRING("serial.control", serialEntry->name.c_str());
    TEST_ASSERT_EQUAL_STRING("disabled.query", disabledEntry->name.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", effectsCoreEntry->name.c_str());

    TEST_ASSERT_EQUAL_STRING("serial.control", serialEntry->name.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, serialEntry->rank);
    TEST_ASSERT_TRUE(serialEntry->enabled);
    TEST_ASSERT_TRUE(serialEntry->critical);
    TEST_ASSERT_EQUAL_STRING("enabled", serialEntry->status.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, serialEntry->commands.size());
    TEST_ASSERT_EQUAL_UINT32(2, serialEntry->queries.size());
    TEST_ASSERT_EQUAL_STRING("query.serial.control.discovery", serialEntry->queries[0].c_str());
    TEST_ASSERT_EQUAL_STRING(GetSerialControlStatusQuery::TypeKey.data(), serialEntry->queries[1].c_str());

    TEST_ASSERT_EQUAL_STRING("disabled.query", disabledEntry->name.c_str());
    TEST_ASSERT_EQUAL_UINT32(20, disabledEntry->rank);
    TEST_ASSERT_FALSE(disabledEntry->enabled);
    TEST_ASSERT_EQUAL_STRING("disabled", disabledEntry->status.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, disabledEntry->commands.size());
    TEST_ASSERT_EQUAL_UINT32(0, disabledEntry->queries.size());

    TEST_ASSERT_EQUAL_UINT32(20, effectsCoreEntry->rank);
    TEST_ASSERT_TRUE(effectsCoreEntry->enabled);
    TEST_ASSERT_EQUAL_STRING("enabled", effectsCoreEntry->status.c_str());
    TEST_ASSERT_EQUAL_UINT32(0, effectsCoreEntry->commands.size());
    TEST_ASSERT_EQUAL_UINT32(0, effectsCoreEntry->queries.size());
}

void test_module_catalog_state_version_increments_when_module_is_disabled_by_startup_failure()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);

    class FailingModule : public Module
    {
      public:
        FailingModule() : Module("failing.module", 10, false, true) {}

        bool begin(Kernel&) override { return false; }
    } failingModule;

    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(failingModule));
    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    const uint32_t setupGeneration = moduleManager.catalogGeneration();

    TEST_ASSERT_TRUE(kernel.begin());
    TEST_ASSERT_TRUE(kernel.isDegraded());
    TEST_ASSERT_FALSE(failingModule.isEnabled());
    TEST_ASSERT_TRUE(moduleManager.catalogGeneration() > setupGeneration);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_module_catalog_query_lists_registered_modules_and_runtime_contracts);
    RUN_TEST(test_module_catalog_state_version_increments_when_module_is_disabled_by_startup_failure);
    return UNITY_END();
}
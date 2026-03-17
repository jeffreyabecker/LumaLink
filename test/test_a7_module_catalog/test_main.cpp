#include <fstream>

#include <unity.h>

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
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::Module;
using PicoLED::ModuleManager;
using PicoLED::PaletteCatalogStore;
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
      "id": "fallback",
      "displayName": "Fallback",
      "sortOrder": 20.0,
      "source": {
          "stops": ")") +
                PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF") +
                R"("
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

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_module_manager_lists_registered_modules_and_runtime_status()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    DisabledQueryModule disabledModule;
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(disabledModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    const auto modules = moduleManager.modules();

    TEST_ASSERT_EQUAL_UINT32(4, modules.size());
    TEST_ASSERT_EQUAL_STRING("serial.control", std::string(modules[0]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("disabled.query", std::string(modules[1]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", std::string(modules[2]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.fire", std::string(modules[3]->name()).c_str());

    TEST_ASSERT_EQUAL_UINT32(0, modules[0]->rank());
    TEST_ASSERT_TRUE(modules[0]->isEnabled());
    TEST_ASSERT_TRUE(modules[0]->isCritical());

    TEST_ASSERT_EQUAL_UINT32(20, modules[1]->rank());
    TEST_ASSERT_FALSE(modules[1]->isEnabled());
    TEST_ASSERT_FALSE(modules[1]->isCritical());

    TEST_ASSERT_EQUAL_UINT32(20, modules[2]->rank());
    TEST_ASSERT_TRUE(modules[2]->isEnabled());
    TEST_ASSERT_FALSE(modules[2]->isCritical());

    TEST_ASSERT_EQUAL_UINT32(20, modules[3]->rank());
    TEST_ASSERT_TRUE(modules[3]->isEnabled());
    TEST_ASSERT_FALSE(modules[3]->isCritical());
}

void test_module_catalog_state_version_increments_when_module_is_disabled_by_startup_failure()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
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
    RUN_TEST(test_module_manager_lists_registered_modules_and_runtime_status);
    RUN_TEST(test_module_catalog_state_version_increments_when_module_is_disabled_by_startup_failure);
    return UNITY_END();
}
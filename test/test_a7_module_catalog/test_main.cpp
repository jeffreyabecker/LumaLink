#include <array>
#include <fstream>
#include <memory>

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

template <typename ModuleType, typename... Args>
ModuleType& registerOwnedModule(ModuleManager& moduleManager, Args&&... args)
{
  auto module = std::make_unique<ModuleType>(std::forward<Args>(args)...);
  ModuleType& reference = *module;
  TEST_ASSERT_TRUE(moduleManager.registerModule(std::move(module)));
  return reference;
}

class DisabledQueryModule : public Module
{
  public:
    DisabledQueryModule() : Module("disabled.query", 20, false) {}
};

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_module_manager_lists_registered_modules_and_metadata()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    registerOwnedModule<DisabledQueryModule>(moduleManager);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    const auto modules = moduleManager.modules();

    TEST_ASSERT_EQUAL_UINT32(4, modules.size());
    TEST_ASSERT_EQUAL_STRING("serial.control", std::string(modules[0]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("disabled.query", std::string(modules[1]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", std::string(modules[2]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.fire", std::string(modules[3]->name()).c_str());

    TEST_ASSERT_EQUAL_UINT32(0, modules[0]->rank());
    TEST_ASSERT_TRUE(modules[0]->isCritical());

    TEST_ASSERT_EQUAL_UINT32(20, modules[1]->rank());
    TEST_ASSERT_FALSE(modules[1]->isCritical());

    TEST_ASSERT_EQUAL_UINT32(20, modules[2]->rank());
    TEST_ASSERT_FALSE(modules[2]->isCritical());

    TEST_ASSERT_EQUAL_UINT32(20, modules[3]->rank());
    TEST_ASSERT_FALSE(modules[3]->isCritical());
}

void test_module_catalog_membership_stays_stable_when_optional_module_fails_startup()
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
        FailingModule() : Module("failing.module", 10, false) {}

        bool begin(Kernel&) override { return false; }
    };

    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);
    std::array<PicoLED::LogEvent, 4> snapshot{};

    registerOwnedModule<FailingModule>(moduleManager);
    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    const auto modulesBeforeBegin = moduleManager.modules();
    TEST_ASSERT_EQUAL_UINT32(4, modulesBeforeBegin.size());

    TEST_ASSERT_TRUE(kernel.begin());

    const auto modulesAfterBegin = moduleManager.modules();
    TEST_ASSERT_EQUAL_UINT32(modulesBeforeBegin.size(), modulesAfterBegin.size());
    TEST_ASSERT_EQUAL_STRING("serial.control", std::string(modulesAfterBegin[0]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("failing.module", std::string(modulesAfterBegin[1]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", std::string(modulesAfterBegin[2]->name()).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.fire", std::string(modulesAfterBegin[3]->name()).c_str());
    TEST_ASSERT_EQUAL_UINT32(1, logger.size());

    const std::size_t copied = logger.snapshot(snapshot);
    TEST_ASSERT_EQUAL_UINT32(1, copied);
    TEST_ASSERT_EQUAL(PicoLED::LogLevel::Error, snapshot[0].level);
    TEST_ASSERT_TRUE(snapshot[0].scope.has_value());
    TEST_ASSERT_EQUAL_STRING("failing.module", snapshot[0].scope->c_str());
    TEST_ASSERT_EQUAL_STRING("MODULE_BEGIN_FAILED: Module begin failed", snapshot[0].message.c_str());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_module_manager_lists_registered_modules_and_metadata);
    RUN_TEST(test_module_catalog_membership_stays_stable_when_optional_module_fails_startup);
    return UNITY_END();
}
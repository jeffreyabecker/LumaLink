#include <fstream>

#include <unity.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteManager.h"
#include "module/ModuleCatalogContracts.h"
#include "module/Module.h"
#include "module/ModuleManager.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::ControlSource;
using PicoLED::GetModuleCatalogQuery;
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::KernelPhase;
using PicoLED::Logger;
using PicoLED::Module;
using PicoLED::ModuleCatalogReadModel;
using PicoLED::ModuleManager;
using PicoLED::PaletteManager;
using PicoLED::QueryContext;
using PicoLED::StartupIssue;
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
            "id": "sunset",
            "displayName": "Sunset",
            "sortOrder": 10.0,
            "source": {
                "stops": "0,000000|255,FFFFFF"
            }
        }
    ]
})";
}

uint32_t testNow()
{
    return 100;
}

[[nodiscard]] QueryContext serialQueryContext(const uint32_t correlationId = 1000)
{
    return QueryContext{
        .source = ControlSource::Serial,
        .correlationId = correlationId,
        .timestampMs = testNow(),
        .actor = "serial-test",
    };
}

} // namespace

namespace
{

class RecordingModule : public Module
{
  public:
    explicit RecordingModule(std::string_view name, uint16_t rank = 100, bool critical = false)
        : Module(name, rank, critical)
    {
    }

    bool configure(Kernel&) override
    {
        configureCalls += 1;
        return configureResult;
    }

    bool setup(Kernel&) override
    {
        setupCalls += 1;
        return setupResult;
    }

    bool begin(Kernel&) override
    {
        beginCalls += 1;
        return beginResult;
    }

    int configureCalls = 0;
    int setupCalls = 0;
    int beginCalls = 0;
    bool configureResult = true;
    bool setupResult = true;
    bool beginResult = true;
};

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_kernel_reaches_running_phase_through_ordered_lifecycle()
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
    TEST_ASSERT_EQUAL(KernelPhase::Configuring, kernel.phase());
    TEST_ASSERT_TRUE(configurationManager.ready());

    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_EQUAL(KernelPhase::SettingUp, kernel.phase());
    TEST_ASSERT_TRUE(hardwareManager.ready());
    TEST_ASSERT_TRUE(paletteManager.ready());

    TEST_ASSERT_TRUE(kernel.begin());
    TEST_ASSERT_EQUAL(KernelPhase::Running, kernel.phase());
    TEST_ASSERT_FALSE(kernel.isFaulted());
    TEST_ASSERT_EQUAL_UINT32(0, kernel.startupIssues().size());
}

void test_kernel_registers_module_catalog_query_as_baseline_contract_during_configure()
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
    TEST_ASSERT_TRUE((kernel.queries().hasHandler<GetModuleCatalogQuery, ModuleCatalogReadModel>()));

    const auto result = kernel.queries().execute<GetModuleCatalogQuery, ModuleCatalogReadModel>(
        GetModuleCatalogQuery{}, serialQueryContext());

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(moduleManager.catalogGeneration(), result.response->stateVersion);
    TEST_ASSERT_EQUAL_UINT32(0, result.response->modules.size());
}

void test_kernel_rejects_invalid_lifecycle_transition_with_stable_code()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_FALSE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.isFaulted());
    TEST_ASSERT_EQUAL(KernelPhase::Faulted, kernel.phase());
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());
    TEST_ASSERT_EQUAL_STRING("KERNEL_INVALID_PHASE_TRANSITION", kernel.startupIssues().front().code.data());
}

void test_kernel_reports_config_load_failure_with_stable_code()
{
    FS filesystem;
    ConfigurationManager configurationManager(filesystem, "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_FALSE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.isFaulted());
    TEST_ASSERT_EQUAL(KernelPhase::Faulted, kernel.phase());
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());

    const StartupIssue& issue = kernel.startupIssues().front();
    TEST_ASSERT_EQUAL_STRING("config", issue.subsystem.data());
    TEST_ASSERT_EQUAL_STRING("CFG_LOAD_FAILED", issue.code.data());
    TEST_ASSERT_TRUE(issue.isCritical);
}

void test_kernel_degrades_when_optional_module_fails_during_setup()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    RecordingModule optionalModule("optional.module", 50, false);
    RecordingModule healthyModule("healthy.module", 10, false);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    optionalModule.setupResult = false;

    TEST_ASSERT_TRUE(moduleManager.registerModule(optionalModule));
    TEST_ASSERT_TRUE(moduleManager.registerModule(healthyModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.begin());

    TEST_ASSERT_TRUE(kernel.isDegraded());
    TEST_ASSERT_FALSE(kernel.isFaulted());
    TEST_ASSERT_FALSE(optionalModule.isEnabled());
    TEST_ASSERT_EQUAL_INT(1, optionalModule.configureCalls);
    TEST_ASSERT_EQUAL_INT(1, optionalModule.setupCalls);
    TEST_ASSERT_EQUAL_INT(0, optionalModule.beginCalls);
    TEST_ASSERT_EQUAL_INT(1, healthyModule.configureCalls);
    TEST_ASSERT_EQUAL_INT(1, healthyModule.setupCalls);
    TEST_ASSERT_EQUAL_INT(1, healthyModule.beginCalls);
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());
    TEST_ASSERT_EQUAL_STRING("optional.module", kernel.startupIssues().front().subsystem.data());
    TEST_ASSERT_EQUAL_STRING("MODULE_SETUP_FAILED", kernel.startupIssues().front().code.data());
    TEST_ASSERT_FALSE(kernel.startupIssues().front().isCritical);
}

void test_kernel_faults_when_critical_module_fails_during_begin()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    RecordingModule criticalModule("critical.module", 0, true);
    RecordingModule healthyModule("healthy.module", 10, false);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    criticalModule.beginResult = false;

    TEST_ASSERT_TRUE(moduleManager.registerModule(criticalModule));
    TEST_ASSERT_TRUE(moduleManager.registerModule(healthyModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_FALSE(kernel.begin());

    TEST_ASSERT_TRUE(kernel.isFaulted());
    TEST_ASSERT_EQUAL(KernelPhase::Faulted, kernel.phase());
    TEST_ASSERT_EQUAL_INT(1, criticalModule.configureCalls);
    TEST_ASSERT_EQUAL_INT(1, criticalModule.setupCalls);
    TEST_ASSERT_EQUAL_INT(1, criticalModule.beginCalls);
    TEST_ASSERT_EQUAL_INT(1, healthyModule.configureCalls);
    TEST_ASSERT_EQUAL_INT(1, healthyModule.setupCalls);
    TEST_ASSERT_EQUAL_INT(0, healthyModule.beginCalls);
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());

    const StartupIssue& issue = kernel.startupIssues().front();
    TEST_ASSERT_EQUAL_STRING("critical.module", issue.subsystem.data());
    TEST_ASSERT_EQUAL_STRING("MODULE_BEGIN_FAILED", issue.code.data());
    TEST_ASSERT_TRUE(issue.isCritical);
}

void test_kernel_records_startup_issue_in_logger()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteManager paletteManager(configurationManager);
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);
    std::array<PicoLED::LogEvent, 4> snapshot{};

    TEST_ASSERT_FALSE(kernel.setup());
    TEST_ASSERT_EQUAL_UINT32(1, logger.size());

    const std::size_t copied = logger.snapshot(snapshot);
    TEST_ASSERT_EQUAL_UINT32(1, copied);
    TEST_ASSERT_EQUAL(PicoLED::LogLevel::Critical, snapshot[0].level);
    TEST_ASSERT_TRUE(snapshot[0].scope.has_value());
    TEST_ASSERT_EQUAL_STRING("kernel", snapshot[0].scope->c_str());
    TEST_ASSERT_EQUAL_STRING("KERNEL_INVALID_PHASE_TRANSITION: Lifecycle call attempted in the wrong kernel phase",
                             snapshot[0].message.c_str());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_kernel_reaches_running_phase_through_ordered_lifecycle);
    RUN_TEST(test_kernel_registers_module_catalog_query_as_baseline_contract_during_configure);
    RUN_TEST(test_kernel_rejects_invalid_lifecycle_transition_with_stable_code);
    RUN_TEST(test_kernel_reports_config_load_failure_with_stable_code);
    RUN_TEST(test_kernel_degrades_when_optional_module_fails_during_setup);
    RUN_TEST(test_kernel_faults_when_critical_module_fails_during_begin);
    RUN_TEST(test_kernel_records_startup_issue_in_logger);
    return UNITY_END();
}
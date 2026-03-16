#include <algorithm>
#include <fstream>

#include <unity.h>

#include <vector>

#include "control/ControlCatalogProvider.h"
#include "control/contracts/effects/EffectControlContracts.h"
#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "control/contracts/system/SystemControlContracts.h"
#include "control/support/ControlSupport.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectRegistration.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "module/EffectModule.h"
#include "module/ModuleCatalogContracts.h"
#include "module/Module.h"
#include "module/ModuleManager.h"
#include "module/PaletteModule.h"
#include "modules/effects_core/EffectsCoreModule.h"
#include "observability/Logger.h"
#include "TestPaletteFactories.h"
#include "HostFsFixture.h"

using PicoLED::ConfigurationManager;
using PicoLED::ControlCatalogReadModel;
using PicoLED::ControlContractKind;
using PicoLED::ControlRequestEnvelope;
using PicoLED::ControlSource;
using PicoLED::EffectModule;
using PicoLED::EffectModuleRegistrationPhase;
using PicoLED::EffectRegistrar;
using PicoLED::EffectsCoreModule;
using PicoLED::GetControlCatalogQuery;
using PicoLED::GetModuleCatalogQuery;
using PicoLED::GetSystemStateQuery;
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::KernelPhase;
using PicoLED::KernelTaskCore;
using PicoLED::Logger;
using PicoLED::Module;
using PicoLED::ModuleCatalogReadModel;
using PicoLED::ModuleManager;
using PicoLED::PaletteCatalogStore;
using PicoLED::PaletteModule;
using PicoLED::PaletteModuleRegistrationPhase;
using PicoLED::PaletteRegistrar;
using PicoLED::QueryContext;
using PicoLED::RebootCommand;
using PicoLED::StartupIssue;
using PicoLED::SystemStateReadModel;
using PicoLED::TurnOffLightsCommand;
using PicoLED::EffectControl::EffectCatalogReadModel;
using PicoLED::EffectControl::GetEffectCatalogQuery;
using PicoLED::Render::EffectParameterControlType;
using PicoLED::Render::EffectParameterValueType;
using PicoLED::Test::HostFsFixture;

namespace
{

void writeDefaultPalettes(HostFsFixture& fixture)
{
    std::filesystem::create_directories(fixture.rootPath() / "config");
    const std::string palettePath = (fixture.rootPath() / "config" / "default-palettes.json").string();
    std::ofstream file(palettePath, std::ios::binary | std::ios::trunc);
    file << R"({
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

[[nodiscard]] std::string makeCatalogSource(const std::string_view paletteId)
{
    return std::string(paletteId);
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

class TestKernelEffect : public PicoLED::Render::BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x544B4546u;

    TestKernelEffect() : BaseEffect(16) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

  protected:
    uint32_t renderEffect(PicoLED::PixelView&, PicoLED::RuntimePaletteInterface&, uint32_t) override
    {
        return defaultFrameDelayMs();
    }
};

class OrderedRecordingModule : public Module
{
  public:
    OrderedRecordingModule(std::string_view name, uint16_t rank, std::vector<std::string>& events)
        : Module(name, rank, false), events_(events)
    {
    }

    bool configure(Kernel&) override
    {
        events_.push_back(std::string("configure:") + std::string(name()));
        return true;
    }

    bool setup(Kernel&) override
    {
        events_.push_back(std::string("setup:") + std::string(name()));
        return true;
    }

    bool begin(Kernel&) override
    {
        events_.push_back(std::string("begin:") + std::string(name()));
        return true;
    }

  private:
    std::vector<std::string>& events_;
};

class TaskRegisteringModule : public Module
{
  public:
    explicit TaskRegisteringModule(std::string_view name) : Module(name, 10, false) {}

    bool begin(Kernel& kernel) override
    {
        PicoLED::KernelTaskRegistration task;
        task.name = std::string(name()) + ".worker";
        task.owner = std::string(name());
        task.stackSizeWords = 512;
        task.priority = 2;
        task.entryPoint = &TaskRegisteringModule::taskEntryPoint;
        task.context = this;
        return kernel.registerTask(std::move(task));
    }

    static void taskEntryPoint(void* context) { (void)context; }
};

class EffectRegisteringModule : public EffectModule
{
  public:
    explicit EffectRegisteringModule(std::string_view name, EffectModuleRegistrationPhase registrationPhase =
                                                                EffectModuleRegistrationPhase::Configure)
        : EffectModule(name, registrationPhase, 10, false)
    {
    }

    bool onConfigure(Kernel& kernel) override
    {
        configureSawReady = kernel.effects().ready();
        return true;
    }

    bool onSetup(Kernel& kernel) override
    {
        setupSawReady = kernel.effects().ready();
        return true;
    }

    bool registerEffects(EffectRegistrar& registrar) override
    {
        sawRegistrarSourceModule = registrar.sourceModule() == name();
        registerCalls += 1;

        const char* suffix = registrationPhase() == EffectModuleRegistrationPhase::Configure ? "configure" : "setup";
        registeredEffectId = std::string(name()) + "." + suffix;
        registered = registrar.registerEffect(makeRegistration(registeredEffectId));
        return registered;
    }

    bool configureSawReady = false;
    bool setupSawReady = false;
    bool sawRegistrarSourceModule = false;
    bool registered = false;
    int registerCalls = 0;
    std::string registeredEffectId{};

  private:
    [[nodiscard]] static PicoLED::Render::EffectRegistration makeRegistration(std::string effectId)
    {
        PicoLED::Render::EffectRegistration registration;
        registration.id = std::move(effectId);
        registration.displayName = registration.id;
        registration.description = "Kernel lifecycle registration test effect";
        registration.tags = "test,lifecycle";

        PicoLED::Render::EffectParameterDescriptor accentColor;
        accentColor.id = "accentColor";
        accentColor.displayName = "Accent Color";
        accentColor.icon = "palette";
        accentColor.valueType = PicoLED::Render::EffectParameterValueType::Color;
        accentColor.controlType = PicoLED::Render::EffectParameterControlType::ColorPicker;
        accentColor.initialValue = std::string{"#3366FF"};
        registration.parameters.push_back(std::move(accentColor));

        registration.factory = []() -> PicoLED::Render::BaseEffectPtr { return std::make_unique<TestKernelEffect>(); };
        return registration;
    }
};

class PaletteRegisteringModule : public PaletteModule
{
  public:
    explicit PaletteRegisteringModule(
        std::string_view name,
        PaletteModuleRegistrationPhase registrationPhase = PaletteModuleRegistrationPhase::Configure,
        bool registerDuplicatePalette = false)
        : PaletteModule(name, registrationPhase, 10, false), registerDuplicatePalette_(registerDuplicatePalette)
    {
    }

    bool onConfigure(Kernel& kernel) override
    {
        configureSawReady = kernel.palettes().ready();
        return true;
    }

    bool onSetup(Kernel& kernel) override
    {
        setupSawReady = kernel.palettes().ready();
        return true;
    }

    bool onBegin(Kernel& kernel) override
    {
        beginSawReady = kernel.palettes().ready();
        return true;
    }

    bool registerPalettes(PaletteRegistrar& registrar) override
    {
        sawRegistrarSourceModule = registrar.sourceModule() == name();
        registerCalls += 1;

        if (registerDuplicatePalette_)
        {
            registeredPaletteId = "lw.rainbow";
            registered = registrar.registerPalette(registeredPaletteId, "Duplicate Rainbow", {},
                                                   PicoLED::Test::makeStopPaletteFactory("0,112233|255,AABBCC"));
            return registered;
        }

        switch (registrationPhase())
        {
            case PaletteModuleRegistrationPhase::Configure:
                registeredPaletteId = "module-configure-palette";
                break;
            case PaletteModuleRegistrationPhase::Setup:
                registeredPaletteId = "module-setup-palette";
                break;
            case PaletteModuleRegistrationPhase::Begin:
                registeredPaletteId = "module-begin-palette";
                break;
        }

        registered = registrar.registerPalette(registeredPaletteId, "Module Registered Palette", {},
                                               PicoLED::Test::makeStopPaletteFactory("0,112233|255,AABBCC"));
        return registered;
    }

    bool configureSawReady = false;
    bool setupSawReady = false;
    bool beginSawReady = false;
    bool sawRegistrarSourceModule = false;
    bool registered = false;
    int registerCalls = 0;
    std::string registeredPaletteId{};

  private:
    bool registerDuplicatePalette_ = false;
};

[[nodiscard]] const PicoLED::PaletteCatalogEntry* findPalette(std::span<const PicoLED::PaletteCatalogEntry> palettes,
                                                              std::string_view paletteId)
{
    for (const PicoLED::PaletteCatalogEntry& palette : palettes)
    {
        if (palette.id == paletteId)
        {
            return &palette;
        }
    }

    return nullptr;
}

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
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_EQUAL(KernelPhase::Configuring, kernel.phase());
    TEST_ASSERT_TRUE(configurationManager.ready());

    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_EQUAL(KernelPhase::SettingUp, kernel.phase());
    TEST_ASSERT_TRUE(hardwareManager.ready());
    TEST_ASSERT_TRUE(kernel.effects().ready());
    TEST_ASSERT_TRUE(paletteManager.ready());

    TEST_ASSERT_TRUE(kernel.begin());
    TEST_ASSERT_EQUAL(KernelPhase::Running, kernel.phase());
    TEST_ASSERT_FALSE(kernel.isFaulted());
    TEST_ASSERT_EQUAL_UINT32(0, kernel.startupIssues().size());
}

void test_kernel_exposes_ready_effect_manager_during_module_configure_and_setup()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    EffectRegisteringModule effectModule("effects.lifecycle.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(effectModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());

    TEST_ASSERT_TRUE(effectModule.configureSawReady);
    TEST_ASSERT_TRUE(effectModule.setupSawReady);
    TEST_ASSERT_TRUE(effectModule.sawRegistrarSourceModule);
    TEST_ASSERT_TRUE(effectModule.registered);
    TEST_ASSERT_EQUAL(1, effectModule.registerCalls);
    TEST_ASSERT_TRUE(kernel.effects().ready());
    TEST_ASSERT_EQUAL_UINT32(9, static_cast<uint32_t>(kernel.effects().registrationCount()));

    const PicoLED::Render::EffectRegistration* stored = kernel.effects().find(effectModule.registeredEffectId);
    TEST_ASSERT_NOT_NULL(stored);
    TEST_ASSERT_EQUAL_STRING("effects.lifecycle.module", stored->sourceModule.c_str());

    const PicoLED::Render::EffectRegistration* fallback = kernel.effects().find(EffectsCoreModule::DefaultEffectId);
    TEST_ASSERT_NOT_NULL(fallback);
    TEST_ASSERT_EQUAL_STRING("effects.core", fallback->sourceModule.c_str());
}

void test_effect_module_can_register_during_setup_phase()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    EffectRegisteringModule effectModule("effects.lifecycle.setup-module", EffectModuleRegistrationPhase::Setup);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(effectModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(kernel.effects().registrationCount()));

    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(effectModule.configureSawReady);
    TEST_ASSERT_TRUE(effectModule.setupSawReady);
    TEST_ASSERT_TRUE(effectModule.sawRegistrarSourceModule);
    TEST_ASSERT_TRUE(effectModule.registered);
    TEST_ASSERT_EQUAL(1, effectModule.registerCalls);
    TEST_ASSERT_EQUAL_UINT32(9, static_cast<uint32_t>(kernel.effects().registrationCount()));

    const PicoLED::Render::EffectRegistration* stored = kernel.effects().find(effectModule.registeredEffectId);
    TEST_ASSERT_NOT_NULL(stored);
    TEST_ASSERT_EQUAL_STRING("effects.lifecycle.setup-module", stored->sourceModule.c_str());
}

void test_palette_module_can_register_during_configure_phase()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    PaletteRegisteringModule paletteModule("palettes.lifecycle.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(paletteModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(kernel.palettes().palettes().size()));

    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(paletteModule.configureSawReady);
    TEST_ASSERT_TRUE(paletteModule.setupSawReady);
    TEST_ASSERT_TRUE(paletteModule.sawRegistrarSourceModule);
    TEST_ASSERT_TRUE(paletteModule.registered);
    TEST_ASSERT_EQUAL(1, paletteModule.registerCalls);

    const auto palettes = kernel.palettes().palettes();
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(palettes.size()));
    TEST_ASSERT_NOT_NULL(findPalette(palettes, paletteModule.registeredPaletteId));
    TEST_ASSERT_TRUE(
        static_cast<bool>(kernel.palettes().createPalette(makeCatalogSource(paletteModule.registeredPaletteId))));
}

void test_palette_module_can_register_during_setup_phase()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    PaletteRegisteringModule paletteModule("palettes.lifecycle.setup-module", PaletteModuleRegistrationPhase::Setup);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(paletteModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(kernel.palettes().palettes().size()));

    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(paletteModule.configureSawReady);
    TEST_ASSERT_TRUE(paletteModule.setupSawReady);
    TEST_ASSERT_TRUE(paletteModule.sawRegistrarSourceModule);
    TEST_ASSERT_TRUE(paletteModule.registered);
    TEST_ASSERT_EQUAL(1, paletteModule.registerCalls);

    const auto palettes = kernel.palettes().palettes();
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(palettes.size()));
    TEST_ASSERT_NOT_NULL(findPalette(palettes, paletteModule.registeredPaletteId));
    TEST_ASSERT_TRUE(
        static_cast<bool>(kernel.palettes().createPalette(makeCatalogSource(paletteModule.registeredPaletteId))));
}

void test_palette_module_can_register_during_begin_phase()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    PaletteRegisteringModule paletteModule("palettes.lifecycle.begin-module", PaletteModuleRegistrationPhase::Begin);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(paletteModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(kernel.palettes().palettes().size()));

    TEST_ASSERT_TRUE(kernel.begin());
    TEST_ASSERT_TRUE(paletteModule.beginSawReady);
    TEST_ASSERT_TRUE(paletteModule.sawRegistrarSourceModule);
    TEST_ASSERT_TRUE(paletteModule.registered);
    TEST_ASSERT_EQUAL(1, paletteModule.registerCalls);

    const auto palettes = kernel.palettes().palettes();
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(palettes.size()));
    TEST_ASSERT_NOT_NULL(findPalette(palettes, paletteModule.registeredPaletteId));
    TEST_ASSERT_TRUE(
        static_cast<bool>(kernel.palettes().createPalette(makeCatalogSource(paletteModule.registeredPaletteId))));
}

void test_optional_palette_module_duplicate_palette_registration_degrades_startup()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    PaletteRegisteringModule paletteModule("palettes.lifecycle.duplicate-module",
                                           PaletteModuleRegistrationPhase::Configure, true);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(paletteModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_FALSE(paletteModule.registered);
    TEST_ASSERT_FALSE(paletteModule.isEnabled());
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(kernel.palettes().palettes().size()));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(kernel.startupIssues().size()));
    TEST_ASSERT_EQUAL_STRING("MODULE_CONFIGURE_FAILED", kernel.startupIssues()[0].code.data());
}

void test_kernel_runs_module_lifecycle_in_rank_then_name_order()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);
    std::vector<std::string> events;
    OrderedRecordingModule zebra("zebra.module", 50, events);
    OrderedRecordingModule alpha("alpha.module", 10, events);
    OrderedRecordingModule beta("beta.module", 10, events);

    TEST_ASSERT_TRUE(moduleManager.registerModule(zebra));
    TEST_ASSERT_TRUE(moduleManager.registerModule(alpha));
    TEST_ASSERT_TRUE(moduleManager.registerModule(beta));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.begin());

    const std::vector<std::string> expectedEvents = {
        "configure:alpha.module", "setup:alpha.module",     "configure:beta.module",
        "setup:beta.module",      "configure:zebra.module", "setup:zebra.module",
        "begin:alpha.module",     "begin:beta.module",      "begin:zebra.module",
    };

    TEST_ASSERT_EQUAL_UINT32(expectedEvents.size(), events.size());
    for (std::size_t index = 0; index < expectedEvents.size(); ++index)
    {
        TEST_ASSERT_EQUAL_STRING(expectedEvents[index].c_str(), events[index].c_str());
    }
}

void test_kernel_starts_registered_tasks_during_begin()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    TaskRegisteringModule taskModule("task.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(taskModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE(kernel.begin());
    TEST_ASSERT_TRUE(kernel.hasTask("task.module.worker"));
    TEST_ASSERT_TRUE(kernel.isTaskStarted("task.module.worker"));
    TEST_ASSERT_TRUE(kernel.hasTask("serial.control.io"));
    TEST_ASSERT_TRUE(kernel.isTaskStarted("serial.control.io"));

    const auto tasks = kernel.tasks();
    TEST_ASSERT_EQUAL_UINT32(2, tasks.size());

    const auto workerTask =
        std::find_if(tasks.begin(), tasks.end(), [](const auto& task) { return task.name == "task.module.worker"; });
    TEST_ASSERT_TRUE(workerTask != tasks.end());
    TEST_ASSERT_EQUAL(static_cast<int>(KernelTaskCore::Any), static_cast<int>(workerTask->coreAffinity));

    const auto serialTask =
        std::find_if(tasks.begin(), tasks.end(), [](const auto& task) { return task.name == "serial.control.io"; });
    TEST_ASSERT_TRUE(serialTask != tasks.end());
    TEST_ASSERT_EQUAL(static_cast<int>(KernelTaskCore::Core0), static_cast<int>(serialTask->coreAffinity));
}

void test_kernel_registers_module_catalog_query_as_baseline_contract_during_configure()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE((kernel.queries().hasHandler<GetModuleCatalogQuery, ModuleCatalogReadModel>()));

    const auto result = kernel.queries().execute<GetModuleCatalogQuery, ModuleCatalogReadModel>(GetModuleCatalogQuery{},
                                                                                                serialQueryContext());

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(moduleManager.catalogGeneration(), result.response->stateVersion);
    TEST_ASSERT_EQUAL_UINT32(0, result.response->modules.size());
}

void test_kernel_registers_control_catalog_query_as_baseline_contract_during_configure()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE((kernel.queries().hasHandler<GetControlCatalogQuery, ControlCatalogReadModel>()));

    const auto result = kernel.queries().execute<GetControlCatalogQuery, ControlCatalogReadModel>(
        GetControlCatalogQuery{}, serialQueryContext(1001));

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(kernel.controlCatalog().catalogGeneration(), result.response->stateVersion);
    TEST_ASSERT_EQUAL_UINT32(kernel.controlCatalog().catalogGeneration(), result.response->catalogGeneration);
    TEST_ASSERT_EQUAL_UINT32(23, result.response->contracts.size());
    TEST_ASSERT_EQUAL_STRING("command.rendering.output.add", result.response->contracts[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.output.remove", result.response->contracts[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.add", result.response->contracts[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.display.set", result.response->contracts[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.effect-stage.remove", result.response->contracts[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.effect-stage.set", result.response->contracts[5].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.effect-stages.set", result.response->contracts[6].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.palette.set", result.response->contracts[7].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.remove", result.response->contracts[8].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.render-mode.set", result.response->contracts[9].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.state.remove", result.response->contracts[10].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.state.upsert", result.response->contracts[11].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.system.lights.off", result.response->contracts[12].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.system.reboot", result.response->contracts[13].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.control.catalog", result.response->contracts[14].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.effect.catalog", result.response->contracts[15].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.module.catalog", result.response->contracts[16].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.palette.catalog", result.response->contracts[17].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.palette.get", result.response->contracts[18].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.output", result.response->contracts[19].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.segment.definition", result.response->contracts[20].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.segment.state", result.response->contracts[21].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.system.state", result.response->contracts[22].id.c_str());
}

void test_kernel_registers_effect_catalog_query_and_flows_tags()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    EffectRegisteringModule effectModule("effects.lifecycle.module");
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(moduleManager.registerModule(effectModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_TRUE((kernel.queries().hasHandler<GetEffectCatalogQuery, EffectCatalogReadModel>()));

    const auto result = kernel.queries().execute<GetEffectCatalogQuery, EffectCatalogReadModel>(
        GetEffectCatalogQuery{}, serialQueryContext(1005));

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(kernel.effects().catalogVersion(), result.response->stateVersion);
    TEST_ASSERT_EQUAL_UINT32(kernel.effects().catalogVersion(), result.response->catalogVersion);

    const auto lifecycleIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(),
                     [&effectModule](const auto& effect) { return effect.id == effectModule.registeredEffectId; });
    TEST_ASSERT_TRUE(lifecycleIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("effects.lifecycle.module", lifecycleIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("test,lifecycle", lifecycleIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(lifecycleIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("palette", lifecycleIterator->parameters[0].icon.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterValueType::Color),
                            static_cast<uint8_t>(lifecycleIterator->parameters[0].valueType));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterControlType::ColorPicker),
                            static_cast<uint8_t>(lifecycleIterator->parameters[0].controlType));

    const auto fallbackIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::DefaultEffectId; });
    TEST_ASSERT_TRUE(fallbackIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("Fill", fallbackIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", fallbackIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,default,fallback,fill", fallbackIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(fallbackIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("phase_time_ms", fallbackIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("wrap_mode", fallbackIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("blend_mode", fallbackIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("scale_palette", fallbackIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", fallbackIterator->parameters[4].id.c_str());

    const auto timeOverlayIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::IntensityInTimeOverlayEffectId; });
    TEST_ASSERT_TRUE(timeOverlayIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("Intensity In Time Overlay", timeOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", timeOverlayIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,overlay,intensity,time,waveform", timeOverlayIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(8, static_cast<uint32_t>(timeOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("cycle_time_ms", timeOverlayIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_offset_fraction", timeOverlayIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_skew", timeOverlayIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("minimum_level", timeOverlayIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("maximum_level", timeOverlayIterator->parameters[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("waveform", timeOverlayIterator->parameters[5].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", timeOverlayIterator->parameters[6].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", timeOverlayIterator->parameters[7].id.c_str());

    const auto wipeTravelIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::WipeTravelEffectId; });
    TEST_ASSERT_TRUE(wipeTravelIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("Wipe Travel", wipeTravelIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", wipeTravelIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,motion,transition,wipe,travel", wipeTravelIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(6, static_cast<uint32_t>(wipeTravelIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("travel_time_ms", wipeTravelIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("edge_softness", wipeTravelIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", wipeTravelIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("travel_mode", wipeTravelIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("scale_palette", wipeTravelIterator->parameters[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", wipeTravelIterator->parameters[5].id.c_str());

    const auto colorLoopIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::ColorLoopEffectId; });
    TEST_ASSERT_TRUE(colorLoopIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("ColorLoop", colorLoopIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", colorLoopIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,color,cycle", colorLoopIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(colorLoopIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("phase_time_ms", colorLoopIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_offset_fraction", colorLoopIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("scale_palette", colorLoopIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", colorLoopIterator->parameters[3].id.c_str());

    const auto spaceOverlayIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(), [](const auto& effect)
                     { return effect.id == EffectsCoreModule::IntensityInSpaceOverlayEffectId; });
    TEST_ASSERT_TRUE(spaceOverlayIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("Intensity In Space Overlay", spaceOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", spaceOverlayIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,overlay,intensity,space,waveform", spaceOverlayIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(8, static_cast<uint32_t>(spaceOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("phase_time_ms", spaceOverlayIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_offset_fraction", spaceOverlayIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_skew", spaceOverlayIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("minimum_level", spaceOverlayIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("maximum_level", spaceOverlayIterator->parameters[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("waveform", spaceOverlayIterator->parameters[5].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", spaceOverlayIterator->parameters[6].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", spaceOverlayIterator->parameters[7].id.c_str());

    const auto flickerOverlayIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::FlickerOverlayEffectId; });
    TEST_ASSERT_TRUE(flickerOverlayIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("Flicker Overlay", flickerOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", flickerOverlayIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,overlay,flicker,intensity,atmosphere", flickerOverlayIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(flickerOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("cycle_time_ms", flickerOverlayIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("flicker_depth", flickerOverlayIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("density", flickerOverlayIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", flickerOverlayIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", flickerOverlayIterator->parameters[4].id.c_str());

    const auto complementOverlayIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::ComplementOverlayEffectId; });
    TEST_ASSERT_TRUE(complementOverlayIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("Complement Overlay", complementOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", complementOverlayIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,overlay,color,complement,invert", complementOverlayIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(complementOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("blend_amount", complementOverlayIterator->parameters[0].id.c_str());

    const auto sparkleOverlayIterator =
        std::find_if(result.response->effects.begin(), result.response->effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::SparkleOverlayEffectId; });
    TEST_ASSERT_TRUE(sparkleOverlayIterator != result.response->effects.end());
    TEST_ASSERT_EQUAL_STRING("Sparkle Overlay", sparkleOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.core", sparkleOverlayIterator->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,overlay,sparkle,glitter", sparkleOverlayIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(sparkleOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("spawn_time_ms", sparkleOverlayIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("density", sparkleOverlayIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", sparkleOverlayIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_level", sparkleOverlayIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", sparkleOverlayIterator->parameters[4].id.c_str());

    ControlRequestEnvelope request;
    request.kind = ControlContractKind::Query;
    request.id = std::string(GetEffectCatalogQuery::TypeKey);
    request.correlationId = 1006;

    const auto envelope = kernel.controlDispatcher().dispatch(request, serialQueryContext(1006));
    TEST_ASSERT_TRUE(envelope.ok);
    TEST_ASSERT_TRUE(envelope.stateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(kernel.effects().catalogVersion(), *envelope.stateVersion);

    JsonDocument payloadDocument;
    const DeserializationError payloadParseResult = deserializeJson(payloadDocument, envelope.payloadJson);
    TEST_ASSERT_TRUE(payloadParseResult == DeserializationError::Ok);
    const auto dispatchedModel = PicoLED::fromJsonObject<EffectCatalogReadModel>(payloadDocument.as<JsonObjectConst>());
    const auto dispatchedLifecycleIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(),
                     [&effectModule](const auto& effect) { return effect.id == effectModule.registeredEffectId; });
    TEST_ASSERT_TRUE(dispatchedLifecycleIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("test,lifecycle", dispatchedLifecycleIterator->tags.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(dispatchedLifecycleIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("palette", dispatchedLifecycleIterator->parameters[0].icon.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterValueType::Color),
                            static_cast<uint8_t>(dispatchedLifecycleIterator->parameters[0].valueType));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterControlType::ColorPicker),
                            static_cast<uint8_t>(dispatchedLifecycleIterator->parameters[0].controlType));

    const auto dispatchedFallbackIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::DefaultEffectId; });
    TEST_ASSERT_TRUE(dispatchedFallbackIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("Fill", dispatchedFallbackIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(dispatchedFallbackIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("phase_time_ms", dispatchedFallbackIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("wrap_mode", dispatchedFallbackIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("blend_mode", dispatchedFallbackIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("scale_palette", dispatchedFallbackIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", dispatchedFallbackIterator->parameters[4].id.c_str());

    const auto dispatchedTimeOverlayIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::IntensityInTimeOverlayEffectId; });
    TEST_ASSERT_TRUE(dispatchedTimeOverlayIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("Intensity In Time Overlay", dispatchedTimeOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(8, static_cast<uint32_t>(dispatchedTimeOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("cycle_time_ms", dispatchedTimeOverlayIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_offset_fraction", dispatchedTimeOverlayIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_skew", dispatchedTimeOverlayIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("minimum_level", dispatchedTimeOverlayIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("maximum_level", dispatchedTimeOverlayIterator->parameters[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("waveform", dispatchedTimeOverlayIterator->parameters[5].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", dispatchedTimeOverlayIterator->parameters[6].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", dispatchedTimeOverlayIterator->parameters[7].id.c_str());

    const auto dispatchedWipeTravelIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::WipeTravelEffectId; });
    TEST_ASSERT_TRUE(dispatchedWipeTravelIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("Wipe Travel", dispatchedWipeTravelIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(6, static_cast<uint32_t>(dispatchedWipeTravelIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("travel_time_ms", dispatchedWipeTravelIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("edge_softness", dispatchedWipeTravelIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", dispatchedWipeTravelIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("travel_mode", dispatchedWipeTravelIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("scale_palette", dispatchedWipeTravelIterator->parameters[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", dispatchedWipeTravelIterator->parameters[5].id.c_str());

    const auto dispatchedColorLoopIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::ColorLoopEffectId; });
    TEST_ASSERT_TRUE(dispatchedColorLoopIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("ColorLoop", dispatchedColorLoopIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(dispatchedColorLoopIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("phase_time_ms", dispatchedColorLoopIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_offset_fraction", dispatchedColorLoopIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("scale_palette", dispatchedColorLoopIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", dispatchedColorLoopIterator->parameters[3].id.c_str());

    const auto dispatchedSpaceOverlayIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(), [](const auto& effect)
                     { return effect.id == EffectsCoreModule::IntensityInSpaceOverlayEffectId; });
    TEST_ASSERT_TRUE(dispatchedSpaceOverlayIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("Intensity In Space Overlay", dispatchedSpaceOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(8, static_cast<uint32_t>(dispatchedSpaceOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("phase_time_ms", dispatchedSpaceOverlayIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_offset_fraction", dispatchedSpaceOverlayIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("phase_skew", dispatchedSpaceOverlayIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("minimum_level", dispatchedSpaceOverlayIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("maximum_level", dispatchedSpaceOverlayIterator->parameters[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("waveform", dispatchedSpaceOverlayIterator->parameters[5].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", dispatchedSpaceOverlayIterator->parameters[6].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", dispatchedSpaceOverlayIterator->parameters[7].id.c_str());

    const auto dispatchedFlickerOverlayIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::FlickerOverlayEffectId; });
    TEST_ASSERT_TRUE(dispatchedFlickerOverlayIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("Flicker Overlay", dispatchedFlickerOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(dispatchedFlickerOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("cycle_time_ms", dispatchedFlickerOverlayIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("flicker_depth", dispatchedFlickerOverlayIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("density", dispatchedFlickerOverlayIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", dispatchedFlickerOverlayIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", dispatchedFlickerOverlayIterator->parameters[4].id.c_str());

    const auto dispatchedComplementOverlayIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::ComplementOverlayEffectId; });
    TEST_ASSERT_TRUE(dispatchedComplementOverlayIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("Complement Overlay", dispatchedComplementOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(dispatchedComplementOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("blend_amount", dispatchedComplementOverlayIterator->parameters[0].id.c_str());

    const auto dispatchedSparkleOverlayIterator =
        std::find_if(dispatchedModel.effects.begin(), dispatchedModel.effects.end(),
                     [](const auto& effect) { return effect.id == EffectsCoreModule::SparkleOverlayEffectId; });
    TEST_ASSERT_TRUE(dispatchedSparkleOverlayIterator != dispatchedModel.effects.end());
    TEST_ASSERT_EQUAL_STRING("Sparkle Overlay", dispatchedSparkleOverlayIterator->displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(dispatchedSparkleOverlayIterator->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("spawn_time_ms", dispatchedSparkleOverlayIterator->parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("density", dispatchedSparkleOverlayIterator->parameters[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_mode", dispatchedSparkleOverlayIterator->parameters[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("background_level", dispatchedSparkleOverlayIterator->parameters[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("palette_step", dispatchedSparkleOverlayIterator->parameters[4].id.c_str());
}

void test_kernel_registers_and_executes_baseline_system_state_contracts_during_configure()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.commands().hasHandler<RebootCommand>());
    TEST_ASSERT_TRUE(kernel.commands().hasHandler<TurnOffLightsCommand>());
    TEST_ASSERT_TRUE((kernel.queries().hasHandler<GetSystemStateQuery, SystemStateReadModel>()));

    const auto initialState = kernel.queries().execute<GetSystemStateQuery, SystemStateReadModel>(
        GetSystemStateQuery{}, serialQueryContext(1002));

    TEST_ASSERT_TRUE(initialState.ok);
    TEST_ASSERT_TRUE(initialState.response.has_value());
    TEST_ASSERT_TRUE(initialState.response->powerEnabled);
    TEST_ASSERT_EQUAL_UINT32(100, initialState.response->generatedAtMs);
    TEST_ASSERT_EQUAL_UINT32(0, initialState.response->stateVersion);

    const auto turnOffLightsResult = kernel.commands().execute(TurnOffLightsCommand{}, serialQueryContext(1003));

    TEST_ASSERT_TRUE(turnOffLightsResult.ok);
    TEST_ASSERT_TRUE(turnOffLightsResult.newStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, *turnOffLightsResult.newStateVersion);

    const auto rebootResult = kernel.commands().execute(RebootCommand{}, serialQueryContext(1004));

    TEST_ASSERT_TRUE(rebootResult.ok);
    TEST_ASSERT_TRUE(rebootResult.newStateVersion.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, *rebootResult.newStateVersion);

    const auto updatedState = kernel.queries().execute<GetSystemStateQuery, SystemStateReadModel>(
        GetSystemStateQuery{}, serialQueryContext(1005));

    TEST_ASSERT_TRUE(updatedState.ok);
    TEST_ASSERT_TRUE(updatedState.response.has_value());
    TEST_ASSERT_TRUE(updatedState.response->powerEnabled);
    TEST_ASSERT_EQUAL_UINT32(0, updatedState.response->stateVersion);
}

void test_kernel_rejects_invalid_lifecycle_transition_with_stable_code()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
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
    PaletteCatalogStore paletteManager;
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
    PaletteCatalogStore paletteManager;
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
    PaletteCatalogStore paletteManager;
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

void test_kernel_faults_when_rank_zero_module_fails_without_explicit_critical_flag()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    RecordingModule rankZeroModule("rank.zero.module", 0, false);
    RecordingModule healthyModule("healthy.module", 10, false);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    rankZeroModule.beginResult = false;

    TEST_ASSERT_TRUE(moduleManager.registerModule(rankZeroModule));
    TEST_ASSERT_TRUE(moduleManager.registerModule(healthyModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_FALSE(kernel.begin());

    TEST_ASSERT_TRUE(kernel.isFaulted());
    TEST_ASSERT_EQUAL(KernelPhase::Faulted, kernel.phase());
    TEST_ASSERT_EQUAL_INT(1, rankZeroModule.configureCalls);
    TEST_ASSERT_EQUAL_INT(1, rankZeroModule.setupCalls);
    TEST_ASSERT_EQUAL_INT(1, rankZeroModule.beginCalls);
    TEST_ASSERT_EQUAL_INT(1, healthyModule.configureCalls);
    TEST_ASSERT_EQUAL_INT(1, healthyModule.setupCalls);
    TEST_ASSERT_EQUAL_INT(0, healthyModule.beginCalls);
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());

    const StartupIssue& issue = kernel.startupIssues().front();
    TEST_ASSERT_EQUAL_STRING("rank.zero.module", issue.subsystem.data());
    TEST_ASSERT_EQUAL_STRING("MODULE_BEGIN_FAILED", issue.code.data());
    TEST_ASSERT_TRUE(issue.isCritical);
}

void test_kernel_faults_when_nonzero_rank_module_is_explicitly_critical()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
    ModuleManager moduleManager(configurationManager);
    RecordingModule explicitCriticalModule("explicit.critical.module", 25, true);
    RecordingModule healthyModule("healthy.module", 10, false);
    Logger logger(testNow, 8);
    Kernel kernel(configurationManager, hardwareManager, paletteManager, moduleManager, logger);

    explicitCriticalModule.beginResult = false;

    TEST_ASSERT_TRUE(moduleManager.registerModule(explicitCriticalModule));
    TEST_ASSERT_TRUE(moduleManager.registerModule(healthyModule));

    TEST_ASSERT_TRUE(kernel.configure());
    TEST_ASSERT_TRUE(kernel.setup());
    TEST_ASSERT_FALSE(kernel.begin());

    TEST_ASSERT_TRUE(kernel.isFaulted());
    TEST_ASSERT_EQUAL(KernelPhase::Faulted, kernel.phase());
    TEST_ASSERT_EQUAL_UINT32(1, kernel.startupIssues().size());

    const StartupIssue& issue = kernel.startupIssues().front();
    TEST_ASSERT_EQUAL_STRING("explicit.critical.module", issue.subsystem.data());
    TEST_ASSERT_EQUAL_STRING("MODULE_BEGIN_FAILED", issue.code.data());
    TEST_ASSERT_TRUE(issue.isCritical);
}

void test_kernel_records_startup_issue_in_logger()
{
    HostFsFixture fixture;
    writeDefaultPalettes(fixture);
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    HardwareManager hardwareManager(configurationManager);
    PaletteCatalogStore paletteManager;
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
    RUN_TEST(test_kernel_exposes_ready_effect_manager_during_module_configure_and_setup);
    RUN_TEST(test_effect_module_can_register_during_setup_phase);
    RUN_TEST(test_palette_module_can_register_during_configure_phase);
    RUN_TEST(test_palette_module_can_register_during_setup_phase);
    RUN_TEST(test_palette_module_can_register_during_begin_phase);
    RUN_TEST(test_optional_palette_module_duplicate_palette_registration_degrades_startup);
    RUN_TEST(test_kernel_runs_module_lifecycle_in_rank_then_name_order);
    RUN_TEST(test_kernel_starts_registered_tasks_during_begin);
    RUN_TEST(test_kernel_registers_module_catalog_query_as_baseline_contract_during_configure);
    RUN_TEST(test_kernel_registers_control_catalog_query_as_baseline_contract_during_configure);
    RUN_TEST(test_kernel_registers_effect_catalog_query_and_flows_tags);
    RUN_TEST(test_kernel_registers_and_executes_baseline_system_state_contracts_during_configure);
    RUN_TEST(test_kernel_rejects_invalid_lifecycle_transition_with_stable_code);
    RUN_TEST(test_kernel_reports_config_load_failure_with_stable_code);
    RUN_TEST(test_kernel_degrades_when_optional_module_fails_during_setup);
    RUN_TEST(test_kernel_faults_when_critical_module_fails_during_begin);
    RUN_TEST(test_kernel_faults_when_rank_zero_module_fails_without_explicit_critical_flag);
    RUN_TEST(test_kernel_faults_when_nonzero_rank_module_is_explicitly_critical);
    RUN_TEST(test_kernel_records_startup_issue_in_logger);
    return UNITY_END();
}
#include <unity.h>

#include "control/ControlCatalogProvider.h"
#include "control/CommandBus.h"
#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "control/contracts/palette/PaletteControlContracts.h"
#include "control/QueryBus.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "module/ModuleManager.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::CommandContext;
using PicoLED::CommandResult;
using PicoLED::ConfigurationManager;
using PicoLED::ControlCatalogReadModel;
using PicoLED::ControlSource;
using PicoLED::GetControlCatalogQuery;
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::Logger;
using PicoLED::ModuleManager;
using PicoLED::PaletteCatalogStore;
using PicoLED::QueryContext;
using PicoLED::Test::HostFsFixture;

using PicoLED::PaletteControl::GetPaletteCatalogQuery;
using PicoLED::PaletteControl::GetPaletteQuery;
using PicoLED::PaletteControl::PaletteCatalogReadModel;
using PicoLED::PaletteControl::PaletteReadModel;

namespace
{
uint32_t testNow()
{
    return 400;
}

struct KernelFixture
{
    HostFsFixture filesystemFixture{};
    ConfigurationManager configurationManager{filesystemFixture.filesystem(), "/config"};
    HardwareManager hardwareManager{configurationManager};
    PaletteCatalogStore paletteManager{};
    ModuleManager moduleManager{configurationManager};
    Logger logger{testNow, 8};
    Kernel kernel{configurationManager, hardwareManager, paletteManager, moduleManager, logger};

    bool boot() { return kernel.configure() && kernel.setup(); }
};

[[nodiscard]] QueryContext serialQueryContext(const uint32_t correlationId = 88)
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

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_palette_control_contract_handlers_are_registered_during_kernel_setup()
{
    KernelFixture fixture;

    TEST_ASSERT_TRUE(fixture.boot());

    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetPaletteCatalogQuery, PaletteCatalogReadModel>()));
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetPaletteQuery, PaletteReadModel>()));
}

void test_palette_control_contracts_are_published_through_shared_control_catalog()
{
    KernelFixture fixture;

    TEST_ASSERT_TRUE(fixture.boot());

    const auto catalog = fixture.kernel.queries().execute<GetControlCatalogQuery, ControlCatalogReadModel>(
        GetControlCatalogQuery{}, serialQueryContext(89));

    TEST_ASSERT_TRUE(catalog.ok);
    TEST_ASSERT_TRUE(catalog.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(25, catalog.response->contracts.size());
    TEST_ASSERT_EQUAL_STRING("command.rendering.output.add", catalog.response->contracts[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.output.remove", catalog.response->contracts[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.add", catalog.response->contracts[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.display.set", catalog.response->contracts[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.effect-stage.remove",
                             catalog.response->contracts[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.effect-stage.set", catalog.response->contracts[5].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.effect-stages.set", catalog.response->contracts[6].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.palette.set", catalog.response->contracts[7].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.remove", catalog.response->contracts[8].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.render-mode.set", catalog.response->contracts[9].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.state.remove", catalog.response->contracts[10].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.state.upsert", catalog.response->contracts[11].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.system.lights.off", catalog.response->contracts[12].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.system.reboot", catalog.response->contracts[13].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.control.catalog", catalog.response->contracts[14].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.effect.catalog", catalog.response->contracts[15].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.module.catalog", catalog.response->contracts[16].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.palette.catalog", catalog.response->contracts[17].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.palette.get", catalog.response->contracts[18].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.output", catalog.response->contracts[19].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.segment.definition", catalog.response->contracts[20].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.segment.state", catalog.response->contracts[21].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.serial.control.discovery", catalog.response->contracts[22].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.serial.control.status", catalog.response->contracts[23].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.system.state", catalog.response->contracts[24].id.c_str());

    const auto* paletteCatalogContract = findContract(*catalog.response, "query.palette.catalog");
    const auto* paletteGetContract = findContract(*catalog.response, "query.palette.get");
    const auto* outputsContract = findContract(*catalog.response, "query.rendering.output");
    const auto* renderStateContract = findContract(*catalog.response, "query.rendering.segment.state");
    const auto* serialDiscoveryContract = findContract(*catalog.response, "query.serial.control.discovery");

    TEST_ASSERT_NOT_NULL(paletteCatalogContract);
    TEST_ASSERT_NOT_NULL(paletteGetContract);
    TEST_ASSERT_NOT_NULL(outputsContract);
    TEST_ASSERT_NOT_NULL(renderStateContract);
    TEST_ASSERT_NOT_NULL(serialDiscoveryContract);

    TEST_ASSERT_NULL(findContract(*catalog.response, "command.palette.upsert"));
    TEST_ASSERT_NULL(findContract(*catalog.response, "command.palette.remove"));
    TEST_ASSERT_NULL(findContract(*catalog.response, "command.palette.reorder"));
    TEST_ASSERT_NULL(strstr(paletteCatalogContract->responseSchema.c_str(), "\"fallbackPaletteId\""));
    TEST_ASSERT_NULL(strstr(paletteCatalogContract->responseSchema.c_str(), "\"generators\""));
    TEST_ASSERT_NOT_NULL(strstr(paletteCatalogContract->responseSchema.c_str(), "\"parameters\""));
    TEST_ASSERT_NOT_NULL(strstr(paletteGetContract->requestSchema.c_str(), "\"paletteId\""));
    TEST_ASSERT_NOT_NULL(strstr(outputsContract->responseSchema.c_str(), "\"output\""));
    TEST_ASSERT_NOT_NULL(strstr(renderStateContract->responseSchema.c_str(), "\"segment\""));
    TEST_ASSERT_NOT_NULL(strstr(serialDiscoveryContract->responseSchema.c_str(), "\"moduleCatalogGeneration\""));
}

void test_palette_catalog_query_returns_serial_friendly_read_model()
{
    KernelFixture fixture;

    TEST_ASSERT_TRUE(fixture.boot());

    const auto result = fixture.kernel.queries().execute<GetPaletteCatalogQuery, PaletteCatalogReadModel>(
        GetPaletteCatalogQuery{}, serialQueryContext());

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", result.code.c_str());
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
    TEST_ASSERT_EQUAL_UINT32(4, result.response->palettes.size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", result.response->palettes[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("Rainbow", result.response->palettes[0].displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(4, result.response->palettes[0].parameters.size());
    TEST_ASSERT_EQUAL_STRING("stop_count", result.response->palettes[0].parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("Stop Count", result.response->palettes[0].parameters[0].displayName.c_str());
}

void test_palette_get_query_returns_existing_palette_snapshot()
{
    KernelFixture fixture;

    TEST_ASSERT_TRUE(fixture.boot());

    GetPaletteQuery getPaletteQuery;
    getPaletteQuery.paletteId = "lw.rainbow";

    const auto getResult =
        fixture.kernel.queries().execute<GetPaletteQuery, PaletteReadModel>(getPaletteQuery, serialQueryContext(92));

    TEST_ASSERT_TRUE(getResult.ok);
    TEST_ASSERT_TRUE(getResult.response.has_value());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", getResult.response->palette.id.c_str());
    TEST_ASSERT_EQUAL_STRING("Rainbow", getResult.response->palette.displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(4, getResult.response->palette.parameters.size());
    TEST_ASSERT_EQUAL_STRING("hue_offset", getResult.response->palette.parameters[3].id.c_str());
}

void test_palette_get_query_rejects_unknown_palette_id()
{
    KernelFixture fixture;

    TEST_ASSERT_TRUE(fixture.boot());

    GetPaletteQuery getRemovedQuery;
    getRemovedQuery.paletteId = "missing";
    const auto removedResult =
        fixture.kernel.queries().execute<GetPaletteQuery, PaletteReadModel>(getRemovedQuery, serialQueryContext(105));
    TEST_ASSERT_FALSE(removedResult.ok);
    TEST_ASSERT_EQUAL_STRING("PALETTE_NOT_FOUND", removedResult.code.c_str());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_palette_control_contract_handlers_are_registered_during_kernel_setup);
    RUN_TEST(test_palette_control_contracts_are_published_through_shared_control_catalog);
    RUN_TEST(test_palette_catalog_query_returns_serial_friendly_read_model);
    RUN_TEST(test_palette_get_query_returns_existing_palette_snapshot);
    RUN_TEST(test_palette_get_query_rejects_unknown_palette_id);
    return UNITY_END();
}
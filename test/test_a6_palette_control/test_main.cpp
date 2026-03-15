#include <fstream>

#include <unity.h>

#include "control/ControlCatalogProvider.h"
#include "control/CommandBus.h"
#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "control/contracts/palette/PaletteControlContracts.h"
#include "control/QueryBus.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteManager.h"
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
using PicoLED::PaletteManager;
using PicoLED::QueryContext;
using PicoLED::Test::HostFsFixture;

using PicoLED::PaletteControl::GetPaletteCatalogQuery;
using PicoLED::PaletteControl::GetPaletteQuery;
using PicoLED::PaletteControl::PaletteCatalogReadModel;
using PicoLED::PaletteControl::PaletteReadModel;
using PicoLED::PaletteControl::RemovePaletteCommand;
using PicoLED::PaletteControl::ReorderPalettesCommand;
using PicoLED::PaletteControl::UpsertPaletteCommand;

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
    },
    {
      "id": "aurora",
      "displayName": "Aurora",
      "sortOrder": 10.0,
      "source": {
        "stops": "0,000033|255,00FFCC"
      }
    }
  ]
})";
}

uint32_t testNow()
{
    return 400;
}

struct KernelFixture
{
    HostFsFixture filesystemFixture{};
    ConfigurationManager configurationManager{filesystemFixture.filesystem(), "/config"};
    HardwareManager hardwareManager{configurationManager};
    PaletteManager paletteManager{configurationManager};
    ModuleManager moduleManager{configurationManager};
    Logger logger{testNow, 8};
    Kernel kernel{configurationManager, hardwareManager, paletteManager, moduleManager, logger};

    bool boot() { return kernel.configure() && kernel.setup(); }
};

[[nodiscard]] CommandContext serialCommandContext(const uint32_t correlationId = 77)
{
    return CommandContext{
        .source = ControlSource::Serial,
        .correlationId = correlationId,
        .timestampMs = testNow(),
        .actor = "serial-test",
    };
}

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
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<UpsertPaletteCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<RemovePaletteCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<ReorderPalettesCommand>());
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetPaletteCatalogQuery, PaletteCatalogReadModel>()));
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetPaletteQuery, PaletteReadModel>()));
}

void test_palette_control_contracts_are_published_through_shared_control_catalog()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    const auto catalog = fixture.kernel.queries().execute<GetControlCatalogQuery, ControlCatalogReadModel>(
        GetControlCatalogQuery{}, serialQueryContext(89));

    TEST_ASSERT_TRUE(catalog.ok);
    TEST_ASSERT_TRUE(catalog.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(25, catalog.response->contracts.size());
    TEST_ASSERT_EQUAL_STRING("command.palette.remove", catalog.response->contracts[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.palette.reorder", catalog.response->contracts[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.palette.upsert", catalog.response->contracts[2].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.outputs.replace", catalog.response->contracts[3].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.display.set", catalog.response->contracts[4].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.effect.set", catalog.response->contracts[5].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.effects.replace", catalog.response->contracts[6].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.overlay.set", catalog.response->contracts[7].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.palette.set", catalog.response->contracts[8].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segment.render-mode.set", catalog.response->contracts[9].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.segments.replace", catalog.response->contracts[10].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.rendering.state.replace", catalog.response->contracts[11].id.c_str());
    TEST_ASSERT_EQUAL_STRING("command.system.state.apply", catalog.response->contracts[12].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.control.catalog", catalog.response->contracts[13].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.effect.catalog", catalog.response->contracts[14].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.module.catalog", catalog.response->contracts[15].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.palette.catalog", catalog.response->contracts[16].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.palette.get", catalog.response->contracts[17].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.applied", catalog.response->contracts[18].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.outputs", catalog.response->contracts[19].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.segments", catalog.response->contracts[20].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.rendering.state", catalog.response->contracts[21].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.serial.control.discovery", catalog.response->contracts[22].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.serial.control.status", catalog.response->contracts[23].id.c_str());
    TEST_ASSERT_EQUAL_STRING("query.system.state", catalog.response->contracts[24].id.c_str());

    const auto* upsertContract = findContract(*catalog.response, "command.palette.upsert");
    const auto* paletteCatalogContract = findContract(*catalog.response, "query.palette.catalog");
    const auto* paletteGetContract = findContract(*catalog.response, "query.palette.get");
    const auto* removeContract = findContract(*catalog.response, "command.palette.remove");
    const auto* outputsContract = findContract(*catalog.response, "query.rendering.outputs");
    const auto* renderStateContract = findContract(*catalog.response, "query.rendering.state");
    const auto* appliedRenderStateContract = findContract(*catalog.response, "query.rendering.applied");
    const auto* serialDiscoveryContract = findContract(*catalog.response, "query.serial.control.discovery");

    TEST_ASSERT_NOT_NULL(upsertContract);
    TEST_ASSERT_NOT_NULL(paletteCatalogContract);
    TEST_ASSERT_NOT_NULL(paletteGetContract);
    TEST_ASSERT_NOT_NULL(removeContract);
    TEST_ASSERT_NOT_NULL(outputsContract);
    TEST_ASSERT_NOT_NULL(renderStateContract);
    TEST_ASSERT_NOT_NULL(appliedRenderStateContract);
    TEST_ASSERT_NOT_NULL(serialDiscoveryContract);

    TEST_ASSERT_NOT_NULL(strstr(upsertContract->requestSchema.c_str(), "\"palette\""));
    TEST_ASSERT_NOT_NULL(strstr(paletteCatalogContract->responseSchema.c_str(), "\"fallbackPaletteId\""));
    TEST_ASSERT_NOT_NULL(strstr(paletteCatalogContract->responseSchema.c_str(), "\"generators\""));
    TEST_ASSERT_NOT_NULL(strstr(paletteGetContract->requestSchema.c_str(), "\"paletteId\""));
    TEST_ASSERT_NOT_NULL(strstr(removeContract->requestSchema.c_str(), "\"paletteId\""));
    TEST_ASSERT_NOT_NULL(strstr(outputsContract->responseSchema.c_str(), "\"outputsConfig\""));
    TEST_ASSERT_NOT_NULL(strstr(renderStateContract->responseSchema.c_str(), "\"renderStateConfig\""));
    TEST_ASSERT_NOT_NULL(strstr(appliedRenderStateContract->responseSchema.c_str(), "\"renderedFramesTotal\""));
    TEST_ASSERT_NOT_NULL(strstr(serialDiscoveryContract->responseSchema.c_str(), "\"moduleCatalogGeneration\""));
}

void test_palette_catalog_query_returns_serial_friendly_read_model()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    const auto result = fixture.kernel.queries().execute<GetPaletteCatalogQuery, PaletteCatalogReadModel>(
        GetPaletteCatalogQuery{}, serialQueryContext());

    TEST_ASSERT_TRUE(result.ok);
    TEST_ASSERT_EQUAL_STRING("QRY_OK", result.code.c_str());
    TEST_ASSERT_TRUE(result.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, result.response->schemaVersion);
    TEST_ASSERT_EQUAL_STRING("fallback", result.response->fallbackPaletteId.c_str());
    TEST_ASSERT_EQUAL_UINT32(4, result.response->supportedGeneratorIds.size());
    TEST_ASSERT_EQUAL_UINT32(4, result.response->generators.size());
    TEST_ASSERT_EQUAL_UINT32(2, result.response->palettes.size());
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", result.response->generators[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("Rainbow", result.response->generators[0].displayName.c_str());
    TEST_ASSERT_EQUAL_UINT32(5, result.response->generators[0].parameters.size());
    TEST_ASSERT_EQUAL_STRING("stopCount", result.response->generators[0].parameters[0].key.c_str());
    TEST_ASSERT_EQUAL_STRING("integer", result.response->generators[0].parameters[0].valueType.c_str());
    TEST_ASSERT_EQUAL_STRING("16", result.response->generators[0].parameters[0].defaultValue.c_str());
    TEST_ASSERT_EQUAL_STRING("2", result.response->generators[0].parameters[0].minimumValue.c_str());
    TEST_ASSERT_EQUAL_STRING("64", result.response->generators[0].parameters[0].maximumValue.c_str());
    TEST_ASSERT_EQUAL_STRING("lw.temporal-rainbow", result.response->generators[1].id.c_str());
    TEST_ASSERT_EQUAL_UINT32(6, result.response->generators[1].parameters.size());
    TEST_ASSERT_EQUAL_STRING("stepIndex", result.response->generators[1].parameters[4].key.c_str());
    TEST_ASSERT_EQUAL_STRING("uint32", result.response->generators[1].parameters[4].valueType.c_str());
    TEST_ASSERT_EQUAL_STRING("aurora", result.response->palettes[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("stops", result.response->palettes[0].sourceKind.c_str());
}

void test_palette_commands_mutate_catalog_and_get_query_reads_updated_palette()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    UpsertPaletteCommand upsertCommand;
    upsertCommand.palette.id = "twilight";
    upsertCommand.palette.displayName = "Twilight";
    upsertCommand.palette.sortOrder = 30.0;
    upsertCommand.palette.source.kind = PicoLED::PaletteSourceKind::Stops;
    upsertCommand.palette.source.stops = "0,220044|255,FF66AA";
    upsertCommand.palette.source.hasStopsField = true;

    const CommandResult upsertResult = fixture.kernel.commands().execute(upsertCommand, serialCommandContext(91));

    TEST_ASSERT_TRUE(upsertResult.ok);
    TEST_ASSERT_EQUAL_STRING("CMD_OK", upsertResult.code.c_str());
    TEST_ASSERT_TRUE(upsertResult.previousStateVersion.has_value());
    TEST_ASSERT_TRUE(upsertResult.newStateVersion.has_value());
    TEST_ASSERT_TRUE(*upsertResult.newStateVersion > *upsertResult.previousStateVersion);

    GetPaletteQuery getPaletteQuery;
    getPaletteQuery.paletteId = "twilight";

    const auto getResult =
        fixture.kernel.queries().execute<GetPaletteQuery, PaletteReadModel>(getPaletteQuery, serialQueryContext(92));

    TEST_ASSERT_TRUE(getResult.ok);
    TEST_ASSERT_TRUE(getResult.response.has_value());
    TEST_ASSERT_EQUAL_STRING("twilight", getResult.response->palette.id.c_str());
    TEST_ASSERT_EQUAL_STRING("Twilight", getResult.response->palette.displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("0,220044|255,FF66AA", getResult.response->palette.stops.c_str());
}

void test_palette_remove_and_reorder_commands_update_catalog_via_kernel_bus()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    UpsertPaletteCommand upsertCommand;
    upsertCommand.palette.id = "twilight";
    upsertCommand.palette.displayName = "Twilight";
    upsertCommand.palette.sortOrder = 30.0;
    upsertCommand.palette.source.kind = PicoLED::PaletteSourceKind::Stops;
    upsertCommand.palette.source.stops = "0,220044|255,FF66AA";
    upsertCommand.palette.source.hasStopsField = true;
    TEST_ASSERT_TRUE(fixture.kernel.commands().execute(upsertCommand, serialCommandContext(101)).ok);

    ReorderPalettesCommand reorderCommand;
    reorderCommand.orderedIds = {"fallback", "aurora", "twilight"};
    const CommandResult reorderResult = fixture.kernel.commands().execute(reorderCommand, serialCommandContext(102));
    TEST_ASSERT_TRUE(reorderResult.ok);

    const auto reorderedCatalog = fixture.kernel.queries().execute<GetPaletteCatalogQuery, PaletteCatalogReadModel>(
        GetPaletteCatalogQuery{}, serialQueryContext(103));
    TEST_ASSERT_TRUE(reorderedCatalog.ok);
    TEST_ASSERT_EQUAL_STRING("fallback", reorderedCatalog.response->palettes[0].id.c_str());

    RemovePaletteCommand removeCommand;
    removeCommand.paletteId = "aurora";
    const CommandResult removeResult = fixture.kernel.commands().execute(removeCommand, serialCommandContext(104));
    TEST_ASSERT_TRUE(removeResult.ok);

    GetPaletteQuery getRemovedQuery;
    getRemovedQuery.paletteId = "aurora";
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
    RUN_TEST(test_palette_commands_mutate_catalog_and_get_query_reads_updated_palette);
    RUN_TEST(test_palette_remove_and_reorder_commands_update_catalog_via_kernel_bus);
    return UNITY_END();
}
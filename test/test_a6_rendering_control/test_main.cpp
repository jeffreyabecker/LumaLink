#include <fstream>

#include <unity.h>

#include "control/contracts/catalog/ControlCatalogContracts.h"
#include "control/contracts/rendering/RenderingControlContracts.h"
#include "config/RenderingConfigs.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/RenderingManager.h"
#include "kernel/RenderingManagerSerialization.h"
#include "module/ModuleManager.h"
#include "modules/serial_control/SerialControlAdapter.h"
#include "observability/Logger.h"
#include "HostFsFixture.h"

using PicoLED::CommandContext;
using PicoLED::CommandResult;
using PicoLED::ConfigurationManager;
using PicoLED::ControlCatalogReadModel;
using PicoLED::ControlResponseEnvelope;
using PicoLED::ControlSource;
using PicoLED::EffectManager;
using PicoLED::GetControlCatalogQuery;
using PicoLED::HardwareManager;
using PicoLED::Kernel;
using PicoLED::LightOutputConfig;
using PicoLED::Logger;
using PicoLED::ModuleManager;
using PicoLED::OutputConfig;
using PicoLED::OutputKind;
using PicoLED::OutputsConfig;
using PicoLED::PaletteCatalogStore;
using PicoLED::QueryContext;
using PicoLED::RenderEffectParameterConfig;
using PicoLED::RenderEffectStageConfig;
using PicoLED::RenderingManager;
using PicoLED::RenderPaletteParameterConfig;
using PicoLED::RenderStateConfig;
using PicoLED::SegmentConfig;
using PicoLED::SegmentDefinitionConfig;
using PicoLED::SegmentRenderStateConfig;
using PicoLED::SegmentRunConfig;
using PicoLED::SerialControlAdapter;
using PicoLED::StripOutputConfig;
using PicoLED::Render::BaseEffect;
using PicoLED::Render::EffectParameterControlType;
using PicoLED::Render::EffectParameterDescriptor;
using PicoLED::Render::EffectParameterOption;
using PicoLED::Render::EffectParameterValueType;
using PicoLED::Render::EffectRegistration;
using PicoLED::Test::HostFsFixture;

using PicoLED::RenderingControl::AppliedRenderStateReadModel;
using PicoLED::RenderingControl::GetAppliedRenderStateQuery;
using PicoLED::RenderingControl::GetOutputsConfigQuery;
using PicoLED::RenderingControl::GetRenderStateConfigQuery;
using PicoLED::RenderingControl::GetSegmentConfigQuery;
using PicoLED::RenderingControl::OutputsConfigReadModel;
using PicoLED::RenderingControl::RenderStateConfigReadModel;
using PicoLED::RenderingControl::ReplaceOutputsConfigCommand;
using PicoLED::RenderingControl::ReplaceRenderStateConfigCommand;
using PicoLED::RenderingControl::ReplaceSegmentConfigCommand;
using PicoLED::RenderingControl::ReplaceSegmentEffectStagesCommand;
using PicoLED::RenderingControl::SegmentConfigReadModel;
using PicoLED::RenderingControl::SetSegmentDisplayCommand;
using PicoLED::RenderingControl::SetSegmentEffectCommand;
using PicoLED::RenderingControl::SetSegmentOverlayCommand;
using PicoLED::RenderingControl::SetSegmentPaletteCommand;
using PicoLED::RenderingControl::SetSegmentRenderModeCommand;

namespace
{

std::string makeUpdatedPaletteSource()
{
    return "0,FF0000|255,00FF00";
}

class TestControlEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x5443544Cu;

    explicit TestControlEffect(const uint32_t defaultFrameDelayMs = 17) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

  protected:
    uint32_t renderEffect(PicoLED::PixelView&, PicoLED::RuntimePaletteInterface&, uint32_t) override
    {
        return defaultFrameDelayMs();
    }
};

void writeDefaultPalettes(HostFsFixture& fixture)
{
    std::filesystem::create_directories(fixture.rootPath() / "config");
    const std::string palettePath = (fixture.rootPath() / "config" / "default-palettes.json").string();
    std::ofstream file(palettePath, std::ios::binary | std::ios::trunc);
    file << R"({
  "version": 1,
  "palettes": [
    {
      "id": "fallback",
      "displayName": "Fallback",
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
    return 510;
}

struct KernelFixture
{
    HostFsFixture filesystemFixture{};
    ConfigurationManager configurationManager{filesystemFixture.filesystem(), "/config"};
    HardwareManager hardwareManager{configurationManager};
    PaletteCatalogStore paletteManager{};
    RenderingManager renderingManager{configurationManager};
    ModuleManager moduleManager{configurationManager};
    Logger logger{testNow, 8};
    Kernel kernel{configurationManager, hardwareManager, paletteManager, renderingManager, moduleManager, logger};
    SerialControlAdapter adapter{kernel};

    bool boot() { return kernel.configure() && kernel.setup(); }
};

[[nodiscard]] CommandContext serialCommandContext(const uint32_t correlationId = 501)
{
    return CommandContext{
        .source = ControlSource::Serial,
        .correlationId = correlationId,
        .timestampMs = testNow(),
        .actor = "serial-test",
    };
}

[[nodiscard]] QueryContext serialQueryContext(const uint32_t correlationId = 601)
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

OutputsConfig makeOutputsConfig()
{
    OutputsConfig outputsConfig;

    StripOutputConfig strip;
    strip.key = "main";
    strip.length = 24;
    strip.pin = 2;
    outputsConfig.outputs.emplace_back(OutputKind::Strip, strip);

    LightOutputConfig light;
    light.key = "accent";
    light.driver = "pwm";
    light.channelPins['R'] = 3;
    outputsConfig.outputs.emplace_back(OutputKind::Light, light);

    return outputsConfig;
}

SegmentConfig makeSegmentConfig()
{
    SegmentConfig segmentConfig;

    SegmentDefinitionConfig segment;
    segment.title = "Front";
    segment.key = "front";
    segment.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 4,
        .physicalLength = 8,
    });

    segmentConfig.segments.push_back(std::move(segment));
    return segmentConfig;
}

[[nodiscard]] OutputsConfigReadModel parseOutputsPayload(const ControlResponseEnvelope& response)
{
    JsonDocument document;
    const auto error = deserializeJson(document, response.payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<OutputsConfigReadModel>(document.as<JsonObjectConst>());
}

[[nodiscard]] SegmentConfigReadModel parseSegmentsPayload(const ControlResponseEnvelope& response)
{
    JsonDocument document;
    const auto error = deserializeJson(document, response.payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<SegmentConfigReadModel>(document.as<JsonObjectConst>());
}

[[nodiscard]] RenderStateConfigReadModel parseRenderStatePayload(const ControlResponseEnvelope& response)
{
    JsonDocument document;
    const auto error = deserializeJson(document, response.payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<RenderStateConfigReadModel>(document.as<JsonObjectConst>());
}

[[nodiscard]] AppliedRenderStateReadModel parseAppliedRenderStatePayload(const ControlResponseEnvelope& response)
{
    JsonDocument document;
    const auto error = deserializeJson(document, response.payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<AppliedRenderStateReadModel>(document.as<JsonObjectConst>());
}

RenderStateConfig makeRenderStateConfig()
{
    RenderStateConfig renderStateConfig;
    renderStateConfig.segments.push_back(SegmentRenderStateConfig{
        .segmentKey = "front",
        .renderMode = PicoLED::SegmentRenderMode::Off,
        .paletteSource = "0,000000|255,FFFFFF",
        .paletteParameters = {RenderPaletteParameterConfig{.id = "stop_count", .value = int32_t{12}}},
        .effectStages =
            {
                RenderEffectStageConfig{.effectId = "solid",
                                        .parameters = {RenderEffectParameterConfig{.id = "speed", .value = int32_t{7}}},
                                        .enabled = true},
                RenderEffectStageConfig{
                    .effectId = "overlay.wave",
                    .parameters = {RenderEffectParameterConfig{.id = "minimum_level", .value = 0.5f}},
                    .enabled = true},
            },
    });
    return renderStateConfig;
}

EffectRegistration
makeValidatedEffectRegistration(const char* effectId = "effects.test.validated",
                                PicoLED::Render::EffectStageKind stageKind = PicoLED::Render::EffectStageKind::Source)
{
    EffectRegistration registration;
    registration.id = effectId;
    registration.displayName = "Validated";
    registration.sourceModule = "effects.test";
    registration.description = "Validated control test effect";
    registration.stageKind = stageKind;

    EffectParameterDescriptor speed;
    speed.id = "speed";
    speed.displayName = "Speed";
    speed.icon = "gauge";
    speed.valueType = EffectParameterValueType::Integer;
    speed.controlType = EffectParameterControlType::Slider;
    speed.initialValue = int32_t{5};
    speed.minValue = int32_t{1};
    speed.maxValue = int32_t{10};

    EffectParameterDescriptor mode;
    mode.id = "mode";
    mode.displayName = "Mode";
    mode.icon = "switches";
    mode.valueType = EffectParameterValueType::Enum;
    mode.controlType = EffectParameterControlType::Select;
    mode.initialValue = std::string{"steady"};
    mode.options = {
        EffectParameterOption{.id = "steady", .displayName = "Steady"},
        EffectParameterOption{.id = "pulse", .displayName = "Pulse"},
    };

    EffectParameterDescriptor accentColor;
    accentColor.id = "accentColor";
    accentColor.displayName = "Accent Color";
    accentColor.icon = "palette";
    accentColor.valueType = EffectParameterValueType::Color;
    accentColor.controlType = EffectParameterControlType::ColorPicker;
    accentColor.initialValue = std::string{"#3366FF"};

    registration.parameters.push_back(std::move(speed));
    registration.parameters.push_back(std::move(mode));
    registration.parameters.push_back(std::move(accentColor));
    registration.factory = []() -> PicoLED::Render::BaseEffectPtr { return std::make_unique<TestControlEffect>(); };
    return registration;
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_rendering_control_contract_handlers_are_registered_during_kernel_setup()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<ReplaceOutputsConfigCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<ReplaceRenderStateConfigCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentRenderModeCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentPaletteCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentEffectCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentOverlayCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<ReplaceSegmentEffectStagesCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentDisplayCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<ReplaceSegmentConfigCommand>());
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetOutputsConfigQuery, OutputsConfigReadModel>()));
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetSegmentConfigQuery, SegmentConfigReadModel>()));
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetRenderStateConfigQuery, RenderStateConfigReadModel>()));
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetAppliedRenderStateQuery, AppliedRenderStateReadModel>()));
}

void test_rendering_control_contracts_are_published_through_shared_control_catalog()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    const auto catalog = fixture.kernel.queries().execute<GetControlCatalogQuery, ControlCatalogReadModel>(
        GetControlCatalogQuery{}, serialQueryContext(602));

    TEST_ASSERT_TRUE(catalog.ok);
    TEST_ASSERT_TRUE(catalog.response.has_value());
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.outputs.replace"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.effect.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.overlay.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.effects.replace"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.render-mode.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.display.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.palette.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segments.replace"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.state.replace"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "query.rendering.outputs"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "query.rendering.segments"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "query.rendering.state"));
    const auto* appliedContract = findContract(*catalog.response, "query.rendering.applied");
    TEST_ASSERT_NOT_NULL(appliedContract);
    TEST_ASSERT_NULL(strstr(appliedContract->responseSchema.c_str(), "\"selectedPaletteSource\""));
    TEST_ASSERT_NULL(strstr(appliedContract->responseSchema.c_str(), "\"requestedEffectId\""));
}

void test_rendering_control_commands_mutate_descriptor_and_render_state_and_queries_return_read_models()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    ReplaceOutputsConfigCommand outputsCommand;
    outputsCommand.outputsConfig = makeOutputsConfig();
    const CommandResult outputsResult = fixture.kernel.commands().execute(outputsCommand, serialCommandContext(701));

    TEST_ASSERT_TRUE(outputsResult.ok);
    TEST_ASSERT_TRUE(outputsResult.newStateVersion.has_value());

    ReplaceSegmentConfigCommand segmentsCommand;
    segmentsCommand.segmentConfig = makeSegmentConfig();
    const CommandResult segmentsResult = fixture.kernel.commands().execute(segmentsCommand, serialCommandContext(702));

    TEST_ASSERT_TRUE(segmentsResult.ok);
    TEST_ASSERT_TRUE(segmentsResult.newStateVersion.has_value());
    TEST_ASSERT_TRUE(*segmentsResult.newStateVersion > *outputsResult.newStateVersion);

    ReplaceRenderStateConfigCommand renderStateCommand;
    renderStateCommand.renderStateConfig = makeRenderStateConfig();
    const CommandResult renderStateResult =
        fixture.kernel.commands().execute(renderStateCommand, serialCommandContext(703));

    TEST_ASSERT_TRUE(renderStateResult.ok);
    TEST_ASSERT_TRUE(renderStateResult.newStateVersion.has_value());

    const CommandResult renderModeResult = fixture.kernel.commands().execute(
        SetSegmentRenderModeCommand{.segmentKey = "front", .renderMode = "effect"}, serialCommandContext(704));
    TEST_ASSERT_TRUE(renderModeResult.ok);

    const CommandResult paletteResult = fixture.kernel.commands().execute(
        SetSegmentPaletteCommand{
            .segmentKey = "front",
            .paletteSource = makeUpdatedPaletteSource(),
            .paletteParameters = {RenderPaletteParameterConfig{.id = "stop_count", .value = int32_t{9}}}},
        serialCommandContext(705));
    TEST_ASSERT_TRUE(paletteResult.ok);

    SetSegmentEffectCommand effectCommand;
    effectCommand.segmentKey = "front";
    effectCommand.effectId = "blink";
    effectCommand.effectParameters.push_back(RenderEffectParameterConfig{.id = "speed", .value = int32_t{9}});
    const CommandResult effectResult = fixture.kernel.commands().execute(effectCommand, serialCommandContext(706));
    TEST_ASSERT_TRUE(effectResult.ok);

    SetSegmentOverlayCommand overlayCommand;
    overlayCommand.segmentKey = "front";
    overlayCommand.overlayId = "overlay.wave";
    overlayCommand.overlayParameters.push_back(RenderEffectParameterConfig{.id = "minimum_level", .value = 0.4f});
    const CommandResult overlayResult = fixture.kernel.commands().execute(overlayCommand, serialCommandContext(7061));
    TEST_ASSERT_TRUE(overlayResult.ok);

    const auto outputsQuery = fixture.kernel.queries().execute<GetOutputsConfigQuery, OutputsConfigReadModel>(
        GetOutputsConfigQuery{}, serialQueryContext(707));
    TEST_ASSERT_TRUE(outputsQuery.ok);
    TEST_ASSERT_TRUE(outputsQuery.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, outputsQuery.response->outputGeneration);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(outputsQuery.response->outputsConfig.outputs.size()));

    const auto segmentsQuery = fixture.kernel.queries().execute<GetSegmentConfigQuery, SegmentConfigReadModel>(
        GetSegmentConfigQuery{}, serialQueryContext(708));
    TEST_ASSERT_TRUE(segmentsQuery.ok);
    TEST_ASSERT_TRUE(segmentsQuery.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, segmentsQuery.response->mappingGeneration);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(segmentsQuery.response->segmentConfig.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", segmentsQuery.response->segmentConfig.segments[0].key.c_str());

    const auto renderStateQuery =
        fixture.kernel.queries().execute<GetRenderStateConfigQuery, RenderStateConfigReadModel>(
            GetRenderStateConfigQuery{}, serialQueryContext(709));
    TEST_ASSERT_TRUE(renderStateQuery.ok);
    TEST_ASSERT_TRUE(renderStateQuery.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderStateQuery.response->renderStateConfig.segments.size()));
    TEST_ASSERT_EQUAL_STRING(
        "effect", PicoLED::toString(renderStateQuery.response->renderStateConfig.segments[0].renderMode).data());
    TEST_ASSERT_TRUE(renderStateQuery.response->renderStateConfig.segments[0].paletteSource ==
                     makeUpdatedPaletteSource());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(renderStateQuery.response->renderStateConfig.segments[0].paletteParameters.size()));
    TEST_ASSERT_EQUAL_STRING("stop_count",
                             renderStateQuery.response->renderStateConfig.segments[0].paletteParameters[0].id.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        2, static_cast<uint32_t>(renderStateQuery.response->renderStateConfig.segments[0].effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("blink",
                             renderStateQuery.response->renderStateConfig.segments[0].effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(
               renderStateQuery.response->renderStateConfig.segments[0].effectStages[0].parameters.size()));
    TEST_ASSERT_EQUAL_STRING(
        "speed", renderStateQuery.response->renderStateConfig.segments[0].effectStages[0].parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("overlay.wave",
                             renderStateQuery.response->renderStateConfig.segments[0].effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(
               renderStateQuery.response->renderStateConfig.segments[0].effectStages[1].parameters.size()));

    fixture.kernel.loop();
    const auto appliedStateQuery =
        fixture.kernel.queries().execute<GetAppliedRenderStateQuery, AppliedRenderStateReadModel>(
            GetAppliedRenderStateQuery{}, serialQueryContext(710));
    TEST_ASSERT_TRUE(appliedStateQuery.ok);
    TEST_ASSERT_TRUE(appliedStateQuery.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(appliedStateQuery.response->appliedStateVersion, appliedStateQuery.response->stateVersion);

    JsonDocument appliedStateDocument = PicoLED::toJsonDocument(*appliedStateQuery.response);
    JsonObjectConst appliedStateJson = appliedStateDocument.as<JsonObjectConst>();
    TEST_ASSERT_TRUE(appliedStateJson["segments"].is<JsonArrayConst>());
    JsonArrayConst appliedSegments = appliedStateJson["segments"].as<JsonArrayConst>();
    if (!appliedSegments.isNull() && appliedSegments.size() > 0)
    {
        JsonObjectConst appliedSegmentJson = appliedSegments[0].as<JsonObjectConst>();
        TEST_ASSERT_TRUE(appliedSegmentJson["selectedPaletteSource"].isNull());
        TEST_ASSERT_TRUE(appliedSegmentJson["requestedEffectId"].isNull());
    }

    const OutputsConfig persistedOutputs = PicoLED::RenderingManagerSerialization::readConfigDocument<OutputsConfig>(
        fixture.configurationManager, PicoLED::RenderingManagerSerialization::Detail::OutputsDocumentKey);
    const SegmentConfig persistedSegments = PicoLED::RenderingManagerSerialization::readConfigDocument<SegmentConfig>(
        fixture.configurationManager, PicoLED::RenderingManagerSerialization::Detail::SegmentDocumentKey);
    const RenderStateConfig persistedRenderState =
        PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
            fixture.configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(persistedOutputs.outputs.size()));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedSegments.segments.size()));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments.size()));
    TEST_ASSERT_TRUE(persistedRenderState.segments[0].paletteSource == makeUpdatedPaletteSource());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments[0].paletteParameters.size()));
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(persistedRenderState.segments[0].effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("blink", persistedRenderState.segments[0].effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_STRING("overlay.wave", persistedRenderState.segments[0].effectStages[1].effectId.c_str());
}

void test_rendering_control_serial_adapter_dispatches_descriptor_and_render_state_requests()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    const ControlResponseEnvelope outputsCommandResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.rendering.outputs.replace","correlationId":801,"payload":{"outputsConfig":{"outputs":[{"kind":"strip","key":"main","enabled":true,"type":"Ws2812x","length":16,"pin":2}]}}})json");
    TEST_ASSERT_TRUE(outputsCommandResponse.ok);
    TEST_ASSERT_TRUE(outputsCommandResponse.stateVersion.has_value());

    const ControlResponseEnvelope outputsQueryResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.rendering.outputs","correlationId":802,"payload":{}})json");
    TEST_ASSERT_TRUE(outputsQueryResponse.ok);
    const OutputsConfigReadModel outputsModel = parseOutputsPayload(outputsQueryResponse);
    TEST_ASSERT_EQUAL_UINT32(1, outputsModel.outputGeneration);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(outputsModel.outputsConfig.outputs.size()));

    const ControlResponseEnvelope segmentsCommandResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.rendering.segments.replace","correlationId":803,"payload":{"segmentConfig":{"segments":[{"title":"Front","key":"front","runs":[{"outputKey":"main","physicalStart":1,"physicalLength":6}]}]}}})json");
    TEST_ASSERT_TRUE(segmentsCommandResponse.ok);
    TEST_ASSERT_TRUE(segmentsCommandResponse.stateVersion.has_value());

    const ControlResponseEnvelope segmentsQueryResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.rendering.segments","correlationId":804,"payload":{}})json");
    TEST_ASSERT_TRUE(segmentsQueryResponse.ok);
    const SegmentConfigReadModel segmentModel = parseSegmentsPayload(segmentsQueryResponse);
    TEST_ASSERT_EQUAL_UINT32(1, segmentModel.mappingGeneration);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(segmentModel.segmentConfig.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", segmentModel.segmentConfig.segments[0].key.c_str());

    const ControlResponseEnvelope renderStateCommandResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.rendering.state.replace","correlationId":805,"payload":{"renderStateConfig":{"segments":[{"segmentKey":"front","renderMode":"off","paletteSource":{"stops":"0,000000|255,FFFFFF"},"effectId":"solid","effectParameters":[{"id":"speed","value":5}]}]}}})json");
    TEST_ASSERT_TRUE(renderStateCommandResponse.ok);

    const ControlResponseEnvelope renderModeCommandResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.rendering.segment.render-mode.set","correlationId":806,"payload":{"segmentKey":"front","renderMode":"effect"}})json");
    TEST_ASSERT_TRUE(renderModeCommandResponse.ok);

    const ControlResponseEnvelope effectCommandResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.rendering.segment.effect.set","correlationId":807,"payload":{"segmentKey":"front","effectId":"blink","effectParameters":[{"id":"speed","value":11}]}})json");
    TEST_ASSERT_TRUE(effectCommandResponse.ok);

    const ControlResponseEnvelope overlayCommandResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"command","id":"command.rendering.segment.overlay.set","correlationId":8071,"payload":{"segmentKey":"front","overlayId":"overlay.wave","overlayParameters":[{"id":"minimum_level","value":0.4}]}})json");
    TEST_ASSERT_TRUE(overlayCommandResponse.ok);

    const ControlResponseEnvelope renderStateQueryResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.rendering.state","correlationId":808,"payload":{}})json");
    TEST_ASSERT_TRUE(renderStateQueryResponse.ok);
    const RenderStateConfigReadModel renderStateModel = parseRenderStatePayload(renderStateQueryResponse);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderStateModel.renderStateConfig.segments.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PicoLED::SegmentRenderMode::Effect),
                            static_cast<uint8_t>(renderStateModel.renderStateConfig.segments[0].renderMode));
    TEST_ASSERT_EQUAL_UINT32(2,
                             static_cast<uint32_t>(renderStateModel.renderStateConfig.segments[0].effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("blink", renderStateModel.renderStateConfig.segments[0].effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(renderStateModel.renderStateConfig.segments[0].effectStages[0].parameters.size()));
    TEST_ASSERT_EQUAL_STRING("overlay.wave",
                             renderStateModel.renderStateConfig.segments[0].effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(renderStateModel.renderStateConfig.segments[0].effectStages[1].parameters.size()));

    fixture.kernel.loop();
    const ControlResponseEnvelope appliedStateQueryResponse = fixture.adapter.handleJsonRequest(
        R"json({"kind":"query","id":"query.rendering.applied","correlationId":809,"payload":{}})json");
    TEST_ASSERT_TRUE(appliedStateQueryResponse.ok);
    const AppliedRenderStateReadModel appliedStateModel = parseAppliedRenderStatePayload(appliedStateQueryResponse);
    TEST_ASSERT_EQUAL_UINT32(appliedStateModel.appliedStateVersion, appliedStateModel.stateVersion);
}

void test_rendering_control_validates_known_effect_assignments_through_command_path()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());
    TEST_ASSERT_TRUE(fixture.kernel.effects().registerEffect(makeValidatedEffectRegistration()));
    TEST_ASSERT_TRUE(fixture.kernel.effects().registerEffect(
        makeValidatedEffectRegistration("effects.test.validated.filter", PicoLED::Render::EffectStageKind::Filter)));

    ReplaceOutputsConfigCommand outputsCommand;
    outputsCommand.outputsConfig = makeOutputsConfig();
    TEST_ASSERT_TRUE(fixture.kernel.commands().execute(outputsCommand, serialCommandContext(900)).ok);

    ReplaceSegmentConfigCommand segmentsCommand;
    segmentsCommand.segmentConfig = makeSegmentConfig();
    TEST_ASSERT_TRUE(fixture.kernel.commands().execute(segmentsCommand, serialCommandContext(901)).ok);

    SetSegmentEffectCommand validCommand;
    validCommand.segmentKey = "front";
    validCommand.effectId = "effects.test.validated";
    validCommand.effectParameters.push_back(RenderEffectParameterConfig{.id = "speed", .value = int32_t{8}});

    const CommandResult validResult = fixture.kernel.commands().execute(validCommand, serialCommandContext(902));
    TEST_ASSERT_TRUE(validResult.ok);

    SetSegmentOverlayCommand validOverlayCommand;
    validOverlayCommand.segmentKey = "front";
    validOverlayCommand.overlayId = "effects.test.validated.filter";
    validOverlayCommand.overlayParameters.push_back(RenderEffectParameterConfig{.id = "speed", .value = int32_t{8}});

    const CommandResult validOverlayResult =
        fixture.kernel.commands().execute(validOverlayCommand, serialCommandContext(9021));
    TEST_ASSERT_TRUE(validOverlayResult.ok);

    const auto renderStateQuery =
        fixture.kernel.queries().execute<GetRenderStateConfigQuery, RenderStateConfigReadModel>(
            GetRenderStateConfigQuery{}, serialQueryContext(903));
    TEST_ASSERT_TRUE(renderStateQuery.ok);
    TEST_ASSERT_TRUE(renderStateQuery.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(
        2, static_cast<uint32_t>(renderStateQuery.response->renderStateConfig.segments[0].effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("effects.test.validated",
                             renderStateQuery.response->renderStateConfig.segments[0].effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        3, static_cast<uint32_t>(
               renderStateQuery.response->renderStateConfig.segments[0].effectStages[0].parameters.size()));
    TEST_ASSERT_EQUAL_STRING(
        "steady", std::get<std::string>(
                      renderStateQuery.response->renderStateConfig.segments[0].effectStages[0].parameters[1].value)
                      .c_str());
    TEST_ASSERT_EQUAL_STRING(
        "#3366FF", std::get<std::string>(
                       renderStateQuery.response->renderStateConfig.segments[0].effectStages[0].parameters[2].value)
                       .c_str());
    TEST_ASSERT_EQUAL_STRING("effects.test.validated.filter",
                             renderStateQuery.response->renderStateConfig.segments[0].effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        3, static_cast<uint32_t>(
               renderStateQuery.response->renderStateConfig.segments[0].effectStages[1].parameters.size()));

    SetSegmentEffectCommand invalidCommand;
    invalidCommand.segmentKey = "front";
    invalidCommand.effectId = "effects.test.validated";
    invalidCommand.effectParameters.push_back(RenderEffectParameterConfig{.id = "speed", .value = int32_t{99}});

    const CommandResult invalidResult = fixture.kernel.commands().execute(invalidCommand, serialCommandContext(904));
    TEST_ASSERT_FALSE(invalidResult.ok);
    TEST_ASSERT_EQUAL_STRING("SEGMENT_EFFECT_SET_FAILED", invalidResult.code.c_str());

    SetSegmentEffectCommand invalidColorCommand;
    invalidColorCommand.segmentKey = "front";
    invalidColorCommand.effectId = "effects.test.validated";
    invalidColorCommand.effectParameters.push_back(
        RenderEffectParameterConfig{.id = "accentColor", .value = std::string{"blue"}});

    const CommandResult invalidColorResult =
        fixture.kernel.commands().execute(invalidColorCommand, serialCommandContext(905));
    TEST_ASSERT_FALSE(invalidColorResult.ok);
    TEST_ASSERT_EQUAL_STRING("SEGMENT_EFFECT_SET_FAILED", invalidColorResult.code.c_str());

    SetSegmentOverlayCommand invalidOverlayCommand;
    invalidOverlayCommand.segmentKey = "front";
    invalidOverlayCommand.overlayId = "effects.test.validated.filter";
    invalidOverlayCommand.overlayParameters.push_back(RenderEffectParameterConfig{.id = "speed", .value = int32_t{99}});

    const CommandResult invalidOverlayResult =
        fixture.kernel.commands().execute(invalidOverlayCommand, serialCommandContext(906));
    TEST_ASSERT_FALSE(invalidOverlayResult.ok);
    TEST_ASSERT_EQUAL_STRING("SEGMENT_OVERLAY_SET_FAILED", invalidOverlayResult.code.c_str());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_rendering_control_contract_handlers_are_registered_during_kernel_setup);
    RUN_TEST(test_rendering_control_contracts_are_published_through_shared_control_catalog);
    RUN_TEST(test_rendering_control_commands_mutate_descriptor_and_render_state_and_queries_return_read_models);
    RUN_TEST(test_rendering_control_serial_adapter_dispatches_descriptor_and_render_state_requests);
    RUN_TEST(test_rendering_control_validates_known_effect_assignments_through_command_path);
    return UNITY_END();
}
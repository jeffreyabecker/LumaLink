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
#include "control/contracts/rendering/RenderingJsonPersistence.h"
#include "module/ModuleManager.h"
#include "TestPaletteFactories.h"
#include "modules/serial_control/SerialControlModule.h"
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
using PicoLED::SerialControlModule;
using PicoLED::StripOutputConfig;
using PicoLED::Render::BaseEffect;
using PicoLED::Render::EffectParameterControlType;
using PicoLED::Render::EffectParameterDescriptor;
using PicoLED::Render::EffectParameterOption;
using PicoLED::Render::EffectParameterValueType;
using PicoLED::Render::EffectRegistration;
using PicoLED::RenderingControl::OutputReadModel;
using PicoLED::RenderingControl::SegmentDefinitionReadModel;
using PicoLED::RenderingControl::SegmentRenderStateReadModel;
using PicoLED::Test::HostFsFixture;

using PicoLED::RenderingControl::AddOutputCommand;
using PicoLED::RenderingControl::AddSegmentDefinitionCommand;
using PicoLED::RenderingControl::GetOutputQuery;
using PicoLED::RenderingControl::GetSegmentDefinitionQuery;
using PicoLED::RenderingControl::GetSegmentStateQuery;
using PicoLED::RenderingControl::RemoveOutputCommand;
using PicoLED::RenderingControl::RemoveSegmentDefinitionCommand;
using PicoLED::RenderingControl::RemoveSegmentEffectStageCommand;
using PicoLED::RenderingControl::RemoveSegmentStateCommand;
using PicoLED::RenderingControl::SetSegmentDisplayCommand;
using PicoLED::RenderingControl::SetSegmentEffectStageCommand;
using PicoLED::RenderingControl::SetSegmentEffectStagesCommand;
using PicoLED::RenderingControl::SetSegmentPaletteCommand;
using PicoLED::RenderingControl::SetSegmentRenderModeCommand;
using PicoLED::RenderingControl::UpsertSegmentStateCommand;

namespace
{

[[nodiscard]] std::string_view outputConfigKey(const OutputConfig& outputConfig)
{
    return std::visit([](const auto& concreteConfig) -> std::string_view { return concreteConfig.key; },
                      outputConfig.value);
}

std::string makeUpdatedPaletteSource()
{
    return PicoLED::Test::makeFullRangeStopPaletteSource("FF0000", "00FF00");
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
    file << std::string(R"({
  "version": 1,
  "palettes": [
    {
      "id": "fallback",
      "displayName": "Fallback",
      "sortOrder": 10.0,
      "source": {
                "stops": ")") +
                PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF") + R"("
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

    bool boot() { return kernel.configure() && kernel.setup(); }

    [[nodiscard]] ControlResponseEnvelope dispatch(const std::string_view requestJson)
    {
        return SerialControlModule::handleJsonRequest(kernel, requestJson);
    }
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

[[nodiscard]] OutputReadModel parseOutputPayload(const ControlResponseEnvelope& response)
{
    JsonDocument document;
    const auto error = deserializeJson(document, response.payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<OutputReadModel>(document.as<JsonObjectConst>());
}

[[nodiscard]] SegmentDefinitionReadModel parseSegmentPayload(const ControlResponseEnvelope& response)
{
    JsonDocument document;
    const auto error = deserializeJson(document, response.payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<SegmentDefinitionReadModel>(document.as<JsonObjectConst>());
}

[[nodiscard]] SegmentRenderStateReadModel parseSegmentStatePayload(const ControlResponseEnvelope& response)
{
    JsonDocument document;
    const auto error = deserializeJson(document, response.payloadJson.c_str());
    TEST_ASSERT_FALSE(error);
    return PicoLED::fromJsonObject<SegmentRenderStateReadModel>(document.as<JsonObjectConst>());
}

RenderStateConfig makeRenderStateConfig()
{
    RenderStateConfig renderStateConfig;
    renderStateConfig.segments.push_back(SegmentRenderStateConfig{
        .segmentKey = "front",
        .renderMode = PicoLED::SegmentRenderMode::Off,
        .paletteSource = PicoLED::Test::makeFullRangeStopPaletteSource("000000", "FFFFFF"),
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
        EffectParameterOption{"steady", "Steady"},
        EffectParameterOption{"pulse", "Pulse"},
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

    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<AddOutputCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<RemoveOutputCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<AddSegmentDefinitionCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<RemoveSegmentDefinitionCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<UpsertSegmentStateCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<RemoveSegmentStateCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentRenderModeCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentPaletteCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentEffectStageCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<RemoveSegmentEffectStageCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentEffectStagesCommand>());
    TEST_ASSERT_TRUE(fixture.kernel.commands().hasHandler<SetSegmentDisplayCommand>());
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetOutputQuery, OutputReadModel>()));
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetSegmentDefinitionQuery, SegmentDefinitionReadModel>()));
    TEST_ASSERT_TRUE((fixture.kernel.queries().hasHandler<GetSegmentStateQuery, SegmentRenderStateReadModel>()));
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
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.output.add"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.output.remove"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.add"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.remove"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.state.upsert"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.state.remove"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.effect-stage.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.effect-stage.remove"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.effect-stages.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.render-mode.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.display.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "command.rendering.segment.palette.set"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "query.rendering.output"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "query.rendering.segment.definition"));
    TEST_ASSERT_NOT_NULL(findContract(*catalog.response, "query.rendering.segment.state"));
}

void test_rendering_control_commands_mutate_descriptor_and_render_state_and_queries_return_read_models()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());

    AddOutputCommand outputsCommand;
    outputsCommand.output = makeOutputsConfig().outputs[0];
    const CommandResult outputsResult = fixture.kernel.commands().execute(outputsCommand, serialCommandContext(701));

    TEST_ASSERT_TRUE(outputsResult.ok);
    TEST_ASSERT_TRUE(outputsResult.newStateVersion.has_value());

    AddOutputCommand lightOutputCommand;
    lightOutputCommand.output = makeOutputsConfig().outputs[1];
    const CommandResult lightOutputResult =
        fixture.kernel.commands().execute(lightOutputCommand, serialCommandContext(7011));
    TEST_ASSERT_TRUE(lightOutputResult.ok);

    AddSegmentDefinitionCommand segmentsCommand;
    segmentsCommand.segment = makeSegmentConfig().segments[0];
    const CommandResult segmentsResult = fixture.kernel.commands().execute(segmentsCommand, serialCommandContext(702));

    TEST_ASSERT_TRUE(segmentsResult.ok);
    TEST_ASSERT_TRUE(segmentsResult.newStateVersion.has_value());
    TEST_ASSERT_TRUE(*segmentsResult.newStateVersion > *outputsResult.newStateVersion);

    const CommandResult paletteResult = fixture.kernel.commands().execute(
        SetSegmentPaletteCommand{
            .segmentKey = "front",
            .paletteSource = makeUpdatedPaletteSource(),
            .paletteParameters = {RenderPaletteParameterConfig{.id = "stop_count", .value = int32_t{9}}}},
        serialCommandContext(705));
    TEST_ASSERT_TRUE(paletteResult.ok);

    SetSegmentEffectStageCommand effectCommand;
    effectCommand.segmentKey = "front";
    effectCommand.stageIndex = 0;
    effectCommand.effectStage.effectId = "blink";
    effectCommand.effectStage.parameters.push_back(RenderEffectParameterConfig{.id = "speed", .value = int32_t{9}});
    const CommandResult effectResult = fixture.kernel.commands().execute(effectCommand, serialCommandContext(706));
    TEST_ASSERT_TRUE(effectResult.ok);

    SetSegmentEffectStageCommand overlayCommand;
    overlayCommand.segmentKey = "front";
    overlayCommand.stageIndex = 1;
    overlayCommand.effectStage.effectId = "overlay.wave";
    overlayCommand.effectStage.parameters.push_back(RenderEffectParameterConfig{.id = "minimum_level", .value = 0.4f});
    const CommandResult overlayResult = fixture.kernel.commands().execute(overlayCommand, serialCommandContext(7061));
    TEST_ASSERT_TRUE(overlayResult.ok);

    const auto outputQuery = fixture.kernel.queries().execute<GetOutputQuery, OutputReadModel>(
        GetOutputQuery{.outputKey = "main"}, serialQueryContext(707));
    TEST_ASSERT_TRUE(outputQuery.ok);
    TEST_ASSERT_TRUE(outputQuery.response.has_value());
    TEST_ASSERT_EQUAL_STRING("main", std::string(outputConfigKey(outputQuery.response->output)).c_str());

    const auto segmentQuery = fixture.kernel.queries().execute<GetSegmentDefinitionQuery, SegmentDefinitionReadModel>(
        GetSegmentDefinitionQuery{.segmentKey = "front"}, serialQueryContext(708));
    TEST_ASSERT_TRUE(segmentQuery.ok);
    TEST_ASSERT_TRUE(segmentQuery.response.has_value());
    TEST_ASSERT_EQUAL_STRING("front", segmentQuery.response->segment.key.c_str());

    const auto segmentStateQuery = fixture.kernel.queries().execute<GetSegmentStateQuery, SegmentRenderStateReadModel>(
        GetSegmentStateQuery{.segmentKey = "front"}, serialQueryContext(709));
    TEST_ASSERT_TRUE(segmentStateQuery.ok);
    TEST_ASSERT_TRUE(segmentStateQuery.response.has_value());
    TEST_ASSERT_EQUAL_STRING("effect", PicoLED::toString(segmentStateQuery.response->segment.renderMode).data());
    TEST_ASSERT_TRUE(segmentStateQuery.response->segment.paletteSource == makeUpdatedPaletteSource());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(segmentStateQuery.response->segment.paletteParameters.size()));
    TEST_ASSERT_EQUAL_STRING("stop_count", segmentStateQuery.response->segment.paletteParameters[0].id.c_str());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(segmentStateQuery.response->segment.effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("blink", segmentStateQuery.response->segment.effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(segmentStateQuery.response->segment.effectStages[0].parameters.size()));
    TEST_ASSERT_EQUAL_STRING("speed", segmentStateQuery.response->segment.effectStages[0].parameters[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("overlay.wave", segmentStateQuery.response->segment.effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(segmentStateQuery.response->segment.effectStages[1].parameters.size()));

    const OutputsConfig persistedOutputs =
        PicoLED::RenderingManagerSerialization::readOutputsConfigDocument(fixture.configurationManager);
    const SegmentConfig persistedSegments =
        PicoLED::RenderingManagerSerialization::readSegmentConfigDocument(fixture.configurationManager);
    const RenderStateConfig persistedRenderState =
        PicoLED::RenderingManagerSerialization::readRenderStateConfigDocument(fixture.configurationManager);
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

    const ControlResponseEnvelope outputsCommandResponse = fixture.dispatch(
        R"json({"kind":"command","id":"command.rendering.output.add","correlationId":801,"payload":{"output":{"id":"main","len":16,"pin":2}}})json");
    TEST_ASSERT_TRUE(outputsCommandResponse.ok);
    TEST_ASSERT_TRUE(outputsCommandResponse.stateVersion.has_value());

    const ControlResponseEnvelope lightOutputCommandResponse = fixture.dispatch(
        R"json({"kind":"command","id":"command.rendering.output.add","correlationId":8011,"payload":{"output":{"kd":1,"id":"accent","drv":"pwm","chan":{"r":3}}}})json");
    TEST_ASSERT_TRUE(lightOutputCommandResponse.ok);

    const ControlResponseEnvelope outputsQueryResponse = fixture.dispatch(
        R"json({"kind":"query","id":"query.rendering.output","correlationId":802,"payload":{"outputKey":"main"}})json");
    TEST_ASSERT_TRUE(outputsQueryResponse.ok);
    const OutputReadModel outputModel = parseOutputPayload(outputsQueryResponse);
    TEST_ASSERT_EQUAL_STRING("main", std::string(outputConfigKey(outputModel.output)).c_str());

    const ControlResponseEnvelope segmentsCommandResponse = fixture.dispatch(
        R"json({"kind":"command","id":"command.rendering.segment.add","correlationId":803,"payload":{"segment":{"ttl":"Front","id":"front","runs":[{"out":"main","ps":1,"pl":6}]}}})json");
    TEST_ASSERT_TRUE(segmentsCommandResponse.ok);
    TEST_ASSERT_TRUE(segmentsCommandResponse.stateVersion.has_value());

    const ControlResponseEnvelope segmentsQueryResponse = fixture.dispatch(
        R"json({"kind":"query","id":"query.rendering.segment.definition","correlationId":804,"payload":{"segmentKey":"front"}})json");
    TEST_ASSERT_TRUE(segmentsQueryResponse.ok);
    const SegmentDefinitionReadModel segmentModel = parseSegmentPayload(segmentsQueryResponse);
    TEST_ASSERT_EQUAL_STRING("front", segmentModel.segment.key.c_str());

    const ControlResponseEnvelope effectCommandResponse = fixture.dispatch(
        R"json({"kind":"command","id":"command.rendering.segment.effect-stage.set","correlationId":807,"payload":{"segmentKey":"front","stageIndex":0,"effectStage":{"eid":"blink","prm":[{"id":"speed","val":11}]}}})json");
    TEST_ASSERT_TRUE(effectCommandResponse.ok);

    const ControlResponseEnvelope overlayCommandResponse = fixture.dispatch(
        R"json({"kind":"command","id":"command.rendering.segment.effect-stage.set","correlationId":8071,"payload":{"segmentKey":"front","stageIndex":1,"effectStage":{"eid":"overlay.wave","prm":[{"id":"minimum_level","val":0.4}]}}})json");
    TEST_ASSERT_TRUE(overlayCommandResponse.ok);

    const ControlResponseEnvelope renderStateQueryResponse = fixture.dispatch(
        R"json({"kind":"query","id":"query.rendering.segment.state","correlationId":808,"payload":{"segmentKey":"front"}})json");
    TEST_ASSERT_TRUE(renderStateQueryResponse.ok);
    const SegmentRenderStateReadModel renderStateModel = parseSegmentStatePayload(renderStateQueryResponse);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PicoLED::SegmentRenderMode::Effect),
                            static_cast<uint8_t>(renderStateModel.segment.renderMode));
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(renderStateModel.segment.effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("blink", renderStateModel.segment.effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderStateModel.segment.effectStages[0].parameters.size()));
    TEST_ASSERT_EQUAL_STRING("overlay.wave", renderStateModel.segment.effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderStateModel.segment.effectStages[1].parameters.size()));
}

void test_rendering_control_validates_known_effect_assignments_through_command_path()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());
    TEST_ASSERT_TRUE(fixture.kernel.effects().registerEffect(makeValidatedEffectRegistration()));
    TEST_ASSERT_TRUE(fixture.kernel.effects().registerEffect(
        makeValidatedEffectRegistration("effects.test.validated.filter", PicoLED::Render::EffectStageKind::Filter)));

    AddOutputCommand outputsCommand;
    outputsCommand.output = makeOutputsConfig().outputs[0];
    TEST_ASSERT_TRUE(fixture.kernel.commands().execute(outputsCommand, serialCommandContext(900)).ok);

    AddOutputCommand lightOutputCommand;
    lightOutputCommand.output = makeOutputsConfig().outputs[1];
    TEST_ASSERT_TRUE(fixture.kernel.commands().execute(lightOutputCommand, serialCommandContext(9001)).ok);

    AddSegmentDefinitionCommand segmentsCommand;
    segmentsCommand.segment = makeSegmentConfig().segments[0];
    TEST_ASSERT_TRUE(fixture.kernel.commands().execute(segmentsCommand, serialCommandContext(901)).ok);

    SetSegmentEffectStageCommand validCommand;
    validCommand.segmentKey = "front";
    validCommand.stageIndex = 0;
    validCommand.effectStage.effectId = "effects.test.validated";
    validCommand.effectStage.parameters.push_back(RenderEffectParameterConfig{.id = "speed", .value = int32_t{8}});

    const CommandResult validResult = fixture.kernel.commands().execute(validCommand, serialCommandContext(902));
    TEST_ASSERT_TRUE(validResult.ok);

    SetSegmentEffectStageCommand validOverlayCommand;
    validOverlayCommand.segmentKey = "front";
    validOverlayCommand.stageIndex = 1;
    validOverlayCommand.effectStage.effectId = "effects.test.validated.filter";
    validOverlayCommand.effectStage.parameters.push_back(
        RenderEffectParameterConfig{.id = "speed", .value = int32_t{8}});

    const CommandResult validOverlayResult =
        fixture.kernel.commands().execute(validOverlayCommand, serialCommandContext(9021));
    TEST_ASSERT_TRUE(validOverlayResult.ok);

    const auto renderStateQuery = fixture.kernel.queries().execute<GetSegmentStateQuery, SegmentRenderStateReadModel>(
        GetSegmentStateQuery{.segmentKey = "front"}, serialQueryContext(903));
    TEST_ASSERT_TRUE(renderStateQuery.ok);
    TEST_ASSERT_TRUE(renderStateQuery.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(renderStateQuery.response->segment.effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("effects.test.validated",
                             renderStateQuery.response->segment.effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        3, static_cast<uint32_t>(renderStateQuery.response->segment.effectStages[0].parameters.size()));
    TEST_ASSERT_EQUAL_STRING(
        "steady",
        std::get<std::string>(renderStateQuery.response->segment.effectStages[0].parameters[1].value).c_str());
    TEST_ASSERT_EQUAL_STRING(
        "#3366FF",
        std::get<std::string>(renderStateQuery.response->segment.effectStages[0].parameters[2].value).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.test.validated.filter",
                             renderStateQuery.response->segment.effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        3, static_cast<uint32_t>(renderStateQuery.response->segment.effectStages[1].parameters.size()));

    SetSegmentEffectStageCommand invalidCommand;
    invalidCommand.segmentKey = "front";
    invalidCommand.stageIndex = 0;
    invalidCommand.effectStage.effectId = "effects.test.validated";
    invalidCommand.effectStage.parameters.push_back(RenderEffectParameterConfig{.id = "speed", .value = int32_t{99}});

    const CommandResult invalidResult = fixture.kernel.commands().execute(invalidCommand, serialCommandContext(904));
    TEST_ASSERT_FALSE(invalidResult.ok);
    TEST_ASSERT_EQUAL_STRING("SEGMENT_EFFECT_STAGE_SET_FAILED", invalidResult.code.c_str());

    SetSegmentEffectStageCommand invalidColorCommand;
    invalidColorCommand.segmentKey = "front";
    invalidColorCommand.stageIndex = 0;
    invalidColorCommand.effectStage.effectId = "effects.test.validated";
    invalidColorCommand.effectStage.parameters.push_back(
        RenderEffectParameterConfig{.id = "accentColor", .value = std::string{"blue"}});

    const CommandResult invalidColorResult =
        fixture.kernel.commands().execute(invalidColorCommand, serialCommandContext(905));
    TEST_ASSERT_FALSE(invalidColorResult.ok);
    TEST_ASSERT_EQUAL_STRING("SEGMENT_EFFECT_STAGE_SET_FAILED", invalidColorResult.code.c_str());

    SetSegmentEffectStageCommand invalidOverlayCommand;
    invalidOverlayCommand.segmentKey = "front";
    invalidOverlayCommand.stageIndex = 1;
    invalidOverlayCommand.effectStage.effectId = "effects.test.validated.filter";
    invalidOverlayCommand.effectStage.parameters.push_back(
        RenderEffectParameterConfig{.id = "speed", .value = int32_t{99}});

    const CommandResult invalidOverlayResult =
        fixture.kernel.commands().execute(invalidOverlayCommand, serialCommandContext(906));
    TEST_ASSERT_FALSE(invalidOverlayResult.ok);
    TEST_ASSERT_EQUAL_STRING("SEGMENT_EFFECT_STAGE_SET_FAILED", invalidOverlayResult.code.c_str());
}

void test_rendering_control_bulk_effect_stage_command_preserves_stage_order()
{
    KernelFixture fixture;
    writeDefaultPalettes(fixture.filesystemFixture);

    TEST_ASSERT_TRUE(fixture.boot());
    TEST_ASSERT_TRUE(fixture.kernel.effects().registerEffect(makeValidatedEffectRegistration()));
    TEST_ASSERT_TRUE(fixture.kernel.effects().registerEffect(
        makeValidatedEffectRegistration("effects.test.validated.filter", PicoLED::Render::EffectStageKind::Filter)));

    AddOutputCommand outputsCommand;
    outputsCommand.output = makeOutputsConfig().outputs[0];
    TEST_ASSERT_TRUE(fixture.kernel.commands().execute(outputsCommand, serialCommandContext(950)).ok);

    AddSegmentDefinitionCommand segmentsCommand;
    segmentsCommand.segment = makeSegmentConfig().segments[0];
    TEST_ASSERT_TRUE(fixture.kernel.commands().execute(segmentsCommand, serialCommandContext(951)).ok);

    SetSegmentEffectStagesCommand command;
    command.segmentKey = "front";
    command.effectStages = {
        RenderEffectStageConfig{
            .effectId = "effects.test.validated",
            .parameters = {RenderEffectParameterConfig{.id = "speed", .value = int32_t{8}}},
            .enabled = true,
        },
        RenderEffectStageConfig{
            .effectId = "effects.test.validated.filter",
            .parameters = {RenderEffectParameterConfig{.id = "mode", .value = std::string{"pulse"}}},
            .enabled = true,
        },
    };

    const CommandResult result = fixture.kernel.commands().execute(command, serialCommandContext(953));
    TEST_ASSERT_TRUE(result.ok);

    const auto renderStateQuery = fixture.kernel.queries().execute<GetSegmentStateQuery, SegmentRenderStateReadModel>(
        GetSegmentStateQuery{.segmentKey = "front"}, serialQueryContext(954));
    TEST_ASSERT_TRUE(renderStateQuery.ok);
    TEST_ASSERT_TRUE(renderStateQuery.response.has_value());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(renderStateQuery.response->segment.effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("effects.test.validated",
                             renderStateQuery.response->segment.effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.test.validated.filter",
                             renderStateQuery.response->segment.effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_STRING(
        "pulse", std::get<std::string>(renderStateQuery.response->segment.effectStages[1].parameters[1].value).c_str());
}

void test_set_segment_display_command_decodes_encoded_color_string()
{
    JsonDocument document;
    const auto error = deserializeJson(document, R"json({"segmentKey":"front","colors":"gbr8:ESIz"})json");
    TEST_ASSERT_FALSE(error);

    const JsonObjectConst json = document.as<JsonObjectConst>();
    const PicoLED::JsonValidationResult validation = SetSegmentDisplayCommand::validateJsonObject(json);
    TEST_ASSERT_TRUE(validation.ok);

    const SetSegmentDisplayCommand command = SetSegmentDisplayCommand::fromJsonObject(json);
    TEST_ASSERT_EQUAL_STRING("front", command.segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(command.colors.size()));
    TEST_ASSERT_EQUAL_UINT16(0x3333, command.colors[0]['R']);
    TEST_ASSERT_EQUAL_UINT16(0x1111, command.colors[0]['G']);
    TEST_ASSERT_EQUAL_UINT16(0x2222, command.colors[0]['B']);
    TEST_ASSERT_EQUAL_UINT16(0x0000, command.colors[0]['C']);
    TEST_ASSERT_EQUAL_UINT16(0x0000, command.colors[0]['W']);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_rendering_control_contract_handlers_are_registered_during_kernel_setup);
    RUN_TEST(test_rendering_control_contracts_are_published_through_shared_control_catalog);
    RUN_TEST(test_rendering_control_commands_mutate_descriptor_and_render_state_and_queries_return_read_models);
    RUN_TEST(test_rendering_control_serial_adapter_dispatches_descriptor_and_render_state_requests);
    RUN_TEST(test_rendering_control_validates_known_effect_assignments_through_command_path);
    RUN_TEST(test_rendering_control_bulk_effect_stage_command_preserves_stage_order);
    RUN_TEST(test_set_segment_display_command_decodes_encoded_color_string);
    return UNITY_END();
}
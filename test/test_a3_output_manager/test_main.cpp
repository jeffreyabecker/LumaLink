#include <unity.h>

#include <ArduinoJson.h>

#include <algorithm>
#include <variant>

#include "config/RenderingConfigs.h"
#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/RenderingManager.h"
#include "control/contracts/rendering/RenderingJsonCodecs.h"

using PicoLED::ConfigurationManager;
using PicoLED::ConfiguredRenderSegmentState;
using PicoLED::EffectManager;
using PicoLED::LightOutputConfig;
using PicoLED::OutputConfig;
using PicoLED::OutputKind;
using PicoLED::OutputsConfig;
using PicoLED::RenderChangeClass;
using PicoLED::RenderEffectParameterDto;
using PicoLED::RenderingManager;
using PicoLED::RenderStateChange;
using PicoLED::RenderStateConfig;
using PicoLED::SegmentConfig;
using PicoLED::SegmentDefinitionConfig;
using PicoLED::SegmentRenderMode;
using PicoLED::SegmentRenderStateConfig;
using PicoLED::SegmentRunConfig;
using PicoLED::StripOutputConfig;
using PicoLED::Render::BaseEffect;
using PicoLED::Render::EffectParameterDescriptor;
using PicoLED::Render::EffectParameterOption;
using PicoLED::Render::EffectParameterValueType;
using PicoLED::Render::EffectRegistration;
using PicoLED::Test::HostFsFixture;

namespace
{

class TestAssignmentEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x54414F4Du;

    explicit TestAssignmentEffect(const uint32_t defaultFrameDelayMs = 17) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

  protected:
    uint32_t renderEffect(PicoLED::PixelView&, PicoLED::RuntimePaletteInterface&, uint32_t) override
    {
        return defaultFrameDelayMs();
    }
};

ConfiguredRenderSegmentState makeSegment(const char* key, const char* paletteId, const char* effectId = "")
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = key;
    segment.paletteSource =
        std::string_view(paletteId).empty()
            ? std::string{}
            : std::string(std::string_view(paletteId) == "aurora" ? "0,000033|255,00FFCC" : "0,000000|255,FFFFFF");
    if (*effectId != '\0')
    {
        segment.effectStages.push_back(PicoLED::makeConfiguredRenderEffectStage(effectId));
    }
    return segment;
}

RenderEffectParameterDto makeIntegerParameter(const char* id, const int32_t value)
{
    return RenderEffectParameterDto{.id = id, .value = value};
}

RenderEffectParameterDto makeFloatParameter(const char* id, const float value)
{
    return RenderEffectParameterDto{.id = id, .value = value};
}

OutputsConfig makeOutputsConfig()
{
    OutputsConfig outputsConfig;

    StripOutputConfig strip;
    strip.key = "main";
    strip.length = 12;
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
        .physicalStart = 2,
        .physicalLength = 6,
    });

    segmentConfig.segments.push_back(std::move(segment));
    return segmentConfig;
}

PicoLED::ConfiguredRenderEffectStage makeEffectStage(std::string effectId,
                                                     std::vector<RenderEffectParameterDto> parameters = {})
{
    return PicoLED::makeConfiguredRenderEffectStage(std::move(effectId), std::move(parameters));
}

void addOutputs(RenderingManager& renderingManager, const OutputsConfig& outputsConfig)
{
    for (const OutputConfig& outputConfig : outputsConfig.outputs)
    {
        TEST_ASSERT_TRUE(renderingManager.addOutput(outputConfig));
    }
}

void addSegmentDefinitions(RenderingManager& renderingManager, const SegmentConfig& segmentConfig)
{
    for (const SegmentDefinitionConfig& segment : segmentConfig.segments)
    {
        TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(segment));
    }
}

} // namespace

EffectRegistration
makeRegisteredEffect(const char* effectId = "effects.test.validated",
                     PicoLED::Render::EffectStageKind stageKind = PicoLED::Render::EffectStageKind::Source)
{
    EffectRegistration registration;
    registration.id = effectId;
    registration.displayName = "Validated";
    registration.sourceModule = "effects.test";
    registration.description = "Validated assignment test effect";
    registration.stageKind = stageKind;

    EffectParameterDescriptor speed;
    speed.id = "speed";
    speed.displayName = "Speed";
    speed.icon = "gauge";
    speed.valueType = EffectParameterValueType::Integer;
    speed.initialValue = int32_t{4};
    speed.minValue = int32_t{1};
    speed.maxValue = int32_t{10};

    EffectParameterDescriptor mode;
    mode.id = "mode";
    mode.displayName = "Mode";
    mode.icon = "switches";
    mode.valueType = EffectParameterValueType::Enum;
    mode.initialValue = std::string{"steady"};
    mode.options = {
        EffectParameterOption{.id = "steady", .displayName = "Steady"},
        EffectParameterOption{.id = "pulse", .displayName = "Pulse"},
    };

    registration.parameters.push_back(std::move(speed));
    registration.parameters.push_back(std::move(mode));
    registration.factory = []() -> PicoLED::Render::BaseEffectPtr { return std::make_unique<TestAssignmentEffect>(); };
    return registration;
}

void setUp()
{
}

void tearDown()
{
}

void test_rendering_manager_requires_configuration_manager_ready_before_begin()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_FALSE(renderingManager.begin());
    TEST_ASSERT_FALSE(renderingManager.ready());
    TEST_ASSERT_FALSE(renderingManager.upsertSegment(makeSegment("main", "aurora")));
}

void test_rendering_manager_upsert_segment_versions_state()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeSegment("main", "aurora")));

    const RenderStateConfig persistedRenderState =
        PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
            configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments.size()));
    TEST_ASSERT_EQUAL_STRING("main", persistedRenderState.segments[0].segmentKey.c_str());
    TEST_ASSERT_TRUE(persistedRenderState.segments[0].paletteSource == makeSegment("main", "aurora").paletteSource);
}

void test_rendering_manager_updates_segment_properties_through_public_accessors()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeSegment("main", "aurora", "spark")));
    TEST_ASSERT_TRUE(renderingManager.setSegmentRenderMode("main", SegmentRenderMode::Off));
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("main", makeSegment("main", "fallback").paletteSource));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage("main", 0U, makeEffectStage("solid")));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage(
        "main", 1U, makeEffectStage("overlay.wave", {makeFloatParameter("minimum_level", 0.25f)})));

    const RenderStateConfig persistedRenderState =
        PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
            configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::Off),
                            static_cast<uint8_t>(persistedRenderState.segments[0].renderMode));
    TEST_ASSERT_TRUE(persistedRenderState.segments[0].paletteSource == makeSegment("main", "fallback").paletteSource);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(persistedRenderState.segments[0].effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("solid", persistedRenderState.segments[0].effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_STRING("overlay.wave", persistedRenderState.segments[0].effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1,
                             static_cast<uint32_t>(persistedRenderState.segments[0].effectStages[1].parameters.size()));
}

void test_rendering_manager_tracks_topology_generations_and_segment_removal()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeOutputsConfig());
    addSegmentDefinitions(renderingManager, makeSegmentConfig());

    TEST_ASSERT_TRUE(renderingManager.removeSegmentDefinition("front"));

    const SegmentConfig persistedSegments = PicoLED::RenderingManagerSerialization::readConfigDocument<SegmentConfig>(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::SegmentDocumentKey);
    const RenderStateConfig persistedRenderState =
        PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
            configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    TEST_ASSERT_TRUE(persistedSegments.segments.empty());
    TEST_ASSERT_TRUE(persistedRenderState.segments.empty());
}

void test_rendering_manager_owns_and_persists_descriptor_configurations()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    OutputsConfig outputsConfig = makeOutputsConfig();
    SegmentConfig segmentConfig = makeSegmentConfig();

    addOutputs(renderingManager, outputsConfig);
    addSegmentDefinitions(renderingManager, segmentConfig);

    const OutputsConfig persistedOutputs = PicoLED::RenderingManagerSerialization::readConfigDocument<OutputsConfig>(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::OutputsDocumentKey);
    const SegmentConfig persistedSegments = PicoLED::RenderingManagerSerialization::readConfigDocument<SegmentConfig>(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::SegmentDocumentKey);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(persistedOutputs.outputs.size()));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedSegments.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", persistedSegments.segments[0].key.c_str());
}

void test_rendering_manager_persists_segment_render_state_separately_from_topology()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeOutputsConfig());
    addSegmentDefinitions(renderingManager, makeSegmentConfig());
    TEST_ASSERT_TRUE(renderingManager.setSegmentRenderMode("front", SegmentRenderMode::Off));
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("front", makeSegment("front", "aurora").paletteSource));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage(
        "front", 0U, makeEffectStage("solid", {makeIntegerParameter("speed", 7)})));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage(
        "front", 1U, makeEffectStage("overlay.wave", {makeFloatParameter("minimum_level", 0.5f)})));

    const RenderStateConfig persistedRenderState =
        PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
            configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    const SegmentConfig persistedSegments = PicoLED::RenderingManagerSerialization::readConfigDocument<SegmentConfig>(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::SegmentDocumentKey);

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", persistedRenderState.segments[0].segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::Off),
                            static_cast<uint8_t>(persistedRenderState.segments[0].renderMode));
    TEST_ASSERT_TRUE(persistedRenderState.segments[0].paletteSource == makeSegment("front", "aurora").paletteSource);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(persistedRenderState.segments[0].effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("solid", persistedRenderState.segments[0].effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1,
                             static_cast<uint32_t>(persistedRenderState.segments[0].effectStages[0].parameters.size()));
    TEST_ASSERT_EQUAL_STRING("overlay.wave", persistedRenderState.segments[0].effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1,
                             static_cast<uint32_t>(persistedRenderState.segments[0].effectStages[1].parameters.size()));
    TEST_ASSERT_EQUAL_STRING("front", persistedSegments.segments[0].key.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedSegments.segments[0].runs.size()));
}

void test_rendering_manager_restores_and_syncs_segment_render_state_to_topology_keys()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");

    TEST_ASSERT_TRUE(configurationManager.begin());

    SegmentConfig segmentConfig = makeSegmentConfig();
    TEST_ASSERT_TRUE(PicoLED::RenderingManagerSerialization::writeConfigDocument(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::OutputsDocumentKey, makeOutputsConfig()));
    TEST_ASSERT_TRUE(PicoLED::RenderingManagerSerialization::writeConfigDocument(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::SegmentDocumentKey, segmentConfig));

    RenderStateConfig renderStateConfig;
    renderStateConfig.segments.push_back(SegmentRenderStateConfig{
        .segmentKey = "front",
        .renderMode = SegmentRenderMode::Off,
        .paletteSource = makeSegment("front", "aurora").paletteSource,
        .effectStages =
            {
                PicoLED::RenderEffectStageConfig{
                    .effectId = "solid",
                    .parameters = {PicoLED::RenderEffectParameterConfig{.id = "speed", .value = int32_t{7}}},
                    .enabled = true},
                PicoLED::RenderEffectStageConfig{
                    .effectId = "overlay.wave",
                    .parameters = {PicoLED::RenderEffectParameterConfig{.id = "minimum_level", .value = 0.5f}},
                    .enabled = true},
            },
    });
    renderStateConfig.segments.push_back(SegmentRenderStateConfig{
        .segmentKey = "orphan",
        .renderMode = SegmentRenderMode::Effect,
        .paletteSource = makeSegment("orphan", "fallback").paletteSource,
        .effectStages = {PicoLED::RenderEffectStageConfig{.effectId = "spark", .parameters = {}, .enabled = true}},
    });
    TEST_ASSERT_TRUE(PicoLED::RenderingManagerSerialization::writeConfigDocument(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey,
        renderStateConfig));

    RenderingManager renderingManager(configurationManager);
    TEST_ASSERT_TRUE(renderingManager.begin());

    RenderStateConfig normalizedRenderState =
        PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
            configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(normalizedRenderState.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", normalizedRenderState.segments[0].segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::Off),
                            static_cast<uint8_t>(normalizedRenderState.segments[0].renderMode));
    TEST_ASSERT_TRUE(normalizedRenderState.segments[0].paletteSource == makeSegment("front", "aurora").paletteSource);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(normalizedRenderState.segments[0].effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("solid", normalizedRenderState.segments[0].effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(normalizedRenderState.segments[0].effectStages[0].parameters.size()));
    TEST_ASSERT_EQUAL_STRING("overlay.wave", normalizedRenderState.segments[0].effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(
        1, static_cast<uint32_t>(normalizedRenderState.segments[0].effectStages[1].parameters.size()));

    SegmentConfig expandedConfig = segmentConfig;
    expandedConfig.segments.push_back(SegmentDefinitionConfig{
        .title = "Back",
        .key = "back",
        .runs = {SegmentRunConfig{.outputKey = "main", .physicalStart = 8, .physicalLength = 2}},
    });
    TEST_ASSERT_TRUE(renderingManager.addSegmentDefinition(expandedConfig.segments.back()));

    normalizedRenderState = PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(normalizedRenderState.segments.size()));
    const auto frontIterator =
        std::find_if(normalizedRenderState.segments.begin(), normalizedRenderState.segments.end(),
                     [](const SegmentRenderStateConfig& segment) { return segment.segmentKey == "front"; });
    const auto backIterator =
        std::find_if(normalizedRenderState.segments.begin(), normalizedRenderState.segments.end(),
                     [](const SegmentRenderStateConfig& segment) { return segment.segmentKey == "back"; });
    TEST_ASSERT_TRUE(frontIterator != normalizedRenderState.segments.end());
    TEST_ASSERT_TRUE(backIterator != normalizedRenderState.segments.end());
    TEST_ASSERT_TRUE(frontIterator->paletteSource == makeSegment("front", "aurora").paletteSource);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::Effect),
                            static_cast<uint8_t>(backIterator->renderMode));
    TEST_ASSERT_TRUE(backIterator->effectStages.empty());
}

void test_rendering_manager_rejects_segment_definitions_for_unknown_outputs()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    TEST_ASSERT_FALSE(renderingManager.addSegmentDefinition(makeSegmentConfig().segments.front()));
    const SegmentConfig persistedSegments = PicoLED::RenderingManagerSerialization::readConfigDocument<SegmentConfig>(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::SegmentDocumentKey);
    TEST_ASSERT_TRUE(persistedSegments.segments.empty());
}

void test_rendering_manager_deleting_output_prunes_mapped_segments_and_render_state()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    addOutputs(renderingManager, makeOutputsConfig());
    addSegmentDefinitions(renderingManager, makeSegmentConfig());
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("front", makeSegment("front", "aurora").paletteSource));

    TEST_ASSERT_TRUE(renderingManager.removeOutput("main"));

    const SegmentConfig persistedSegments = PicoLED::RenderingManagerSerialization::readConfigDocument<SegmentConfig>(
        configurationManager, PicoLED::RenderingManagerSerialization::Detail::SegmentDocumentKey);
    const RenderStateConfig persistedRenderState =
        PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
            configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    TEST_ASSERT_TRUE(persistedSegments.segments.empty());
    TEST_ASSERT_TRUE(persistedRenderState.segments.empty());
}

void test_rendering_manager_validates_known_effect_assignments_and_applies_defaults()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    renderingManager.bindEffectManager(effectManager);
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeRegisteredEffect()));
    TEST_ASSERT_TRUE(effectManager.registerEffect(
        makeRegisteredEffect("effects.test.overlay", PicoLED::Render::EffectStageKind::Filter)));
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeSegment("main", "aurora")));

    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage(
        "main", 0U, makeEffectStage("effects.test.validated", {makeIntegerParameter("speed", 7)})));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage(
        "main", 1U, makeEffectStage("effects.test.overlay", {makeIntegerParameter("speed", 6)})));

    const RenderStateConfig persistedRenderState =
        PicoLED::RenderingManagerSerialization::readConfigDocument<RenderStateConfig>(
            configurationManager, PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    const auto baseSpeedParameter =
        std::find_if(persistedRenderState.segments[0].effectStages[0].parameters.begin(),
                     persistedRenderState.segments[0].effectStages[0].parameters.end(),
                     [](const PicoLED::RenderEffectParameterConfig& parameter) { return parameter.id == "speed"; });
    const auto baseModeParameter =
        std::find_if(persistedRenderState.segments[0].effectStages[0].parameters.begin(),
                     persistedRenderState.segments[0].effectStages[0].parameters.end(),
                     [](const PicoLED::RenderEffectParameterConfig& parameter) { return parameter.id == "mode"; });
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments.size()));
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(persistedRenderState.segments[0].effectStages.size()));
    TEST_ASSERT_EQUAL_STRING("effects.test.validated",
                             persistedRenderState.segments[0].effectStages[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(2,
                             static_cast<uint32_t>(persistedRenderState.segments[0].effectStages[0].parameters.size()));
    TEST_ASSERT_TRUE(baseSpeedParameter != persistedRenderState.segments[0].effectStages[0].parameters.end());
    TEST_ASSERT_TRUE(baseModeParameter != persistedRenderState.segments[0].effectStages[0].parameters.end());
    TEST_ASSERT_TRUE(std::holds_alternative<int32_t>(baseSpeedParameter->value));
    TEST_ASSERT_EQUAL_INT32(7, std::get<int32_t>(baseSpeedParameter->value));
    TEST_ASSERT_TRUE(std::holds_alternative<std::string>(baseModeParameter->value));
    TEST_ASSERT_EQUAL_STRING("steady", std::get<std::string>(baseModeParameter->value).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.test.overlay", persistedRenderState.segments[0].effectStages[1].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(2,
                             static_cast<uint32_t>(persistedRenderState.segments[0].effectStages[1].parameters.size()));

    TEST_ASSERT_FALSE(renderingManager.setSegmentEffectStage(
        "main", 0U, makeEffectStage("effects.test.validated", {makeIntegerParameter("speed", 99)})));
    TEST_ASSERT_FALSE(renderingManager.setSegmentEffectStage(
        "main", 0U,
        makeEffectStage("effects.test.validated", {RenderEffectParameterDto{.id = "unknown", .value = int32_t{1}}})));
    TEST_ASSERT_FALSE(renderingManager.setSegmentEffectStage(
        "main", 1U, makeEffectStage("effects.test.overlay", {makeIntegerParameter("speed", 99)})));
}

void test_rendering_manager_persists_render_parameter_values_without_type_metadata()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeSegment("main", "aurora")));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffectStage(
        "main", 0U,
        makeEffectStage("solid", {makeIntegerParameter("speed", 7), makeFloatParameter("minimum_level", 0.5f)})));

    const PicoLED::ConfigDocument persistedDocument =
        configurationManager.readDocument(PicoLED::RenderingManagerSerialization::Detail::RenderStateDocumentKey);
    TEST_ASSERT_TRUE(persistedDocument.exists);
    TEST_ASSERT_FALSE(persistedDocument.content.empty());

    JsonDocument document;
    const DeserializationError parseError =
        deserializeMsgPack(document, persistedDocument.content.data(), persistedDocument.content.size());
    TEST_ASSERT_FALSE(parseError);

    JsonArrayConst segmentsJson = document["segs"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(segmentsJson.size()));

    JsonArrayConst stagesJson = segmentsJson[0]["stg"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(stagesJson.size()));

    JsonArrayConst parametersJson = stagesJson[0]["prm"].as<JsonArrayConst>();
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(parametersJson.size()));
    TEST_ASSERT_EQUAL_INT32(7, static_cast<int32_t>(parametersJson[0]["val"] | 0));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, static_cast<float>(parametersJson[1]["val"] | 0.0f));
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_rendering_manager_requires_configuration_manager_ready_before_begin);
    RUN_TEST(test_rendering_manager_upsert_segment_versions_state);
    RUN_TEST(test_rendering_manager_updates_segment_properties_through_public_accessors);
    RUN_TEST(test_rendering_manager_tracks_topology_generations_and_segment_removal);
    RUN_TEST(test_rendering_manager_owns_and_persists_descriptor_configurations);
    RUN_TEST(test_rendering_manager_persists_segment_render_state_separately_from_topology);
    RUN_TEST(test_rendering_manager_restores_and_syncs_segment_render_state_to_topology_keys);
    RUN_TEST(test_rendering_manager_rejects_segment_definitions_for_unknown_outputs);
    RUN_TEST(test_rendering_manager_deleting_output_prunes_mapped_segments_and_render_state);
    RUN_TEST(test_rendering_manager_validates_known_effect_assignments_and_applies_defaults);
    RUN_TEST(test_rendering_manager_persists_render_parameter_values_without_type_metadata);
    return UNITY_END();
}
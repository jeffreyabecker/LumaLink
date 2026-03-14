#include <unity.h>

#include <algorithm>
#include <variant>

#include "config/OutputsConfig.h"
#include "config/RenderStateConfig.h"
#include "config/SegmentConfig.h"
#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"
#include "kernel/RenderingManager.h"

using PicoLED::ConfigurationManager;
using PicoLED::ConfiguredRenderSegmentState;
using PicoLED::EffectManager;
using PicoLED::LightOutputConfig;
using PicoLED::OutputConfig;
using PicoLED::OutputKind;
using PicoLED::OutputsConfig;
using PicoLED::PaletteSourceConfig;
using PicoLED::PaletteSourceKind;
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
    explicit TestAssignmentEffect(const uint32_t defaultFrameDelayMs = 17) : BaseEffect(defaultFrameDelayMs) {}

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
    segment.paletteSource = std::string_view(paletteId).empty() ? PaletteSourceConfig{} : [&paletteId]()
    {
        PaletteSourceConfig source;
        source.kind = PaletteSourceKind::Stops;
        source.hasStopsField = true;
        source.stops = std::string_view(paletteId) == "aurora" ? "0,000033|255,00FFCC" : "0,000000|255,FFFFFF";
        return source;
    }();
    segment.effectAssignment.requestedEffectId = effectId;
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
    light.channelPins.r = 3;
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

} // namespace

EffectRegistration makeRegisteredEffect()
{
    EffectRegistration registration;
    registration.id = "effects.test.validated";
    registration.displayName = "Validated";
    registration.sourceModule = "effects.test";
    registration.description = "Validated assignment test effect";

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

    const PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(1, snapshot.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderStateChange::SegmentAdded),
                            static_cast<uint8_t>(snapshot.lastCommittedChangeMask));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderChangeClass::Intrusive),
                            static_cast<uint8_t>(snapshot.lastCommittedChangeClass));
    TEST_ASSERT_EQUAL_STRING("main", snapshot.segments[0].segmentKey.c_str());
    TEST_ASSERT_TRUE(snapshot.segments[0].paletteSource == makeSegment("main", "aurora").paletteSource);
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
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffect("main", "solid"));
    TEST_ASSERT_TRUE(
        renderingManager.setSegmentOverlay("main", "overlay.wave", {makeFloatParameter("minimum_level", 0.25f)}));

    const PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(5, snapshot.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::Off),
                            static_cast<uint8_t>(snapshot.segments[0].renderMode));
    TEST_ASSERT_TRUE(snapshot.segments[0].paletteSource == makeSegment("main", "fallback").paletteSource);
    TEST_ASSERT_EQUAL_STRING("solid", snapshot.segments[0].effectAssignment.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_STRING("overlay.wave", snapshot.segments[0].overlayAssignment.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments[0].overlayAssignment.parameterValues.size()));
}

void test_rendering_manager_tracks_topology_generations_and_segment_removal()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeSegment("main", "aurora")));
    TEST_ASSERT_TRUE(renderingManager.setTopologyGenerations(1, 2));

    PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, snapshot.outputGeneration);
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.mappingGeneration);
    TEST_ASSERT_TRUE(renderingManager.removeSegment("main"));

    snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(3, snapshot.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(snapshot.segments.size()));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderStateChange::SegmentRemoved),
                            static_cast<uint8_t>(snapshot.lastCommittedChangeMask));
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

    TEST_ASSERT_TRUE(renderingManager.replaceOutputsConfig(outputsConfig));
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(segmentConfig));

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(renderingManager.outputsConfig().outputs.size()));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(renderingManager.segmentConfig().segments.size()));

    const PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(3, snapshot.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, snapshot.outputGeneration);
    TEST_ASSERT_EQUAL_UINT32(1, snapshot.mappingGeneration);
    TEST_ASSERT_EQUAL_UINT32(static_cast<uint32_t>(RenderStateChange::SegmentTopology),
                             static_cast<uint32_t>(snapshot.lastCommittedChangeMask));

    const OutputsConfig persistedOutputs = configurationManager.read<OutputsConfig>("outputs");
    const SegmentConfig persistedSegments = configurationManager.read<SegmentConfig>("segments");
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
    TEST_ASSERT_TRUE(renderingManager.replaceOutputsConfig(makeOutputsConfig()));
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(makeSegmentConfig()));
    TEST_ASSERT_TRUE(renderingManager.setSegmentRenderMode("front", SegmentRenderMode::Off));
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("front", makeSegment("front", "aurora").paletteSource));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffect("front", "solid", {makeIntegerParameter("speed", 7)}));
    TEST_ASSERT_TRUE(
        renderingManager.setSegmentOverlay("front", "overlay.wave", {makeFloatParameter("minimum_level", 0.5f)}));

    const RenderStateConfig persistedRenderState = configurationManager.read<RenderStateConfig>("render-state");
    const SegmentConfig persistedSegments = configurationManager.read<SegmentConfig>("segments");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", persistedRenderState.segments[0].segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::Off),
                            static_cast<uint8_t>(persistedRenderState.segments[0].renderMode));
    TEST_ASSERT_TRUE(persistedRenderState.segments[0].paletteSource == makeSegment("front", "aurora").paletteSource);
    TEST_ASSERT_EQUAL_STRING("solid", persistedRenderState.segments[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments[0].effectParameters.size()));
    TEST_ASSERT_EQUAL_STRING("overlay.wave", persistedRenderState.segments[0].overlayId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments[0].overlayParameters.size()));
    TEST_ASSERT_EQUAL_STRING("front", persistedSegments.segments[0].key.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedSegments.segments[0].runs.size()));
}

void test_rendering_manager_restores_and_syncs_segment_render_state_to_topology_keys()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");

    TEST_ASSERT_TRUE(configurationManager.begin());

    SegmentConfig segmentConfig = makeSegmentConfig();
    TEST_ASSERT_TRUE(configurationManager.write("outputs", makeOutputsConfig()));
    TEST_ASSERT_TRUE(configurationManager.write("segments", segmentConfig));

    RenderStateConfig renderStateConfig;
    renderStateConfig.segments.push_back(SegmentRenderStateConfig{
        .segmentKey = "front",
        .renderMode = SegmentRenderMode::Off,
        .paletteSource = makeSegment("front", "aurora").paletteSource,
        .effectId = "solid",
        .effectParameters = {PicoLED::RenderEffectParameterConfig{.id = "speed", .value = int32_t{7}}},
        .overlayId = "overlay.wave",
        .overlayParameters = {PicoLED::RenderEffectParameterConfig{.id = "minimum_level", .value = 0.5f}},
    });
    renderStateConfig.segments.push_back(SegmentRenderStateConfig{
        .segmentKey = "orphan",
        .renderMode = SegmentRenderMode::Effect,
        .paletteSource = makeSegment("orphan", "fallback").paletteSource,
        .effectId = "spark",
        .effectParameters = {},
        .overlayId = "",
        .overlayParameters = {},
    });
    TEST_ASSERT_TRUE(configurationManager.write("render-state", renderStateConfig));

    RenderingManager renderingManager(configurationManager);
    TEST_ASSERT_TRUE(renderingManager.begin());

    const PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", snapshot.segments[0].segmentKey.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::Off),
                            static_cast<uint8_t>(snapshot.segments[0].renderMode));
    TEST_ASSERT_TRUE(snapshot.segments[0].paletteSource == makeSegment("front", "aurora").paletteSource);
    TEST_ASSERT_EQUAL_STRING("solid", snapshot.segments[0].effectAssignment.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments[0].effectAssignment.parameterValues.size()));
    TEST_ASSERT_EQUAL_STRING("overlay.wave", snapshot.segments[0].overlayAssignment.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments[0].overlayAssignment.parameterValues.size()));
    TEST_ASSERT_TRUE(snapshot.stateVersion > 0);

    SegmentConfig expandedConfig = segmentConfig;
    expandedConfig.segments.push_back(SegmentDefinitionConfig{
        .title = "Back",
        .key = "back",
        .runs = {SegmentRunConfig{.outputKey = "main", .physicalStart = 8, .physicalLength = 2}},
    });
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(expandedConfig));

    const PicoLED::ConfiguredRenderStateSnapshot expandedSnapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(expandedSnapshot.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", expandedSnapshot.segments[0].segmentKey.c_str());
    TEST_ASSERT_EQUAL_STRING("back", expandedSnapshot.segments[1].segmentKey.c_str());
    TEST_ASSERT_TRUE(expandedSnapshot.segments[0].paletteSource == makeSegment("front", "aurora").paletteSource);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(SegmentRenderMode::Effect),
                            static_cast<uint8_t>(expandedSnapshot.segments[1].renderMode));
    TEST_ASSERT_TRUE(expandedSnapshot.segments[1].paletteSource == PaletteSourceConfig{});
    TEST_ASSERT_TRUE(expandedSnapshot.segments[1].effectAssignment.requestedEffectId.empty());
    TEST_ASSERT_TRUE(expandedSnapshot.segments[1].overlayAssignment.requestedEffectId.empty());
}

void test_rendering_manager_rejects_segment_definitions_for_unknown_outputs()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());

    TEST_ASSERT_FALSE(renderingManager.replaceSegmentConfig(makeSegmentConfig()));
    TEST_ASSERT_TRUE(renderingManager.segmentConfig().segments.empty());
}

void test_rendering_manager_deleting_output_prunes_mapped_segments_and_render_state()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.replaceOutputsConfig(makeOutputsConfig()));
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(makeSegmentConfig()));
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("front", makeSegment("front", "aurora").paletteSource));

    OutputsConfig outputsConfig = makeOutputsConfig();
    std::erase_if(outputsConfig.outputs, [](const OutputConfig& outputConfig)
                  { return std::holds_alternative<StripOutputConfig>(outputConfig.value); });

    TEST_ASSERT_TRUE(renderingManager.replaceOutputsConfig(outputsConfig));

    const PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_TRUE(renderingManager.segmentConfig().segments.empty());
    TEST_ASSERT_TRUE(snapshot.segments.empty());
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.outputGeneration);
    TEST_ASSERT_EQUAL_UINT32(2, snapshot.mappingGeneration);

    const SegmentConfig persistedSegments = configurationManager.read<SegmentConfig>("segments");
    const RenderStateConfig persistedRenderState = configurationManager.read<RenderStateConfig>("render-state");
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
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeSegment("main", "aurora")));

    TEST_ASSERT_TRUE(
        renderingManager.setSegmentEffect("main", "effects.test.validated", {makeIntegerParameter("speed", 7)}));
    TEST_ASSERT_TRUE(
        renderingManager.setSegmentOverlay("main", "effects.test.validated", {makeIntegerParameter("speed", 6)}));

    const PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_STRING("effects.test.validated", snapshot.segments[0].effectAssignment.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(snapshot.segments[0].effectAssignment.parameterValues.size()));
    TEST_ASSERT_EQUAL_STRING("speed", snapshot.segments[0].effectAssignment.parameterValues[0].id.c_str());
    TEST_ASSERT_EQUAL_INT32(7, std::get<int32_t>(snapshot.segments[0].effectAssignment.parameterValues[0].value));
    TEST_ASSERT_EQUAL_STRING("mode", snapshot.segments[0].effectAssignment.parameterValues[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING(
        "steady", std::get<std::string>(snapshot.segments[0].effectAssignment.parameterValues[1].value).c_str());
    TEST_ASSERT_EQUAL_STRING("effects.test.validated",
                             snapshot.segments[0].overlayAssignment.requestedEffectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(snapshot.segments[0].overlayAssignment.parameterValues.size()));

    TEST_ASSERT_FALSE(
        renderingManager.setSegmentEffect("main", "effects.test.validated", {makeIntegerParameter("speed", 99)}));
    TEST_ASSERT_FALSE(renderingManager.setSegmentEffect(
        "main", "effects.test.validated", {RenderEffectParameterDto{.id = "unknown", .value = int32_t{1}}}));
    TEST_ASSERT_FALSE(
        renderingManager.setSegmentOverlay("main", "effects.test.validated", {makeIntegerParameter("speed", 99)}));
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
    return UNITY_END();
}
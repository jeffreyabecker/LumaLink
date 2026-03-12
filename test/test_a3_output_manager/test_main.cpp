#include <unity.h>

#include "config/OutputsConfig.h"
#include "config/RenderStateConfig.h"
#include "config/SegmentConfig.h"
#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/RenderingManager.h"

using PicoLED::ConfigurationManager;
using PicoLED::ConfiguredRenderSegmentState;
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
using PicoLED::SegmentRenderStateConfig;
using PicoLED::SegmentRunConfig;
using PicoLED::StripOutputConfig;
using PicoLED::Test::HostFsFixture;

namespace
{

ConfiguredRenderSegmentState makeSegment(const char* key, const char* paletteId, const char* effectId = "")
{
    ConfiguredRenderSegmentState segment;
    segment.segmentKey = key;
    segment.paletteId = paletteId;
    segment.effectId = effectId;
    return segment;
}

RenderEffectParameterDto makeIntegerParameter(const char* id, const int32_t value)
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
    TEST_ASSERT_EQUAL_STRING("aurora", snapshot.segments[0].paletteId.c_str());
}

void test_rendering_manager_updates_segment_properties_through_public_accessors()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    RenderingManager renderingManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(renderingManager.begin());
    TEST_ASSERT_TRUE(renderingManager.upsertSegment(makeSegment("main", "aurora", "spark")));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEnabled("main", false));
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("main", "fallback"));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffect("main", "solid"));

    const PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(4, snapshot.stateVersion);
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments.size()));
    TEST_ASSERT_FALSE(snapshot.segments[0].enabled);
    TEST_ASSERT_EQUAL_STRING("fallback", snapshot.segments[0].paletteId.c_str());
    TEST_ASSERT_EQUAL_STRING("solid", snapshot.segments[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(RenderStateChange::EffectSelection),
                            static_cast<uint8_t>(snapshot.lastCommittedChangeMask));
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
    TEST_ASSERT_TRUE(renderingManager.replaceSegmentConfig(makeSegmentConfig()));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEnabled("front", false));
    TEST_ASSERT_TRUE(renderingManager.setSegmentPalette("front", "aurora"));
    TEST_ASSERT_TRUE(renderingManager.setSegmentEffect("front", "solid", {makeIntegerParameter("speed", 7)}));

    const RenderStateConfig persistedRenderState = configurationManager.read<RenderStateConfig>("render-state");
    const SegmentConfig persistedSegments = configurationManager.read<SegmentConfig>("segments");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", persistedRenderState.segments[0].segmentKey.c_str());
    TEST_ASSERT_FALSE(persistedRenderState.segments[0].enabled);
    TEST_ASSERT_EQUAL_STRING("aurora", persistedRenderState.segments[0].paletteId.c_str());
    TEST_ASSERT_EQUAL_STRING("solid", persistedRenderState.segments[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedRenderState.segments[0].effectParameters.size()));
    TEST_ASSERT_EQUAL_STRING("front", persistedSegments.segments[0].key.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(persistedSegments.segments[0].runs.size()));
}

void test_rendering_manager_restores_and_syncs_segment_render_state_to_topology_keys()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");

    TEST_ASSERT_TRUE(configurationManager.begin());

    SegmentConfig segmentConfig = makeSegmentConfig();
    TEST_ASSERT_TRUE(configurationManager.write("segments", segmentConfig));

    RenderStateConfig renderStateConfig;
    renderStateConfig.segments.push_back(SegmentRenderStateConfig{
        .segmentKey = "front",
        .enabled = false,
        .paletteId = "aurora",
        .effectId = "solid",
        .effectParameters = {PicoLED::RenderEffectParameterConfig{.id = "speed", .value = int32_t{7}}},
    });
    renderStateConfig.segments.push_back(SegmentRenderStateConfig{
        .segmentKey = "orphan",
        .enabled = true,
        .paletteId = "fallback",
        .effectId = "spark",
        .effectParameters = {},
    });
    TEST_ASSERT_TRUE(configurationManager.write("render-state", renderStateConfig));

    RenderingManager renderingManager(configurationManager);
    TEST_ASSERT_TRUE(renderingManager.begin());

    const PicoLED::ConfiguredRenderStateSnapshot snapshot = renderingManager.snapshot();
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments.size()));
    TEST_ASSERT_EQUAL_STRING("front", snapshot.segments[0].segmentKey.c_str());
    TEST_ASSERT_FALSE(snapshot.segments[0].enabled);
    TEST_ASSERT_EQUAL_STRING("aurora", snapshot.segments[0].paletteId.c_str());
    TEST_ASSERT_EQUAL_STRING("solid", snapshot.segments[0].effectId.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(snapshot.segments[0].effectParameters.size()));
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
    TEST_ASSERT_EQUAL_STRING("aurora", expandedSnapshot.segments[0].paletteId.c_str());
    TEST_ASSERT_TRUE(expandedSnapshot.segments[1].enabled);
    TEST_ASSERT_TRUE(expandedSnapshot.segments[1].paletteId.empty());
    TEST_ASSERT_TRUE(expandedSnapshot.segments[1].effectId.empty());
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
    return UNITY_END();
}
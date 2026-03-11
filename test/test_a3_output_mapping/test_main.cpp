#include <unity.h>

#include <string_view>

#include "config/OutputsConfig.h"
#include "config/SegmentConfig.h"
#include "output/OutputFactory.h"
#include "output/OutputMapping.h"

using PicoLED::BuiltOutput;
using PicoLED::LightOutputConfig;
using PicoLED::OutputBuildResult;
using PicoLED::OutputConfig;
using PicoLED::OutputFactory;
using PicoLED::OutputKind;
using PicoLED::OutputRangeResolver;
using PicoLED::OutputsConfig;
using PicoLED::OutputSurfaceColor;
using PicoLED::SegmentConfig;
using PicoLED::SegmentDefinitionConfig;
using PicoLED::SegmentRunConfig;
using PicoLED::StripOutputConfig;

namespace
{

PicoLED::OneWireTimingConfig makeGeneric800Timing()
{
    return PicoLED::OneWireTimingConfig{400, 850, 800, 450, 50000, PicoLED::OneWireCadence::ThreeStep};
}

OutputsConfig makeMappingConfig()
{
    OutputsConfig config;

    StripOutputConfig strip;
    strip.key = "main";
    strip.type = "Ws2812x";
    strip.length = 8;
    strip.pin = 2;
    strip.colorOrder = "GRB";
    strip.protocolColorModel = "rgb";
    strip.timing = makeGeneric800Timing();
    strip.frequencyKHz = 800;

    StripOutputConfig accent;
    accent.key = "accent";
    accent.type = "Ws2812x";
    accent.length = 4;
    accent.pin = 3;
    accent.colorOrder = "GRB";
    accent.protocolColorModel = "rgb";
    accent.timing = makeGeneric800Timing();
    accent.frequencyKHz = 800;

    LightOutputConfig light;
    light.key = "lamp";
    light.driver = "pwm";
    light.channelPins.set('W', 4);

    config.outputs.push_back(OutputConfig{OutputKind::Strip, strip});
    config.outputs.push_back(OutputConfig{OutputKind::Strip, accent});
    config.outputs.push_back(OutputConfig{OutputKind::Light, light});
    return config;
}

SegmentConfig makeSegmentConfig()
{
    SegmentConfig config;

    SegmentDefinitionConfig front;
    front.title = "Front Edge";
    front.key = "front";
    front.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 0,
        .physicalLength = 3,
    });
    front.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 5,
        .physicalLength = 2,
    });
    front.runs.push_back(SegmentRunConfig{
        .outputKey = "lamp",
        .physicalStart = 0,
        .physicalLength = 1,
    });

    SegmentDefinitionConfig accent;
    accent.title = "Accent Strip";
    accent.key = "accent-zone";
    accent.runs.push_back(SegmentRunConfig{
        .outputKey = "accent",
        .physicalStart = 1,
        .physicalLength = 3,
    });

    config.segments.push_back(std::move(front));
    config.segments.push_back(std::move(accent));
    return config;
}

SegmentConfig makeOverlappingSegmentConfig()
{
    SegmentConfig config;

    SegmentDefinitionConfig overlap;
    overlap.title = "Overlap";
    overlap.key = "overlap";
    overlap.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 0,
        .physicalLength = 3,
    });
    overlap.runs.push_back(SegmentRunConfig{
        .outputKey = "main",
        .physicalStart = 2,
        .physicalLength = 3,
    });

    config.segments.push_back(std::move(overlap));
    return config;
}

const BuiltOutput* requireOutput(const OutputBuildResult& result, std::string_view key)
{
    const BuiltOutput* output = result.findByKey(key);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_TRUE(output->isAddressable());
    return output;
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_output_range_resolver_precomputes_addressable_surface_lengths()
{
    OutputBuildResult build = OutputFactory::build(makeMappingConfig());
    TEST_ASSERT_TRUE(build.ok());

    OutputRangeResolver resolver(build, makeSegmentConfig());
    TEST_ASSERT_EQUAL_UINT32(2, resolver.segments().size());
    TEST_ASSERT_EQUAL_STRING("Front Edge", resolver.segments()[0].title.c_str());
    TEST_ASSERT_EQUAL_STRING("front", resolver.segments()[0].key.c_str());
    TEST_ASSERT_EQUAL_UINT32(6, resolver.segments()[0].logicalLength);
    TEST_ASSERT_EQUAL_UINT32(3, resolver.segments()[0].runs.size());
    TEST_ASSERT_EQUAL_STRING("main", resolver.segments()[0].runs[0].outputKey.c_str());
    TEST_ASSERT_EQUAL_STRING("Accent Strip", resolver.segments()[1].title.c_str());
    TEST_ASSERT_EQUAL_STRING("accent-zone", resolver.segments()[1].key.c_str());
    TEST_ASSERT_EQUAL_UINT32(3, resolver.segments()[1].logicalLength);
}

void test_output_range_resolver_concatenates_multiple_runs_into_one_segment_view()
{
    OutputBuildResult build = OutputFactory::build(makeMappingConfig());
    TEST_ASSERT_TRUE(build.ok());

    OutputRangeResolver resolver(build, makeSegmentConfig());
    auto segment = resolver.pixelsForSegment("front");
    TEST_ASSERT_TRUE(segment.has_value());
    TEST_ASSERT_EQUAL_UINT32(6, static_cast<uint32_t>(segment->size()));

    (*segment)[0] = OutputSurfaceColor{1, 2, 3, 4, 5};
    (*segment)[1] = OutputSurfaceColor{6, 7, 8, 9, 10};
    (*segment)[2] = OutputSurfaceColor{11, 12, 13, 14, 15};
    (*segment)[3] = OutputSurfaceColor{16, 17, 18, 19, 20};
    (*segment)[4] = OutputSurfaceColor{21, 22, 23, 24, 25};
    (*segment)[5] = OutputSurfaceColor{26, 27, 28, 29, 30};

    const BuiltOutput* mainOutput = requireOutput(build, "main");
    const BuiltOutput* lampOutput = requireOutput(build, "lamp");
    const auto* pixels = mainOutput->pixelsOrNull();
    const auto* lampPixels = lampOutput->pixelsOrNull();
    const OutputSurfaceColor expected0{1, 2, 3, 4, 5};
    const OutputSurfaceColor expected1{6, 7, 8, 9, 10};
    const OutputSurfaceColor expected2{11, 12, 13, 14, 15};
    const OutputSurfaceColor expected3{16, 17, 18, 19, 20};
    const OutputSurfaceColor expected4{21, 22, 23, 24, 25};
    const OutputSurfaceColor expected5{26, 27, 28, 29, 30};
    TEST_ASSERT_NOT_NULL(pixels);
    TEST_ASSERT_NOT_NULL(lampPixels);
    TEST_ASSERT_TRUE((*pixels)[0] == expected0);
    TEST_ASSERT_TRUE((*pixels)[1] == expected1);
    TEST_ASSERT_TRUE((*pixels)[2] == expected2);
    TEST_ASSERT_TRUE((*pixels)[5] == expected3);
    TEST_ASSERT_TRUE((*pixels)[6] == expected4);
    TEST_ASSERT_TRUE((*lampPixels)[0] == expected5);
}

void test_output_range_resolver_rejects_overlapping_runs_within_a_segment()
{
    OutputBuildResult build = OutputFactory::build(makeMappingConfig());
    TEST_ASSERT_TRUE(build.ok());

    OutputRangeResolver resolver(build, makeOverlappingSegmentConfig());
    TEST_ASSERT_EQUAL_UINT32(1, resolver.segmentKeys().size());
    TEST_ASSERT_EQUAL_STRING("overlap", std::string(resolver.segmentKeys()[0]).c_str());
    TEST_ASSERT_FALSE(resolver.pixelsForSegment("overlap").has_value());
    TEST_ASSERT_FALSE(resolver.pixelsForSegment("missing").has_value());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_output_range_resolver_precomputes_addressable_surface_lengths);
    RUN_TEST(test_output_range_resolver_concatenates_multiple_runs_into_one_segment_view);
    RUN_TEST(test_output_range_resolver_rejects_overlapping_runs_within_a_segment);
    return UNITY_END();
}
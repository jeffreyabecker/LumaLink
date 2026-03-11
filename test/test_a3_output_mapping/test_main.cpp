#include <unity.h>

#include <string_view>

#include "config/HardwareConfig.h"
#include "output/OutputFactory.h"
#include "output/OutputMapping.h"

using PicoLED::AggregateStripOutputConfig;
using PicoLED::BuiltOutput;
using PicoLED::HardwareConfig;
using PicoLED::LightOutputConfig;
using PicoLED::OutputBuildResult;
using PicoLED::OutputConfig;
using PicoLED::OutputFactory;
using PicoLED::OutputKind;
using PicoLED::OutputRangeResolver;
using PicoLED::OutputSurfaceColor;
using PicoLED::StripOutputConfig;

namespace
{

PicoLED::OneWireTimingConfig makeGeneric800Timing()
{
    return PicoLED::OneWireTimingConfig{400, 850, 800, 450, 50000, PicoLED::OneWireCadence::ThreeStep};
}

HardwareConfig makeMappingConfig()
{
    HardwareConfig config;

    StripOutputConfig strip;
    strip.key = "main";
    strip.type = "Ws2812x";
    strip.length = 8;
    strip.pin = 2;
    strip.colorOrder = "GRB";
    strip.protocolColorModel = "rgb";
    strip.timing = makeGeneric800Timing();
    strip.frequencyKHz = 800;

    LightOutputConfig light;
    light.key = "lamp";
    light.driver = "pwm";
    light.channelPins.set('W', 4);

    AggregateStripOutputConfig aggregate;
    aggregate.key = "ambient";
    aggregate.members = {"main", "lamp"};
    aggregate.topology = "linear";

    config.outputs.push_back(OutputConfig{OutputKind::Strip, strip});
    config.outputs.push_back(OutputConfig{OutputKind::Light, light});
    config.outputs.push_back(OutputConfig{OutputKind::AggregateStrip, aggregate});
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

    OutputRangeResolver resolver(build);
    TEST_ASSERT_EQUAL_UINT32(3, resolver.segments().size());
    TEST_ASSERT_EQUAL_STRING("main", resolver.segments()[0].key.c_str());
    TEST_ASSERT_EQUAL_STRING("main", resolver.segments()[0].outputKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(8, resolver.segments()[0].logicalLength);
    TEST_ASSERT_EQUAL_STRING("lamp", resolver.segments()[1].key.c_str());
    TEST_ASSERT_EQUAL_STRING("lamp", resolver.segments()[1].outputKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, resolver.segments()[1].logicalLength);
    TEST_ASSERT_EQUAL_STRING("ambient", resolver.segments()[2].key.c_str());
    TEST_ASSERT_EQUAL_STRING("ambient", resolver.segments()[2].outputKey.c_str());
    TEST_ASSERT_EQUAL_UINT32(9, resolver.segments()[2].logicalLength);
}

void test_output_range_resolver_returns_contiguous_strip_slice()
{
    OutputBuildResult build = OutputFactory::build(makeMappingConfig());
    TEST_ASSERT_TRUE(build.ok());

    OutputRangeResolver resolver(build);
    auto segment = resolver.pixelsForSegment("main");
    TEST_ASSERT_TRUE(segment.has_value());
    auto view = segment->slice(2, 5);
    TEST_ASSERT_EQUAL_UINT32(3, view.size());

    view[0] = OutputSurfaceColor{1, 2, 3, 4, 5};
    view[1] = OutputSurfaceColor{6, 7, 8, 9, 10};
    view[2] = OutputSurfaceColor{11, 12, 13, 14, 15};

    const BuiltOutput* mainOutput = requireOutput(build, "main");
    const auto* pixels = mainOutput->pixelsOrNull();
    const OutputSurfaceColor expected0{1, 2, 3, 4, 5};
    const OutputSurfaceColor expected1{6, 7, 8, 9, 10};
    const OutputSurfaceColor expected2{11, 12, 13, 14, 15};
    TEST_ASSERT_NOT_NULL(pixels);
    TEST_ASSERT_TRUE((*pixels)[2] == expected0);
    TEST_ASSERT_TRUE((*pixels)[3] == expected1);
    TEST_ASSERT_TRUE((*pixels)[4] == expected2);
}

void test_output_range_resolver_spans_aggregate_member_boundary()
{
    OutputBuildResult build = OutputFactory::build(makeMappingConfig());
    TEST_ASSERT_TRUE(build.ok());

    OutputRangeResolver resolver(build);
    auto segment = resolver.pixelsForSegment("ambient");
    TEST_ASSERT_TRUE(segment.has_value());
    auto view = segment->slice(7, 9);
    TEST_ASSERT_EQUAL_UINT32(2, view.size());

    const OutputSurfaceColor stripTail{21, 22, 23, 24, 25};
    const OutputSurfaceColor lampPixel{31, 32, 33, 34, 35};
    view[0] = stripTail;
    view[1] = lampPixel;

    const BuiltOutput* mainOutput = requireOutput(build, "main");
    const BuiltOutput* lampOutput = requireOutput(build, "lamp");
    TEST_ASSERT_TRUE((*mainOutput->pixelsOrNull())[7] == stripTail);
    TEST_ASSERT_TRUE((*lampOutput->pixelsOrNull())[0] == lampPixel);
}

void test_output_range_resolver_rejects_disabled_or_missing_segments()
{
    HardwareConfig config = makeMappingConfig();
    std::get<StripOutputConfig>(config.outputs[0].value).enabled = false;

    OutputBuildResult build = OutputFactory::build(config);
    TEST_ASSERT_TRUE(build.ok());

    OutputRangeResolver resolver(build);
    TEST_ASSERT_FALSE(resolver.pixelsForSegment("main").has_value());
    TEST_ASSERT_FALSE(resolver.pixelsForSegment("missing").has_value());
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_output_range_resolver_precomputes_addressable_surface_lengths);
    RUN_TEST(test_output_range_resolver_returns_contiguous_strip_slice);
    RUN_TEST(test_output_range_resolver_spans_aggregate_member_boundary);
    RUN_TEST(test_output_range_resolver_rejects_disabled_or_missing_segments);
    return UNITY_END();
}
#include <unity.h>

#include <string_view>

#include "config/HardwareConfig.h"
#include "output/OutputFactory.h"

using PicoLED::AggregateStripOutputConfig;
using PicoLED::BuiltOutput;
using PicoLED::HardwareConfig;
using PicoLED::LightOutputConfig;
using PicoLED::OutputBuildResult;
using PicoLED::OutputConfig;
using PicoLED::OutputFactory;
using PicoLED::OutputKind;
using PicoLED::OutputValidationResult;
using PicoLED::StripOutputConfig;
using PicoLED::OutputErrorCode::BuilderNotFound;
using PicoLED::OutputErrorCode::DescriptorInvalid;

namespace
{

PicoLED::OneWireTimingConfig makeGeneric800Timing()
{
    return PicoLED::OneWireTimingConfig{400, 850, 800, 450, 50000, PicoLED::OneWireCadence::ThreeStep};
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

static const PicoLED::OutputIssue* findIssue(const OutputValidationResult& result, std::string_view code)
{
    for (const PicoLED::OutputIssue& issue : result.issues)
    {
        if (issue.code == code.data())
        {
            return &issue;
        }
    }

    return nullptr;
}

static const PicoLED::OutputIssue* findIssueContaining(const OutputValidationResult& result, std::string_view code,
                                                       std::string_view messageFragment)
{
    for (const PicoLED::OutputIssue& issue : result.issues)
    {
        if (issue.code == code.data() && issue.message.find(messageFragment) != std::string::npos)
        {
            return &issue;
        }
    }

    return nullptr;
}

static const BuiltOutput* requireOutput(const OutputBuildResult& result, std::string_view key)
{
    const BuiltOutput* output = result.findByKey(key);
    TEST_ASSERT_NOT_NULL(output);
    TEST_ASSERT_TRUE(output->isAddressable());
    return output;
}

void test_output_factory_rejects_invalid_descriptors_with_stable_codes()
{
    HardwareConfig config;

    StripOutputConfig invalidStrip;
    invalidStrip.key = "dup";
    invalidStrip.type = "Ws2812x";
    invalidStrip.length = 4;
    invalidStrip.pin = 2;
    invalidStrip.colorOrder = "WRGB";
    invalidStrip.protocolColorModel = "rgb";
    invalidStrip.timing = makeGeneric800Timing();
    invalidStrip.idleHigh = false;

    LightOutputConfig invalidLight;
    invalidLight.key = "dup";
    invalidLight.driver = "pwm";
    invalidLight.channelPins.set('R', 1);
    invalidLight.channelPins.set('G', 2);

    config.outputs.push_back(OutputConfig{OutputKind::Strip, invalidStrip});
    config.outputs.push_back(OutputConfig{OutputKind::Light, invalidLight});

    const OutputValidationResult validation = OutputFactory::validate(config);
    TEST_ASSERT_FALSE(validation.ok());
    TEST_ASSERT_NOT_NULL(findIssue(validation, DescriptorInvalid));
}

void test_output_factory_reports_builder_not_found_for_unsupported_stock_type()
{
    HardwareConfig config;

    StripOutputConfig strip;
    strip.key = "ucs";
    strip.type = "Ucs8903";
    strip.length = 16;
    strip.pin = 3;
    strip.colorOrder = "RGB";
    strip.protocolColorModel = "rgb";
    strip.timing = makeGeneric800Timing();
    strip.idleHigh = false;

    config.outputs.push_back(OutputConfig{OutputKind::Strip, strip});

    const OutputValidationResult validation = OutputFactory::validate(config);
    TEST_ASSERT_FALSE(validation.ok());
    TEST_ASSERT_NOT_NULL(findIssue(validation, BuilderNotFound));
}

void test_output_factory_builds_builtin_strip_light_and_aggregate_outputs()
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
    strip.idleHigh = false;
    strip.frequencyKHz = 800;

    LightOutputConfig light;
    light.key = "lamp";
    light.driver = "pwm";
    light.channelPins.set('W', 4);
    light.channelPins.set('C', 5);

    AggregateStripOutputConfig aggregate;
    aggregate.key = "ambient";
    aggregate.members = {"main", "lamp"};
    aggregate.topology = "linear";

    config.outputs.push_back(OutputConfig{OutputKind::Strip, strip});
    config.outputs.push_back(OutputConfig{OutputKind::Light, light});
    config.outputs.push_back(OutputConfig{OutputKind::AggregateStrip, aggregate});

    const OutputBuildResult build = OutputFactory::build(config);
    TEST_ASSERT_TRUE(build.ok());
    TEST_ASSERT_EQUAL_UINT32(3, build.outputs.size());

    const BuiltOutput* builtStrip = requireOutput(build, "main");
    const BuiltOutput* builtLight = requireOutput(build, "lamp");
    const BuiltOutput* builtAggregate = requireOutput(build, "ambient");

    const uint32_t stripLength = builtStrip->addressableLength();
    const uint32_t lightLength = builtLight->addressableLength();
    const uint32_t aggregateLength = builtAggregate->addressableLength();

    TEST_ASSERT_EQUAL_UINT32(8, stripLength);
    TEST_ASSERT_EQUAL_UINT32(1, lightLength);
    TEST_ASSERT_EQUAL_UINT32(9, aggregateLength);
}

void test_output_factory_rejects_missing_aggregate_members()
{
    HardwareConfig config;

    AggregateStripOutputConfig aggregate;
    aggregate.key = "ambient";
    aggregate.members = {"missing"};

    config.outputs.push_back(OutputConfig{OutputKind::AggregateStrip, aggregate});

    const OutputValidationResult validation = OutputFactory::validate(config);
    TEST_ASSERT_FALSE(validation.ok());
    TEST_ASSERT_NOT_NULL(findIssue(validation, DescriptorInvalid));
}

void test_output_factory_rejects_unsupported_strip_runtime_options()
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
    strip.gammaMethod = "srgb";

    config.outputs.push_back(OutputConfig{OutputKind::Strip, strip});

    const OutputValidationResult validation = OutputFactory::validate(config);
    TEST_ASSERT_FALSE(validation.ok());
    TEST_ASSERT_NOT_NULL(findIssueContaining(validation, DescriptorInvalid, "do not yet support"));
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_output_factory_rejects_invalid_descriptors_with_stable_codes);
    RUN_TEST(test_output_factory_reports_builder_not_found_for_unsupported_stock_type);
    RUN_TEST(test_output_factory_builds_builtin_strip_light_and_aggregate_outputs);
    RUN_TEST(test_output_factory_rejects_missing_aggregate_members);
    RUN_TEST(test_output_factory_rejects_unsupported_strip_runtime_options);
    return UNITY_END();
}
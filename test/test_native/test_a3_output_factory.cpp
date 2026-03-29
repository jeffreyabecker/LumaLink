#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <string_view>

#include "config/RenderingConfigs.h"
#include "module/ServiceRegistry.h"
#include "modules/platform_native/firmware/NativeModule.h"
#include "render/OutputFactory.h"
#include "render/OutputDescriptor.h"

using PicoLED::LightOutputConfig;
using PicoLED::MessageDispatchError;
using PicoLED::OutputConfig;
using PicoLED::OutputDescriptor;
using PicoLED::OutputFactory;
using PicoLED::OutputKind;
using PicoLED::OutputsConfig;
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

static void localSetUp()
{
}

static void localTearDown()
{
}

static const MessageDispatchError* findIssue(const std::vector<MessageDispatchError>& errors, std::string_view code)
{
    for (const MessageDispatchError& issue : errors)
    {
        if (issue.code == code.data())
        {
            return &issue;
        }
    }

    return nullptr;
}

static const MessageDispatchError* findIssueContaining(const std::vector<MessageDispatchError>& errors,
                                                       std::string_view code, std::string_view messageFragment)
{
    for (const MessageDispatchError& issue : errors)
    {
        if (issue.code == code.data() && issue.message.find(messageFragment) != std::string::npos)
        {
            return &issue;
        }
    }

    return nullptr;
}

void test_output_factory_rejects_invalid_descriptors_with_stable_codes()
{
    OutputsConfig config;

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
    invalidLight.channelPins['R'] = 1;
    invalidLight.channelPins['G'] = 2;

    config.outputs.push_back(OutputConfig{OutputKind::Strip, invalidStrip});
    config.outputs.push_back(OutputConfig{OutputKind::Light, invalidLight});

    const auto validation = PicoLED::makeOutputDescriptors(config);
    TEST_ASSERT_FALSE(validation.has_value());
    TEST_ASSERT_NOT_NULL(findIssue(validation.error(), DescriptorInvalid));
}

void test_output_factory_reports_builder_not_found_for_unsupported_stock_type()
{
    OutputsConfig config;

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

    const auto validation = PicoLED::makeOutputDescriptors(config);
    TEST_ASSERT_FALSE(validation.has_value());
    TEST_ASSERT_NOT_NULL(findIssue(validation.error(), BuilderNotFound));
}

void test_output_factory_builds_native_print_output_after_module_registration()
{
    StripOutputConfig strip;
    strip.key = "main";
    strip.type = "print";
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
    light.channelPins['W'] = 4;
    light.channelPins['C'] = 5;

    const auto stripDescriptor = PicoLED::makeOutputDescriptor(OutputConfig{OutputKind::Strip, strip});
    const auto lightDescriptor = PicoLED::makeOutputDescriptor(OutputConfig{OutputKind::Light, light});
    TEST_ASSERT_TRUE(stripDescriptor.has_value());
    TEST_ASSERT_TRUE(lightDescriptor.has_value());

    OutputFactory outputFactory;
    PicoLED::ServiceRegistry services;
    services.set(PicoLED::ServiceRegistry::OutputFactoryServiceTag, &outputFactory);

    PicoLED::NativeModule nativeModule;
    TEST_ASSERT_TRUE(nativeModule.initialize(services));

    std::unique_ptr<lw::IPixelBus<PicoLED::Color>> stripBus = outputFactory.buildBus(*stripDescriptor);
    std::unique_ptr<lw::IPixelBus<PicoLED::Color>> lightBus = outputFactory.buildBus(*lightDescriptor);

    TEST_ASSERT_NOT_NULL(stripBus.get());
    TEST_ASSERT_NULL(lightBus.get());
    TEST_ASSERT_EQUAL_UINT32(8, stripBus->pixels().size());
}

void test_output_factory_rejects_unsupported_strip_runtime_options()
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
    strip.gammaMethod = "srgb";

    config.outputs.push_back(OutputConfig{OutputKind::Strip, strip});

    const auto validation = PicoLED::makeOutputDescriptors(config);
    TEST_ASSERT_FALSE(validation.has_value());
    TEST_ASSERT_NOT_NULL(findIssueContaining(validation.error(), DescriptorInvalid, "do not yet support"));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_output_factory_rejects_invalid_descriptors_with_stable_codes);
    RUN_TEST(test_output_factory_reports_builder_not_found_for_unsupported_stock_type);
    RUN_TEST(test_output_factory_builds_native_print_output_after_module_registration);
    RUN_TEST(test_output_factory_rejects_unsupported_strip_runtime_options);
    return UNITY_END();
}

int run_test_a3_output_factory()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
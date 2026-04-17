#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <string_view>

#include "DebugOnlyOutput.h"
#include "ICreateRenderingResources.h"
#include "Logger.h"
#include "module/ServiceRegistry.h"
#include "test/support/include/OutputTestBuilders.h"

using lumalink::test::LightOutputOptions;
using lumalink::test::StripOutputOptions;

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_output_factory_builds_debug_only_output_after_descriptor_registration()
{
    lumalink::OutputDefinition stripDocument = lumalink::test::makeStripOutputDefinition(StripOutputOptions{
        .key = "main",
        .type = "debug-only",
        .length = 8,
        .pin = 2,
        .colorOrder = "GRB",
        .protocolColorModel = "rgb",
        .frequencyKHz = 800,
    });
    lumalink::OutputDefinition lightDocument = lumalink::test::makeLightOutputDefinition(LightOutputOptions{
        .key = "lamp",
        .driver = "pwm",
        .channelPins = {{'W', 4}, {'C', 5}},
    });

    lumalink::Logger logger;
    lumalink::DefaultRenderingResourcesProvider outputFactory;
    lumalink::DebugOnlyOutputTypeDescriptor debugDescriptor;
    TEST_ASSERT_TRUE(outputFactory.registerOutputType(debugDescriptor));

    std::unique_ptr<lw::IPixelBus<lw::Color>> stripBus = outputFactory.createOutputBus(stripDocument);
    std::unique_ptr<lw::IPixelBus<lw::Color>> lightBus = outputFactory.createOutputBus(lightDocument);

    TEST_ASSERT_NOT_NULL(stripBus.get());
    TEST_ASSERT_NULL(lightBus.get());
    TEST_ASSERT_EQUAL_UINT32(8, stripBus->pixels().size());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_output_factory_builds_debug_only_output_after_descriptor_registration);
    return UNITY_END();
}

int run_test_a3_output_factory()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
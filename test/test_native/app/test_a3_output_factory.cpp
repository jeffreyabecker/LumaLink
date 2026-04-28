#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <string_view>

#include "DebugOnlyOutput.h"
#include "ICreateRenderingResources.h"
#include "Logger.h"
#include "module/ServiceRegistry.h"
// Build minimal output definitions inline to avoid depending on removed test helpers.


static void localSetUp()
{
}

static void localTearDown()
{
}

void test_output_factory_builds_debug_only_output_after_descriptor_registration()
{
    lumalink::OutputDefinition stripDocument;
    stripDocument.key = "main";
    stripDocument.info.type = "debug-only";
    stripDocument.info.enabled = true;
    stripDocument.info.length = 8;
    lumalink::DebugOnlyOutputVariant debugVariant;
    stripDocument.variant = debugVariant;

    lumalink::OutputDefinition lightDocument;
    lightDocument.key = "lamp";
    lightDocument.info.type = "pwm";
    lightDocument.info.enabled = true;
    lightDocument.info.length = 0;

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
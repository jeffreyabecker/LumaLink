#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <string_view>

#include "module/ServiceRegistry.h"
#include "modules/outputs/firmware/OutputsModule.h"
#include "render/OutputFactory.h"
#include "render/OutputConfigJson.h"
#include "test/support/include/OutputTestBuilders.h"

using lumalink::OutputFactory;
using lumalink::test::LightOutputOptions;
using lumalink::test::StripOutputOptions;

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_output_factory_builds_debug_only_output_after_module_registration()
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

    OutputFactory outputFactory;
    lumalink::ServiceRegistry services;
    services.set(lumalink::ServiceRegistry::OutputFactoryServiceTag, &outputFactory);

    lumalink::OutputsModule outputsModule;
    TEST_ASSERT_TRUE(outputsModule.initialize(services));

    JsonDocument stripOutputDocument = lumalink::cloneOutputDocument(stripDocument);
    JsonDocument lightOutputDocument = lumalink::cloneOutputDocument(lightDocument);

    std::unique_ptr<lw::IPixelBus<lw::Color>> stripBus =
        outputFactory.buildBus(stripOutputDocument.as<JsonObjectConst>());
    std::unique_ptr<lw::IPixelBus<lw::Color>> lightBus =
        outputFactory.buildBus(lightOutputDocument.as<JsonObjectConst>());

    TEST_ASSERT_NOT_NULL(stripBus.get());
    TEST_ASSERT_NULL(lightBus.get());
    TEST_ASSERT_EQUAL_UINT32(8, stripBus->pixels().size());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_output_factory_builds_debug_only_output_after_module_registration);
    return UNITY_END();
}

int run_test_a3_output_factory()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
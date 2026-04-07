#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <optional>
#include <string_view>

#include "module/ServiceRegistry.h"
#include "modules/outputs/firmware/OutputsModule.h"
#include "render/OutputFactory.h"
#include "test/support/include/OutputTestBuilders.h"

using LumaLink::MessageDispatchError;
using LumaLink::OutputFactory;
using LumaLink::OutputErrorCode::BuilderNotFound;
using LumaLink::OutputErrorCode::DescriptorInvalid;
using LumaLink::Test::LightOutputOptions;
using LumaLink::Test::StripOutputOptions;

static void localSetUp()
{
}

static void localTearDown()
{
}

static bool issueContains(const std::optional<MessageDispatchError>& issue, std::string_view code,
                          std::string_view messageFragment = {})
{
    if (!issue.has_value())
    {
        return false;
    }

    if (issue->code != code)
    {
        return false;
    }

    return messageFragment.empty() || issue->message.find(messageFragment) != std::string::npos;
}

void test_output_factory_rejects_invalid_descriptors_with_stable_codes()
{
    OutputFactory outputFactory;
    LumaLink::ServiceRegistry services;
    services.set(LumaLink::ServiceRegistry::OutputFactoryServiceTag, &outputFactory);

    LumaLink::OutputsModule outputsModule;
    TEST_ASSERT_TRUE(outputsModule.initialize(services));

    const auto issue = outputFactory.validateConfig(LumaLink::Test::makeStripOutputDefinition(StripOutputOptions{
                                                                                                 .key = "",
                                                                                                 .type = "debug-only",
                                                                                                 .length = 4,
                                                                                             })
                                                        .document.as<JsonObjectConst>());

    TEST_ASSERT_TRUE(issueContains(issue, DescriptorInvalid));
}

void test_output_factory_reports_builder_not_found_for_unsupported_stock_type()
{
    OutputFactory outputFactory;
    const auto issue =
        outputFactory.validateConfig(LumaLink::Test::makeStripOutputDefinition(StripOutputOptions{
                                                                                  .key = "ucs",
                                                                                  .type = "Ucs8903",
                                                                                  .length = 16,
                                                                                  .pin = 3,
                                                                                  .colorOrder = "RGB",
                                                                                  .protocolColorModel = "rgb",
                                                                              })
                                         .document.as<JsonObjectConst>());

    TEST_ASSERT_TRUE(issueContains(issue, BuilderNotFound));
}

void test_output_factory_builds_debug_only_output_after_module_registration()
{
    LumaLink::OutputDefinition stripDocument = LumaLink::Test::makeStripOutputDefinition(StripOutputOptions{
        .key = "main",
        .type = "debug-only",
        .length = 8,
        .pin = 2,
        .colorOrder = "GRB",
        .protocolColorModel = "rgb",
        .frequencyKHz = 800,
    });
    LumaLink::OutputDefinition lightDocument = LumaLink::Test::makeLightOutputDefinition(LightOutputOptions{
        .key = "lamp",
        .driver = "pwm",
        .channelPins = {{'W', 4}, {'C', 5}},
    });

    OutputFactory outputFactory;
    LumaLink::ServiceRegistry services;
    services.set(LumaLink::ServiceRegistry::OutputFactoryServiceTag, &outputFactory);

    LumaLink::OutputsModule outputsModule;
    TEST_ASSERT_TRUE(outputsModule.initialize(services));

    std::unique_ptr<lw::IPixelBus<lw::Color>> stripBus =
        outputFactory.buildBus(stripDocument.document.as<JsonObjectConst>());
    std::unique_ptr<lw::IPixelBus<lw::Color>> lightBus =
        outputFactory.buildBus(lightDocument.document.as<JsonObjectConst>());

    TEST_ASSERT_NOT_NULL(stripBus.get());
    TEST_ASSERT_NULL(lightBus.get());
    TEST_ASSERT_EQUAL_UINT32(8, stripBus->pixels().size());
}

void test_output_factory_accepts_debug_only_with_protocol_specific_fields_present()
{
    LumaLink::ServiceRegistry services;
    OutputFactory outputFactory;
    services.set(LumaLink::ServiceRegistry::OutputFactoryServiceTag, &outputFactory);

    LumaLink::OutputsModule outputsModule;
    TEST_ASSERT_TRUE(outputsModule.initialize(services));

    const auto issue =
        outputFactory.validateConfig(LumaLink::Test::makeStripOutputDefinition(StripOutputOptions{
                                                                                  .key = "main",
                                                                                  .type = "debug-only",
                                                                                  .length = 8,
                                                                                  .pin = 2,
                                                                                  .colorOrder = "WRGB",
                                                                                  .protocolColorModel = "rgb",
                                                                                  .cadence = 9,
                                                                                  .idleHigh = true,
                                                                              })
                                         .document.as<JsonObjectConst>());

    TEST_ASSERT_FALSE(issue.has_value());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_output_factory_rejects_invalid_descriptors_with_stable_codes);
    RUN_TEST(test_output_factory_reports_builder_not_found_for_unsupported_stock_type);
    RUN_TEST(test_output_factory_builds_debug_only_output_after_module_registration);
    RUN_TEST(test_output_factory_accepts_debug_only_with_protocol_specific_fields_present);
    return UNITY_END();
}

int run_test_a3_output_factory()
{
    return LumaLink::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
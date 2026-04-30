#include "ConsolidatedNativeSuite.h"

#include <string>
#include <vector>

#include <unity.h>

#include "Logger.h"
#include "logging/LoggerFactory.h"
#include "logging/LoggerRegistry.h"

using lumalink::LogEvent;
using lumalink::Logger;
using lumalink::LogLevel;

namespace
{

class CaptureEmitter final : public lumalink::logging::IEmitLogMessages
{
    public:
        explicit CaptureEmitter(std::vector<std::string>* received) : received_(received)
        {
        }

        void emit(const std::string& message, const lumalink::logging::EmitterDefinition* definition) const override
        {
                if (received_ == nullptr)
                {
                        return;
                }

                const std::string emitterName = definition != nullptr ? definition->name : std::string("unknown");
                received_->push_back(emitterName + ":" + message);
        }

        std::string_view type() const override
        {
                return "capture";
        }

    private:
        std::vector<std::string>* received_;
};

class CaptureFormatter final : public lumalink::logging::IFormatLogMessages
{
    public:
        std::string format(const LogEvent& event, const lumalink::logging::FormatterDefinition* definition) const override
        {
                const std::string formatterName = definition != nullptr ? definition->name : std::string("unknown");
                return formatterName + ":" + event.message;
        }

        std::string_view type() const override
        {
                return "capture";
        }
};

class RegistryProbe final : public lumalink::logging::LoggerRegistry
{
    public:
        using LoggerRegistry::registerEmitterType;
        using LoggerRegistry::registerFormatterType;
};

int sinkInvocationCount = 0;
LogEvent lastEvent{};

void recordSink(LogEvent& event)
{
    sinkInvocationCount += 1;
    lastEvent = event;
}

void discardSink(LogEvent&)
{
}

} // namespace

static void localSetUp()
{
    sinkInvocationCount = 0;
    lastEvent = {};
}

static void localTearDown()
{
}

void test_nil_log_sink_does_not_invoke_record_sink()
{
    Logger logger("core.test", discardSink);
    logger.log(LogEvent{.level = LogLevel::Info, .message = "discarded"});

    TEST_ASSERT_EQUAL_UINT32(0, sinkInvocationCount);
}

void test_logger_applies_explicit_source_to_formatted_messages()
{
    Logger logger("core.test", recordSink);

    logger.log<LogLevel::Info>("message {}", 7);

    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("core.test", std::string(lastEvent.source).c_str());
    TEST_ASSERT_EQUAL_STRING("message 7", lastEvent.message.c_str());
}

void test_logger_accepts_deferred_message_factory()
{
    Logger logger("core.test", recordSink);

    logger.logIf<LogLevel::Warn>(
        []()
        {
            return std::string{"deferred message"};
        });

    TEST_ASSERT_EQUAL_UINT32(1, sinkInvocationCount);
    TEST_ASSERT_EQUAL_STRING("core.test", std::string(lastEvent.source).c_str());
    TEST_ASSERT_EQUAL_STRING("deferred message", lastEvent.message.c_str());
}

void test_logger_registry_prevents_removing_default_named_entries()
{
    auto registry = lumalink::logging::LoggerRegistry::create();

    registry->removeEmitter("default");
    registry->removeFormatter("default");
    registry->removeLogger("default");

    TEST_ASSERT_TRUE(registry->emitters().find("default") != registry->emitters().end());
    TEST_ASSERT_TRUE(registry->formatters().find("default") != registry->formatters().end());
    TEST_ASSERT_TRUE(registry->sinks().find("default") != registry->sinks().end());
}

void test_registry_logger_factory_falls_back_to_default_emitter_and_formatter()
{
    auto registry = lumalink::logging::LoggerRegistry::create<RegistryProbe>();
    std::vector<std::string> received;

    registry->registerEmitterType(std::make_unique<CaptureEmitter>(&received));
    registry->registerFormatterType(std::make_unique<CaptureFormatter>());

    registry->addOrReplaceEmitter(std::make_unique<lumalink::logging::EmitterDefinition>(
        lumalink::logging::EmitterDefinition{.name = "default", .type = "capture", .delimiter = "\n"}));
    registry->addOrReplaceFormatter(std::make_unique<lumalink::logging::FormatterDefinition>(
        lumalink::logging::FormatterDefinition{.name = "default", .type = "capture"}));
    registry->addOrReplaceLogger(std::make_unique<lumalink::logging::LoggerDefinition>(
        lumalink::logging::LoggerDefinition{.name = "default",
                                            .level = lumalink::LogLevel::Trace,
                                            .emitter = "missing-emitter",
                                            .formatter = "missing-formatter"}));

    lumalink::logging::LoggerFactory factory;
    factory.configure(*registry);

    Logger logger = factory.createLogger("core.test");
    logger.log<LogLevel::Info>("fallback");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("default:default:fallback", received[0].c_str());
}

void test_registry_logger_factory_keeps_configured_named_route_after_registry_removal()
{
    auto registry = lumalink::logging::LoggerRegistry::create<RegistryProbe>();
    std::vector<std::string> received;

    registry->registerEmitterType(std::make_unique<CaptureEmitter>(&received));
    registry->registerFormatterType(std::make_unique<CaptureFormatter>());

    registry->addOrReplaceEmitter(std::make_unique<lumalink::logging::EmitterDefinition>(
        lumalink::logging::EmitterDefinition{.name = "default", .type = "capture", .delimiter = "\n"}));
    registry->addOrReplaceEmitter(std::make_unique<lumalink::logging::EmitterDefinition>(
        lumalink::logging::EmitterDefinition{.name = "render-emitter", .type = "capture", .delimiter = "\n"}));
    registry->addOrReplaceFormatter(std::make_unique<lumalink::logging::FormatterDefinition>(
        lumalink::logging::FormatterDefinition{.name = "default", .type = "capture"}));
    registry->addOrReplaceFormatter(std::make_unique<lumalink::logging::FormatterDefinition>(
        lumalink::logging::FormatterDefinition{.name = "render-formatter", .type = "capture"}));
    registry->addOrReplaceLogger(std::make_unique<lumalink::logging::LoggerDefinition>(
        lumalink::logging::LoggerDefinition{.name = "default",
                                            .level = lumalink::LogLevel::Trace,
                                            .emitter = "default",
                                            .formatter = "default"}));
    registry->addOrReplaceLogger(std::make_unique<lumalink::logging::LoggerDefinition>(
        lumalink::logging::LoggerDefinition{.name = "core.render",
                                            .level = lumalink::LogLevel::Trace,
                                            .emitter = "render-emitter",
                                            .formatter = "render-formatter"}));

    lumalink::logging::LoggerFactory factory;
    factory.configure(*registry);

    registry->removeLogger("core.render");
    registry->removeEmitter("render-emitter");
    registry->removeFormatter("render-formatter");

    Logger logger = factory.createLogger("core.render.loop");
    logger.log<LogLevel::Info>("configured-route");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("render-emitter:render-formatter:configured-route", received[0].c_str());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_nil_log_sink_does_not_invoke_record_sink);
    RUN_TEST(test_logger_applies_explicit_source_to_formatted_messages);
    RUN_TEST(test_logger_accepts_deferred_message_factory);
    RUN_TEST(test_logger_registry_prevents_removing_default_named_entries);
    RUN_TEST(test_registry_logger_factory_falls_back_to_default_emitter_and_formatter);
    RUN_TEST(test_registry_logger_factory_keeps_configured_named_route_after_registry_removal);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
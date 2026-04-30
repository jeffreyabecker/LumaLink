#include "ConsolidatedNativeSuite.h"

#include <string>
#include <vector>

#include <unity.h>

#include "Logger.h"
#include "LoggerFactory.h"
#include "NativeLoggerFactory.h"
#include "logging/LoggerFactory.h"
#include "logging/LoggerRegistry.h"

using lumalink::LogEvent;
using lumalink::Logger;
using lumalink::LoggerFactoryBase;
using lumalink::LogLevel;

namespace
{

class PrefixRoutingLoggerFactory final : public lumalink::logging::ConfigedLoggerFactory
{
  public:
    PrefixRoutingLoggerFactory() : ConfigedLoggerFactory([]() { return lumalink::platform::time::MonotonicMillis{}; })
    {
    }

    void configureSinks(const std::vector<std::string>& sinkNames, std::vector<std::string>* received)
    {
        received_ = received;
        loggerConfigs_.clear();
        emitterConfigs_.clear();
        formatterConfigs_.clear();

        auto formatterConfig = std::make_unique<lumalink::logging::FormatterConfig>();
        formatterConfig->name = "default";
        formatterConfig->type = "capture";
        addOrReplaceFormatterConfig(std::move(formatterConfig));

        for (const std::string& sinkName : sinkNames)
        {
            auto emitterConfig = std::make_unique<lumalink::logging::EmitterConfig>();
            emitterConfig->name = sinkName;
            emitterConfig->type = "capture";
            addOrReplaceEmitterConfig(std::move(emitterConfig));

            auto sinkConfig = std::make_unique<lumalink::logging::SinkConfig>();
            sinkConfig->name = sinkName;
            sinkConfig->level = lumalink::LogLevel::Trace;
            sinkConfig->emitter = sinkName;
            sinkConfig->formatter = "default";
            addOrReplaceSinkConfig(std::move(sinkConfig));
        }

        materializeSinksFromConfigs();
    }

  protected:
    void installDefaultConfigs() override
    {
    }

    lumalink::logging::LogEmitter materializeEmitter(const lumalink::logging::EmitterConfig* config) override
    {
        const std::string sinkName = config != nullptr ? config->name : std::string("unknown");
        return [this, sinkName](const std::string& message)
        {
            if (received_ != nullptr)
            {
                received_->push_back(sinkName + ":" + message);
            }
        };
    }

    lumalink::logging::LogFormatter materializeFormatter(const lumalink::logging::FormatterConfig* config) override
    {
        (void)config;
        return [](const LogEvent& event) { return event.message; };
    }

    std::unique_ptr<lumalink::logging::EmitterConfig> parseEmitter(const std::string& emitterName,
                                                                   const JsonObjectConst& emitterConfig) override
    {
        (void)emitterName;
        (void)emitterConfig;
        return nullptr;
    }

    std::unique_ptr<lumalink::logging::FormatterConfig> parseFormatter(const std::string& formatterName,
                                                                       const JsonObjectConst& formatterConfig) override
    {
        (void)formatterName;
        (void)formatterConfig;
        return nullptr;
    }

  private:
    std::vector<std::string>* received_ = nullptr;
};

class BaseConfiguredLoggerFactoryProbe final : public lumalink::logging::ConfigedLoggerFactory
{
  public:
    BaseConfiguredLoggerFactoryProbe()
        : ConfigedLoggerFactory([]() { return lumalink::platform::time::MonotonicMillis{}; })
    {
    }

    using ConfigedLoggerFactory::materializeEmitter;
    using ConfigedLoggerFactory::materializeFormatter;
    using ConfigedLoggerFactory::materializeSinksFromConfigs;
    using ConfigedLoggerFactory::parseEmitter;
    using ConfigedLoggerFactory::parseFormatter;

    const auto& loggerConfigs() const
    {
        return loggerConfigs_;
    }
};

class NativeLoggerFactoryProbe final : public lumalink::native_runtime::logging::NativeLoggerFactory
{
    public:
        using NativeLoggerFactory::materializeFormatter;
        using NativeLoggerFactory::parseFormatter;
};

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

void test_logger_factory_uses_first_matching_sink()
{
    LoggerFactoryBase factory;
    Logger logger = factory.createLogger("core.test");
    std::vector<std::string> received;

    factory.addSink("first",
                    [&received](LogEvent& event) { received.push_back("first:" + event.message); });
    factory.addSink("second",
                    [&received](LogEvent& event) { received.push_back("second:" + event.message); });

    logger.log<LogLevel::Info>("routed");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("first:routed", received[0].c_str());
}

void test_logger_factory_uses_first_accepting_sink_in_registration_order()
{
    LoggerFactoryBase factory;
    Logger noisyLogger = factory.createLogger("core.noisy");
    Logger quietLogger = factory.createLogger("core.quiet");
    std::vector<std::string> received;

    factory.addSink("default",
                    [&received](LogEvent& event) { received.push_back("default:" + std::string(event.source)); });
    factory.addSink("filtered",
                    [&received](LogEvent& event) { received.push_back("filtered:" + std::string(event.source)); },
                    [](const LogEvent& event)
                    {
                        return event.source != "core.noisy" || event.level >= LogLevel::Error;
                    });

    noisyLogger.log<LogLevel::Warn>("suppressed");
    quietLogger.log<LogLevel::Warn>("accepted");
    noisyLogger.log<LogLevel::Error>("accepted");

    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("default:core.noisy", received[0].c_str());
    TEST_ASSERT_EQUAL_STRING("default:core.quiet", received[1].c_str());
    TEST_ASSERT_EQUAL_STRING("default:core.noisy", received[2].c_str());
}

void test_configured_logger_factory_prefers_longest_matching_prefix_sink()
{
    PrefixRoutingLoggerFactory factory;
    std::vector<std::string> received;
    factory.configureSinks({"core", "core.rendering", "core.rendering.loop"}, &received);

    Logger logger = factory.createLogger("core.rendering.loop-start");
    logger.log<LogLevel::Info>("tick");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("core.rendering.loop:tick", received[0].c_str());
}

void test_logger_factory_replaces_existing_sink_with_same_name()
{
    LoggerFactoryBase factory;
    Logger logger = factory.createLogger("core.test");
    std::vector<std::string> received;

    factory.addSink("shared",
                    [&received](LogEvent& event) { received.push_back("first:" + event.message); });
    factory.addSink("shared",
                    [&received](LogEvent& event) { received.push_back("second:" + event.message); });

    logger.log<LogLevel::Info>("updated");

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(received.size()));
    TEST_ASSERT_EQUAL_STRING("second:updated", received[0].c_str());
}

void test_native_logger_factory_supports_empty_formatter_config()
{
    BaseConfiguredLoggerFactoryProbe factory;

    JsonDocument formatterDocument;
    formatterDocument["type"] = "empty";

    std::unique_ptr<lumalink::logging::FormatterConfig> config =
        factory.parseFormatter("muted", formatterDocument.as<JsonObjectConst>());

    TEST_ASSERT_NOT_NULL(config.get());
    TEST_ASSERT_EQUAL_STRING("empty", config->type.c_str());

    const lumalink::logging::LogFormatter formatter = factory.materializeFormatter(config.get());
    const std::string formatted = formatter(LogEvent{.level = LogLevel::Info, .source = "core.test", .message = "x"});

    TEST_ASSERT_TRUE(formatted.empty());
}

void test_base_configured_logger_factory_supports_nil_emitter_config()
{
    BaseConfiguredLoggerFactoryProbe factory;

    JsonDocument emitterDocument;
    emitterDocument["type"] = "nil";

    std::unique_ptr<lumalink::logging::EmitterConfig> config =
        factory.parseEmitter("muted", emitterDocument.as<JsonObjectConst>());

    TEST_ASSERT_NOT_NULL(config.get());
    TEST_ASSERT_EQUAL_STRING("nil", config->type.c_str());

    const lumalink::logging::LogEmitter emitter = factory.materializeEmitter(config.get());
    TEST_ASSERT_TRUE(static_cast<bool>(emitter));
    emitter("discarded");
}

void test_base_configured_logger_factory_installs_noop_defaults_when_empty()
{
    BaseConfiguredLoggerFactoryProbe factory;

    factory.materializeSinksFromConfigs();

    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(factory.loggerConfigs().size()));

    Logger logger = factory.createLogger("core.test");
    logger.log<LogLevel::Info>("discarded");
}

void test_native_logger_factory_supports_colored_console_formatter_config()
{
    NativeLoggerFactoryProbe factory;

    JsonDocument formatterDocument;
    formatterDocument["type"] = "colored-console";

    std::unique_ptr<lumalink::logging::FormatterConfig> config =
        factory.parseFormatter("default", formatterDocument.as<JsonObjectConst>());

    TEST_ASSERT_NOT_NULL(config.get());
    TEST_ASSERT_EQUAL_STRING("colored-console", config->type.c_str());

    const lumalink::logging::LogFormatter formatter = factory.materializeFormatter(config.get());
    TEST_ASSERT_TRUE(static_cast<bool>(formatter));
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
    RUN_TEST(test_logger_factory_uses_first_matching_sink);
    RUN_TEST(test_logger_factory_uses_first_accepting_sink_in_registration_order);
    RUN_TEST(test_configured_logger_factory_prefers_longest_matching_prefix_sink);
    RUN_TEST(test_logger_factory_replaces_existing_sink_with_same_name);
    RUN_TEST(test_native_logger_factory_supports_empty_formatter_config);
    RUN_TEST(test_base_configured_logger_factory_supports_nil_emitter_config);
    RUN_TEST(test_base_configured_logger_factory_installs_noop_defaults_when_empty);
    RUN_TEST(test_native_logger_factory_supports_colored_console_formatter_config);
    RUN_TEST(test_logger_registry_prevents_removing_default_named_entries);
    RUN_TEST(test_registry_logger_factory_falls_back_to_default_emitter_and_formatter);
    RUN_TEST(test_registry_logger_factory_keeps_configured_named_route_after_registry_removal);
    return UNITY_END();
}

int run_test_a8_logger()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
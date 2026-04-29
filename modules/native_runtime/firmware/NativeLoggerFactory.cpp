#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "NativeLoggerFactory.h"

#include <ArduinoJson.h>

#include <fstream>
#include <iostream>
#include <iterator>

namespace lumalink
{
namespace native_runtime
{
namespace logging
{

using lumalink::logging::makeColoredConsoleFormatter;

struct ConsoleEmitterConfig : public lumalink::logging::EmitterConfig
{
    static constexpr std::string_view TypeToken = "console";
    std::string stream = "log";
};

struct ColoredConsoleFormatterConfig : public lumalink::logging::FormatterConfig
{
    static constexpr std::string_view TypeToken = "colored-console";
};

} // namespace logging
} // namespace native_runtime
} // namespace lumalink

namespace lumalink::logging
{

template <> struct EmitterConfigParser<lumalink::native_runtime::logging::ConsoleEmitterConfig>
{
    static std::unique_ptr<lumalink::native_runtime::logging::ConsoleEmitterConfig>
    parse(const std::string& emitterName, const JsonObjectConst& emitterConfig)
    {
        auto result = std::make_unique<lumalink::native_runtime::logging::ConsoleEmitterConfig>();
        populateBaseEmitterConfig(*result, emitterName, emitterConfig);

        if (emitterConfig["stream"].is<std::string_view>())
        {
            result->stream = std::string(emitterConfig["stream"].as<std::string_view>());
        }

        return result;
    }
};

} // namespace lumalink::logging

namespace lumalink
{
namespace native_runtime
{
namespace logging
{

namespace
{

std::shared_ptr<std::ostream> makeStream(std::string_view streamName)
{
    if (streamName == "err")
    {
        return std::shared_ptr<std::ostream>(&std::cerr, [](std::ostream*) {});
    }

    if (streamName == "out")
    {
        return std::shared_ptr<std::ostream>(&std::cout, [](std::ostream*) {});
    }

    return std::shared_ptr<std::ostream>(&std::clog, [](std::ostream*) {});
}
} // namespace

NativeLoggerFactory::NativeLoggerFactory(TimestampProvider timestampProvider)
    : ConfigedLoggerFactory(std::move(timestampProvider))
{
    materializeSinksFromConfigs();
}

bool NativeLoggerFactory::installFromPayload(std::string_view payload)
{
    JsonDocument doc;
    const DeserializationError error = deserializeJson(doc, payload.data(), payload.size());
    if (error != DeserializationError::Ok)
    {
        systemLogger().log<LogLevel::Error>("Failed to parse logger config JSON: {}", error.c_str());
        return false;
    }

    if (!doc.is<JsonObjectConst>())
    {
        systemLogger().log<LogLevel::Error>("Logger config root must be a JSON object");
        return false;
    }

    loggerConfigs_.clear();
    emitterConfigs_.clear();
    formatterConfigs_.clear();
    if (!ConfigedLoggerFactory::installFromPayload(doc))
    {
        return false;
    }


    return true;
}

bool NativeLoggerFactory::installFromFile(const std::filesystem::path& configFile)
{
    if (!std::filesystem::exists(configFile))
    {
        systemLogger().log<LogLevel::Info>("Logger config not found; using defaults: {}",
                                           configFile.generic_string());
        return true;
    }

    std::ifstream stream(configFile, std::ios::binary);
    if (!stream.is_open())
    {
        systemLogger().log<LogLevel::Error>("Failed to open logger config: {}", configFile.generic_string());
        return false;
    }

    const std::string payload((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    return installFromPayload(payload);
}

void NativeLoggerFactory::installDefaultConfigs()
{
    auto consoleConfig = std::make_unique<ConsoleEmitterConfig>();
    consoleConfig->name = "default";
    consoleConfig->type = std::string(ConsoleEmitterConfig::TypeToken);
    consoleConfig->stream = "log";
    consoleConfig->delimiter = std::string("\n");
    addOrReplaceEmitterConfig(std::move(consoleConfig));

    auto formatterConfig = std::make_unique<ColoredConsoleFormatterConfig>();
    formatterConfig->name = "default";
    formatterConfig->type = std::string(ColoredConsoleFormatterConfig::TypeToken);
    addOrReplaceFormatterConfig(std::move(formatterConfig));
}



lumalink::logging::LogEmitter NativeLoggerFactory::buildEmitter(std::shared_ptr<std::ostream> stream,
                                                                std::string delimiter)
{
    auto mutex = std::make_shared<std::mutex>();
    return [stream, mutex = std::move(mutex), delimiter = std::move(delimiter)](const std::string& message)
    {
        std::lock_guard<std::mutex> lock(*mutex);
        if (stream != nullptr && stream->good())
        {
            (*stream) << message;
            (*stream) << delimiter;
            stream->flush();
        }
    };
}

lumalink::logging::LogEmitter NativeLoggerFactory::materializeEmitter(const lumalink::logging::EmitterConfig* config)
{
    if (const lumalink::logging::LogEmitter emitter = ConfigedLoggerFactory::materializeEmitter(config))
    {
        return emitter;
    }

    if (config == nullptr || config->type.empty() || config->type == ConsoleEmitterConfig::TypeToken)
    {
        const ConsoleEmitterConfig* consoleConfig = static_cast<const ConsoleEmitterConfig*>(config);
        const std::string_view streamName = consoleConfig != nullptr ? std::string_view(consoleConfig->stream) : "log";
        const std::string delimiter =
            consoleConfig && consoleConfig->delimiter.has_value() ? *consoleConfig->delimiter : std::string("\n");
        return buildEmitter(makeStream(streamName), delimiter);
    }

    return {};
}

lumalink::logging::LogFormatter
NativeLoggerFactory::materializeFormatter(const lumalink::logging::FormatterConfig* config)
{
    if (const lumalink::logging::LogFormatter formatter = ConfigedLoggerFactory::materializeFormatter(config))
    {
        return formatter;
    }

    if (config != nullptr && config->type == "colored-console")
    {
        return lumalink::logging::makeColoredConsoleFormatter();
    }

    return {};
}

std::unique_ptr<lumalink::logging::EmitterConfig>
NativeLoggerFactory::parseEmitter(const std::string& emitterName, const JsonObjectConst& emitterConfig)
{
    std::unique_ptr<lumalink::logging::EmitterConfig> config = ConfigedLoggerFactory::parseEmitter(emitterName,
                                                                                                    emitterConfig);

    if (config)
    {
        return config;
    }

    config = lumalink::logging::parseKnownEmitterConfigByType<ConsoleEmitterConfig>(emitterName, emitterConfig);

    if (config)
    {
        return config;
    }

    const std::string_view type = emitterConfig["type"].as<std::string_view>();
    systemLogger().log<LogLevel::Warn>("Emitter config for `{}` uses unsupported type `{}`", emitterName, type);
    return nullptr;
}

std::unique_ptr<lumalink::logging::FormatterConfig>
NativeLoggerFactory::parseFormatter(const std::string& formatterName, const JsonObjectConst& formatterConfig)
{
    std::unique_ptr<lumalink::logging::FormatterConfig> config = ConfigedLoggerFactory::parseFormatter(formatterName,
                                                                                                        formatterConfig);

    if (config)
    {
        return config;
    }

    config = lumalink::logging::parseKnownFormatterConfigByType<ColoredConsoleFormatterConfig>(formatterName,
                                                                                                formatterConfig);

    if (config)
    {
        return config;
    }

    const std::string_view type = formatterConfig["type"].as<std::string_view>();
    systemLogger().log<LogLevel::Warn>("Formatter config for `{}` uses unsupported type `{}`", formatterName, type);
    return nullptr;
}

} // namespace logging
} // namespace native_runtime
} // namespace lumalink

#endif

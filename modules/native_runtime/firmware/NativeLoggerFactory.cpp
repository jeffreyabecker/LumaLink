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

using lumalink::logging::formatLogEvent;
using lumalink::logging::makeColoredConsoleFormatter;

namespace
{
struct ConsoleEmitterConfig : public lumalink::logging::EmitterConfig
{
    std::string stream = "log";
};

struct FileEmitterConfig : public lumalink::logging::EmitterConfig
{
    std::string filePath;
    bool append = true;
};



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

std::shared_ptr<std::ostream> openStream(const std::filesystem::path& path, bool append)
{
    std::ios_base::openmode mode = std::ios::out;
    if (append)
    {
        mode |= std::ios::app;
    }

    auto stream = std::make_shared<std::ofstream>(path, mode);
    if (!stream->is_open())
    {
        return nullptr;
    }

    return std::static_pointer_cast<std::ostream>(stream);
}

} // namespace

NativeLoggerFactory::NativeLoggerFactory( TimestampProvider timestampProvider)
    : ConfigedLoggerFactory(std::move(timestampProvider))
{
    materializeSinksFromConfigs();
}

bool NativeLoggerFactory::installFromPayload(std::string_view payload, std::vector<std::string>& diagnostics)
{
    JsonDocument doc;
    const DeserializationError error = deserializeJson(doc, payload.data(), payload.size());
    if (error != DeserializationError::Ok)
    {
        diagnostics.push_back("Failed to parse logger config JSON: " + std::string(error.c_str()));
        return false;
    }

    if (!doc.is<JsonObjectConst>())
    {
        diagnostics.push_back("Logger config root must be a JSON object");
        return false;
    }

    materializeSinksFromConfigs();
    return true;
}

bool NativeLoggerFactory::installFromFile(const std::filesystem::path& configFile,
                                          std::vector<std::string>& diagnostics)
{
    if (!std::filesystem::exists(configFile))
    {
        diagnostics.push_back("Logger config is missing: " + configFile.generic_string());
        return false;
    }

    std::ifstream stream(configFile, std::ios::binary);
    if (!stream.is_open())
    {
        diagnostics.push_back("Failed to open logger config: " + configFile.generic_string());
        return false;
    }

    const std::string payload((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    return installFromPayload(payload, diagnostics);
}

void NativeLoggerFactory::installDefaultConfigs()
{
    auto consoleConfig = std::make_unique<ConsoleEmitterConfig>();
    consoleConfig->type = "console";
    consoleConfig->stream = "log";
    consoleConfig->delimiter = std::string("\n");
    emitterConfigs_["default"] = std::move(consoleConfig);
    formatterConfigs_["default"] = std::make_unique<::lumalink::logging::FormatterConfig>();
    formatterConfigs_["default"]->type = "colored-console";
}

void NativeLoggerFactory::materializeSinksFromConfigs()
{
    systemLogger_ = nullptr;
    sinks_.clear();
    emitters_.clear();
    formatters_.clear();
    loggerConfigs_.clear();
    emitterConfigs_.clear();
    formatterConfigs_.clear();

    installDefaultConfigs();

    for (const auto& [emitterName, emitterConfig] : emitterConfigs_)
    {
        emitters_[emitterName] = materializeEmitter(emitterConfig.get());
    }

    for (const auto& [formatterName, formatterConfig] : formatterConfigs_)
    {
        formatters_[formatterName] = materializeFormatter(formatterConfig.get());
    }

    const ::lumalink::logging::LogEmitter emitter = emitters_["default"];
    const ::lumalink::logging::LogFormatter formatter = formatters_["default"];
    addSink(
        "default", [emitter, formatter](const LogEvent& event) { emitter(formatter(event)); },
        [](const LogEvent&) { return true; });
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
    if (config == nullptr || config->type == "console")
    {
        const ConsoleEmitterConfig* consoleConfig = static_cast<const ConsoleEmitterConfig*>(config);
        const std::string_view streamName = consoleConfig != nullptr ? std::string_view(consoleConfig->stream) : "log";
        const std::string delimiter = consoleConfig && consoleConfig->delimiter.has_value() ? *consoleConfig->delimiter
                                                                                           : std::string("\n");
        return buildEmitter(makeStream(streamName), delimiter);
    }

    return [](const std::string&) {};
}

lumalink::logging::LogFormatter
NativeLoggerFactory::materializeFormatter(const lumalink::logging::FormatterConfig* config)
{
    if (config != nullptr && config->type == "colored-console")
    {
        return lumalink::logging::makeColoredConsoleFormatter();
    }

    return lumalink::logging::makeDefaultFormatter();
}

std::unique_ptr<lumalink::logging::EmitterConfig>
NativeLoggerFactory::parseEmitter(const std::string& emitterName, const JsonObjectConst& emitterConfig)
{
    auto config = std::make_unique<ConsoleEmitterConfig>();
    config->name = emitterName;
    if (emitterConfig.containsKey("stream") && emitterConfig["stream"].is<std::string_view>())
    {
        config->stream = std::string(emitterConfig["stream"].as<std::string_view>());
    }
    if (emitterConfig.containsKey("delimiter"))
    {
        if (emitterConfig["delimiter"].is<std::string_view>())
        {
            config->delimiter = std::string(emitterConfig["delimiter"].as<std::string_view>());
        }
        else if (emitterConfig["delimiter"].is<const char*>())
        {
            config->delimiter = std::string(emitterConfig["delimiter"].as<const char*>());
        }
    }
    return config;
}

std::unique_ptr<lumalink::logging::FormatterConfig>
NativeLoggerFactory::parseFormatter(const std::string& formatterName, const JsonObjectConst& formatterConfig)
{
    auto config = std::unique_ptr<::lumalink::logging::FormatterConfig>(new ::lumalink::logging::FormatterConfig());
    config->name = formatterName;
    if (formatterConfig.containsKey("type") && formatterConfig["type"].is<std::string_view>())
    {
        config->type = std::string(formatterConfig["type"].as<std::string_view>());
    }
    return config;
}

} // namespace logging
} // namespace native_runtime
} // namespace lumalink

#endif

#include "LoggerFactory.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <unordered_map>
#include <ranges>

namespace lumalink
{

LoggerFactory::LoggerFactory(TimestampProvider timestampProvider) : timestampProvider_(std::move(timestampProvider))
{
}

void LoggerFactory::addSink(std::string_view name, SinkCallback callback, LogFilter filter)
{
    if (!callback)
    {
        return;
    }

    if (!filter)
    {
        filter = [](const LogEvent&) { return true; };
    }

    LoggerSinkEntry entry{std::string(name), std::move(callback), std::move(filter)};
    for (LoggerSinkEntry& existing : sinks_)
    {
        if (existing.name == entry.name)
        {
            existing = std::move(entry);
            return;
        }
    }
    sinks_.push_back(std::move(entry));
}

void LoggerFactory::log(LogEvent& event)
{
    event.timestamp = timestampProvider_();
    for (const LoggerSinkEntry& entry : sinks_)
    {
        if (!entry.filter || entry.filter(event))
        {
            entry.callback(event);
            return;
        }
    }
}

Logger LoggerFactory::createLogger(std::string_view source)
{
    return Logger(source,
                  [this, source](LogEvent& event)
                  {
                      event.source = source;
                      log(event);
                  });
}

namespace logging
{

LogEmitter nilEmitter()
{
    return [](const std::string&) {};
}

std::string_view logLevelName(const LogLevel level)
{
    switch (level)
    {
        case LogLevel::Trace:
            return "TRACE";
        case LogLevel::Debug:
            return "DEBUG";
        case LogLevel::Info:
            return "INFO";
        case LogLevel::Warn:
            return "WARN";
        case LogLevel::Error:
            return "ERROR";
        case LogLevel::Critical:
            return "CRITICAL";
        default:
            return "UNKNOWN";
    }
}

std::string formatLogEvent(const LogEvent& event)
{
    std::string source(event.source);
    if (source.empty())
    {
        source = "unspecified";
    }

    std::string line;
    line.reserve(32 + event.message.size());
    line += '[';
    line += logLevelName(event.level);
    line += "] ";
    line += source;
    line += ": ";
    line += event.message;
    return line;
}
std::string formatEmpty(const LogEvent& event)
{
    (void)event;
    return std::string();
}
LogFormatter makeEmptyFormatter()
{
    return [](const LogEvent& event) { return formatEmpty(event); };
}

std::string formatColoredConsole(const LogEvent& event)
{
    const char* color = "\x1b[0m";
    switch (event.level)
    {
        case LogLevel::Trace:
            color = "\x1b[90m";
            break;
        case LogLevel::Debug:
            color = "\x1b[36m";
            break;
        case LogLevel::Info:
            color = "\x1b[32m";
            break;
        case LogLevel::Warn:
            color = "\x1b[33m";
            break;
        case LogLevel::Error:
            color = "\x1b[31m";
            break;
        case LogLevel::Critical:
            color = "\x1b[1;31m";
            break;
        default:
            break;
    }

    std::string source(event.source);
    if (source.empty())
    {
        source = "unspecified";
    }

    std::string line;
    line.reserve(64 + event.message.size());
    line += color;
    line += '[';
    line += logLevelName(event.level);
    line += "] ";
    line += source;
    line += ": ";
    line += event.message;
    line += "\x1b[0m";
    return line;
}

LogFormatter makeDefaultFormatter()
{
    return [](const LogEvent& event) { return formatLogEvent(event); };
}

LogFormatter makeColoredConsoleFormatter()
{
    return [](const LogEvent& event) { return formatColoredConsole(event); };
}

LogLevel parseLogLevel(std::string_view value)
{
    using lumalink::LogLevel;

    if (value == "trace")
    {
        return LogLevel::Trace;
    }

    if (value == "debug")
    {
        return LogLevel::Debug;
    }

    if (value == "info")
    {
        return LogLevel::Info;
    }

    if (value == "warn" || value == "warning")
    {
        return LogLevel::Warn;
    }

    if (value == "error")
    {
        return LogLevel::Error;
    }

    if (value == "critical")
    {
        return LogLevel::Critical;
    }

    return lumalink::CompileTimeLogMinLevel;
}

ConfigedLoggerFactory::ConfigedLoggerFactory(TimestampProvider timestampProvider)
    : LoggerFactory(std::move(timestampProvider))
{
}

bool ConfigedLoggerFactory::installFromPayload(const JsonDocument& doc)
{
    if (!doc.is<JsonObjectConst>())
    {
        systemLogger().log<LogLevel::Warn>("Logger config root must be a JSON object");
        return false;
    }

    if (doc["emitters"].is<JsonObjectConst>())
    {
        for (const JsonPairConst pair : doc["emitters"].as<JsonObjectConst>())
        {
            const std::string emitterName = pair.key().c_str();
            if (!pair.value().is<JsonObjectConst>())
            {
                systemLogger().log<LogLevel::Warn>("Emitter config for `{}` must be a JSON object", emitterName);
                continue;
            }

            const JsonObjectConst emitterConfig = pair.value().as<JsonObjectConst>();
            if (!emitterConfig["type"].is<std::string_view>())
            {
                systemLogger().log<LogLevel::Warn>("Emitter config for `{}` must contain a string `type` field",
                                                   emitterName);
                continue;
            }

            std::unique_ptr<EmitterConfig> config = parseEmitter(emitterName, emitterConfig);
            if (config)
            {
                emitterConfigs_[emitterName] = std::move(config);
            }
        }
    }

    if (doc["formatters"].is<JsonObjectConst>())
    {
        for (const JsonPairConst pair : doc["formatters"].as<JsonObjectConst>())
        {
            const std::string formatterName = pair.key().c_str();
            if (!pair.value().is<JsonObjectConst>())
            {
                systemLogger().log<LogLevel::Warn>("Formatter config for `{}` must be a JSON object", formatterName);
                continue;
            }

            const JsonObjectConst formatterConfig = pair.value().as<JsonObjectConst>();
            if (!formatterConfig["type"].is<std::string_view>())
            {
                systemLogger().log<LogLevel::Warn>("Formatter config for `{}` must contain a string `type` field",
                                                   formatterName);
                continue;
            }

            std::unique_ptr<FormatterConfig> config = parseFormatter(formatterName, formatterConfig);
            if (config)
            {
                formatterConfigs_[formatterName] = std::move(config);
            }
        }
    }

    if (doc["sinks"].is<JsonObjectConst>())
    {
        for (const JsonPairConst pair : doc["sinks"].as<JsonObjectConst>())
        {
            const std::string sinkName = pair.key().c_str();
            if (!pair.value().is<JsonObjectConst>())
            {
                systemLogger().log<LogLevel::Warn>("Sink config for `{}` must be a JSON object", sinkName);
                continue;
            }

            const JsonObjectConst sinkConfig = pair.value().as<JsonObjectConst>();
            SinkConfig config = parseSinkConfig(sinkName, sinkConfig);
            loggerConfigs_[sinkName] = std::move(config);
        }
    }
    materializeSinksFromConfigs();
    return true;
}

Logger& ConfigedLoggerFactory::systemLogger()
{
    if (!systemLogger_)
    {
        systemLogger_ = std::make_unique<Logger>("system", [this](LogEvent& event) { log(event); });
    }

    return *systemLogger_;
}

LogEmitter ConfigedLoggerFactory::materializeEmitter(const EmitterConfig* config)
{
    if (config != nullptr && config->type == NilEmitterConfig::TypeToken)
    {
        return nilEmitter();
    }

    return {};
}

LogFormatter ConfigedLoggerFactory::materializeFormatter(const FormatterConfig* config)
{
    if (config != nullptr && config->type == EmptyFormatterConfig::TypeToken)
    {
        return makeEmptyFormatter();
    }

    return {};
}

std::unique_ptr<EmitterConfig> ConfigedLoggerFactory::parseEmitter(const std::string& emitterName,
                                                                   const JsonObjectConst& emitterConfig)
{
    return parseKnownEmitterConfigByType<NilEmitterConfig>(emitterName, emitterConfig);
}

std::unique_ptr<FormatterConfig> ConfigedLoggerFactory::parseFormatter(const std::string& formatterName,
                                                                       const JsonObjectConst& formatterConfig)
{
    return parseKnownFormatterConfigByType<EmptyFormatterConfig>(formatterName, formatterConfig);
}

void ConfigedLoggerFactory::materializeSinksFromConfigs()
{
    systemLogger_ = nullptr;
    sinks_.clear();
    emitters_.clear();
    formatters_.clear();
    if (loggerConfigs_.empty())
    {
        installDefaultConfigs();
    }

    for (const auto& [emitterName, emitterConfig] : emitterConfigs_)
    {
        emitters_[emitterName] = materializeEmitter(emitterConfig.get());
    }

    for (const auto& [formatterName, formatterConfig] : formatterConfigs_)
    {
        formatters_[formatterName] = materializeFormatter(formatterConfig.get());
    }
    std::vector<SinkConfig*> loggerConfigs;
    loggerConfigs.reserve(loggerConfigs_.size());
    for (auto& cfg : loggerConfigs_ | std::views::values)
    {
        loggerConfigs.push_back(&cfg);
    }

    std::ranges::sort(loggerConfigs,
                      [](const SinkConfig* a, const SinkConfig* b)
                      {
                          const bool a_default = (a->name == "default");
                          const bool b_default = (b->name == "default");

                          if (a_default != b_default)
                          {
                              return !a_default;
                          }

                          if (a->name.size() != b->name.size())
                          {
                              return a->name.size() > b->name.size();
                          }

                          return a->name < b->name;
                      });
    for (const auto& loggerConfig : loggerConfigs)
    {
        LogEmitter emitter;
        if (emitters_.find(loggerConfig->emitter) == emitters_.end())
        {
            systemLogger().log<LogLevel::Warn>("Emitter `{}` for sink `{}` not found; using default emitter",
                                               loggerConfig->emitter, loggerConfig->name);
            emitter = emitters_["default"];
        }
        else
        {
            emitter = emitters_[loggerConfig->emitter];
        }

        LogFormatter formatter;
        if (formatters_.find(loggerConfig->formatter) == formatters_.end())
        {
            systemLogger().log<LogLevel::Warn>("Formatter `{}` for sink `{}` not found; using default formatter",
                                               loggerConfig->formatter, loggerConfig->name);
            formatter = formatters_["default"];
        }
        else
        {
            formatter = formatters_[loggerConfig->formatter];
        }

        const LogFilter filter = materializeFilter(*loggerConfig);
        addSink(
            loggerConfig->name, [emitter, formatter](const LogEvent& event) { emitter(formatter(event)); },
            std::move(filter));
    }

    systemLogger().log<LogLevel::Trace>("Logger configuration reloaded with {} emitters, {} formatters, and {} loggers",
                                        emitters_.size(), formatters_.size(), loggerConfigs_.size());
}

SinkConfig ConfigedLoggerFactory::parseSinkConfig(const std::string& sinkName, const JsonObjectConst& sinkConfig)
{
    SinkConfig config;
    config.name = sinkName;

    const std::string_view emitterName = sinkConfig["emitter"] | "default";
    config.emitter = std::string(emitterName);

    const std::string_view formatterName = sinkConfig["formatter"] | "default";
    config.formatter = std::string(formatterName);

    const std::string_view levelToken = sinkConfig["level"] | "";
    config.level = parseLogLevel(levelToken);
    return config;
}

LogFilter ConfigedLoggerFactory::materializeFilter(const SinkConfig& config)
{
    if (config.name == "default")
    {
        return [](const LogEvent& event) { return true; };
    }

    return [minLevel = config.level, prefix = config.name](const LogEvent& event)
    { return event.source.starts_with(prefix); };
}

} // namespace logging

} // namespace lumalink

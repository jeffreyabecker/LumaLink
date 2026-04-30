#pragma once
#include "Logger.h"
#include <concepts>
#include <string>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <vector>
#include <string_view>

#include <ArduinoJson.h>

namespace lumalink
{
using TimestampProvider = std::function<platform::time::MonotonicMillis()>;
using LogFilter = std::function<bool(const LogEvent&)>;
class LoggerFactoryBase : public ILoggerFactory
{
  public:
    explicit LoggerFactoryBase(TimestampProvider timestampProvider = []() { return platform::time::MonotonicMillis{}; });
    void addSink(std::string_view name, LoggerInvocation callback, LogFilter filter = {});
    void log(LogEvent& event);
    Logger createLogger(std::string_view source) override;

  private:
    struct LoggerSinkEntry
    {
        std::string name;
        LoggerInvocation callback;
        LogFilter filter;
        bool operator==(const LoggerSinkEntry& other) const
        {
            return callback.target_type() == other.callback.target_type() &&
                   filter.target_type() == other.filter.target_type();
        }
    };

  protected:
    TimestampProvider timestampProvider_;
    std::vector<LoggerSinkEntry> sinks_{};
};

namespace logging
{
using LogFormatter = std::function<std::string(const LogEvent&)>;
using LogEmitter = std::function<void(const std::string&)>;
LogEmitter nilEmitter();
std::string_view logLevelName(LogLevel level);
std::string formatLogEvent(const LogEvent& event);
std::string formatColoredConsole(const LogEvent& event);
std::string formatEmpty(const LogEvent& event);
LogFormatter makeDefaultFormatter();
LogFormatter makeColoredConsoleFormatter();
LogFormatter makeEmptyFormatter();

struct EmitterConfig
{
    std::string name;
    std::string type;
    std::optional<std::string> delimiter;
};

struct NilEmitterConfig : public EmitterConfig
{
    static constexpr std::string_view TypeToken = "nil";
};

struct FormatterConfig
{
    std::string name;
    std::string type;
};

struct EmptyFormatterConfig : public FormatterConfig
{
    static constexpr std::string_view TypeToken = "empty";
};

struct SinkConfig
{
    std::string name;
    lumalink::LogLevel level;
    std::string emitter;
    std::string formatter;
};
lumalink::LogLevel parseLogLevel(std::string_view value);
class ConfigedLoggerFactory : public LoggerFactoryBase
{
  public:
    explicit ConfigedLoggerFactory(TimestampProvider timestampProvider);
    bool installFromPayload(const JsonDocument& doc);
    Logger& systemLogger();

  protected:
    std::vector<std::unique_ptr<SinkConfig>> loggerConfigs_;
    std::vector<std::unique_ptr<EmitterConfig>> emitterConfigs_;
    std::vector<std::unique_ptr<FormatterConfig>> formatterConfigs_;

    std::unique_ptr<Logger> systemLogger_;

    virtual void installDefaultConfigs();
    void materializeSinksFromConfigs();

    void addOrReplaceSinkConfig(std::unique_ptr<SinkConfig> config);
    void removeSinkConfig(std::string_view name);
    void addOrReplaceEmitterConfig(std::unique_ptr<EmitterConfig> config);
    void removeEmitterConfig(std::string_view name);
    void addOrReplaceFormatterConfig(std::unique_ptr<FormatterConfig> config);
    void removeFormatterConfig(std::string_view name);

    virtual LogEmitter materializeEmitter(const EmitterConfig* config);
    virtual LogFormatter materializeFormatter(const FormatterConfig* config);
    virtual LogFilter materializeFilter(const SinkConfig* config);

    virtual std::unique_ptr<EmitterConfig> parseEmitter(const std::string& emitterName,
                                                        const JsonObjectConst& emitterConfig);
    virtual std::unique_ptr<FormatterConfig> parseFormatter(const std::string& formatterName,
                                                            const JsonObjectConst& formatterConfig);
    virtual std::unique_ptr<SinkConfig> parseSinkConfig(const std::string& sinkName, const JsonObjectConst& sinkConfig);
};
template <typename TEmitterConfig>
concept HasConfigTypeToken = requires {
    { TEmitterConfig::TypeToken } -> std::convertible_to<std::string_view>;
};

template <typename TEmitterConfig>
    requires std::derived_from<TEmitterConfig, EmitterConfig> && HasConfigTypeToken<TEmitterConfig>
void populateBaseEmitterConfig(TEmitterConfig& config, const std::string& emitterName,
                               const JsonObjectConst& emitterConfig)
{
    config.name = emitterName;
    config.type = std::string(TEmitterConfig::TypeToken);

    if (emitterConfig["delimiter"].is<std::string_view>())
    {
        config.delimiter = std::string(emitterConfig["delimiter"].as<std::string_view>());
    }
    else if (emitterConfig["delimiter"].is<const char*>())
    {
        config.delimiter = std::string(emitterConfig["delimiter"].as<const char*>());
    }
}

template <typename TFormatterConfig>
    requires std::derived_from<TFormatterConfig, FormatterConfig> && HasConfigTypeToken<TFormatterConfig>
void populateBaseFormatterConfig(TFormatterConfig& config, const std::string& formatterName)
{
    config.name = formatterName;
    config.type = std::string(TFormatterConfig::TypeToken);
}

template <typename TEmitterConfig>
    requires std::derived_from<TEmitterConfig, EmitterConfig> && std::default_initializable<TEmitterConfig> &&
             HasConfigTypeToken<TEmitterConfig>
struct EmitterConfigParser
{
    static std::unique_ptr<TEmitterConfig> parse(const std::string& emitterName, const JsonObjectConst& emitterConfig)
    {
        auto result = std::make_unique<TEmitterConfig>();
        populateBaseEmitterConfig(*result, emitterName, emitterConfig);
        return result;
    }
};

template <typename TFormatterConfig>
    requires std::derived_from<TFormatterConfig, FormatterConfig> && std::default_initializable<TFormatterConfig> &&
             HasConfigTypeToken<TFormatterConfig>
struct FormatterConfigParser
{
    static std::unique_ptr<TFormatterConfig> parse(const std::string& formatterName,
                                                   const JsonObjectConst& formatterConfig)
    {
        (void)formatterConfig;
        auto result = std::make_unique<TFormatterConfig>();
        populateBaseFormatterConfig(*result, formatterName);
        return result;
    }
};

template <typename TEmitterConfig>
    requires std::derived_from<TEmitterConfig, EmitterConfig> && std::default_initializable<TEmitterConfig> &&
             HasConfigTypeToken<TEmitterConfig>
std::unique_ptr<TEmitterConfig> parseEmitterConfig(const std::string& emitterName, const JsonObjectConst& emitterConfig)
{
    return EmitterConfigParser<TEmitterConfig>::parse(emitterName, emitterConfig);
}

template <typename TFormatterConfig>
    requires std::derived_from<TFormatterConfig, FormatterConfig> && std::default_initializable<TFormatterConfig> &&
             HasConfigTypeToken<TFormatterConfig>
std::unique_ptr<TFormatterConfig> parseFormatterConfig(const std::string& formatterName,
                                                       const JsonObjectConst& formatterConfig)
{
    return FormatterConfigParser<TFormatterConfig>::parse(formatterName, formatterConfig);
}

template <typename... TEmitterConfigs>
    requires(std::derived_from<TEmitterConfigs, EmitterConfig> && ...) &&
            (std::default_initializable<TEmitterConfigs> && ...) && (HasConfigTypeToken<TEmitterConfigs> && ...)
std::unique_ptr<EmitterConfig> parseKnownEmitterConfigByType(const std::string& emitterName,
                                                             const JsonObjectConst& emitterConfig)
{
    const std::string_view type = emitterConfig["type"].as<std::string_view>();
    std::unique_ptr<EmitterConfig> result;

    (void)((type == TEmitterConfigs::TypeToken
                ? (result = parseEmitterConfig<TEmitterConfigs>(emitterName, emitterConfig), true)
                : false) ||
           ...);

    return result;
}

template <typename... TFormatterConfigs>
    requires(std::derived_from<TFormatterConfigs, FormatterConfig> && ...) &&
            (std::default_initializable<TFormatterConfigs> && ...) && (HasConfigTypeToken<TFormatterConfigs> && ...)
std::unique_ptr<FormatterConfig> parseKnownFormatterConfigByType(const std::string& formatterName,
                                                                 const JsonObjectConst& formatterConfig)
{
    const std::string_view type = formatterConfig["type"].as<std::string_view>();
    std::unique_ptr<FormatterConfig> result;

    (void)((type == TFormatterConfigs::TypeToken
                ? (result = parseFormatterConfig<TFormatterConfigs>(formatterName, formatterConfig), true)
                : false) ||
           ...);

    return result;
}
} // namespace logging
} // namespace lumalink
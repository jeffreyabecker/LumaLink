#include "LoggerRegistry.h"

#include <algorithm>
#include <cctype>

namespace lumalink::logging
{

namespace
{

static constexpr std::string_view DefaultEntryName = "default";

} // namespace

std::string_view logLevelName(LogLevel level)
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
    }

    return "INFO";
}

LogLevel parseLogLevel(std::string_view levelToken)
{
    std::string normalized(levelToken);
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                   [](unsigned char character) { return static_cast<char>(std::tolower(character)); });

    if (normalized == "trace")
    {
        return LogLevel::Trace;
    }

    if (normalized == "debug")
    {
        return LogLevel::Debug;
    }

    if (normalized == "warn" || normalized == "warning")
    {
        return LogLevel::Warn;
    }

    if (normalized == "error")
    {
        return LogLevel::Error;
    }

    if (normalized == "critical")
    {
        return LogLevel::Critical;
    }

    return LogLevel::Info;
}

void NilEmitter::emit(const std::string& message, const EmitterDefinition* definition) const
{
    (void)message;
    (void)definition;
}

std::string_view NilEmitter::type() const
{
    return NilEmitterTypeToken;
}

std::string EmptyFormatter::format(const LogEvent& event, const FormatterDefinition* definition) const
{
    (void)event;
    (void)definition;
    return std::string();
}

std::string_view EmptyFormatter::type() const
{
    return EmptyFormatterTypeToken;
}

std::string BasicFormatter::format(const LogEvent& event, const FormatterDefinition* definition) const
{
    (void)definition;

    return std::format("[{}] [{}] {}", logLevelName(event.level), (!event.source.empty() ? event.source : "UNKNOWN"),
                       event.message);
}

std::string_view BasicFormatter::type() const
{
    return BasicFormatterTypeToken;
}

LoggerRegistry::LoggerRegistry()
{
}

const LoggerRegistry::MapOfPointersToThings<IEmitLogMessages>& LoggerRegistry::emitterTypes() const
{
    return emitterTypes_;
}

const LoggerRegistry::MapOfPointersToThings<IFormatLogMessages>& LoggerRegistry::formatterTypes() const
{
    return formatterTypes_;
}

const LoggerRegistry::MapOfPointersToThings<EmitterDefinition>& LoggerRegistry::emitters() const
{
    return emitters_;
}

const LoggerRegistry::MapOfPointersToThings<FormatterDefinition>& LoggerRegistry::formatters() const
{
    return formatters_;
}

const LoggerRegistry::MapOfPointersToThings<LoggerDefinition>& LoggerRegistry::sinks() const
{
    return sinks_;
}

std::shared_ptr<const LoggerDefinition> LoggerRegistry::loggerOrDefault(std::string_view name) const
{
    const auto found = sinks_.find(name);
    if (found != sinks_.end())
    {
        return found->second;
    }

    return sinks_.find(std::string(DefaultEntryName))->second;
}

std::shared_ptr<const EmitterDefinition> LoggerRegistry::emitterOrDefault(std::string_view name) const
{
    const auto found = emitters_.find(name);
    if (found != emitters_.end())
    {
        return found->second;
    }

    return emitters_.find(std::string(DefaultEntryName))->second;
}

std::shared_ptr<const FormatterDefinition> LoggerRegistry::formatterOrDefault(std::string_view name) const
{
    const auto found = formatters_.find(name);
    if (found != formatters_.end())
    {
        return found->second;
    }

    return formatters_.find(std::string(DefaultEntryName))->second;
}

std::shared_ptr<const IEmitLogMessages> LoggerRegistry::emitterTypeOrDefault(std::string_view type) const
{
    const auto found = emitterTypes_.find(type);
    if (found != emitterTypes_.end())
    {
        return found->second;
    }

    return emitterTypes_.find(std::string(NilEmitterTypeToken))->second;
}

std::shared_ptr<const IFormatLogMessages> LoggerRegistry::formatterTypeOrDefault(std::string_view type) const
{
    const auto found = formatterTypes_.find(type);
    if (found != formatterTypes_.end())
    {
        return found->second;
    }

    return formatterTypes_.find(std::string(EmptyFormatterTypeToken))->second;
}

void LoggerRegistry::clear()
{
    emitterTypes_.clear();
    formatterTypes_.clear();
    emitters_.clear();
    formatters_.clear();
    sinks_.clear();
}

void LoggerRegistry::addOrReplaceEmitter(std::unique_ptr<EmitterDefinition> definition)
{
    if (!definition)
    {
        return;
    }

    const std::string name = definition->name;
    emitters_[name] = std::shared_ptr<EmitterDefinition>(std::move(definition));
}

void LoggerRegistry::removeEmitter(std::string_view name)
{
    if (name == DefaultEntryName)
    {
        return;
    }

    emitters_.erase(std::string(name));
}

void LoggerRegistry::addOrReplaceFormatter(std::unique_ptr<FormatterDefinition> definition)
{
    if (!definition)
    {
        return;
    }

    const std::string name = definition->name;
    formatters_[name] = std::shared_ptr<FormatterDefinition>(std::move(definition));
}

void LoggerRegistry::removeFormatter(std::string_view name)
{
    if (name == DefaultEntryName)
    {
        return;
    }

    formatters_.erase(std::string(name));
}

void LoggerRegistry::addOrReplaceLogger(std::unique_ptr<LoggerDefinition> definition)
{
    if (!definition)
    {
        return;
    }

    const std::string name = definition->name;
    sinks_[name] = std::shared_ptr<LoggerDefinition>(std::move(definition));
}

void LoggerRegistry::removeLogger(std::string_view name)
{
    if (name == DefaultEntryName)
    {
        return;
    }

    sinks_.erase(std::string(name));
}

void LoggerRegistry::registerEmitterType(std::unique_ptr<IEmitLogMessages> emitterType)
{
    if (!emitterType)
    {
        return;
    }

    const std::string type = std::string(emitterType->type());
    emitterTypes_[type] = std::shared_ptr<IEmitLogMessages>(std::move(emitterType));
}

void LoggerRegistry::registerFormatterType(std::unique_ptr<IFormatLogMessages> formatterType)
{
    if (!formatterType)
    {
        return;
    }

    const std::string type = std::string(formatterType->type());
    formatterTypes_[type] = std::shared_ptr<IFormatLogMessages>(std::move(formatterType));
}

void LoggerRegistry::removeEmitterType(std::string_view type)
{
    emitterTypes_.erase(std::string(type));
}

void LoggerRegistry::removeFormatterType(std::string_view type)
{
    formatterTypes_.erase(std::string(type));
}

void LoggerRegistry::installDefaultEmittersAndFormatters()
{
    registerEmitterType(std::make_unique<NilEmitter>());
    registerFormatterType(std::make_unique<EmptyFormatter>());
    registerFormatterType(std::make_unique<BasicFormatter>());

    auto defaultEmitter = std::make_unique<EmitterDefinition>();
    defaultEmitter->name = "default";
    defaultEmitter->type = "nil";
    defaultEmitter->delimiter = "\n";
    addOrReplaceEmitter(std::move(defaultEmitter));

    addOrReplaceFormatter(
        std::make_unique<FormatterDefinition>(FormatterDefinition{.name = "default", .type = "basic"}));
    addOrReplaceLogger(std::make_unique<LoggerDefinition>(LoggerDefinition{
        .name = "default",
        .level = lumalink::CompileTimeLogMinLevel,
        .emitter = "default",
        .formatter = "default",
    }));
}

} // namespace lumalink::logging
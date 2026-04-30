#include "LoggerFactory.h"

#include <algorithm>

namespace lumalink::logging
{

namespace
{

bool loggerDefinitionSort(const LoggerDefinition* left, const LoggerDefinition* right)
{
    const bool leftIsDefault = left != nullptr && left->name == "default";
    const bool rightIsDefault = right != nullptr && right->name == "default";

    if (leftIsDefault != rightIsDefault)
    {
        return !leftIsDefault;
    }

    if (left != nullptr && right != nullptr && left->name.size() != right->name.size())
    {
        return left->name.size() > right->name.size();
    }

    if (left == nullptr || right == nullptr)
    {
        return left != nullptr;
    }

    return left->name < right->name;
}

} // namespace

LoggerFactory::LoggerFactory(TimestampProvider timestampProvider) : timestampProvider_(std::move(timestampProvider))
{
}

void LoggerFactory::configure(LoggerRegistry& registry)
{
    sinks_.clear();

    std::vector<const LoggerDefinition*> loggerDefinitions;
    loggerDefinitions.reserve(registry.sinks().size());
    for (const auto& [name, definition] : registry.sinks())
    {
        (void)name;
        if (definition)
        {
            loggerDefinitions.push_back(definition.get());
        }
    }

    std::sort(loggerDefinitions.begin(), loggerDefinitions.end(), loggerDefinitionSort);

    for (const LoggerDefinition* loggerDefinition : loggerDefinitions)
    {
        if (loggerDefinition == nullptr)
        {
            continue;
        }

        const std::string loggerName = loggerDefinition->name;

        LoggerSinkEntry entry{};
        entry.name = loggerName;

        entry.callback = [&registry, loggerName](LogEvent& event)
        {
            const LoggerDefinition& resolvedLogger = registry.loggerOrDefault(loggerName);
            const EmitterDefinition& emitterDefinition = registry.emitterOrDefault(resolvedLogger.emitter);
            const FormatterDefinition& formatterDefinition = registry.formatterOrDefault(resolvedLogger.formatter);
            const IEmitLogMessages& emitter = registry.emitterTypeOrDefault(emitterDefinition.type);
            const IFormatLogMessages& formatter = registry.formatterTypeOrDefault(formatterDefinition.type);

            emitter.emit(formatter.format(event, &formatterDefinition), &emitterDefinition);
        };

        entry.filter = [&registry, loggerName](const LogEvent& event)
        {
            const LoggerDefinition& resolvedLogger = registry.loggerOrDefault(loggerName);
            const LogMessageFilter& filter = registry.filterTypeOrDefault(DefaultFilterTokenType);
            return filter(event, &resolvedLogger);
        };

        sinks_.push_back(std::move(entry));
    }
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

bool LoggerFactory::LoggerSinkEntry::operator==(const LoggerSinkEntry& other) const
{
    return callback.target_type() == other.callback.target_type() && filter.target_type() == other.filter.target_type();
}

} // namespace lumalink::logging
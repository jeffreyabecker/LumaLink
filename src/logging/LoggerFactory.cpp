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

        auto resolvedLogger = registry.loggerOrDefault(loggerDefinition->name);
        auto emitterDefinition = registry.emitterOrDefault(resolvedLogger->emitter);
        auto formatterDefinition = registry.formatterOrDefault(resolvedLogger->formatter);
        auto emitter = registry.emitterTypeOrDefault(emitterDefinition->type);
        auto formatter = (emitterDefinition->type == NilEmitterTypeToken)
                             ? emptyFormatter_
                             : registry.formatterTypeOrDefault(formatterDefinition->type);

        LoggerSinkEntry entry{};
        entry.name = resolvedLogger->name;

        entry.callback = [emitter, formatter, emitterDefinition, formatterDefinition](LogEvent& event)
        { emitter->emit(formatter->format(event, formatterDefinition.get()), emitterDefinition.get()); };

        entry.filter = [resolvedLogger](const LogEvent& event) { return shouldLogToSink(event, *resolvedLogger); };

        sinks_.push_back(std::move(entry));
    }
}

bool LoggerFactory::shouldLogToSink(const LogEvent& event, const LoggerDefinition& definition)
{
    if (definition.name == "default")
    {
        return event.level >= definition.level;
    }

    return event.source.starts_with(definition.name) && event.level >= definition.level;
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
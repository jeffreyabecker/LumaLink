#include "LoggerRegistry.h"

namespace lumalink::logging
{

namespace
{

static constexpr std::string_view DefaultEntryName = "default";

} // namespace

std::string_view LogMessageFilter::type() const
{
    return DefaultFilterTokenType;
}

bool LogMessageFilter::operator()(const LogEvent& event, const LoggerDefinition* definition) const
{
    if (definition == nullptr)
    {
        return false;
    }

    if (definition->name == "default")
    {
        return event.level >= definition->level;
    }

    return event.source.starts_with(definition->name) && event.level >= definition->level;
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

LoggerRegistry::LoggerRegistry()
{
    installDefaultEmittersAndFormatters();
}

const LoggerRegistry::MapOfPointersToThings<IEmitLogMessages>& LoggerRegistry::emitterTypes() const
{
    return emitterTypes_;
}

const LoggerRegistry::MapOfPointersToThings<IFormatLogMessages>& LoggerRegistry::formatterTypes() const
{
    return formatterTypes_;
}

const LoggerRegistry::MapOfPointersToThings<LogMessageFilter>& LoggerRegistry::filterTypes() const
{
    return filterTypes_;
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

const LoggerDefinition& LoggerRegistry::loggerOrDefault(std::string_view name) const
{
    const auto found = sinks_.find(name);
    if (found != sinks_.end())
    {
        return *found->second;
    }

    return *sinks_.find(std::string(DefaultEntryName))->second;
}

const EmitterDefinition& LoggerRegistry::emitterOrDefault(std::string_view name) const
{
    const auto found = emitters_.find(name);
    if (found != emitters_.end())
    {
        return *found->second;
    }

    return *emitters_.find(std::string(DefaultEntryName))->second;
}

const FormatterDefinition& LoggerRegistry::formatterOrDefault(std::string_view name) const
{
    const auto found = formatters_.find(name);
    if (found != formatters_.end())
    {
        return *found->second;
    }

    return *formatters_.find(std::string(DefaultEntryName))->second;
}

const IEmitLogMessages& LoggerRegistry::emitterTypeOrDefault(std::string_view type) const
{
    const auto found = emitterTypes_.find(type);
    if (found != emitterTypes_.end())
    {
        return *found->second;
    }

    return *emitterTypes_.find(std::string(NilEmitterTypeToken))->second;
}

const IFormatLogMessages& LoggerRegistry::formatterTypeOrDefault(std::string_view type) const
{
    const auto found = formatterTypes_.find(type);
    if (found != formatterTypes_.end())
    {
        return *found->second;
    }

    return *formatterTypes_.find(std::string(EmptyFormatterTypeToken))->second;
}

const LogMessageFilter& LoggerRegistry::filterTypeOrDefault(std::string_view type) const
{
    const auto found = filterTypes_.find(type);
    if (found != filterTypes_.end())
    {
        return *found->second;
    }

    return *filterTypes_.find(std::string(DefaultFilterTokenType))->second;
}

void LoggerRegistry::clear()
{
    emitterTypes_.clear();
    formatterTypes_.clear();
    filterTypes_.clear();
    emitters_.clear();
    formatters_.clear();
    sinks_.clear();
    installDefaultEmittersAndFormatters();
}

void LoggerRegistry::addOrReplaceEmitter(std::unique_ptr<EmitterDefinition> definition)
{
    if (!definition)
    {
        return;
    }

    emitters_[definition->name] = std::move(definition);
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

    formatters_[definition->name] = std::move(definition);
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

    sinks_[definition->name] = std::move(definition);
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

    emitterTypes_[std::string(emitterType->type())] = std::move(emitterType);
}

void LoggerRegistry::registerFormatterType(std::unique_ptr<IFormatLogMessages> formatterType)
{
    if (!formatterType)
    {
        return;
    }

    formatterTypes_[std::string(formatterType->type())] = std::move(formatterType);
}

void LoggerRegistry::removeEmitterType(std::string_view type)
{
    emitterTypes_.erase(std::string(type));
}

void LoggerRegistry::removeFormatterType(std::string_view type)
{
    formatterTypes_.erase(std::string(type));
}

void LoggerRegistry::registerFilterType(std::unique_ptr<LogMessageFilter> filterType)
{
    if (!filterType)
    {
        return;
    }

    filterTypes_[std::string(filterType->type())] = std::move(filterType);
}

void LoggerRegistry::removeFilterType(std::string_view type)
{
    if (type == DefaultFilterTokenType)
    {
        return;
    }

    filterTypes_.erase(std::string(type));
}

void LoggerRegistry::installDefaultEmittersAndFormatters()
{
    registerEmitterType(std::make_unique<NilEmitter>());
    registerFormatterType(std::make_unique<EmptyFormatter>());
    registerFilterType(std::make_unique<LogMessageFilter>());
    addOrReplaceEmitter(std::make_unique<EmitterDefinition>(EmitterDefinition{
        .name = "default",
        .type = "nil",
        .delimiter = std::nullopt,
    }));
    addOrReplaceFormatter(std::make_unique<FormatterDefinition>(FormatterDefinition{.name = "default", .type = "empty"}));
    addOrReplaceLogger(std::make_unique<LoggerDefinition>(LoggerDefinition{
        .name = "default",
        .level = lumalink::CompileTimeLogMinLevel,
        .emitter = "default",
        .formatter = "default",
    }));
}

} // namespace lumalink::logging
#pragma once

#include "../Logger.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <memory>

namespace lumalink::logging
{

inline constexpr std::string_view NilEmitterTypeToken = "nil";
inline constexpr std::string_view EmptyFormatterTypeToken = "empty";
inline constexpr std::string_view DefaultFilterTokenType = "default";

struct EmitterDefinition
{
    std::string name;
    std::string type;
    std::optional<std::string> delimiter;
};

struct FormatterDefinition
{
    std::string name;
    std::string type;
};

struct LoggerDefinition
{
    std::string name;
    lumalink::LogLevel level = lumalink::CompileTimeLogMinLevel;
    std::string emitter = "default";
    std::string formatter = "default";
};

class IEmitLogMessages
{
  public:
    virtual ~IEmitLogMessages() = default;
    virtual void emit(const std::string& message, const EmitterDefinition* definition) = 0;
    virtual std::string_view type() const = 0;
};
class IFormatLogMessages
{
  public:
    virtual ~IFormatLogMessages() = default;
    virtual std::string format(const LogEvent& event, const FormatterDefinition* definition) = 0;
    virtual std::string_view type() const = 0;
};
class LogMessageFilter
{
  public:
    virtual ~LogMessageFilter() = default;

    virtual std::string_view type() const { return DefaultFilterTokenType; }
    virtual bool operator()(const LogEvent& event, const LoggerDefinition* definition)
    {
        if (definition && (event.source.starts_with(definition->name) || definition->name == "default"))
        {
            return event.level >= definition->level;
        }
        return false;
    }
};

class NilEmitter : public IEmitLogMessages
{
  public:
    void emit(const std::string&, const EmitterDefinition*) override {}
    std::string_view type() const override { return NilEmitterTypeToken; }
};
class EmptyFormatter : public IFormatLogMessages
{
  public:
    std::string format(const LogEvent&, const FormatterDefinition*) override { return std::string(); }
    std::string_view type() const override { return EmptyFormatterTypeToken; }
};

class LoggerRegistry
{
  public:
    template <typename TThing> using MapOfPointersToThings = std::map<std::string_view, std::unique_ptr<TThing>>;
    LoggerRegistry() { installDefaultEmittersAndFormatters(); }
    const MapOfPointersToThings<IEmitLogMessages>& emitterTypes() const { return emitterTypes_; }
    const MapOfPointersToThings<IFormatLogMessages>& formatterTypes() const { return formatterTypes_; }
    const MapOfPointersToThings<EmitterDefinition>& emitters() const { return emitters_; }
    const MapOfPointersToThings<FormatterDefinition>& formatters() const { return formatters_; }
    const MapOfPointersToThings<LoggerDefinition>& sinks() const { return sinks_; }
    void clear()
    {
        emitterTypes_.clear();
        formatterTypes_.clear();
        emitters_.clear();
        formatters_.clear();
        sinks_.clear();
        installDefaultEmittersAndFormatters();
    }

    void addOrReplaceEmitter(std::unique_ptr<EmitterDefinition> definition)
    {
        emitters_[definition->name] = std::move(definition);
    }

    void removeEmitter(std::string_view name) { emitters_.erase(name); }

    void addOrReplaceFormatter(std::unique_ptr<FormatterDefinition> definition)
    {
        formatters_[definition->name] = std::move(definition);
    }

    void addOrReplaceFormatter(std::unique_ptr<FormatterDefinition> definition)
    {
        formatters_[definition->name] = std::move(definition);
    }

    void removeFormatter(std::string_view name) { formatters_.erase(name); }

    void addOrReplaceLogger(std::unique_ptr<LoggerDefinition> definition)
    {
        sinks_[definition->name] = std::move(definition);
    }

    void removeLogger(std::string_view name) { sinks_.erase(name); }

  protected:
    void registerEmitterType(std::unique_ptr<IEmitLogMessages> emitterType)
    {
        emitterTypes_[emitterType->type()] = std::move(emitterType);
    }
    void registerFormatterType(std::unique_ptr<IFormatLogMessages> formatterType)
    {
        formatterTypes_[formatterType->type()] = std::move(formatterType);
    }
    void removeEmitterType(std::string_view type) { emitterTypes_.erase(type); }
    void removeFormatterType(std::string_view type) { formatterTypes_.erase(type); }

    void registerFilterType(std::unique_ptr<LogMessageFilter> filterType)
    {
        filterTypes_[filterType->type()] = std::move(filterType);
    }
    void removeFilterType(std::string_view type) { filterTypes_.erase(type); }

    virtual void installDefaultEmittersAndFormatters()
    {
        registerEmitterType(std::make_unique<NilEmitter>());
        registerFormatterType(std::make_unique<EmptyFormatter>());
        registerFilterType(std::make_unique<LogMessageFilter>());
        addOrReplaceEmitter(std::make_unique<EmitterDefinition>(EmitterDefinition{.name = "default", .type = "nil"}));
        addOrReplaceFormatter(
            std::make_unique<FormatterDefinition>(FormatterDefinition{.name = "default", .type = "empty"}));
        addOrReplaceLogger(
            std::make_unique<LoggerDefinition>(LoggerDefinition{.name = "default",
                                                                .level = lumalink::CompileTimeLogMinLevel,
                                                                .emitter = "default",
                                                                .formatter = "default"}));
    }
    MapOfPointersToThings<IEmitLogMessages> emitterTypes_{};
    MapOfPointersToThings<IFormatLogMessages> formatterTypes_{};
    MapOfPointersToThings<LogMessageFilter> filterTypes_{};
    MapOfPointersToThings<EmitterDefinition> emitters_{};
    MapOfPointersToThings<FormatterDefinition> formatters_{};
    MapOfPointersToThings<LoggerDefinition> sinks_{};
};

} // namespace lumalink::logging
#pragma once

#include "../Logger.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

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
    virtual void emit(const std::string& message, const EmitterDefinition* definition) const = 0;
    virtual std::string_view type() const = 0;
};

class IFormatLogMessages
{
  public:
    virtual ~IFormatLogMessages() = default;
    virtual std::string format(const LogEvent& event, const FormatterDefinition* definition) const = 0;
    virtual std::string_view type() const = 0;
};

class LogMessageFilter
{
  public:
    virtual ~LogMessageFilter() = default;

    virtual std::string_view type() const;
    virtual bool operator()(const LogEvent& event, const LoggerDefinition* definition) const;
};

class NilEmitter : public IEmitLogMessages
{
  public:
    void emit(const std::string& message, const EmitterDefinition* definition) const override;
    std::string_view type() const override;
};

class EmptyFormatter : public IFormatLogMessages
{
  public:
    std::string format(const LogEvent& event, const FormatterDefinition* definition) const override;
    std::string_view type() const override;
};

class LoggerRegistry
{
  public:
    template <typename TThing> using MapOfPointersToThings = std::map<std::string, std::unique_ptr<TThing>, std::less<>>;

    LoggerRegistry();

    const MapOfPointersToThings<IEmitLogMessages>& emitterTypes() const;
    const MapOfPointersToThings<IFormatLogMessages>& formatterTypes() const;
    const MapOfPointersToThings<LogMessageFilter>& filterTypes() const;
    const MapOfPointersToThings<EmitterDefinition>& emitters() const;
    const MapOfPointersToThings<FormatterDefinition>& formatters() const;
    const MapOfPointersToThings<LoggerDefinition>& sinks() const;

    const LoggerDefinition& loggerOrDefault(std::string_view name) const;
    const EmitterDefinition& emitterOrDefault(std::string_view name) const;
    const FormatterDefinition& formatterOrDefault(std::string_view name) const;
    const IEmitLogMessages& emitterTypeOrDefault(std::string_view type) const;
    const IFormatLogMessages& formatterTypeOrDefault(std::string_view type) const;
    const LogMessageFilter& filterTypeOrDefault(std::string_view type) const;

    void clear();

    void addOrReplaceEmitter(std::unique_ptr<EmitterDefinition> definition);
    void removeEmitter(std::string_view name);

    void addOrReplaceFormatter(std::unique_ptr<FormatterDefinition> definition);
    void removeFormatter(std::string_view name);

    void addOrReplaceLogger(std::unique_ptr<LoggerDefinition> definition);
    void removeLogger(std::string_view name);

  protected:
    void registerEmitterType(std::unique_ptr<IEmitLogMessages> emitterType);
    void registerFormatterType(std::unique_ptr<IFormatLogMessages> formatterType);
    void removeEmitterType(std::string_view type);
    void removeFormatterType(std::string_view type);

    void registerFilterType(std::unique_ptr<LogMessageFilter> filterType);
    void removeFilterType(std::string_view type);

    virtual void installDefaultEmittersAndFormatters();

    MapOfPointersToThings<IEmitLogMessages> emitterTypes_{};
    MapOfPointersToThings<IFormatLogMessages> formatterTypes_{};
    MapOfPointersToThings<LogMessageFilter> filterTypes_{};
    MapOfPointersToThings<EmitterDefinition> emitters_{};
    MapOfPointersToThings<FormatterDefinition> formatters_{};
    MapOfPointersToThings<LoggerDefinition> sinks_{};
};

} // namespace lumalink::logging
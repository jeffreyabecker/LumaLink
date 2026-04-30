#pragma once

#include "../Logger.h"

#include <concepts>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace lumalink::logging
{

inline constexpr std::string_view NilEmitterTypeToken = "nil";
inline constexpr std::string_view EmptyFormatterTypeToken = "empty";
inline constexpr std::string_view BasicFormatterTypeToken = "basic";

std::string_view logLevelName(LogLevel level);
LogLevel parseLogLevel(std::string_view levelToken);

struct EmitterDefinition
{
    virtual ~EmitterDefinition() = default;
    std::string name;
    std::string type;
    std::string delimiter = "\n";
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
class BasicFormatter : public IFormatLogMessages
{
  public:
    std::string format(const LogEvent& event, const FormatterDefinition* definition) const override;
    std::string_view type() const override;
};

class LoggerRegistry
{
  public:
    template <typename TThing>
    using MapOfPointersToThings = std::map<std::string, std::shared_ptr<TThing>, std::less<>>;

    template <typename TRegistry = LoggerRegistry, typename... TArgs>
    static std::unique_ptr<TRegistry> create(TArgs&&... args)
    {
        static_assert(std::derived_from<TRegistry, LoggerRegistry>);

        auto registry = std::make_unique<TRegistry>(std::forward<TArgs>(args)...);
        registry->installDefaultEmittersAndFormatters();
        return registry;
    }

    LoggerRegistry();

    const MapOfPointersToThings<IEmitLogMessages>& emitterTypes() const;
    const MapOfPointersToThings<IFormatLogMessages>& formatterTypes() const;
    const MapOfPointersToThings<EmitterDefinition>& emitters() const;
    const MapOfPointersToThings<FormatterDefinition>& formatters() const;
    const MapOfPointersToThings<LoggerDefinition>& sinks() const;

    std::shared_ptr<const LoggerDefinition> loggerOrDefault(std::string_view name) const;
    std::shared_ptr<const EmitterDefinition> emitterOrDefault(std::string_view name) const;
    std::shared_ptr<const FormatterDefinition> formatterOrDefault(std::string_view name) const;
    std::shared_ptr<const IEmitLogMessages> emitterTypeOrDefault(std::string_view type) const;
    std::shared_ptr<const IFormatLogMessages> formatterTypeOrDefault(std::string_view type) const;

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

    virtual void installDefaultEmittersAndFormatters();

    MapOfPointersToThings<IEmitLogMessages> emitterTypes_{};
    MapOfPointersToThings<IFormatLogMessages> formatterTypes_{};
    MapOfPointersToThings<EmitterDefinition> emitters_{};
    MapOfPointersToThings<FormatterDefinition> formatters_{};
    MapOfPointersToThings<LoggerDefinition> sinks_{};
};

} // namespace lumalink::logging
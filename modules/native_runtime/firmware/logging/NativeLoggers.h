#pragma once

#include <cstdint>
#include <filesystem>
#include <expected>
#include <memory>
#include <mutex>
#include <ostream>
#include <string>
#include <string_view>
#include "Logger.h"
#include "logging/LoggerFactory.h"
#include "logging/LoggerRegistry.h"

namespace lumalink::native_runtime::logging
{
using namespace lumalink::logging;
inline constexpr std::string_view ConsoleEmitterTypeToken = "console";
inline constexpr std::string_view FileEmitterTypeToken = "file";
inline constexpr std::string_view AnsiFormatterTypeToken = "ansi";

struct StreamEmitterDefinition : public EmitterDefinition
{
    std::shared_ptr<std::ostream> stream;
    std::shared_ptr<std::mutex> streamMutex;
};

struct AnsiFormatter : public IFormatLogMessages
{
    struct Colorization
    {
        int foreground;
        int background;
        bool bold = false;
        std::string toAnsiCode() const;
    };

    static constexpr Colorization getColorization(LogLevel level)
    {
        switch (level)
        {
            case LogLevel::Trace:
                return Colorization{.foreground = 30, .background = 40, .bold = false};
            case LogLevel::Debug:
                return Colorization{.foreground = 33, .background = 40, .bold = false};
            case LogLevel::Info:
                return Colorization{.foreground = 37, .background = 40, .bold = false};
            case LogLevel::Warn:
                return Colorization{.foreground = 30, .background = 47, .bold = false};
            case LogLevel::Error:
                return Colorization{.foreground = 30, .background = 41, .bold = true};
            case LogLevel::Critical:
                return Colorization{.foreground = 31, .background = 47, .bold = true};
            default:
                return Colorization{.foreground = 37, .background = 40, .bold = false};
        }
    }

    std::string format(const LogEvent& event, const FormatterDefinition* definition) const override;
    std::string_view type() const override;
};

class StreamEmitterBase : public IEmitLogMessages
{
  public:
    explicit StreamEmitterBase(std::string_view type);
    void emit(const std::string& message, const EmitterDefinition* definition) const override;

    std::string_view type() const override;

  private:
    std::string type_;
};

class ConsoleEmitter : public StreamEmitterBase
{
  public:
    ConsoleEmitter();
};

class FileEmitter : public StreamEmitterBase
{
  public:
    FileEmitter();
};

} // namespace lumalink::native_runtime::logging
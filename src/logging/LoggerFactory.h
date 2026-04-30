#pragma once

#include "../Logger.h"

#include "LoggerRegistry.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace lumalink::logging
{

using TimestampProvider = std::function<platform::time::MonotonicMillis()>;
using LogFilter = std::function<bool(const LogEvent&)>;

class LoggerFactory : public ILoggerFactory
{
  public:
    explicit LoggerFactory(TimestampProvider timestampProvider = []() { return platform::time::MonotonicMillis{}; });
    void configure(LoggerRegistry& registry);
    void log(LogEvent& event);
    Logger createLogger(std::string_view source) override;

  private:
    struct LoggerSinkEntry
    {
        std::string_view name;
        LoggerInvocation callback;
        LogFilter filter;

        bool operator==(const LoggerSinkEntry& other) const;
    };

    static bool shouldLogToSink(const LogEvent& event, const LoggerDefinition& definition);

  protected:
    TimestampProvider timestampProvider_;
    std::shared_ptr<const IFormatLogMessages> emptyFormatter_{std::make_shared<EmptyFormatter>()};
    std::vector<LoggerSinkEntry> sinks_{};
};

} // namespace lumalink::logging
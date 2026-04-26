#pragma once
#include "LumaLinkBuild.h"

#if LUMALINK_PLATFORM_NATIVE

#include "NativeRuntimeHost.h"
#include "LumaLinkConfig.h"

#include "Logger.h"
#include <fstream>
#include <iostream>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <ArduinoJson.h>
// ANSI-colored console formatter for log events
class ColoredConsoleLogFormatter
{
  public:
    std::string operator()(const lumalink::LogEvent& event) const
    {
        const char* color = "\x1b[0m";
        const char* levelStr = "INFO";
        switch (event.level)
        {
            case lumalink::LogLevel::Trace:
                color = "\x1b[90m"; // bright black
                levelStr = "TRACE";
                break;
            case lumalink::LogLevel::Debug:
                color = "\x1b[36m"; // cyan
                levelStr = "DEBUG";
                break;
            case lumalink::LogLevel::Info:
                color = "\x1b[32m"; // green
                levelStr = "INFO";
                break;
            case lumalink::LogLevel::Warn:
                color = "\x1b[33m"; // yellow
                levelStr = "WARN";
                break;
            case lumalink::LogLevel::Error:
                color = "\x1b[31m"; // red
                levelStr = "ERROR";
                break;
            case lumalink::LogLevel::Critical:
                color = "\x1b[1;31m"; // bold red
                levelStr = "CRIT";
                break;
        }

        std::string src(event.source);
        if (src.empty())
            src = "unspecified";

        std::string out;
        out.reserve(64 + event.message.size());
        out += color;
        out += '[';
        out += levelStr;
        out += "] ";
        out += src;
        out += ": ";
        out += event.message;
        out += "\x1b[0m"; // reset
        return out;
    }
};

inline LogFormatter makeColoredConsoleFormatter()
{
    return ColoredConsoleLogFormatter{};
}

// Default line-based formatter: "[LEVEL] source: message"
class DefaultLogFormatter
{
  public:
    std::string operator()(const lumalink::LogEvent& event) const
    {
        const char* levelStr = "INFO";
        switch (event.level)
        {
            case lumalink::LogLevel::Trace:
                levelStr = "TRACE";
                break;
            case lumalink::LogLevel::Debug:
                levelStr = "DEBUG";
                break;
            case lumalink::LogLevel::Info:
                levelStr = "INFO";
                break;
            case lumalink::LogLevel::Warn:
                levelStr = "WARN";
                break;
            case lumalink::LogLevel::Error:
                levelStr = "ERROR";
                break;
            case lumalink::LogLevel::Critical:
                levelStr = "CRIT";
                break;
        }

        std::string src(event.source);
        if (src.empty())
            src = "unspecified";

        std::string out;
        out.reserve(32 + event.message.size());
        out += '[';
        out += levelStr;
        out += "] ";
        out += src;
        out += ": ";
        out += event.message;
        return out;
    }
};

inline LogFormatter makeDefaultFormatter()
{
    return DefaultLogFormatter{};
}
using LogFormatter = std::function<std::string(const lumalink::LogEvent&)>;
class LoggerSinkBase : public std::enable_shared_from_this<LoggerSinkBase>
{
  protected:
    LogFormatter logFormatter_{};
    virtual void emit(const std::string& message) = 0;
    LoggerSinkBase(LogFormatter formatter = {}) : logFormatter_(std::move(formatter))
    {
        if (!logFormatter_)
        {
            logFormatter_ = makeDefaultFormatter();
        }
    }

  public:
    virtual ~LoggerSinkBase() = default;
    virtual void log(lumalink::LogEvent& event) { emit(logFormatter_ ? logFormatter_(event) : event.message); }

    virtual void setFormatter(LogFormatter formatter) { logFormatter_ = std::move(formatter); }

    // Return a SinkCallback that keeps the sink instance alive via shared_ptr
    virtual lumalink::SinkCallback toCallback()
    {
        auto self = this->shared_from_this();
        return [self](lumalink::LogEvent& e) { self->log(e); };
    }
};

// Stream-based sink that writes to a provided std::ostream. Keeps its own mutex.
class StreamLoggerSink : public LoggerSinkBase
{
  public:
    explicit StreamLoggerSink(std::shared_ptr<std::ostream> stream, LogFormatter formatter = {}) : LoggerSinkBase(std::move(formatter)), stream_(std::move(stream)) {}

  protected:
    void emit(const std::string& message) override
    {
        std::lock_guard lock(mutex_);
        if (stream_ && stream_->good())
        {
            (*stream_) << message << std::endl;
        }
        else
        {
            std::cerr << "[LoggerSink:stream-bad] " << message << std::endl;
        }
    }

  private:
    std::shared_ptr<std::ostream> stream_;
    std::mutex mutex_;
};

class ConsoleLoggerSink : public StreamLoggerSink
{
  public:
    explicit ConsoleLoggerSink(bool useStdErr = true, LogFormatter formatter = {})
        : StreamLoggerSink(std::shared_ptr<std::ostream>(useStdErr ? &std::cerr : &std::cout, [](std::ostream*) {}), std::move(formatter))
    {
    }
};

class FileLoggerSink : public StreamLoggerSink
{
  public:
    explicit FileLoggerSink(const std::string& path, bool append = true, LogFormatter formatter = {})
        : StreamLoggerSink(nullptr, std::move(formatter)), path_(path), ok_(false)
    {
        std::ios_base::openmode mode = std::ios::out;
        if (append)
            mode |= std::ios::app;
        auto ofs = std::make_shared<std::ofstream>(path_, mode);
        ok_ = ofs->is_open();
        if (ok_)
        {
            streamPtr_ = std::static_pointer_cast<std::ostream>(ofs);
        }
    }

    ~FileLoggerSink() override
    {
        // flush happens in ofstream destructor
    }

  protected:
    void emit(const std::string& message) override
    {
        std::lock_guard lock(mutex_);
        if (ok_ && streamPtr_)
        {
            (*streamPtr_) << message << std::endl;
            // flush to ensure durability
            streamPtr_->flush();
        }
        else
        {
            std::cerr << "[LoggerSink:file-not-open] " << path_ << " -> " << message << std::endl;
        }
    }

  private:
    std::string path_;
    std::shared_ptr<std::ostream> streamPtr_;
    std::mutex mutex_;
    bool ok_;
};

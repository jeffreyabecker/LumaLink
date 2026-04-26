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
namespace
{
using LogFormatter = std::function<std::string(const lumalink::LogEvent&)>;
class LoggerSinkBase : public std::enable_shared_from_this<LoggerSinkBase>
{
  protected:
    LogFormatter logFormatter_{};
    virtual void emit(const std::string& message) = 0;

  public:
    virtual ~LoggerSinkBase() = default;
    virtual void log(lumalink::LogEvent& event) { emit(logFormatter_ ? logFormatter_(event) : event.message); }

    virtual void setFormatter(LogFormatter formatter)
    {
        logFormatter_ = std::move(formatter);
    }

    // Return a SinkCallback that keeps the sink instance alive via shared_ptr
    virtual lumalink::SinkCallback toCallback()
    {
        auto self = this->shared_from_this();
        return [self](lumalink::LogEvent& e) { self->log(e); };
    }
};


class ConsoleLoggerSink : public LoggerSinkBase
{
  public:
  explicit ConsoleLoggerSink(bool useStdErr = true) : useStdErr_(useStdErr) {}

  protected:
  void emit(const std::string& message) override
  {
    std::lock_guard lock(mutex_);
    if (useStdErr_)
    {
      std::cerr << message << std::endl;
    }
    else
    {
      std::cout << message << std::endl;
    }
  }

  private:
  std::mutex mutex_;
  bool useStdErr_ = true;
};

class FileLoggerSink : public LoggerSinkBase
{
  public:
  explicit FileLoggerSink(std::string path, bool append = true)
    : path_(std::move(path)), ofs_(), ok_(false)
  {
    std::ios_base::openmode mode = std::ios::out;
    if (append)
      mode |= std::ios::app;
    ofs_.open(path_, mode);
    ok_ = ofs_.is_open();
  }

  ~FileLoggerSink() override
  {
    std::lock_guard lock(mutex_);
    if (ofs_.is_open())
      ofs_.flush();
  }

  protected:
  void emit(const std::string& message) override
  {
    std::lock_guard lock(mutex_);
    if (ok_)
    {
      ofs_ << message << '\n';
      ofs_.flush();
    }
    else
    {
      std::cerr << "[LoggerSink:file-not-open] " << path_ << " -> " << message << std::endl;
    }
  }

  private:
  std::string path_;
  std::ofstream ofs_;
  std::mutex mutex_;
  bool ok_;
};

// Factory helpers that return a lumalink::SinkCallback and own the sink instance via shared_ptr
inline lumalink::SinkCallback makeConsoleSink(bool useStdErr = true, LogFormatter formatter = {})
{
  auto sink = std::make_shared<ConsoleLoggerSink>(useStdErr);
  if (formatter)
    sink->setFormatter(std::move(formatter));
  return sink->toCallback();
}

inline lumalink::SinkCallback makeFileSink(const std::string& path, bool append = true, LogFormatter formatter = {})
{
  auto sink = std::make_shared<FileLoggerSink>(path, append);
  if (formatter)
    sink->setFormatter(std::move(formatter));
  return sink->toCallback();
}

} // namespace
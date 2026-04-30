#pragma once

#include <cstdint>
#include <filesystem>
#include <expected>
#include <string>
#include <string_view>
#include "Logger.h"
#include "logging/LoggerFactory.h"
#include "logging/LoggerRegistry.h"

namespace lumalink::native_runtime::logging
{
using namespace lumalink::logging;
class NativeLoggerRegistry : public LoggerRegistry
{
  public:
    NativeLoggerRegistry();

  protected:
    void installDefaultEmittersAndFormatters() override;
};
} // namespace lumalink::native_runtime::logging
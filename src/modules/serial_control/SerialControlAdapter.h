#pragma once

#include <string>
#include <string_view>

#include "control/support/ControlSupport.h"

namespace PicoLED
{

class Kernel;

class SerialControlAdapter
{
  public:
    explicit SerialControlAdapter(Kernel& kernel);

    [[nodiscard]] ControlResponseEnvelope handleRequest(const ControlRequestEnvelope& request) const;
    [[nodiscard]] ControlResponseEnvelope handleJsonRequest(std::string_view requestJson) const;
    [[nodiscard]] std::string handleJsonRequestAsJson(std::string_view requestJson) const;

  private:
    Kernel& kernel_;
};

} // namespace PicoLED
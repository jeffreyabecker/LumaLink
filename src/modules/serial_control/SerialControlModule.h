#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "control/support/ControlSupport.h"
#include "module/Module.h"

namespace PicoLED
{

class Kernel;

class SerialControlModule : public Module
{
  public:
    SerialControlModule();
    ~SerialControlModule() override;

    [[nodiscard]] static ControlResponseEnvelope handleRequest(Kernel& kernel, const ControlRequestEnvelope& request);
    [[nodiscard]] static ControlResponseEnvelope handleJsonRequest(Kernel& kernel, std::string_view requestJson);
    [[nodiscard]] static std::string handleJsonRequestAsJson(Kernel& kernel, std::string_view requestJson);

    bool setup(Kernel& kernel) override;
    bool begin(Kernel& kernel) override;

  private:
    class StatusQueryHandler;
    class DiscoveryQueryHandler;
    class State;
    StatusQueryHandler* statusHandler_ = nullptr;
    DiscoveryQueryHandler* discoveryHandler_ = nullptr;
    std::unique_ptr<State> state_;
};

} // namespace PicoLED
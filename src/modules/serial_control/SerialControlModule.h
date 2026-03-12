#pragma once

#include <memory>

#include "module/Module.h"

namespace PicoLED
{

class SerialControlModule : public Module
{
  public:
    SerialControlModule();
    ~SerialControlModule() override;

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
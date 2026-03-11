#pragma once

#include "module/Module.h"

namespace PicoLED
{

class SerialControlModule : public Module
{
  public:
    SerialControlModule();

    bool setup(Kernel& kernel) override;

  private:
    class StatusQueryHandler;
    StatusQueryHandler* handler_ = nullptr;
};

} // namespace PicoLED
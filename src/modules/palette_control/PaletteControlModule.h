#pragma once

#include <memory>

#include "module/Module.h"

namespace PicoLED
{

class PaletteControlModule : public Module
{
  public:
    PaletteControlModule();
    ~PaletteControlModule() override;

    bool setup(Kernel& kernel) override;
    bool registerCommandHandlers(CommandBus& commands) override;
    bool registerQueryHandlers(QueryBus& queries) override;

  private:
    class State;
    std::unique_ptr<State> state_;
};

} // namespace PicoLED
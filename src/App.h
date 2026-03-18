#pragma once

#include "kernel/Kernel.h"
#include "observability/Logger.h"

namespace PicoLED
{

class App
{
  public:
    App();
    void setup();
    void loop();

  private:
    Logger logger_;
    Kernel kernel_;
};

extern App app;

} // namespace PicoLED
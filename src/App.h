#pragma once

#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PresetValueStore.h"
#include "kernel/RenderingManager.h"
#include "module/ModuleManager.h"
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
    ConfigurationManager config_;
    HardwareManager hardware_;
    PaletteCatalogStore paletteManager_;
    PresetValueStore presetValueStore_;
    RenderingManager renderingManager_;
    ModuleManager moduleManager_;
    Logger logger_;
    Kernel kernel_;
};

extern App app;

} // namespace PicoLED
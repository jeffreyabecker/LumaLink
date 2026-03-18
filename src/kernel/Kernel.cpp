#include "kernel/Kernel.h"

#include "observability/Logger.h"

namespace PicoLED
{

Kernel::Kernel(FS& filesystem, Logger& logger, const char* configPath)
    : configurationManager_(filesystem, configPath), hardwareManager_(configurationManager_), paletteManager_(),
      presetValueStore_(configurationManager_), effectManager_(), renderingManager_(configurationManager_),
      renderPipeline_(renderCommandQueue_, &effectManager_, &paletteManager_), logger_(logger)
{
    renderingManager_.bindEffectManager(effectManager_);
    renderingManager_.bindRenderCommandQueue(renderCommandQueue_);
}

void Kernel::initialize()
{
}

void Kernel::configure()
{
}

void Kernel::run()
{
}

Tasks& Kernel::tasks()
{
    return tasks_;
}

MessageBus& Kernel::messageBus()
{
    return messageBus_;
}

Logger& Kernel::logger()
{
    return logger_;
}

PaletteCatalogStore& Kernel::palettes()
{
    return paletteManager_;
}

EffectManager& Kernel::effects()
{
    return effectManager_;
}

} // namespace PicoLED
#include "kernel/Kernel.h"

#include "module/ModuleRegistry.h"
#include "observability/Logger.h"

namespace PicoLED
{

namespace
{

template <typename Callback>
bool forEachModule(std::span<Module* const> modules, Callback&& callback)
{
    for (Module* const module : modules)
    {
        if (module == nullptr)
        {
            continue;
        }

        if (!callback(*module))
        {
            return false;
        }
    }

    return true;
}

} // namespace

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
    if (modules_.empty())
    {
        for (std::unique_ptr<Module>& module : createBuiltInModules())
        {
            if (!registerModule(std::move(module)))
            {
                logger_.warn("Failed to register built-in module", std::string("kernel:modules"));
                break;
            }
        }

        sortModules();
    }

    (void)forEachModule(modules(), [this](Module& module) { return module.initialize(*this); });
}

void Kernel::configure()
{
    (void)forEachModule(modules(), [this](Module& module) { return module.configure(*this); });
    (void)forEachModule(modules(), [this](Module& module) { return module.configure(effectManager_); });
    (void)forEachModule(modules(), [this](Module& module) { return module.configure(paletteManager_); });
}

void Kernel::run()
{
    (void)forEachModule(modules(), [this](Module& module) { return module.run(*this); });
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
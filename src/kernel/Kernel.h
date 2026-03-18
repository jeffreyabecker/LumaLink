#pragma once

#include <algorithm>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "msgbus/MessageBus.h"
#include "kernel/ConfigurationManager.h"

#include "kernel/EffectManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PresetValueStore.h"
#include "kernel/RenderingManager.h"
#include "kernel/Tasks.h"

#include "module/Module.h"
#include "render/RenderCommandQueue.h"
#include "render/RenderPipeline.h"

namespace PicoLED
{

class Logger;

class Kernel
{
  public:
    Kernel(FS& filesystem, Logger& logger, const char* configPath = "/config");

    void boot();
    void initialize();
    void configure();
    void run();

    [[nodiscard]] bool registerModule(std::unique_ptr<Module> module)
    {
      if (module == nullptr || findModule(module->name()) != nullptr)
      {
        return false;
      }

      modules_.push_back(std::move(module));
      rebuildModuleView();

      return true;
    }

    void sortModules()
    {
      std::sort(modules_.begin(), modules_.end(),
            [](const std::unique_ptr<Module>& left, const std::unique_ptr<Module>& right)
            {
              if (left->rank() == right->rank())
              {
                return left->name() < right->name();
              }

              return left->rank() < right->rank();
            });

      rebuildModuleView();
    }

    [[nodiscard]] std::span<Module* const> modules() const
    {
      return std::span<Module* const>(moduleView_.data(), moduleView_.size());
    }

    [[nodiscard]] Module* findModule(std::string_view name) const
    {
      for (const auto& module : modules_)
      {
        if (module->name() == name)
        {
          return module.get();
        }
      }

      return nullptr;
    }

    [[nodiscard]] Tasks& tasks();
    [[nodiscard]] MessageBus& messageBus();
    [[nodiscard]] Logger& logger();
    [[nodiscard]] PaletteCatalogStore& palettes();
    [[nodiscard]] EffectManager& effects();

    ConfigurationManager configurationManager_;
    HardwareManager hardwareManager_;
    PaletteCatalogStore paletteManager_;
    PresetValueStore presetValueStore_;
    EffectManager effectManager_;
    RenderingManager renderingManager_;
    InMemoryRenderCommandQueue renderCommandQueue_{};
    RenderPipeline renderPipeline_;
    Logger& logger_;
    MessageBus messageBus_{};
    Tasks tasks_{};

    private:
    void rebuildModuleView()
    {
      moduleView_.clear();
      moduleView_.reserve(modules_.size());

      for (const std::unique_ptr<Module>& module : modules_)
      {
        moduleView_.push_back(module.get());
      }
    }

    std::vector<std::unique_ptr<Module>> modules_{};
    std::vector<Module*> moduleView_{};
};

} // namespace PicoLED
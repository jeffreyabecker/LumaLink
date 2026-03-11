#pragma once

#include <algorithm>
#include <span>
#include <string_view>
#include <vector>

#include "kernel/ConfigurationManager.h"
#include "module/Module.h"

namespace PicoLED
{

class ModuleManager
{
  public:
    explicit ModuleManager(ConfigurationManager& configurationManager) : configurationManager_(configurationManager) {}

    [[nodiscard]] bool registerModule(Module& module)
    {
        if (initialized_ || find(module.name()) != nullptr)
        {
            return false;
        }

        modules_.push_back(&module);
        catalogGeneration_ += 1;
        return true;
    }

    [[nodiscard]] bool begin()
    {
        if (initialized_)
        {
            return true;
        }

        if (!configurationManager_.ready())
        {
            return false;
        }

        std::sort(modules_.begin(), modules_.end(),
                  [](const Module* left, const Module* right)
                  {
                      if (left->rank() == right->rank())
                      {
                          return left->name() < right->name();
                      }

                      return left->rank() < right->rank();
                  });

        initialized_ = true;
        catalogGeneration_ += 1;
        return true;
    }

    [[nodiscard]] bool ready() const { return initialized_; }

    [[nodiscard]] std::span<Module* const> modules() const
    {
        return std::span<Module* const>(modules_.data(), modules_.size());
    }

    [[nodiscard]] Module* find(std::string_view name) const
    {
        for (Module* module : modules_)
        {
            if (module->name() == name)
            {
                return module;
            }
        }

        return nullptr;
    }

    [[nodiscard]] bool disableModule(std::string_view name)
    {
        Module* module = find(name);
        if (module == nullptr || !module->isEnabled())
        {
            return false;
        }

        module->setEnabled(false);
        catalogGeneration_ += 1;
        return true;
    }

    [[nodiscard]] uint32_t catalogGeneration() const { return catalogGeneration_; }

  private:
    ConfigurationManager& configurationManager_;
    bool initialized_ = false;
    uint32_t catalogGeneration_ = 0;
    std::vector<Module*> modules_;
};

} // namespace PicoLED
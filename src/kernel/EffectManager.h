#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "kernel/ConfigurationManager.h"
#include "kernel/EffectRegistration.h"

namespace PicoLED
{

class EffectManager
{
  public:
    explicit EffectManager(ConfigurationManager& configurationManager) : configurationManager_(configurationManager) {}

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] bool registerEffect(Render::EffectRegistration registration);
    [[nodiscard]] bool registerEffectFromModule(std::string_view sourceModule, Render::EffectRegistration registration);
    [[nodiscard]] bool unregisterEffect(std::string_view effectId);
    [[nodiscard]] std::size_t unregisterEffectsFromModule(std::string_view sourceModule);
    [[nodiscard]] const Render::EffectRegistration* find(std::string_view effectId) const;
    [[nodiscard]] std::span<const Render::EffectRegistration> registrations() const;
    [[nodiscard]] std::size_t registrationCount() const;
    [[nodiscard]] uint32_t catalogVersion() const;

  private:
    ConfigurationManager& configurationManager_;
    std::vector<Render::EffectRegistration> registrations_{};
    uint32_t catalogVersion_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED
#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "kernel/ConfigurationManager.h"
#include "render/EffectRegistration.h"
#include "render/RenderState.h"

namespace PicoLED
{

class EffectManager : public IRenderEffectResolver
{
  public:
    explicit EffectManager(ConfigurationManager& configurationManager) : configurationManager_(configurationManager) {}

    bool begin();
    [[nodiscard]] bool ready() const;
    [[nodiscard]] bool registerEffect(Render::EffectRegistration registration);
    [[nodiscard]] bool unregisterEffect(std::string_view effectId);
    [[nodiscard]] std::size_t unregisterEffectsFromModule(std::string_view sourceModule);
    [[nodiscard]] const Render::EffectRegistration* find(std::string_view effectId) const;
    [[nodiscard]] std::span<const Render::EffectRegistration> registrations() const;
    [[nodiscard]] std::size_t registrationCount() const;
    [[nodiscard]] uint32_t catalogVersion() const;
    [[nodiscard]] Render::BaseEffectPtr createEffect(std::string_view effectId) const override;

  private:
    ConfigurationManager& configurationManager_;
    std::vector<Render::EffectRegistration> registrations_{};
    uint32_t catalogVersion_ = 0;
    bool initialized_ = false;
};

} // namespace PicoLED
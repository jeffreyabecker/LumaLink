#pragma once

#include <cstdint>
#include <string_view>

#include "kernel/EffectRegistration.h"
#include "module/Module.h"

namespace PicoLED
{

class EffectManager;
class Kernel;

enum class EffectModuleRegistrationPhase : uint8_t
{
    Configure,
    Setup,
};

class EffectRegistrar
{
  public:
    EffectRegistrar(EffectManager& effectManager, std::string_view sourceModule)
        : effectManager_(effectManager), sourceModule_(sourceModule)
    {
    }

    [[nodiscard]] bool registerEffect(Render::EffectRegistration registration);
    [[nodiscard]] std::string_view sourceModule() const { return sourceModule_; }

  private:
    EffectManager& effectManager_;
    std::string_view sourceModule_;
};

class EffectModule : public Module
{
  public:
    static constexpr std::string_view EffectModuleNamePrefix = "effects.";

    explicit EffectModule(std::string_view name,
                          EffectModuleRegistrationPhase registrationPhase = EffectModuleRegistrationPhase::Configure,
                          uint16_t rank = 100, bool critical = false, bool enabledByDefault = true)
        : Module(name, rank, critical, enabledByDefault), registrationPhase_(registrationPhase)
    {
    }

    bool configure(Kernel& kernel) final;
    bool setup(Kernel& kernel) final;

  protected:
    virtual bool onConfigure(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool onSetup(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool registerEffects(EffectRegistrar& registrar) = 0;

    [[nodiscard]] EffectModuleRegistrationPhase registrationPhase() const { return registrationPhase_; }

  private:
    [[nodiscard]] bool runEffectRegistration(Kernel& kernel, EffectModuleRegistrationPhase currentPhase);

    EffectModuleRegistrationPhase registrationPhase_ = EffectModuleRegistrationPhase::Configure;
    bool effectsRegistered_ = false;
};

} // namespace PicoLED
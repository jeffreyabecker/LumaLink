#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/EffectRegistration.h"
#include "module/Module.h"
#include "render/RuntimePaletteTypes.h"

namespace PicoLED
{

class Kernel;

enum class PaletteModuleRegistrationPhase : uint8_t
{
    Configure,
    Setup,
    Begin,
};

class PaletteRegistrar
{
  public:
    PaletteRegistrar(Kernel& kernel, std::string_view sourceModule) : kernel_(kernel), sourceModule_(sourceModule) {}

    [[nodiscard]] bool registerPalette(std::string id, std::string displayName,
                                       std::vector<Render::EffectParameterDescriptor> parameters,
                                       RuntimePaletteFactory factory);
    [[nodiscard]] std::string_view sourceModule() const { return sourceModule_; }

  private:
    Kernel& kernel_;
    std::string_view sourceModule_;
};

class PaletteModule : public Module
{
  public:
    static constexpr std::string_view PaletteModuleNamePrefix = "palettes.";

    explicit PaletteModule(std::string_view name,
                           PaletteModuleRegistrationPhase registrationPhase = PaletteModuleRegistrationPhase::Configure,
                           uint16_t rank = 100, bool critical = false, bool enabledByDefault = true)
        : Module(name, rank, critical, enabledByDefault), registrationPhase_(registrationPhase)
    {
    }

    bool configure(Kernel& kernel) final;
    bool setup(Kernel& kernel) final;
    bool begin(Kernel& kernel) final;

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

    virtual bool onBegin(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool registerPalettes(PaletteRegistrar& registrar) = 0;

    [[nodiscard]] PaletteModuleRegistrationPhase registrationPhase() const { return registrationPhase_; }

  private:
    [[nodiscard]] bool runPaletteRegistration(Kernel& kernel, PaletteModuleRegistrationPhase currentPhase);

    PaletteModuleRegistrationPhase registrationPhase_ = PaletteModuleRegistrationPhase::Configure;
    bool palettesRegistered_ = false;
};

} // namespace PicoLED
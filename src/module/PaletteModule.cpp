#include "module/PaletteModule.h"

#include "kernel/Kernel.h"

namespace PicoLED
{

bool PaletteRegistrar::registerPalette(std::string id, std::string displayName,
                                       std::vector<Render::EffectParameterDescriptor> parameters,
                                       RuntimePaletteFactory factory)
{
    return kernel_.registerModulePalette(sourceModule_, std::move(id), std::move(displayName), std::move(parameters),
                                         std::move(factory));
}

bool PaletteModule::configure(Kernel& kernel)
{
    if (!onConfigure(kernel))
    {
        return false;
    }

    if (!isEnabled())
    {
        return true;
    }

    return runPaletteRegistration(kernel, PaletteModuleRegistrationPhase::Configure);
}

bool PaletteModule::setup(Kernel& kernel)
{
    if (!onSetup(kernel))
    {
        return false;
    }

    if (!isEnabled())
    {
        return true;
    }

    return runPaletteRegistration(kernel, PaletteModuleRegistrationPhase::Setup);
}

bool PaletteModule::begin(Kernel& kernel)
{
    if (!onBegin(kernel))
    {
        return false;
    }

    if (!isEnabled())
    {
        return true;
    }

    return runPaletteRegistration(kernel, PaletteModuleRegistrationPhase::Begin);
}

bool PaletteModule::runPaletteRegistration(Kernel& kernel, PaletteModuleRegistrationPhase currentPhase)
{
    if (palettesRegistered_ || registrationPhase_ != currentPhase)
    {
        return true;
    }

    if (!name().starts_with(PaletteModuleNamePrefix))
    {
        return false;
    }

    PaletteRegistrar registrar(kernel, name());
    if (!registerPalettes(registrar))
    {
        return false;
    }

    palettesRegistered_ = true;
    return true;
}

} // namespace PicoLED
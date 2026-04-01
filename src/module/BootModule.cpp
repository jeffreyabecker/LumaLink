#include "module/BootModule.h"

#include "kernel/EffectManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PresetValueStore.h"
#include "kernel/RenderingManager.h"
#include "msgbus/MessageBus.h"
#include "msgbus/effects/EffectCatalogMessageRegistration.h"
#include "msgbus/palettes/PaletteCatalogMessageRegistration.h"
#include "msgbus/presets/PresetValueMessageRegistration.h"
#include "msgbus/rendering/RenderingMessageRegistration.h"
#include "msgbus/system/SystemControlMessageRegistration.h"
#include "platform/IRuntimeControlSurface.h"
#include "render/OutputFactory.h"

namespace PicoLED
{

BootModule::BootModule() : Module(ModuleName, StartupRequiredRank, true)
{
}

bool BootModule::configure(ServiceRegistry& services)
{
    if (baselineMessagesRegistered_)
    {
        return true;
    }

    MessageBus* messageBus = services.find<MessageBus>(ServiceRegistry::MessageBusServiceTag);
    EffectManager* effectManager = services.find<EffectManager>(ServiceRegistry::EffectManagerServiceTag);
    PaletteCatalogStore* paletteCatalogStore =
        services.find<PaletteCatalogStore>(ServiceRegistry::PaletteCatalogStoreServiceTag);
    PresetValueStore* presetValueStore = services.find<PresetValueStore>(ServiceRegistry::PresetValueStoreServiceTag);
    HardwareManager* hardwareManager = services.find<HardwareManager>(ServiceRegistry::HardwareManagerServiceTag);
    RenderingManager* renderingManager = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);
    OutputFactory* outputFactory = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    IRuntimeControlSurface* runtimeControl =
        services.find<IRuntimeControlSurface>(ServiceRegistry::RuntimeControlServiceTag);

    if (messageBus == nullptr || effectManager == nullptr || paletteCatalogStore == nullptr ||
        presetValueStore == nullptr || renderingManager == nullptr || outputFactory == nullptr)
    {
        return true;
    }

    baselineMessagesRegistered_ =
        registerEffectCatalogMessages(*messageBus, *effectManager) &&
        registerPaletteCatalogMessages(*messageBus, *paletteCatalogStore) &&
        registerPresetValueMessages(*messageBus, *presetValueStore) &&
        MsgBus::Rendering::registerRenderingMessages(*messageBus, *renderingManager, *outputFactory) &&
        MsgBus::System::registerSystemControlMessages(*messageBus, renderingManager, runtimeControl, hardwareManager);
    return baselineMessagesRegistered_;
}

} // namespace PicoLED
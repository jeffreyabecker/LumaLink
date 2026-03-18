#include "module/BootModule.h"

#include "kernel/EffectManager.h"
#include "kernel/PaletteCatalogStore.h"
#include "kernel/PresetValueStore.h"
#include "kernel/RenderingManager.h"
#include "msgbus/MessageBus.h"
#include "msgbus/effects/EffectCatalogMessageRegistration.h"
#include "msgbus/palettes/PaletteCatalogMessageRegistration.h"
#include "msgbus/presets/PresetValueMessageRegistration.h"
#include "msgbus/rendering/RenderingMessageRegistration.h"
#include "msgbus/system/SystemControlMessageRegistration.h"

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
    RenderingManager* renderingManager = services.find<RenderingManager>(ServiceRegistry::RenderingManagerServiceTag);

    if (messageBus == nullptr || effectManager == nullptr || paletteCatalogStore == nullptr ||
        presetValueStore == nullptr || renderingManager == nullptr)
    {
        return true;
    }

    baselineMessagesRegistered_ = registerEffectCatalogMessages(*messageBus, *effectManager) &&
                                  registerPaletteCatalogMessages(*messageBus, *paletteCatalogStore) &&
                                  registerPresetValueMessages(*messageBus, *presetValueStore) &&
                                  MsgBus::Rendering::registerRenderingMessages(*messageBus, *renderingManager) &&
                                  registerSystemControlMessages(*messageBus);
    return baselineMessagesRegistered_;
}

} // namespace PicoLED
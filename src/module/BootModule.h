#pragma once

#include "module/Module.h"

namespace PicoLED
{

namespace MsgBus
{
class MessageBus;
}

class EffectManager;
class PaletteCatalogStore;
class PresetValueStore;
class RenderingManager;

using MessageBus = MsgBus::MessageBus;

class BootModule : public Module
{
  public:
    static constexpr std::string_view ModuleName = "boot";

    BootModule();

    bool configure(ServiceRegistry& services);

  private:
    bool baselineMessagesRegistered_ = false;
};

} // namespace PicoLED
#include "kernel/HardwareManager.h"

namespace PicoLED
{
    namespace
    {

        static constexpr const char *PlatformModuleName = "platform";
        static constexpr const char *HardwareModuleName = "hardware";
    }
    HardwareManager::HardwareManager(ConfigurationManager &configManager)
        : configManager_(configManager)
    {
    }

    bool HardwareManager::begin()
    {
        if (initialized_)
        {
            return true;
        }

        if (!configManager_.ready())
        {
            return false;
        }

        initialized_ = true;
        return true;
    }

    bool HardwareManager::ready() const
    {
        return initialized_;
    }

} // namespace PicoLED

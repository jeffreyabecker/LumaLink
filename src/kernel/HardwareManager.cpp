#include "kernel/HardwareManager.h"

namespace PicoLED
{

    HardwareManager::HardwareManager(ConfigurationManager &configManager)
        : configManager_(configManager)
    {
    }

    bool HardwareManager::begin()
    {
        (void)configManager_;
        initialized_ = true;
        return true;
    }

} // namespace PicoLED

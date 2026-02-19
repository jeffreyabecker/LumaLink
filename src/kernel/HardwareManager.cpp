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
        (void)configManager_;
        initialized_ = true;
        return true;
    }

} // namespace PicoLED

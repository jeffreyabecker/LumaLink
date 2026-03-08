#pragma once

#include <Arduino.h>

#include "kernel/ConfigurationManager.h"

namespace PicoLED
{

    class HardwareManager
    {
    public:
        explicit HardwareManager(ConfigurationManager &configManager);
        bool begin();
        [[nodiscard]] bool ready() const;

    private:
        ConfigurationManager &configManager_;
        bool initialized_ = false;
    };

} // namespace PicoLED

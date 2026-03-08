#include <Arduino.h>
#include <LittleFS.h>

#include "config/DeviceConfig.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "module/ModuleManager.h"
#include "observability/BootLog.h"
#include "observability/Logger.h"

namespace PicoLED
{

namespace
{

uint32_t platformMillis()
{
    return millis();
}

} // namespace

class App
{
public:
    void setup()
    {
        Serial.begin(115200);
        installBootLogSink(logger_);

        pinMode(LED_BUILTIN, OUTPUT);
        digitalWrite(LED_BUILTIN, HIGH);

        if (!kernel_.configure() || !kernel_.setup() || !kernel_.begin())
        {
            logger_.critical("Kernel startup failed", std::string("kernel"));

            return;
        }

        const DeviceConfig defaultDeviceConfig{};
        const DeviceConfig deviceConfig = config_.read("device", defaultDeviceConfig);

        if (!config_.write("device", deviceConfig))
        {
            logger_.error("Failed to write device module config", std::string("config:device"));
        }

        logger_.info(std::string("Device name: ") + deviceConfig.name.c_str(),
                     std::string("config:device"));
    }

    void loop()
    {
        kernel_.loop();

        if (kernel_.isFaulted())
        {
            return;
        }

        static uint32_t lastToggleMs = 0;
        static bool on = true;

        uint32_t now = millis();
        if ((now - lastToggleMs) >= 500)
        {
            on = !on;
            digitalWrite(LED_BUILTIN, on ? HIGH : LOW);
            lastToggleMs = now;
        }

    }

private:
    ConfigurationManager config_{LittleFS, "/config"};
    HardwareManager hardware_{config_};
    ModuleManager moduleManager_{config_};
    Logger logger_{platformMillis};
    Kernel kernel_{config_, hardware_, moduleManager_, logger_};
};

App app;

} // namespace PicoLED

void setup()
{
    PicoLED::app.setup();
}

void loop()
{
    PicoLED::app.loop();
}

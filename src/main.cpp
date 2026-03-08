#include <Arduino.h>
#include <LittleFS.h>

#include "kernel/ConfigurationManager.h"
#include "kernel/HardwareManager.h"
#include "kernel/Kernel.h"
#include "module/ModuleManager.h"

namespace PicoLED
{

class App
{
public:
    void setup()
    {
        Serial.begin(115200);

        pinMode(LED_BUILTIN, OUTPUT);
        digitalWrite(LED_BUILTIN, HIGH);

        if (!kernel_.configure() || !kernel_.setup() || !kernel_.begin())
        {
            Serial.println("[kernel] startup failed");

            for (const StartupIssue& issue : kernel_.startupIssues())
            {
                Serial.print("[startup] ");
                Serial.print(issue.subsystem.data());
                Serial.print(" ");
                Serial.print(issue.code.data());
                Serial.print(" ");
                Serial.println(issue.message.data());
            }

            return;
        }

        JsonObject deviceConfig = config_.read("device");
        if (!deviceConfig["name"].is<const char*>())
        {
            deviceConfig["name"] = "picoled";
        }

        if (!deviceConfig["version"].is<const char*>())
        {
            deviceConfig["version"] = "0.1.0";
        }

        if (!config_.write("device", deviceConfig))
        {
            Serial.println("[config] failed to write device module config");
        }

        Serial.print("[config] device name: ");
        Serial.println(deviceConfig["name"] | "picoled");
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
    Kernel kernel_{config_, hardware_, moduleManager_};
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

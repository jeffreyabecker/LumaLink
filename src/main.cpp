#include <Arduino.h>
#include <LittleFS.h>

#include "kernel/ConfigurationManager.h"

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

        if (!config_.begin())
        {
            Serial.println("[config] LittleFS mount failed");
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

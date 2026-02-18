#include <Arduino.h>

namespace PicoLED
{

class App
{
public:
    void setup()
    {
        pinMode(LED_BUILTIN, OUTPUT);
        digitalWrite(LED_BUILTIN, HIGH);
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

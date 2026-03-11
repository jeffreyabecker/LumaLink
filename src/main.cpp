#include "App.h"

void setup()
{
    PicoLED::app.setup();
}

void loop()
{
    while (true)
    {
        PicoLED::app.loop();
    }
}

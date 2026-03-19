#include "App.h"

static void setUp()
{
    PicoLED::app.setUp();
}

void loop()
{
    while (true)
    {
        PicoLED::app.loop();
    }
}

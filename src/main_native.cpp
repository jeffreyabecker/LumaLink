#include "App.h"

#if defined(NATIVE_BUILD) && !defined(PIO_UNIT_TESTING)

int main()
{
    PicoLED::app.setup();
    return 0;
}

#endif
#include "App.h"

#ifdef NATIVE_BUILD

int main()
{
    PicoLED::app.setup();
    return 0;
}

#endif
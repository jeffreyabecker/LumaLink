#include "App.h"

#if defined(NATIVE_BUILD) && defined(NATIVE_APP) && !defined(PIO_UNIT_TESTING)

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    PicoLED::app.setUp();
    return 0;
}

#endif
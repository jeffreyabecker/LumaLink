#pragma once

#include "PicoLedBuild.h"

#include "module/ModuleManager.h"
#include "module/ModuleRegistration.h"

#include "module/BootModule.h"

#if PICOLED_ENABLE_MODULE_EFFECTS_CORE
#include "modules/effects_core/EffectsCoreModule.h"
#endif

#if PICOLED_ENABLE_MODULE_FIRE
#include "modules/fire/FireModule.h"
#endif

#if PICOLED_ENABLE_MODULE_SERIAL_CONTROL
#include "modules/serial_control/SerialControlModule.h"
#endif

#if PICOLED_ENABLE_MODULE_HTTP
#include "modules/http/HttpModule.h"
#endif

#if PICOLED_ENABLE_MODULE_RENDER_STREAM && PICOLED_ENABLE_MODULE_HTTP
#include "modules/render_stream/RenderStreamModule.h"
#endif

#if PICOLED_PLATFORM_ARDUINO
#include "modules/platform/ArduinoModule.h"
#endif

#if PICOLED_PLATFORM_NATIVE
#include "modules/platform/NativeModule.h"
#endif

namespace PicoLED
{

[[nodiscard]] inline bool initializeModules(ModuleManager& moduleManager)
{
    if (!moduleManager.add(ModuleRegistration::create<BootModule>()))
    {
        return false;
    }

#if PICOLED_ENABLE_MODULE_EFFECTS_CORE
    if (!moduleManager.add(ModuleRegistration::create<EffectsCoreModule>()))
    {
        return false;
    }
#endif

#if PICOLED_ENABLE_MODULE_FIRE
    if (!moduleManager.add(ModuleRegistration::create<PicoLED::Fire::FireModule>()))
    {
        return false;
    }
#endif

#if PICOLED_ENABLE_MODULE_SERIAL_CONTROL
    if (!moduleManager.add(ModuleRegistration::create<SerialControlModule>()))
    {
        return false;
    }
#endif

#if PICOLED_ENABLE_MODULE_HTTP
    if (!moduleManager.add(ModuleRegistration::create<HttpModule>()))
    {
        return false;
    }
#endif

#if PICOLED_ENABLE_MODULE_RENDER_STREAM && PICOLED_ENABLE_MODULE_HTTP
    if (!moduleManager.add(ModuleRegistration::create<RenderStreamModule>()))
    {
        return false;
    }
#endif

#if PICOLED_PLATFORM_ARDUINO
    if (!moduleManager.add(ModuleRegistration::create<ArduinoModule>()))
    {
        return false;
    }
#endif

#if PICOLED_PLATFORM_NATIVE
    if (!moduleManager.add(ModuleRegistration::create<NativeModule>()))
    {
        return false;
    }
#endif

    return true;
}

} // namespace PicoLED

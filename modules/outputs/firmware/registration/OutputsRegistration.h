#pragma once

#include <memory>
#include <vector>

#include "modules/outputs/firmware/DebugOnlyOutputTypeDescriptor.h"
#include "module/OutputTypeDescriptor.h"
#include "modules/outputs/firmware/registration/OutputDescriptorVector.h"

#if PICOLED_PLATFORM_ARDUINO
#include "modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptors.h"
#endif

#if PICOLED_PLATFORM_NATIVE
#include "modules/outputs/firmware/platform/native/NativeOutputTypeDescriptors.h"
#endif

namespace PicoLED::OutputsRegistration
{

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeBuiltInOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors;

    descriptors.push_back(std::make_unique<DebugOnlyOutputTypeDescriptor>());

#if PICOLED_PLATFORM_ARDUINO
    appendDescriptors(descriptors, ArduinoOutputTypeDescriptors::makeArduinoOutputTypeDescriptors());
#endif

#if PICOLED_PLATFORM_NATIVE
    appendDescriptors(descriptors, NativeOutputTypeDescriptors::makeNativeOutputTypeDescriptors());
#endif

    return descriptors;
}

} // namespace PicoLED::OutputsRegistration
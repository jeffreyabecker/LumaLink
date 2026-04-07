#pragma once

#include <memory>
#include <vector>

#include "modules/outputs/firmware/DebugOnlyOutputTypeDescriptor.h"
#include "module/OutputTypeDescriptor.h"
#include "modules/outputs/firmware/registration/OutputDescriptorVector.h"

#if LUMALINK_PLATFORM_ARDUINO
#include "modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptors.h"
#endif

namespace lumalink::outputs_registration
{

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeBuiltInOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors;

    descriptors.push_back(std::make_unique<DebugOnlyOutputTypeDescriptor>());

#if LUMALINK_PLATFORM_ARDUINO
    appendDescriptors(descriptors, ArduinoOutputTypeDescriptors::makeArduinoOutputTypeDescriptors());
#endif

    return descriptors;
}

} // namespace lumalink::outputs_registration
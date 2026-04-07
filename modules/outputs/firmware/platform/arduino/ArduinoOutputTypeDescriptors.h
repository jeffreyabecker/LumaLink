#pragma once

#include <memory>
#include <vector>

#include "module/OutputTypeDescriptor.h"
#include "modules/outputs/firmware/platform/arduino/ArduinoClockedOutputTypeDescriptors.h"
#include "modules/outputs/firmware/platform/arduino/ArduinoLightOutputTypeDescriptors.h"
#include "modules/outputs/firmware/platform/arduino/ArduinoOneWireOutputTypeDescriptors.h"

namespace lumalink
{

namespace ArduinoOutputTypeDescriptors
{

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeArduinoOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors = makeArduinoOneWireOutputTypeDescriptors();

    auto clockedDescriptors = makeArduinoClockedOutputTypeDescriptors();
    descriptors.insert(descriptors.end(), std::make_move_iterator(clockedDescriptors.begin()),
                       std::make_move_iterator(clockedDescriptors.end()));

    auto lightDescriptors = makeArduinoLightOutputTypeDescriptors();
    descriptors.insert(descriptors.end(), std::make_move_iterator(lightDescriptors.begin()),
                       std::make_move_iterator(lightDescriptors.end()));

    return descriptors;
}

} // namespace ArduinoOutputTypeDescriptors

} // namespace lumalink
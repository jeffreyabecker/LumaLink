#pragma once

#include <memory>
#include <vector>

#include "module/OutputTypeDescriptor.h"
#include "modules/outputs/firmware/platform/native/NativePrintOutputTypeDescriptor.h"

namespace PicoLED::NativeOutputTypeDescriptors
{

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeNativeOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors;
    descriptors.push_back(std::make_unique<Detail::NativePrintOutputTypeDescriptor>());
    return descriptors;
}

} // namespace PicoLED::NativeOutputTypeDescriptors
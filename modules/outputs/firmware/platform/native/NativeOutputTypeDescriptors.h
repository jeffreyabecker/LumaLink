#pragma once

#include <memory>
#include <vector>

#include "module/OutputTypeDescriptor.h"

namespace PicoLED::NativeOutputTypeDescriptors
{

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeNativeOutputTypeDescriptors()
{
    return {};
}

} // namespace PicoLED::NativeOutputTypeDescriptors
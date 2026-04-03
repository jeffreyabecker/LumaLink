#pragma once

#include <memory>
#include <vector>

#include "module/OutputTypeDescriptor.h"

namespace PicoLED::OutputsRegistration
{

inline void appendDescriptors(std::vector<std::unique_ptr<OutputTypeDescriptor>>& target,
                              std::vector<std::unique_ptr<OutputTypeDescriptor>>&& source)
{
    target.insert(target.end(), std::make_move_iterator(source.begin()), std::make_move_iterator(source.end()));
}

} // namespace PicoLED::OutputsRegistration
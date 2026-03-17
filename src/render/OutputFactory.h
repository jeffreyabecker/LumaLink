#pragma once

#include <memory>

#include "ColorTypes.h"
#include "core/IPixelBus.h"
#include "render/OutputDescriptor.h"

namespace PicoLED
{

class OutputFactory
{
  public:
    [[nodiscard]] static std::unique_ptr<lw::IPixelBus<Color>> buildBus(const OutputDescriptor& descriptor);
};

} // namespace PicoLED
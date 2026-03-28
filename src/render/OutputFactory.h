#pragma once

#include <memory>

#include "ColorTypes.h"
#include "core/IPixelBus.h"
#include "render/OutputDescriptor.h"

namespace PicoLED
{

class Logger;

class OutputFactory
{
  public:
    [[nodiscard]] static std::unique_ptr<lw::IPixelBus<Color>> buildBus(const OutputDescriptor& descriptor,
                                                                        Logger* logger = nullptr);
};

} // namespace PicoLED
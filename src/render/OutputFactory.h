#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>

#include "ColorTypes.h"
#include "core/IPixelBus.h"
#include "render/OutputDescriptor.h"

namespace PicoLED
{

class Logger;

class OutputFactory
{
  public:
    using BuilderFunction = std::function<std::unique_ptr<lw::IPixelBus<Color>>(const OutputDescriptor&)>;

    explicit OutputFactory(Logger* logger = nullptr);

    [[nodiscard]] bool registerBuilder(std::string type, BuilderFunction builder);
    void clearBuilders();

    [[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildBus(const OutputDescriptor& descriptor) const;

  private:
    Logger* logger_ = nullptr;
    std::map<std::string, BuilderFunction> builders_{};
};

} // namespace PicoLED
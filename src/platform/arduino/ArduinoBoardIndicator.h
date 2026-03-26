#pragma once

namespace PicoLED
{

class ArduinoBoardIndicator
{
  public:
    void begin();
    void setActive(bool active);
};

} // namespace PicoLED
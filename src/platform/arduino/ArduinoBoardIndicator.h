#pragma once

namespace lumalink
{

class ArduinoBoardIndicator
{
  public:
    void begin();
    void setActive(bool active);
};

} // namespace lumalink
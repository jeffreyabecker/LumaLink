#pragma once

#include <cstdint>

namespace PicoLED
{

using TimeProvider = uint32_t (*)();

void setTimeProvider(TimeProvider timeProvider);
[[nodiscard]] uint32_t currentTimeMs();

} // namespace PicoLED
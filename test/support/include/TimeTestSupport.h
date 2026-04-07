#pragma once

#include <cstdint>

namespace lumalink::test
{

[[nodiscard]] inline uint32_t& testTimeStorage()
{
    static uint32_t currentTimeMs = 0;
    return currentTimeMs;
}

[[nodiscard]] inline uint32_t currentTestTimeMs()
{
    return testTimeStorage();
}

inline void setCurrentTestTimeMs(const uint32_t value)
{
    testTimeStorage() = value;
}

inline uint32_t testTimeProvider()
{
    return testTimeStorage();
}

} // namespace lumalink::test
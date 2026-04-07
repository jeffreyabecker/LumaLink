#include "util/Time.h"

namespace LumaLink
{

namespace
{

TimeProvider& activeTimeProvider()
{
    static TimeProvider timeProvider = nullptr;
    return timeProvider;
}

} // namespace

void setTimeProvider(TimeProvider timeProvider)
{
    activeTimeProvider() = timeProvider;
}

uint32_t currentTimeMs()
{
    const TimeProvider timeProvider = activeTimeProvider();
    if (timeProvider == nullptr)
    {
        return 0;
    }

    return timeProvider();
}

} // namespace LumaLink
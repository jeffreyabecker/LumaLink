#pragma once

namespace lumalink
{

class Logger;

namespace platform_bootstrap
{

void installTimeProvider();
void prepareAppStartup(Logger& logger);

} // namespace platform_bootstrap

} // namespace lumalink
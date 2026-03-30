#pragma once

namespace PicoLED
{

class Logger;

namespace Platform
{

void installTimeProvider();
void prepareAppStartup(Logger& logger);

} // namespace Platform

} // namespace PicoLED
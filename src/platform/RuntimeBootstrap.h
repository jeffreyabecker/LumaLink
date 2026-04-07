#pragma once

namespace LumaLink
{

class Logger;

namespace Platform
{

void installTimeProvider();
void prepareAppStartup(Logger& logger);

} // namespace Platform

} // namespace LumaLink
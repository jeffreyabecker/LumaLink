#pragma once

#include <iosfwd>

namespace PicoLED::NativeRenderSimulator
{

int runCli(int argc, char** argv, std::ostream& output, std::ostream& error);

} // namespace PicoLED::NativeRenderSimulator
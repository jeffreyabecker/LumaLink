#include "modules/serial_control/SerialControlModule.h"

#include "kernel/Kernel.h"
#include "modules/serial_control/SerialControlModuleState.h"

namespace PicoLED
{

SerialControlModule::SerialControlModule()
    : Module("serial.control", 0, false, true), state_(std::make_unique<SerialControlModuleState>())
{
}

SerialControlModule::~SerialControlModule() = default;

bool SerialControlModule::setup(Kernel& kernel)
{
    (void)kernel;
    return true;
}

bool SerialControlModule::begin(Kernel& kernel)
{
    return state_ != nullptr && state_->registerIoTask(kernel, name());
}

} // namespace PicoLED
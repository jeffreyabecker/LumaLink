#include "modules/serial_control/SerialControlModule.h"

#include <memory>

#include "control/ControlCatalogProvider.h"
#include "control/QueryBus.h"
#include "kernel/Kernel.h"
#include "modules/serial_control/SerialControlContracts.h"

namespace PicoLED
{

using namespace SerialControl;

class SerialControlModule::StatusQueryHandler
    : public IQueryHandler<GetSerialControlStatusQuery, SerialControlStatusReadModel>
{
  public:
    QueryResult<SerialControlStatusReadModel> execute(const GetSerialControlStatusQuery&,
                                                      const QueryContext& context) override
    {
        SerialControlStatusReadModel model;
        return QueryResult<SerialControlStatusReadModel>::success(model, context.correlationId,
                                                                  "Serial control status");
    }
};

SerialControlModule::SerialControlModule() : Module("serial.control", 0, false, true)
{
    static StatusQueryHandler handler;
    handler_ = &handler;
}

bool SerialControlModule::setup(Kernel& kernel)
{
    return kernel.queries().registerHandler<GetSerialControlStatusQuery, SerialControlStatusReadModel>(name(),
                                                                                                       *handler_) &&
           kernel.controlDispatcher().registerQuery<GetSerialControlStatusQuery, SerialControlStatusReadModel>(
               name()) &&
           kernel.controlCatalog().registerQueryContract<GetSerialControlStatusQuery, SerialControlStatusReadModel>(
               name());
}

} // namespace PicoLED
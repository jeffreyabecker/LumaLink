#include "control/services/SystemControlService.h"

namespace PicoLED
{

bool SystemControlService::powerEnabled() const
{
    return powerEnabled_;
}

uint32_t SystemControlService::stateVersion() const
{
    return stateVersion_;
}

CommandValidationResult SystemControlService::validate(const RebootCommand& command) const
{
    (void)command;
    return CommandValidationResult::success();
}

CommandValidationResult SystemControlService::validate(const TurnOffLightsCommand& command) const
{
    (void)command;
    return CommandValidationResult::success();
}

CommandResult SystemControlService::reboot(const RebootCommand& command, const CommandContext& context)
{
    (void)command;
    return CommandResult::success(context.correlationId, stateVersion_, stateVersion_, "Reboot scaffold acknowledged");
}

CommandResult SystemControlService::turnOffLights(const TurnOffLightsCommand& command, const CommandContext& context)
{
    (void)command;
    return CommandResult::success(context.correlationId, stateVersion_, stateVersion_,
                                  "Turn-off-lights scaffold acknowledged");
}

SystemStateReadModel SystemControlService::snapshot(const uint32_t generatedAtMs) const
{
    SystemStateReadModel model;
    model.stateVersion = stateVersion_;
    model.generatedAtMs = generatedAtMs;
    model.powerEnabled = powerEnabled_;
    return model;
}

void SystemControlService::bindHandlers(RebootCommandHandler& rebootCommandHandler,
                                        TurnOffLightsCommandHandler& turnOffLightsCommandHandler,
                                        GetSystemStateQueryHandler& queryHandler)
{
    rebootCommandHandler.bind(*this);
    turnOffLightsCommandHandler.bind(*this);
    queryHandler.bind(*this);
}

bool SystemControlService::registerHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner,
                                            RebootCommandHandler& rebootCommandHandler,
                                            TurnOffLightsCommandHandler& turnOffLightsCommandHandler,
                                            GetSystemStateQueryHandler& queryHandler)
{
    return commands.registerHandler<RebootCommand>(owner, rebootCommandHandler) &&
           commands.registerValidator<RebootCommand>(owner, rebootCommandHandler) &&
           commands.registerHandler<TurnOffLightsCommand>(owner, turnOffLightsCommandHandler) &&
           commands.registerValidator<TurnOffLightsCommand>(owner, turnOffLightsCommandHandler) &&
           queries.registerHandler<GetSystemStateQuery, SystemStateReadModel>(owner, queryHandler);
}

bool SystemControlService::registerCatalog(ControlCatalogProvider& catalog, const std::string_view provider)
{
    return catalog.registerCommandContract<RebootCommand>(provider) &&
           catalog.registerCommandContract<TurnOffLightsCommand>(provider) &&
           catalog.registerQueryContract<GetSystemStateQuery, SystemStateReadModel>(provider);
}

bool SystemControlService::registerDispatcher(ControlDispatcher& dispatcher, const std::string_view provider)
{
    return dispatcher.registerCommand<RebootCommand>(provider) &&
           dispatcher.registerCommand<TurnOffLightsCommand>(provider) &&
           dispatcher.registerQuery<GetSystemStateQuery, SystemStateReadModel>(provider);
}

void RebootCommandHandler::bind(SystemControlService& service)
{
    service_ = &service;
}

CommandValidationResult RebootCommandHandler::validate(const RebootCommand& command, const CommandContext& context)
{
    (void)context;

    if (service_ == nullptr)
    {
        return CommandValidationResult::failure("CMD_INTERNAL_ERROR", "System control service is not initialized");
    }

    return service_->validate(command);
}

CommandResult RebootCommandHandler::execute(const RebootCommand& command, const CommandContext& context)
{
    if (service_ == nullptr)
    {
        return CommandResult::failure(context.correlationId, "CMD_INTERNAL_ERROR",
                                      "System control service is not initialized");
    }

    return service_->reboot(command, context);
}

void TurnOffLightsCommandHandler::bind(SystemControlService& service)
{
    service_ = &service;
}

CommandValidationResult TurnOffLightsCommandHandler::validate(const TurnOffLightsCommand& command,
                                                              const CommandContext& context)
{
    (void)context;

    if (service_ == nullptr)
    {
        return CommandValidationResult::failure("CMD_INTERNAL_ERROR", "System control service is not initialized");
    }

    return service_->validate(command);
}

CommandResult TurnOffLightsCommandHandler::execute(const TurnOffLightsCommand& command, const CommandContext& context)
{
    if (service_ == nullptr)
    {
        return CommandResult::failure(context.correlationId, "CMD_INTERNAL_ERROR",
                                      "System control service is not initialized");
    }

    return service_->turnOffLights(command, context);
}

void GetSystemStateQueryHandler::bind(const SystemControlService& service)
{
    service_ = &service;
}

QueryResult<SystemStateReadModel> GetSystemStateQueryHandler::execute(const GetSystemStateQuery&,
                                                                      const QueryContext& context)
{
    if (service_ == nullptr)
    {
        return QueryResult<SystemStateReadModel>::failure(context.correlationId, "SYSTEM_STATE_UNAVAILABLE",
                                                          "System control service is not initialized");
    }

    return QueryResult<SystemStateReadModel>::success(service_->snapshot(context.timestampMs), context.correlationId,
                                                      "System state snapshot");
}

} // namespace PicoLED
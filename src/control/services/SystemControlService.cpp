#include "control/services/SystemControlService.h"

namespace PicoLED
{

bool SystemControlService::powerEnabled() const
{
    return powerEnabled_;
}

uint8_t SystemControlService::brightness() const
{
    return brightness_;
}

uint32_t SystemControlService::stateVersion() const
{
    return stateVersion_;
}

uint32_t SystemControlService::renderAppliedStateVersion() const
{
    return renderAppliedStateVersion_;
}

CommandValidationResult SystemControlService::validate(const ApplySystemStateCommand& command) const
{
    if (!command.powerEnabled.has_value() && !command.brightness.has_value())
    {
        return CommandValidationResult::failure("CMD_SEMANTIC_INVALID",
                                                "System state command requires at least one field");
    }

    if (command.brightness.has_value() && *command.brightness > 255)
    {
        return CommandValidationResult::failure("CMD_SEMANTIC_INVALID", "Brightness must be between 0 and 255");
    }

    return CommandValidationResult::success();
}

CommandResult SystemControlService::apply(const ApplySystemStateCommand& command, const CommandContext& context)
{
    const uint32_t previousStateVersion = stateVersion_;
    bool changed = false;

    if (command.powerEnabled.has_value() && powerEnabled_ != *command.powerEnabled)
    {
        powerEnabled_ = *command.powerEnabled;
        changed = true;
    }

    if (command.brightness.has_value())
    {
        const uint8_t nextBrightness = static_cast<uint8_t>(*command.brightness);
        if (brightness_ != nextBrightness)
        {
            brightness_ = nextBrightness;
            changed = true;
        }
    }

    if (changed)
    {
        stateVersion_ += 1;
        renderAppliedStateVersion_ = stateVersion_;
        return CommandResult::success(context.correlationId, previousStateVersion, stateVersion_,
                                      "System state applied");
    }

    return CommandResult::success(context.correlationId, previousStateVersion, stateVersion_, "System state unchanged");
}

SystemStateReadModel SystemControlService::snapshot(const uint32_t generatedAtMs) const
{
    SystemStateReadModel model;
    model.stateVersion = stateVersion_;
    model.generatedAtMs = generatedAtMs;
    model.powerEnabled = powerEnabled_;
    model.brightness = brightness_;
    model.renderAppliedStateVersion = renderAppliedStateVersion_;
    return model;
}

void SystemControlService::bindHandlers(ApplySystemStateCommandHandler& commandHandler,
                                        GetSystemStateQueryHandler& queryHandler)
{
    commandHandler.bind(*this);
    queryHandler.bind(*this);
}

bool SystemControlService::registerHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner,
                                            ApplySystemStateCommandHandler& commandHandler,
                                            GetSystemStateQueryHandler& queryHandler)
{
    return commands.registerHandler<ApplySystemStateCommand>(owner, commandHandler) &&
           commands.registerValidator<ApplySystemStateCommand>(owner, commandHandler) &&
           queries.registerHandler<GetSystemStateQuery, SystemStateReadModel>(owner, queryHandler);
}

bool SystemControlService::registerCatalog(ControlCatalogProvider& catalog, const std::string_view provider)
{
    return catalog.registerCommandContract<ApplySystemStateCommand>(provider) &&
           catalog.registerQueryContract<GetSystemStateQuery, SystemStateReadModel>(provider);
}

bool SystemControlService::registerDispatcher(ControlDispatcher& dispatcher, const std::string_view provider)
{
    return dispatcher.registerCommand<ApplySystemStateCommand>(provider) &&
           dispatcher.registerQuery<GetSystemStateQuery, SystemStateReadModel>(provider);
}

void ApplySystemStateCommandHandler::bind(SystemControlService& service)
{
    service_ = &service;
}

CommandValidationResult ApplySystemStateCommandHandler::validate(const ApplySystemStateCommand& command,
                                                                 const CommandContext& context)
{
    (void)context;

    if (service_ == nullptr)
    {
        return CommandValidationResult::failure("CMD_INTERNAL_ERROR", "System control service is not initialized");
    }

    return service_->validate(command);
}

CommandResult ApplySystemStateCommandHandler::execute(const ApplySystemStateCommand& command,
                                                      const CommandContext& context)
{
    if (service_ == nullptr)
    {
        return CommandResult::failure(context.correlationId, "CMD_INTERNAL_ERROR",
                                      "System control service is not initialized");
    }

    return service_->apply(command, context);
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
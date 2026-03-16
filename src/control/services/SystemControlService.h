#pragma once

#include "control/CommandBus.h"
#include "control/ControlCatalogProvider.h"
#include "control/ControlDispatcher.h"
#include "control/QueryBus.h"
#include "control/contracts/system/SystemControlContracts.h"

namespace PicoLED
{

class RebootCommandHandler;
class TurnOffLightsCommandHandler;
class GetSystemStateQueryHandler;

class SystemControlService
{
  public:
    [[nodiscard]] bool powerEnabled() const;
    [[nodiscard]] uint32_t stateVersion() const;

    [[nodiscard]] CommandValidationResult validate(const RebootCommand& command) const;
    [[nodiscard]] CommandValidationResult validate(const TurnOffLightsCommand& command) const;
    [[nodiscard]] CommandResult reboot(const RebootCommand& command, const CommandContext& context);
    [[nodiscard]] CommandResult turnOffLights(const TurnOffLightsCommand& command, const CommandContext& context);
    [[nodiscard]] SystemStateReadModel snapshot(uint32_t generatedAtMs) const;
    void bindHandlers(RebootCommandHandler& rebootCommandHandler,
                      TurnOffLightsCommandHandler& turnOffLightsCommandHandler,
                      GetSystemStateQueryHandler& queryHandler);
    [[nodiscard]] bool registerHandlers(CommandBus& commands, QueryBus& queries, std::string_view owner,
                                        RebootCommandHandler& rebootCommandHandler,
                                        TurnOffLightsCommandHandler& turnOffLightsCommandHandler,
                                        GetSystemStateQueryHandler& queryHandler);
    [[nodiscard]] bool registerCatalog(ControlCatalogProvider& catalog, std::string_view provider);
    [[nodiscard]] bool registerDispatcher(ControlDispatcher& dispatcher, std::string_view provider);

  private:
    bool powerEnabled_ = true;
    uint32_t stateVersion_ = 0;
};

class RebootCommandHandler : public ICommandHandler<RebootCommand>, public ICommandValidator<RebootCommand>
{
  public:
    void bind(SystemControlService& service);

    CommandValidationResult validate(const RebootCommand& command, const CommandContext& context) override;
    CommandResult execute(const RebootCommand& command, const CommandContext& context) override;

  private:
    SystemControlService* service_ = nullptr;
};

class TurnOffLightsCommandHandler : public ICommandHandler<TurnOffLightsCommand>,
                                    public ICommandValidator<TurnOffLightsCommand>
{
  public:
    void bind(SystemControlService& service);

    CommandValidationResult validate(const TurnOffLightsCommand& command, const CommandContext& context) override;
    CommandResult execute(const TurnOffLightsCommand& command, const CommandContext& context) override;

  private:
    SystemControlService* service_ = nullptr;
};

class GetSystemStateQueryHandler : public IQueryHandler<GetSystemStateQuery, SystemStateReadModel>
{
  public:
    void bind(const SystemControlService& service);

    QueryResult<SystemStateReadModel> execute(const GetSystemStateQuery& query, const QueryContext& context) override;

  private:
    const SystemControlService* service_ = nullptr;
};

} // namespace PicoLED
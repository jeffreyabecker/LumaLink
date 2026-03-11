#pragma once

#include "control/CommandBus.h"
#include "control/ControlCatalogProvider.h"
#include "control/ControlDispatcher.h"
#include "control/QueryBus.h"
#include "control/contracts/system/SystemControlContracts.h"

namespace PicoLED
{

class ApplySystemStateCommandHandler;
class GetSystemStateQueryHandler;

class SystemControlService
{
  public:
    [[nodiscard]] bool powerEnabled() const;
    [[nodiscard]] uint8_t brightness() const;
    [[nodiscard]] uint32_t stateVersion() const;
    [[nodiscard]] uint32_t renderAppliedStateVersion() const;

    [[nodiscard]] CommandValidationResult validate(const ApplySystemStateCommand& command) const;
    [[nodiscard]] CommandResult apply(const ApplySystemStateCommand& command, const CommandContext& context);
    [[nodiscard]] SystemStateReadModel snapshot(uint32_t generatedAtMs) const;
    void bindHandlers(ApplySystemStateCommandHandler& commandHandler, GetSystemStateQueryHandler& queryHandler);
    [[nodiscard]] bool registerHandlers(CommandBus& commands, QueryBus& queries, std::string_view owner,
                                        ApplySystemStateCommandHandler& commandHandler,
                                        GetSystemStateQueryHandler& queryHandler);
    [[nodiscard]] bool registerCatalog(ControlCatalogProvider& catalog, std::string_view provider);
    [[nodiscard]] bool registerDispatcher(ControlDispatcher& dispatcher, std::string_view provider);

  private:
    bool powerEnabled_ = true;
    uint8_t brightness_ = 255;
    uint32_t stateVersion_ = 0;
    uint32_t renderAppliedStateVersion_ = 0;
};

class ApplySystemStateCommandHandler : public ICommandHandler<ApplySystemStateCommand>,
                                       public ICommandValidator<ApplySystemStateCommand>
{
  public:
    void bind(SystemControlService& service);

    CommandValidationResult validate(const ApplySystemStateCommand& command, const CommandContext& context) override;
    CommandResult execute(const ApplySystemStateCommand& command, const CommandContext& context) override;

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
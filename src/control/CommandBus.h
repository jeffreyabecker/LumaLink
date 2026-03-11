#pragma once

#include <algorithm>
#include <atomic>
#include <concepts>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "util/Time.h"
#include "util/Json.h"

namespace PicoLED
{

template <typename TType>
concept HasBusTypeKey = requires {
    { TType::TypeKey } -> std::convertible_to<std::string_view>;
};

template <typename TType>
concept IsCommandContract = IsJsonSchemaSerializable<TType> && HasBusTypeKey<TType>;

template <typename TType>
    requires HasBusTypeKey<TType>
[[nodiscard]] constexpr std::string_view busTypeKey()
{
    return std::string_view(TType::TypeKey);
}

enum class ControlSource : uint8_t
{
    Http,
    Serial,
    Ddp,
    Module,
};

struct CommandContext
{
    ControlSource source = ControlSource::Module;
    uint32_t correlationId = 0;
    uint32_t timestampMs = 0;
    std::string actor;
};

struct CommandResult
{
    bool ok = false;
    std::string code;
    std::string message;
    uint32_t correlationId = 0;
    std::optional<uint32_t> previousStateVersion;
    std::optional<uint32_t> newStateVersion;

    static CommandResult success(uint32_t correlationId, std::optional<uint32_t> previousStateVersion = std::nullopt,
                                 std::optional<uint32_t> newStateVersion = std::nullopt,
                                 std::string message = "Command executed")
    {
        return CommandResult{
            .ok = true,
            .code = "CMD_OK",
            .message = std::move(message),
            .correlationId = correlationId,
            .previousStateVersion = previousStateVersion,
            .newStateVersion = newStateVersion,
        };
    }

    static CommandResult failure(uint32_t correlationId, std::string code, std::string message)
    {
        return CommandResult{
            .ok = false,
            .code = std::move(code),
            .message = std::move(message),
            .correlationId = correlationId,
            .previousStateVersion = std::nullopt,
            .newStateVersion = std::nullopt,
        };
    }
};

enum class CommandValidationStage : uint8_t
{
    Schema = 0,
    Semantic = 1,
    Policy = 2,
};

struct CommandValidationResult
{
    bool ok = true;
    std::string code;
    std::string message;

    static CommandValidationResult success()
    {
        return CommandValidationResult{
            .ok = true,
            .code = {},
            .message = {},
        };
    }

    static CommandValidationResult failure(std::string code, std::string message)
    {
        return CommandValidationResult{
            .ok = false,
            .code = std::move(code),
            .message = std::move(message),
        };
    }
};

class ICommandHandlerBase
{
  public:
    virtual ~ICommandHandlerBase() = default;
};

class ICommandValidatorBase
{
  public:
    virtual ~ICommandValidatorBase() = default;
};

template <typename TCommand>
    requires IsCommandContract<TCommand>
class ICommandHandler : public ICommandHandlerBase
{
  public:
    virtual CommandResult execute(const TCommand& command, const CommandContext& context) = 0;
};

template <typename TCommand>
    requires IsCommandContract<TCommand>
class ICommandValidator : public ICommandValidatorBase
{
  public:
    virtual CommandValidationResult validate(const TCommand& command, const CommandContext& context) = 0;
};

class CommandBus
{
  public:
    using ExecutionObserver =
        std::function<void(std::string_view typeKey, const CommandContext& context, const CommandResult& result)>;

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] bool registerHandler(std::string_view owner, ICommandHandler<TCommand>& handler)
    {
        const std::string_view typeKey = busTypeKey<TCommand>();
        if (findRegistration(typeKey) != nullptr)
        {
            return false;
        }

        handlers_.push_back(CommandRegistration{
            .typeKey = typeKey,
            .owner = owner,
            .handler = &handler,
        });
        return true;
    }

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    bool registerValidator(std::string_view owner, ICommandValidator<TCommand>& validator,
                           CommandValidationStage stage = CommandValidationStage::Semantic)
    {
        validators_.push_back(CommandValidatorRegistration{
            .typeKey = busTypeKey<TCommand>(),
            .owner = owner,
            .stage = stage,
            .validator = &validator,
        });
        return true;
    }

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] bool hasHandler() const
    {
        return findRegistration(busTypeKey<TCommand>()) != nullptr;
    }

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] CommandResult execute(const TCommand& command, const CommandContext& context) const
    {
        const std::string_view typeKey = busTypeKey<TCommand>();
        const CommandRegistration* registration = findRegistration(typeKey);
        if (registration == nullptr)
        {
            const CommandResult result =
                CommandResult::failure(context.correlationId, "CMD_NOT_SUPPORTED", "No handler registered for command");
            notifyExecution(typeKey, context, result);
            return result;
        }

        const CommandValidationResult validation = validate(command, context);
        if (!validation.ok)
        {
            const CommandResult result = CommandResult::failure(
                context.correlationId, validation.code.empty() ? std::string("CMD_VALIDATION_FAILED") : validation.code,
                validation.message.empty() ? std::string("Command validation failed") : validation.message);
            notifyExecution(typeKey, context, result);
            return result;
        }

        auto* handler = static_cast<ICommandHandler<TCommand>*>(registration->handler);
        CommandResult result = handler->execute(command, context);
        result.correlationId = context.correlationId;

        if (result.ok && result.code.empty())
        {
            result.code = "CMD_OK";
        }

        if (result.ok && result.message.empty())
        {
            result.message = "Command executed";
        }

        notifyExecution(typeKey, context, result);

        return result;
    }

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] CommandResult execute(const TCommand& command, ControlSource source, std::string actor) const
    {
        return execute(command, CommandContext{
                                    .source = source,
                                    .correlationId = nextCorrelationId(),
                                    .timestampMs = currentTimeMs(),
                                    .actor = std::move(actor),
                                });
    }

    void unregisterOwner(std::string_view owner)
    {
        handlers_.erase(std::remove_if(handlers_.begin(), handlers_.end(),
                                       [owner](const CommandRegistration& registration)
                                       { return registration.owner == owner; }),
                        handlers_.end());

        validators_.erase(std::remove_if(validators_.begin(), validators_.end(),
                                         [owner](const CommandValidatorRegistration& registration)
                                         { return registration.owner == owner; }),
                          validators_.end());
    }

    [[nodiscard]] std::vector<std::string> registeredTypeKeysForOwner(std::string_view owner) const
    {
        std::vector<std::string> typeKeys;
        for (const CommandRegistration& registration : handlers_)
        {
            if (registration.owner == owner)
            {
                typeKeys.emplace_back(registration.typeKey);
            }
        }

        std::sort(typeKeys.begin(), typeKeys.end());
        return typeKeys;
    }

    [[nodiscard]] std::size_t handlerCount() const { return handlers_.size(); }

    void setExecutionObserver(ExecutionObserver observer) { executionObserver_ = std::move(observer); }

    void clearExecutionObserver() { executionObserver_ = {}; }

  private:
    [[nodiscard]] static uint32_t nextCorrelationId()
    {
        static std::atomic<uint32_t> nextId{1};
        return nextId.fetch_add(1, std::memory_order_relaxed);
    }

    struct CommandRegistration
    {
        std::string_view typeKey;
        std::string_view owner;
        ICommandHandlerBase* handler = nullptr;
    };

    struct CommandValidatorRegistration
    {
        std::string_view typeKey;
        std::string_view owner;
        CommandValidationStage stage = CommandValidationStage::Semantic;
        ICommandValidatorBase* validator = nullptr;
    };

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] CommandValidationResult validate(const TCommand& command, const CommandContext& context) const
    {
        for (CommandValidationStage stage :
             {CommandValidationStage::Schema, CommandValidationStage::Semantic, CommandValidationStage::Policy})
        {
            for (const CommandValidatorRegistration& registration : validators_)
            {
                if (registration.typeKey != busTypeKey<TCommand>() || registration.stage != stage)
                {
                    continue;
                }

                auto* validator = static_cast<ICommandValidator<TCommand>*>(registration.validator);
                const CommandValidationResult result = validator->validate(command, context);
                if (!result.ok)
                {
                    return result;
                }
            }
        }

        return CommandValidationResult::success();
    }

    void notifyExecution(std::string_view typeKey, const CommandContext& context, const CommandResult& result) const
    {
        if (executionObserver_)
        {
            executionObserver_(typeKey, context, result);
        }
    }

    [[nodiscard]] CommandRegistration* findRegistration(std::string_view typeKey)
    {
        for (CommandRegistration& registration : handlers_)
        {
            if (registration.typeKey == typeKey)
            {
                return &registration;
            }
        }

        return nullptr;
    }

    [[nodiscard]] const CommandRegistration* findRegistration(std::string_view typeKey) const
    {
        for (const CommandRegistration& registration : handlers_)
        {
            if (registration.typeKey == typeKey)
            {
                return &registration;
            }
        }

        return nullptr;
    }

    std::vector<CommandRegistration> handlers_;
    std::vector<CommandValidatorRegistration> validators_;
    ExecutionObserver executionObserver_{};
};

} // namespace PicoLED
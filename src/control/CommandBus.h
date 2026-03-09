#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "util/Json.h"

namespace PicoLED
{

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

    static CommandResult success(uint32_t correlationId,
                                 std::optional<uint32_t> previousStateVersion = std::nullopt,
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

    static CommandResult failure(uint32_t correlationId,
                                 std::string code,
                                 std::string message)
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

    static CommandValidationResult failure(std::string code,
                                           std::string message)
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

template <IsJsonSerializable TCommand>
class ICommandHandler : public ICommandHandlerBase
{
public:
    virtual CommandResult execute(const TCommand& command, const CommandContext& context) = 0;
};

template <IsJsonSerializable TCommand>
class ICommandValidator : public ICommandValidatorBase
{
public:
    virtual CommandValidationResult validate(const TCommand& command, const CommandContext& context) = 0;
};

class CommandBus
{
public:
    template <IsJsonSerializable TCommand>
    [[nodiscard]] bool registerHandler(std::string_view owner, ICommandHandler<TCommand>& handler)
    {
        const void* typeKey = commandTypeKey<TCommand>();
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

    template <IsJsonSerializable TCommand>
    bool registerValidator(std::string_view owner,
                           ICommandValidator<TCommand>& validator,
                           CommandValidationStage stage = CommandValidationStage::Semantic)
    {
        validators_.push_back(CommandValidatorRegistration{
            .typeKey = commandTypeKey<TCommand>(),
            .owner = owner,
            .stage = stage,
            .validator = &validator,
        });
        return true;
    }

    template <IsJsonSerializable TCommand>
    [[nodiscard]] bool hasHandler() const
    {
        return findRegistration(commandTypeKey<TCommand>()) != nullptr;
    }

    template <IsJsonSerializable TCommand>
    [[nodiscard]] CommandResult execute(const TCommand& command, const CommandContext& context) const
    {
        const CommandRegistration* registration = findRegistration(commandTypeKey<TCommand>());
        if (registration == nullptr)
        {
            return CommandResult::failure(context.correlationId,
                                          "CMD_NOT_SUPPORTED",
                                          "No handler registered for command");
        }

        const CommandValidationResult validation = validate(command, context);
        if (!validation.ok)
        {
            return CommandResult::failure(context.correlationId,
                                          validation.code.empty() ? std::string("CMD_VALIDATION_FAILED") : validation.code,
                                          validation.message.empty() ? std::string("Command validation failed") : validation.message);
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

        return result;
    }

    void unregisterOwner(std::string_view owner)
    {
        handlers_.erase(std::remove_if(handlers_.begin(),
                                       handlers_.end(),
                                       [owner](const CommandRegistration& registration)
                                       {
                                           return registration.owner == owner;
                                       }),
                        handlers_.end());

        validators_.erase(std::remove_if(validators_.begin(),
                                         validators_.end(),
                                         [owner](const CommandValidatorRegistration& registration)
                                         {
                                             return registration.owner == owner;
                                         }),
                          validators_.end());
    }

    [[nodiscard]] std::size_t handlerCount() const
    {
        return handlers_.size();
    }

private:
    template <IsJsonSerializable TCommand>
    static const void* commandTypeKey()
    {
        static constexpr int TypeToken = 0;
        return &TypeToken;
    }

    struct CommandRegistration
    {
        const void* typeKey = nullptr;
        std::string_view owner;
        ICommandHandlerBase* handler = nullptr;
    };

    struct CommandValidatorRegistration
    {
        const void* typeKey = nullptr;
        std::string_view owner;
        CommandValidationStage stage = CommandValidationStage::Semantic;
        ICommandValidatorBase* validator = nullptr;
    };

    template <IsJsonSerializable TCommand>
    [[nodiscard]] CommandValidationResult validate(const TCommand& command, const CommandContext& context) const
    {
        for (CommandValidationStage stage : {CommandValidationStage::Schema,
                                             CommandValidationStage::Semantic,
                                             CommandValidationStage::Policy})
        {
            for (const CommandValidatorRegistration& registration : validators_)
            {
                if (registration.typeKey != commandTypeKey<TCommand>() || registration.stage != stage)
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

    [[nodiscard]] CommandRegistration* findRegistration(const void* typeKey)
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

    [[nodiscard]] const CommandRegistration* findRegistration(const void* typeKey) const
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
};

} // namespace PicoLED
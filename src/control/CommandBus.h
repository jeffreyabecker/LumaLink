#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

class ICommandHandlerBase
{
public:
    virtual ~ICommandHandlerBase() = default;
};

template <typename TCommand>
class ICommandHandler : public ICommandHandlerBase
{
public:
    virtual CommandResult execute(const TCommand& command, const CommandContext& context) = 0;
};

class CommandBus
{
public:
    template <typename TCommand>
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

    template <typename TCommand>
    [[nodiscard]] bool hasHandler() const
    {
        return findRegistration(commandTypeKey<TCommand>()) != nullptr;
    }

    template <typename TCommand>
    [[nodiscard]] CommandResult execute(const TCommand& command, const CommandContext& context) const
    {
        const CommandRegistration* registration = findRegistration(commandTypeKey<TCommand>());
        if (registration == nullptr)
        {
            return CommandResult::failure(context.correlationId,
                                          "CMD_NOT_SUPPORTED",
                                          "No handler registered for command");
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
    }

    [[nodiscard]] std::size_t handlerCount() const
    {
        return handlers_.size();
    }

private:
    template <typename TCommand>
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
};

} // namespace PicoLED
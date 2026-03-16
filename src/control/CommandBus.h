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

#include "expected.hpp"
#include "util/Time.h"
#include "util/Json.h"

namespace PicoLED
{

template <typename TType>
concept HasBusTypeKey = requires {
    { TType::TypeKey } -> std::convertible_to<std::string_view>;
};

template <typename TType>
concept IsCommandContract = IsJsonSchemaDecodable<TType> && HasBusTypeKey<TType>;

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

    [[nodiscard]] static CommandValidationResult fromJsonObject(const JsonObjectConst& json)
    {
        CommandValidationResult result;
        result.ok = json["ok"] | true;
        result.code = json["code"] | "";
        result.message = json["message"] | "";
        return result;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        json["ok"] = ok;
        json["code"] = code.c_str();
        json["message"] = message.c_str();
        return json;
    }

    static CommandValidationResult success()
    {
        CommandValidationResult result;
        result.ok = true;
        result.code.clear();
        result.message.clear();
        return result;
    }

    static CommandValidationResult failure(std::string code, std::string message)
    {
        CommandValidationResult result;
        result.ok = false;
        result.code = std::move(code);
        result.message = std::move(message);
        return result;
    }

  private:
    mutable JsonDocument jsonDocument_;
};

using CommandValidationResults = std::vector<CommandValidationResult>;
using CommandExecutionResult = std::expected<CommandResult, CommandValidationResults>;

class ICommandHandlerBase
{
  public:
    virtual ~ICommandHandlerBase() = default;
};

template <typename TCommand>
    requires IsCommandContract<TCommand>
class ICommandHandler : public ICommandHandlerBase
{
  public:
    virtual CommandExecutionResult execute(const TCommand& command, const CommandContext& context) = 0;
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
    [[nodiscard]] bool hasHandler() const
    {
        return findRegistration(busTypeKey<TCommand>()) != nullptr;
    }

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] CommandExecutionResult executeDetailed(const TCommand& command, const CommandContext& context) const
    {
        const std::string_view typeKey = busTypeKey<TCommand>();
        const CommandRegistration* registration = findRegistration(typeKey);
        if (registration == nullptr)
        {
            return std::unexpected(CommandValidationResults{
                CommandValidationResult::failure("CMD_NOT_SUPPORTED", "No handler registered for command")});
        }

        auto* handler = static_cast<ICommandHandler<TCommand>*>(registration->handler);
        return handler->execute(command, context);
    }

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] CommandResult execute(const TCommand& command, const CommandContext& context) const
    {
        const std::string_view typeKey = busTypeKey<TCommand>();
        const CommandExecutionResult execution = executeDetailed(command, context);
        CommandResult result;

        if (!execution.has_value())
        {
            result = collapseValidationFailures(context, execution.error());
            notifyExecution(typeKey, context, result);
            return result;
        }

        result = *execution;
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
    [[nodiscard]] CommandExecutionResult executeDetailed(const TCommand& command, ControlSource source,
                                                         std::string actor) const
    {
        return executeDetailed(command, CommandContext{
                                            .source = source,
                                            .correlationId = nextCorrelationId(),
                                            .timestampMs = currentTimeMs(),
                                            .actor = std::move(actor),
                                        });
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

    [[nodiscard]] static CommandResult collapseValidationFailures(const CommandContext& context,
                                                                  const CommandValidationResults& failures)
    {
        for (const CommandValidationResult& failure : failures)
        {
            if (failure.ok)
            {
                continue;
            }

            return CommandResult::failure(
                context.correlationId, failure.code.empty() ? std::string("CMD_VALIDATION_FAILED") : failure.code,
                failure.message.empty() ? std::string("Command validation failed") : failure.message);
        }

        return CommandResult::failure(context.correlationId, "CMD_VALIDATION_FAILED", "Command validation failed");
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
    ExecutionObserver executionObserver_{};
};

} // namespace PicoLED
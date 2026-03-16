#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "expected.hpp"
#include "util/Json.h"
#include "util/Time.h"

namespace PicoLED::MsgBus
{

inline constexpr std::string_view MessageOkCode = "MSG_OK";
inline constexpr std::string_view MessageNotSupportedCode = "MSG_NOT_SUPPORTED";
inline constexpr std::string_view MessageDispatchFailedCode = "MSG_DISPATCH_FAILED";
inline constexpr std::string_view MessageRequestInvalidCode = "MSG_REQUEST_INVALID";
inline constexpr std::string_view MessagePayloadInvalidCode = "MSG_PAYLOAD_INVALID";
inline constexpr std::string_view MessageResponseInvalidCode = "MSG_RESPONSE_INVALID";

inline constexpr std::string_view MessageHandledText = "Message handled";
inline constexpr std::string_view MessageNotSupportedText = "No handler registered for message";
inline constexpr std::string_view MessageDispatchFailedText = "Message dispatch failed";
inline constexpr std::string_view MessageRequestInvalidText = "Message request is invalid";
inline constexpr std::string_view MessagePayloadInvalidText = "Message payload is invalid";
inline constexpr std::string_view MessageResponseInvalidText = "Message response is invalid";

struct MessageContext
{
    std::string_view source{};
    uint32_t correlationId = 0;
    uint32_t timestampMs = 0;
};

struct MessageDispatchError
{
    std::string code;
    std::string message;
    uint32_t correlationId = 0;

    [[nodiscard]] static MessageDispatchError unsupported(uint32_t correlationId)
    {
        return MessageDispatchError{
            .code = std::string(MessageNotSupportedCode),
            .message = std::string(MessageNotSupportedText),
            .correlationId = correlationId,
        };
    }

    [[nodiscard]] static MessageDispatchError failed(uint32_t correlationId, std::string code, std::string message)
    {
        return MessageDispatchError{
            .code = std::move(code),
            .message = std::move(message),
            .correlationId = correlationId,
        };
    }
};

template <typename TResult> using MessageDispatchResult = std::expected<TResult, std::vector<MessageDispatchError>>;

class ValidationBuilder
{
  public:
    ValidationBuilder& require(std::optional<MessageDispatchError> error)
    {
        if (error.has_value())
        {
            errors_.push_back(std::move(*error));
        }

        return *this;
    }

    ValidationBuilder& requireObjectField(const JsonObjectConst& json, const char* key, const char* message)
    {
        if (!json[key].is<JsonObjectConst>())
        {
            require(invalidPayload(message));
        }

        return *this;
    }

    ValidationBuilder& requireStringField(const JsonObjectConst& json, const char* key, const char* message)
    {
        if (!json[key].is<const char*>())
        {
            require(invalidPayload(message));
        }

        return *this;
    }

    ValidationBuilder& requireArrayField(const JsonObjectConst& json, const char* key, const char* message)
    {
        if (!json[key].is<JsonArrayConst>())
        {
            require(invalidPayload(message));
        }

        return *this;
    }

    ValidationBuilder& requireUint32Field(const JsonObjectConst& json, const char* key, const char* message)
    {
        if (!(json[key].is<uint32_t>() || json[key].is<uint16_t>() || json[key].is<uint8_t>() || json[key].is<int>()))
        {
            require(invalidPayload(message));
        }

        return *this;
    }

    ValidationBuilder& requireStringNotEmpty(const JsonObjectConst& json, const char* key)
    {
        requireStringField(json, key, makeFieldMessage(key, "must be a string").c_str());

        if (json[key].is<const char*>() && std::string_view(json[key] | "").empty())
        {
            require(invalidPayload(makeFieldMessage(key, "must not be empty")));
        }

        return *this;
    }

    ValidationBuilder& requireStringEnum(const JsonObjectConst& json, const char* key,
                                         std::span<const std::string_view> allowedValues)
    {
        requireStringField(json, key, makeFieldMessage(key, "must be a string").c_str());

        if (json[key].is<const char*>())
        {
            const std::string_view value = json[key] | "";
            if (std::find(allowedValues.begin(), allowedValues.end(), value) == allowedValues.end())
            {
                require(invalidPayload(makeEnumFieldMessage(key, allowedValues)));
            }
        }

        return *this;
    }

    ValidationBuilder& requireOnlyFields(const JsonObjectConst& json, std::span<const std::string_view> allowedKeys,
                                         const char* message)
    {
        for (JsonPairConst entry : json)
        {
            const std::string_view key = entry.key().c_str();
            if (std::find(allowedKeys.begin(), allowedKeys.end(), key) == allowedKeys.end())
            {
                require(invalidPayload(message));
                break;
            }
        }

        return *this;
    }

    [[nodiscard]] bool passed() const { return errors_.empty(); }

    [[nodiscard]] bool failed() const { return !passed(); }

    [[nodiscard]] const std::vector<MessageDispatchError>& errors() const& { return errors_; }

    [[nodiscard]] std::vector<MessageDispatchError> errors() && { return std::move(errors_); }

    [[nodiscard]] std::optional<MessageDispatchError> firstError() const
    {
        if (errors_.empty())
        {
            return std::nullopt;
        }

        return errors_.front();
    }

  private:
    [[nodiscard]] static MessageDispatchError invalidPayload(std::string message)
    {
        return MessageDispatchError::failed(0, std::string(MessagePayloadInvalidCode), std::move(message));
    }

    [[nodiscard]] static std::string makeFieldMessage(const char* key, std::string_view suffix)
    {
        std::string message = "Field '";
        message += key;
        message += "' ";
        message += suffix;
        return message;
    }

    [[nodiscard]] static std::string makeEnumFieldMessage(const char* key,
                                                          std::span<const std::string_view> allowedValues)
    {
        std::string message = "Field '";
        message += key;
        message += "' must be one of ";

        for (std::size_t index = 0; index < allowedValues.size(); ++index)
        {
            if (index != 0)
            {
                message += ", ";
            }

            message += allowedValues[index];
        }

        return message;
    }

    std::vector<MessageDispatchError> errors_;
};

} // namespace PicoLED::MsgBus

namespace PicoLED
{

using MsgBus::MessageContext;
using MsgBus::MessageDispatchError;
using MsgBus::MessageDispatchFailedCode;
using MsgBus::MessageDispatchFailedText;
using MsgBus::MessageDispatchResult;
using MsgBus::MessageHandledText;
using MsgBus::MessageNotSupportedCode;
using MsgBus::MessageNotSupportedText;
using MsgBus::MessageOkCode;
using MsgBus::MessagePayloadInvalidCode;
using MsgBus::MessagePayloadInvalidText;
using MsgBus::MessageRequestInvalidCode;
using MsgBus::MessageRequestInvalidText;
using MsgBus::MessageResponseInvalidCode;
using MsgBus::MessageResponseInvalidText;

} // namespace PicoLED
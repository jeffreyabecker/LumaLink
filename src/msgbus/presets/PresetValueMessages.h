#pragma once

#include <ArduinoJson.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "expected.hpp"
#include "msgbus/MessageBusTypes.h"
#include "util/Json.h"

namespace PicoLED::MsgBus::Presets
{

struct PresetMutationResponse
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","key"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"key":{"type":"string"}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string key;
};

[[nodiscard]] inline JsonDocument serializePresetMutationResponse(const PresetMutationResponse& response)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = response.schemaVersion;
    json["stateVersion"] = response.stateVersion;
    json["key"] = response.key.c_str();
    return document;
}

[[nodiscard]] inline PresetMutationResponse parsePresetMutationResponse(const JsonObjectConst& json)
{
    return PresetMutationResponse{
        .schemaVersion = json["schemaVersion"] | 1U,
        .stateVersion = json["stateVersion"] | 0U,
        .key = json["key"] | "",
    };
}

struct PresetKeysSnapshot
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","keys"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"keys":{"type":"array","items":{"type":"string"}}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::vector<std::string> keys;
};

[[nodiscard]] inline JsonDocument serializePresetKeysSnapshot(const PresetKeysSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;

    JsonArray keysJson = json["keys"].to<JsonArray>();
    for (const std::string& key : snapshot.keys)
    {
        keysJson.add(key.c_str());
    }

    return document;
}

[[nodiscard]] inline PresetKeysSnapshot parsePresetKeysSnapshot(const JsonObjectConst& json)
{
    PresetKeysSnapshot snapshot;
    snapshot.schemaVersion = json["schemaVersion"] | 1U;
    snapshot.stateVersion = json["stateVersion"] | 0U;

    for (JsonVariantConst keyValue : json["keys"].as<JsonArrayConst>())
    {
        snapshot.keys.emplace_back(keyValue | "");
    }

    return snapshot;
}

struct PresetValueSnapshot
{
    static constexpr std::string_view JsonSchema =
        R"json({"type":"object","required":["schemaVersion","stateVersion","key","found"],"properties":{"schemaVersion":{"type":"integer"},"stateVersion":{"type":"integer"},"key":{"type":"string"},"found":{"type":"boolean"},"value":{"type":["string","null"]}}})json";

    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    std::string key;
    bool found = false;
    std::string value;
};

[[nodiscard]] inline std::expected<JsonDocument, MessageDispatchError>
serializePresetValueSnapshot(const PresetValueSnapshot& snapshot)
{
    JsonDocument document;
    JsonObject json = document.to<JsonObject>();
    json["schemaVersion"] = snapshot.schemaVersion;
    json["stateVersion"] = snapshot.stateVersion;
    json["key"] = snapshot.key.c_str();
    json["found"] = snapshot.found;

    if (!snapshot.found)
    {
        json["value"] = nullptr;
        return document;
    }

    json["value"] = snapshot.value.c_str();
    return document;
}

[[nodiscard]] inline PresetValueSnapshot parsePresetValueSnapshot(const JsonObjectConst& json)
{
    PresetValueSnapshot snapshot;
    snapshot.schemaVersion = json["schemaVersion"] | 1U;
    snapshot.stateVersion = json["stateVersion"] | 0U;
    snapshot.key = json["key"] | "";
    snapshot.found = json["found"] | false;

    if (snapshot.found && json["value"].is<const char*>())
    {
        snapshot.value = json["value"] | "";
    }

    return snapshot;
}

namespace Detail
{

inline constexpr std::string_view GetPresetKeysMessageJsonSchema =
    R"json({"type":"object","properties":{"startsWith":{"type":"string"}}})json";

inline constexpr std::string_view GetPresetValueMessageJsonSchema =
    R"json({"type":"object","required":["presetKey"],"properties":{"presetKey":{"type":"string"}}})json";

inline constexpr std::string_view SetPresetValueMessageJsonSchema =
    R"json({"type":"object","required":["key","value"],"properties":{"key":{"type":"string"},"value":{"type":"string"}}})json";

inline constexpr std::string_view RemovePresetValueMessageJsonSchema =
    R"json({"type":"object","required":["key"],"properties":{"key":{"type":"string"}}})json";

} // namespace Detail

struct GetPresetKeysMessage
{
    static constexpr std::string_view MessageId = "presets.keys.get";
    static constexpr std::string_view JsonSchema = Detail::GetPresetKeysMessageJsonSchema;

    using Result = PresetKeysSnapshot;

    std::string startsWith;
};

struct GetPresetValueMessage
{
    static constexpr std::string_view MessageId = "presets.value.get";
    static constexpr std::string_view JsonSchema = Detail::GetPresetValueMessageJsonSchema;

    using Result = PresetValueSnapshot;

    std::string presetKey;
};

struct SetPresetValueMessage
{
    static constexpr std::string_view MessageId = "presets.value.set";
    static constexpr std::string_view JsonSchema = Detail::SetPresetValueMessageJsonSchema;

    using Result = PresetMutationResponse;

    std::string key;
    std::string value;
};

struct RemovePresetValueMessage
{
    static constexpr std::string_view MessageId = "presets.value.remove";
    static constexpr std::string_view JsonSchema = Detail::RemovePresetValueMessageJsonSchema;

    using Result = PresetMutationResponse;

    std::string key;
};

} // namespace PicoLED::MsgBus::Presets
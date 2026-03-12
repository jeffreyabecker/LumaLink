#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace PicoLED
{

enum class ControlContractKind : uint8_t
{
    Command,
    Query,
    Event,
};

[[nodiscard]] inline const char* controlContractKindName(const ControlContractKind kind)
{
    switch (kind)
    {
        case ControlContractKind::Command:
            return "command";
        case ControlContractKind::Query:
            return "query";
        case ControlContractKind::Event:
            return "event";
    }

    return "command";
}

[[nodiscard]] inline ControlContractKind controlContractKindFromString(const std::string_view kind)
{
    if (kind == "query")
    {
        return ControlContractKind::Query;
    }

    if (kind == "event")
    {
        return ControlContractKind::Event;
    }

    return ControlContractKind::Command;
}

struct ControlContractDescriptor
{
    std::string id;
    ControlContractKind kind = ControlContractKind::Command;
    std::string provider;
    std::string requestSchema;
    std::string responseSchema;
    bool enabled = true;
    bool stateMutating = false;
};

struct GetControlCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.control.catalog";
};

struct ControlCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogGeneration = 0;
    std::vector<ControlContractDescriptor> contracts;
};

} // namespace PicoLED

#include "control/contracts/catalog/ControlCatalogJsonCodecs.h"
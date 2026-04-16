#pragma once

#include <any>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <tuple>

#include "buses/ReferenceBus.h"
#include "module/OutputTypeDescriptor.h"
#include "protocols/NilProtocol.h"
#include "transports/NilTransport.h"

namespace lumalink
{

class DebugOnlyOutputVariant : public OutputDefinitionVariant
{
  public:
    std::optional<std::string> log_prefix = std::nullopt;

    bool operator==(const DebugOnlyOutputVariant& other) const = default;
};

using DebugOnlyOutputVariantSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"logPrefix", lumalink::json::spec::optional<lumalink::json::spec::string<>>>>;

struct DebugOnlyOutputVariantBinding
{
    using model_type = DebugOnlyOutputVariant;

    static constexpr auto members = std::make_tuple(&DebugOnlyOutputVariant::log_prefix);
};

class DebugOnlyOutputTypeDescriptor final : public OutputTypeDescriptor
{
  public:
    DebugOnlyOutputTypeDescriptor()
        : OutputTypeDescriptor("debug-only", "Debug-only strip output with nil protocol and nil transport")
    {
    }

    json::expected<std::any> decode(const OutputDefinition& definition, JsonObjectConst config) const override
    {
        if (definition.info.type != type())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output type"});
        }

        auto result =
            json::deserialize<DebugOnlyOutputVariant, DebugOnlyOutputVariantSpec, DebugOnlyOutputVariantBinding>(
                JsonVariantConst(config));
        if (!result.has_value())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "invalid output config"});
        }

        return *result;
    }

    json::expected_void encode(const std::any& output, JsonVariant destination) const override
    {
        const auto* parsed = std::any_cast<DebugOnlyOutputVariant>(&output);
        if (parsed == nullptr)
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output payload"});
        }

        lumalink::json::serialize<DebugOnlyOutputVariantSpec, DebugOnlyOutputVariant, DebugOnlyOutputVariantBinding>(
            *parsed,
            destination);
        return {};
    }

    json::expected_void emitSchema(JsonVariant destination) const override
    {
        return lumalink::json::generate_schema<DebugOnlyOutputVariantSpec>(destination);
    }

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<DebugOnlyOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        using NilProtocol = lw::protocols::NilProtocol<lw::Color>;
        using NilProtocolSettings = typename NilProtocol::SettingsType;
        using NilTransport = lw::transports::NilTransport;
        using NilTransportSettings = typename NilTransport::TransportSettingsType;

        const auto pixelCount = static_cast<lw::PixelCount>(output.info.length);
        auto protocol = std::make_unique<NilProtocol>(pixelCount, NilProtocolSettings{});
        auto transport = std::make_unique<NilTransport>(NilTransportSettings{});
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

} // namespace lumalink
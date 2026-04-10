#pragma once

#include <array>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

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

    [[nodiscard]] bool operator==(const DebugOnlyOutputVariant& other) const = default;
};
using DebugOnlyOutputVariantSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"logPrefix", lumalink::json::spec::optional<lumalink::json::spec::string<>>>>;
class DebugOnlyOutputTypeDescriptor final : public OutputTypeDescriptor
{
  public:
    DebugOnlyOutputTypeDescriptor()
        : OutputTypeDescriptor("debug-only", "Debug-only strip output with nil protocol and nil transport")
    {
    }

    [[nodiscard]] json::expected<std::any> decode(const OutputDefinition& definition,
                                                  JsonObjectConst config) const override
    {
        if (definition.type != type())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output type"});
        }
        auto result = json::deserialize<DebugOnlyOutputVariant, DebugOnlyOutputVariantSpec>(JsonVariantConst(config));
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
        lumalink::json::serialize<DebugOnlyOutputVariantSpec>(*parsed, destination);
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
        const auto pixelCount = static_cast<lw::PixelCount>(output.length.value_or(0));
        auto protocol = std::make_unique<NilProtocol>(pixelCount, NilProtocolSettings{});
        auto transport = std::make_unique<NilTransport>(NilTransportSettings{});
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

} // namespace lumalink

namespace lumalink::json
{

template <> struct traits::object_fields<lumalink::DebugOnlyOutputVariant>
{
    static constexpr auto members = std::make_tuple(&lumalink::DebugOnlyOutputVariant::log_prefix);
};

} // namespace lumalink::json
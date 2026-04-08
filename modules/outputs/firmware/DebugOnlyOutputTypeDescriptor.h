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
#include "render/RenderingJsonSupport.h"
#include "transports/NilTransport.h"

namespace lumalink
{

namespace DebugOnlyOutputTypeDescriptorDetail
{

inline const std::array<OutputTypePropertyMetadata, 3> DebugOnlyStripProperties = {{
    {"id", OutputTypePropertyKind::String, true, "Output ID", "Unique key used to identify this output configuration."},
    {"tp",
     OutputTypePropertyKind::String,
     true,
     "Output Type",
     "Registered output type identifier for this configuration.",
     std::nullopt,
     std::nullopt,
     {},
     "debug-only"},
    {"len", OutputTypePropertyKind::Integer, true, "Strip Length", "Number of addressable pixels on this output.", 1},
}};

struct DebugOnlyStripConfig
{
    std::string type = "debug-only";
    std::string key;
    uint32_t length = 1;

    [[nodiscard]] bool operator==(const DebugOnlyStripConfig& other) const = default;
};

[[nodiscard]] inline std::expected<DebugOnlyStripConfig, MessageDispatchError>
parseDebugOnlyStripConfig(JsonObjectConst config, const std::string_view expectedType)
{
    using namespace lumalink::rendering_json::Detail;

    const std::string_view type = config[OutputJsonKeys::Type] | "";
    if (type != expectedType)
    {
        return std::unexpected(
            MessageDispatchError::failed(0, std::string(OutputErrorCode::BuilderNotFound),
                                         "No debug-only strip descriptor matches the configured type"));
    }

    DebugOnlyStripConfig parsed;
    parsed.type = std::string(type);
    parsed.key = config[OutputJsonKeys::Key] | "";
    parsed.length = config[OutputJsonKeys::Length] | 1U;

    if (parsed.key.empty())
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "Output key must not be empty"));
    }

    if (parsed.length == 0)
    {
        return std::unexpected(MessageDispatchError::failed(0, std::string(OutputErrorCode::DescriptorInvalid),
                                                            "Strip outputs require length > 0"));
    }

    return parsed;
}

[[nodiscard]] inline std::unique_ptr<lw::IPixelBus<lw::Color>>
buildDebugOnlyStripOutput(const DebugOnlyStripConfig& config)
{
    using NilProtocol = lw::protocols::NilProtocol<lw::Color>;
    using NilProtocolSettings = typename NilProtocol::SettingsType;
    using NilTransport = lw::transports::NilTransport;
    using NilTransportSettings = typename NilTransport::TransportSettingsType;

    const auto pixelCount = static_cast<lw::PixelCount>(config.length);
    auto protocol = std::make_unique<NilProtocol>(pixelCount, NilProtocolSettings{});
    auto transport = std::make_unique<NilTransport>(NilTransportSettings{});
    auto bus =
        std::make_unique<lw::busses::ReferenceBus<lw::Color>>(config.length, std::move(protocol), std::move(transport));
    bus->begin();
    return bus;
}

} // namespace DebugOnlyOutputTypeDescriptorDetail

class DebugOnlyOutputTypeDescriptor final : public OutputTypeDescriptor
{
  public:
    DebugOnlyOutputTypeDescriptor()
        : OutputTypeDescriptor(OutputTypeMetadata{
              .type = "debug-only",
              .description = "Debug-only strip output with nil protocol and nil transport",
              .properties = std::vector<OutputTypePropertyMetadata>(
                  DebugOnlyOutputTypeDescriptorDetail::DebugOnlyStripProperties.begin(),
                  DebugOnlyOutputTypeDescriptorDetail::DebugOnlyStripProperties.end()),
          })
    {
    }

    [[nodiscard]] bool matches(JsonObjectConst config) const override
    {
        return (config[lumalink::rendering_json::Detail::OutputJsonKeys::Type] | "") == type();
    }

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const override
    {
        const auto parsed = DebugOnlyOutputTypeDescriptorDetail::parseDebugOnlyStripConfig(config, type());
        if (!parsed.has_value())
        {
            return nullptr;
        }

        return DebugOnlyOutputTypeDescriptorDetail::buildDebugOnlyStripOutput(*parsed);
    }

    [[nodiscard]] std::optional<MessageDispatchError> validate(JsonObjectConst config) const override
    {
        const auto parsed = DebugOnlyOutputTypeDescriptorDetail::parseDebugOnlyStripConfig(config, type());
        if (!parsed.has_value())
        {
            return parsed.error();
        }

        return std::nullopt;
    }
};

} // namespace lumalink
#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "buses/PixelBus.h"
#include "buses/ReferenceBus.h"
#include "buses/ReferenceLightBus.h"
#include "colors/Color.h"
#include "module/OutputTypeDescriptor.h"
#include "protocols/DotStarProtocol.h"
#include "protocols/Lpd6803Protocol.h"
#include "protocols/Lpd8806Protocol.h"
#include "protocols/P9813Protocol.h"
#include "protocols/Tm1814Protocol.h"
#include "protocols/Ws2801Protocol.h"
#include "protocols/Ws2812xProtocol.h"
#include "transports/Transports.h"
namespace lumalink
{
#if defined(ARDUINO_ARCH_RP2040)
using BuiltinStripTransport = lw::transports::rp2040::RpPioTransport;
#else
using BuiltinStripTransport = lw::transports::NilTransport;
#endif
using BuiltinStripTransportSettings = typename BuiltinStripTransport::TransportSettingsType;

inline constexpr std::array<std::string_view, 2> ClockedResourceHints = {{"gpio-pin", "spi-bus"}};

struct ClockedOutputVariant : public OutputDefinitionVariant
{
    std::optional<int> clockPin = std::nullopt;
    std::optional<int> dataPin = std::nullopt;
    std::optional<int> pioUnit = std::nullopt;
    std::optional<uint32_t> frequencyKHz = std::nullopt;
    std::optional<bool> invertedOutput = std::nullopt;
    std::optional<std::string> colorOrder = std::nullopt;
    std::optional<std::string> protocolColorModel = std::nullopt;

     bool operator==(const ClockedOutputVariant& other) const = default;
};

using ClockedOutputVariantSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"clockPin", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"dataPin", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"pioUnit", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"frequencyKHz", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"invertedOutput", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"colorOrder", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"protocolColorModel", lumalink::json::spec::optional<lumalink::json::spec::string<>>>>;

struct ClockedOutputVariantBinding
{
    using model_type = ClockedOutputVariant;

    static constexpr auto members = std::make_tuple(&ClockedOutputVariant::clockPin,
                                                    &ClockedOutputVariant::dataPin,
                                                    &ClockedOutputVariant::pioUnit,
                                                    &ClockedOutputVariant::frequencyKHz,
                                                    &ClockedOutputVariant::invertedOutput,
                                                    &ClockedOutputVariant::colorOrder,
                                                    &ClockedOutputVariant::protocolColorModel);
};

class ClockedStripOutputTypeDescriptor : public OutputTypeDescriptor
{
  public:
    ClockedStripOutputTypeDescriptor(std::string_view type, std::string_view description)
        : OutputTypeDescriptor(std::string(type), std::string(description))
    {
    }

     json::expected<std::any> decode(const OutputDefinition& definition,
                                                  JsonObjectConst config) const override
    {
        if (definition.info.type != type())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output type"});
        }

        auto result =
            json::deserialize<ClockedOutputVariant, ClockedOutputVariantSpec, ClockedOutputVariantBinding>(
                JsonVariantConst(config));
        if (!result.has_value())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "invalid output config"});
        }

        return result.value();
    }

    json::expected_void encode(const std::any& output, JsonVariant destination) const override
    {
        const auto* parsed = std::any_cast<ClockedOutputVariant>(&output);
        if (parsed == nullptr)
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output payload"});
        }

        return lumalink::json::serialize<ClockedOutputVariantSpec,
                         ClockedOutputVariant,
                         ClockedOutputVariantBinding>(*parsed, destination);
    }

     json::expected_void emitSchema(JsonVariant destination) const override
    {
        return lumalink::json::generate_schema<ClockedOutputVariantSpec>(destination);
    }
};

class DotStarOutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    DotStarOutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("DotStar", "Built-in DotStar strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<ClockedOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        const auto pixelCount = output.info.length;

        lw::protocols::Apa102ProtocolSettings protocolSettings{};
        protocolSettings.channelOrder = parsed->colorOrder.has_value() ? parsed->colorOrder->c_str() : "GRB";

        BuiltinStripTransportSettings transportSettings{};
#if defined(ARDUINO_ARCH_RP2040)
        transportSettings.dataPin = parsed->dataPin.value_or(-1);
        transportSettings.clockPin = parsed->clockPin.value_or(-1);
        transportSettings.invert = parsed->invertedOutput.value_or(false);
        transportSettings.pioIndex = parsed->pioUnit.value_or(0);
        if (parsed->frequencyKHz.has_value())
        {
            transportSettings.clockRateHz = static_cast<uint32_t>(*parsed->frequencyKHz) * 1000U;
        }
#endif

        auto transport = std::make_unique<BuiltinStripTransport>(transportSettings);
        auto protocol = std::make_unique<lw::protocols::Apa102Protocol<lw::Color, lw::Rgb8Color>>(
            static_cast<uint16_t>(pixelCount), protocolSettings);
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

class Lpd8806OutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    Lpd8806OutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("Lpd8806", "Built-in LPD8806 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<ClockedOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        const auto pixelCount = output.info.length;

        lw::protocols::Lpd8806ProtocolSettings protocolSettings{};
        protocolSettings.channelOrder = parsed->colorOrder.has_value() ? parsed->colorOrder->c_str() : "GRB";

        BuiltinStripTransportSettings transportSettings{};
#if defined(ARDUINO_ARCH_RP2040)
        transportSettings.dataPin = parsed->dataPin.value_or(-1);
        transportSettings.clockPin = parsed->clockPin.value_or(-1);
        transportSettings.invert = parsed->invertedOutput.value_or(false);
        transportSettings.pioIndex = parsed->pioUnit.value_or(0);
        if (parsed->frequencyKHz.has_value())
        {
            transportSettings.clockRateHz = static_cast<uint32_t>(*parsed->frequencyKHz) * 1000U;
        }
#endif

        auto transport = std::make_unique<BuiltinStripTransport>(transportSettings);
        auto protocol = std::make_unique<lw::protocols::Lpd8806ProtocolT<lw::Color>>(static_cast<uint16_t>(pixelCount),
                                                                                     protocolSettings);
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

class Lpd6803OutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    Lpd6803OutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("Lpd6803", "Built-in LPD6803 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<ClockedOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        const auto pixelCount = output.info.length;

        lw::protocols::Lpd6803ProtocolSettings protocolSettings{};
        protocolSettings.channelOrder = parsed->colorOrder.has_value() ? parsed->colorOrder->c_str() : "GRB";

        BuiltinStripTransportSettings transportSettings{};
#if defined(ARDUINO_ARCH_RP2040)
        transportSettings.dataPin = parsed->dataPin.value_or(-1);
        transportSettings.clockPin = parsed->clockPin.value_or(-1);
        transportSettings.invert = parsed->invertedOutput.value_or(false);
        transportSettings.pioIndex = parsed->pioUnit.value_or(0);
        if (parsed->frequencyKHz.has_value())
        {
            transportSettings.clockRateHz = static_cast<uint32_t>(*parsed->frequencyKHz) * 1000U;
        }
#endif

        auto transport = std::make_unique<BuiltinStripTransport>(transportSettings);
        auto protocol = std::make_unique<lw::protocols::Lpd6803ProtocolT<lw::Color>>(static_cast<uint16_t>(pixelCount),
                                                                                     protocolSettings);
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

class Ws2801OutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    Ws2801OutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("Ws2801", "Built-in WS2801 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<ClockedOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        const auto pixelCount = output.info.length;

        lw::protocols::Ws2801ProtocolSettings protocolSettings{};
        protocolSettings.channelOrder = parsed->colorOrder.has_value() ? parsed->colorOrder->c_str() : "GRB";

        BuiltinStripTransportSettings transportSettings{};
#if defined(ARDUINO_ARCH_RP2040)
        transportSettings.dataPin = parsed->dataPin.value_or(-1);
        transportSettings.clockPin = parsed->clockPin.value_or(-1);
        transportSettings.invert = parsed->invertedOutput.value_or(false);
        transportSettings.pioIndex = parsed->pioUnit.value_or(0);
        if (parsed->frequencyKHz.has_value())
        {
            transportSettings.clockRateHz = static_cast<uint32_t>(*parsed->frequencyKHz) * 1000U;
        }
#endif

        auto transport = std::make_unique<BuiltinStripTransport>(transportSettings);
        auto protocol = std::make_unique<lw::protocols::Ws2801ProtocolT<lw::Color, lw::Rgb8Color>>(
            static_cast<uint16_t>(pixelCount), protocolSettings);
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

class P9813OutputTypeDescriptor final : public ClockedStripOutputTypeDescriptor
{
  public:
    P9813OutputTypeDescriptor() : ClockedStripOutputTypeDescriptor("P9813", "Built-in P9813 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<ClockedOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        const auto pixelCount = output.info.length;

        lw::protocols::P9813ProtocolSettings protocolSettings{};

        BuiltinStripTransportSettings transportSettings{};
#if defined(ARDUINO_ARCH_RP2040)
        transportSettings.dataPin = parsed->dataPin.value_or(-1);
        transportSettings.clockPin = parsed->clockPin.value_or(-1);
        transportSettings.invert = parsed->invertedOutput.value_or(false);
        transportSettings.pioIndex = parsed->pioUnit.value_or(0);
        if (parsed->frequencyKHz.has_value())
        {
            transportSettings.clockRateHz = static_cast<uint32_t>(*parsed->frequencyKHz) * 1000U;
        }
#endif

        auto transport = std::make_unique<BuiltinStripTransport>(transportSettings);
        auto protocol = std::make_unique<lw::protocols::P9813ProtocolT<lw::Color>>(static_cast<uint16_t>(pixelCount),
                                                                                   protocolSettings);
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

} // namespace lumalink

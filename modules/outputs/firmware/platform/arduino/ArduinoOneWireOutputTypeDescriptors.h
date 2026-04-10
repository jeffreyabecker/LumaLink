#pragma once

#include <cctype>
#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "buses/ReferenceBus.h"
#include "modules/outputs/firmware/platform/arduino/ArduinoOutputTypeDescriptorCommon.h"
#include "render/OutputFactory.h"

namespace lumalink
{

[[nodiscard]] inline std::string normalizeOneWireColorOrder(std::optional<std::string> value)
{
    std::string normalized = value.value_or("GRB");
    if (normalized.empty())
    {
        normalized = "GRB";
    }

    for (char& ch : normalized)
    {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }

    return normalized;
}

[[nodiscard]] inline bool isValidOneWireColorOrder(const std::string_view value)
{
    for (const char* candidate : ArduinoOutputTypeDescriptors::Detail::RgbOrders)
    {
        if (value == candidate)
        {
            return true;
        }
    }

    for (const char* candidate : ArduinoOutputTypeDescriptors::Detail::RgbwOrders)
    {
        if (value == candidate)
        {
            return true;
        }
    }

    for (const char* candidate : ArduinoOutputTypeDescriptors::Detail::RgbcwOrders)
    {
        if (value == candidate)
        {
            return true;
        }
    }

    return false;
}

struct TimingSettings
{
    uint32_t t0hNs = 400;
    uint32_t t0lNs = 850;
    uint32_t t1hNs = 800;
    uint32_t t1lNs = 450;
    uint32_t resetNs = 50000;
    uint8_t cadence = 3;

    [[nodiscard]] bool operator==(const TimingSettings& other) const = default;
};
using TimingSettingsSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"t0HNs", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"t0LNs", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"t1HNs", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"t1LNs", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"resetNs", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"cadence", lumalink::json::spec::integer<>>>;

struct OneWireOutputVariant : OutputDefinitionVariant
{

    std::optional<bool> invertedOutput = false;
    std::optional<std::string> colorOrder = "GRB";
    std::optional<TimingSettings> timing{};
    std::optional<bool> idleHigh = false;
    uint8_t pin;
    std::optional<uint8_t> pioUnit = 0;
    std::optional<uint32_t> frequencyKHz = std::nullopt;

    [[nodiscard]] bool operator==(const OneWireOutputVariant& other) const = default;
};
using OneWireOutputVariantSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"invertedOutput", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"colorOrder", lumalink::json::spec::optional<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"timing", lumalink::json::spec::optional<TimingSettingsSpec>>,
    lumalink::json::spec::field<"idleHigh", lumalink::json::spec::optional<lumalink::json::spec::boolean<>>>,
    lumalink::json::spec::field<"pin", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"pioUnit", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"frequencyKHz", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

class OneWireStripOutputTypeDescriptor : public OutputTypeDescriptor
{
  protected:
    OneWireStripOutputTypeDescriptor(std::string_view type, std::string_view description)
        : OutputTypeDescriptor(std::string(type), std::string(description))
    {
    }

  public:
    [[nodiscard]] json::expected<std::any> decode(const OutputDefinition& definition,
                                                  JsonObjectConst config) const override
    {
        if (definition.type != type())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output type"});
        }
        auto result = json::deserialize<OneWireOutputVariant, OneWireOutputVariantSpec>(JsonVariantConst(config));
        if (!result.has_value())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "invalid output config"});
        }

        result->colorOrder = normalizeOneWireColorOrder(result->colorOrder);
        if (!isValidOneWireColorOrder(*result->colorOrder))
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "invalid color order"});
        }

        return result.value();
    }

    json::expected_void encode(const std::any& output, JsonVariant destination) const override
    {
        const auto* parsed = std::any_cast<OneWireOutputVariant>(&output);
        if (parsed == nullptr)
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output payload"});
        }
        return lumalink::json::serialize<OneWireOutputVariantSpec>(*parsed, destination);
    }

    [[nodiscard]] json::expected_void emitSchema(JsonVariant destination) const override
    {
        return lumalink::json::generate_schema<OneWireOutputVariantSpec>(destination);
    }

  protected:
};

class Ws2812xOutputTypeDescriptor final : public OneWireStripOutputTypeDescriptor
{
  public:
    Ws2812xOutputTypeDescriptor() : OneWireStripOutputTypeDescriptor("Ws2812x", "Built-in one-wire strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<OneWireOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        const auto pixelCount = output.length.value_or(0);

        lw::protocols::Ws2812xProtocolSettings protocolSettings{};
        protocolSettings.channelOrder = parsed->colorOrder.has_value() ? parsed->colorOrder->c_str() : "GRB";
        if (parsed->timing.has_value())
        {
            protocolSettings.timing = lw::transports::OneWireTiming{
                parsed->timing->t0hNs,
                parsed->timing->t0lNs,
                parsed->timing->t1hNs,
                parsed->timing->t1lNs,
                parsed->timing->resetNs,
                parsed->timing->cadence == 4 ? lw::transports::EncodedClockDataBitPattern::FourStep
                                             : lw::transports::EncodedClockDataBitPattern::ThreeStep,
            };
        }
        protocolSettings.idleHigh = parsed->idleHigh.value_or(false);

        ArduinoOutputTypeDescriptors::Detail::BuiltinStripTransportSettings transportSettings{};
#if defined(ARDUINO_ARCH_RP2040)
        transportSettings.dataPin = parsed->pin;
        transportSettings.clockPin = -1;
        transportSettings.invert = parsed->invertedOutput.value_or(false);
        transportSettings.pioUnit = parsed->pioUnit.value_or(0);
        if (parsed->frequencyKHz.has_value())
        {
            transportSettings.frequency = *parsed->frequencyKHz;
        }
#endif

        auto transport =
            std::make_unique<ArduinoOutputTypeDescriptors::Detail::BuiltinStripTransport>(transportSettings);
        auto protocol = std::make_unique<lw::protocols::Ws2812xProtocol<lw::Color, lw::Rgb8Color>>(
            static_cast<uint16_t>(pixelCount), protocolSettings);
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

class Tm1829OutputTypeDescriptor final : public OneWireStripOutputTypeDescriptor
{
  public:
    Tm1829OutputTypeDescriptor() : OneWireStripOutputTypeDescriptor("Tm1829", "Built-in TM1829 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<OneWireOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        const auto pixelCount = output.length.value_or(0);

        lw::protocols::Ws2812xProtocolSettings protocolSettings{};
        protocolSettings.channelOrder = parsed->colorOrder.has_value() ? parsed->colorOrder->c_str() : "GRB";
        if (parsed->timing.has_value())
        {
            protocolSettings.timing = lw::transports::OneWireTiming{
                parsed->timing->t0hNs,
                parsed->timing->t0lNs,
                parsed->timing->t1hNs,
                parsed->timing->t1lNs,
                parsed->timing->resetNs,
                parsed->timing->cadence == 4 ? lw::transports::EncodedClockDataBitPattern::FourStep
                                             : lw::transports::EncodedClockDataBitPattern::ThreeStep,
            };
        }
        protocolSettings.idleHigh = parsed->idleHigh.value_or(false);

        ArduinoOutputTypeDescriptors::Detail::BuiltinStripTransportSettings transportSettings{};
#if defined(ARDUINO_ARCH_RP2040)
        transportSettings.dataPin = parsed->pin;
        transportSettings.clockPin = -1;
        transportSettings.invert = parsed->invertedOutput.value_or(false);
        transportSettings.pioUnit = parsed->pioUnit.value_or(0);
        if (parsed->frequencyKHz.has_value())
        {
            transportSettings.frequency = *parsed->frequencyKHz;
        }
#endif

        auto transport =
            std::make_unique<ArduinoOutputTypeDescriptors::Detail::BuiltinStripTransport>(transportSettings);
        auto protocol = std::make_unique<lw::protocols::Ws2812xProtocol<lw::Color, lw::Rgb8Color>>(
            static_cast<uint16_t>(pixelCount), protocolSettings);
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

class Tm1814OutputTypeDescriptor final : public OneWireStripOutputTypeDescriptor
{
  public:
    Tm1814OutputTypeDescriptor() : OneWireStripOutputTypeDescriptor("Tm1814", "Built-in TM1814 strip output") {}

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<OneWireOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        const auto pixelCount = output.length.value_or(0);

        lw::protocols::Tm1814ProtocolSettings protocolSettings{};
        protocolSettings.channelOrder = parsed->colorOrder.has_value() ? parsed->colorOrder->c_str() : "GRB";
        if (parsed->timing.has_value())
        {
            protocolSettings.timing = lw::transports::OneWireTiming{
                parsed->timing->t0hNs,
                parsed->timing->t0lNs,
                parsed->timing->t1hNs,
                parsed->timing->t1lNs,
                parsed->timing->resetNs,
                parsed->timing->cadence == 4 ? lw::transports::EncodedClockDataBitPattern::FourStep
                                             : lw::transports::EncodedClockDataBitPattern::ThreeStep,
            };
        }

        ArduinoOutputTypeDescriptors::Detail::BuiltinStripTransportSettings transportSettings{};
#if defined(ARDUINO_ARCH_RP2040)
        transportSettings.dataPin = parsed->pin;
        transportSettings.clockPin = -1;
        transportSettings.invert = parsed->invertedOutput.value_or(false);
        transportSettings.pioUnit = parsed->pioUnit.value_or(0);
        if (parsed->frequencyKHz.has_value())
        {
            transportSettings.frequency = *parsed->frequencyKHz;
        }
#endif

        auto transport =
            std::make_unique<ArduinoOutputTypeDescriptors::Detail::BuiltinStripTransport>(transportSettings);
        auto protocol = std::make_unique<lw::protocols::Tm1814ProtocolT<lw::Color>>(static_cast<uint16_t>(pixelCount),
                                                                                    protocolSettings);
        auto bus = std::make_unique<lw::busses::ReferenceBus<lw::Color>>(pixelCount, std::move(protocol),
                                                                         std::move(transport));
        bus->begin();
        return bus;
    }
};

[[nodiscard]] inline std::vector<std::unique_ptr<OutputTypeDescriptor>> makeArduinoOneWireOutputTypeDescriptors()
{
    std::vector<std::unique_ptr<OutputTypeDescriptor>> descriptors;
    descriptors.push_back(std::make_unique<Ws2812xOutputTypeDescriptor>());
    descriptors.push_back(std::make_unique<Tm1829OutputTypeDescriptor>());
    descriptors.push_back(std::make_unique<Tm1814OutputTypeDescriptor>());
    return descriptors;
}

} // namespace lumalink
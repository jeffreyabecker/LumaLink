#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "buses/ReferenceBus.h"
#include "render/OutputFactory.h"

namespace lumalink
{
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

        return buildBuiltinOneWireStripOutput(*parsed);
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

        return buildBuiltinOneWireStripOutput(*parsed);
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

        return buildTm1814StripOutput(*parsed);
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
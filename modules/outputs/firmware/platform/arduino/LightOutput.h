#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "render/OutputFactory.h"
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

class PwmLightOutputVariant : public OutputDefinitionVariant
{
  public:
    std::optional<int32_t> r = std::nullopt;
    std::optional<int32_t> g = std::nullopt;
    std::optional<int32_t> b = std::nullopt;
    std::optional<int32_t> w = std::nullopt;
    std::optional<int32_t> c = std::nullopt;

     bool operator==(const PwmLightOutputVariant& other) const = default;
};
using PwmLightOutputVariantSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"r", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"g", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"b", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"w", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>,
    lumalink::json::spec::field<"c", lumalink::json::spec::optional<lumalink::json::spec::integer<>>>>;

struct PwmLightOutputVariantBinding
{
    using model_type = PwmLightOutputVariant;

    static constexpr auto members = std::make_tuple(&PwmLightOutputVariant::r,
                                                    &PwmLightOutputVariant::g,
                                                    &PwmLightOutputVariant::b,
                                                    &PwmLightOutputVariant::w,
                                                    &PwmLightOutputVariant::c);
};

class PwmLightOutputTypeDescriptor final : public OutputTypeDescriptor
{
  public:
    PwmLightOutputTypeDescriptor() : OutputTypeDescriptor("pwm", "Built-in PWM light output") {}

     json::expected<std::any> decode(const OutputDefinition& definition,
                                                  JsonObjectConst config) const override
    {
        if (definition.info.type != type())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output type"});
        }

        auto result = json::deserialize<PwmLightOutputVariant, PwmLightOutputVariantSpec, PwmLightOutputVariantBinding>(
            JsonVariantConst(config));
        if (!result.has_value())
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "invalid output config"});
        }

        return *result;
    }

    json::expected_void encode(const std::any& output, JsonVariant destination) const override
    {
        const auto* parsed = std::any_cast<PwmLightOutputVariant>(&output);
        if (parsed == nullptr)
        {
            return std::unexpected(json::error{json::error_code::validation_failed, {}, "unexpected output payload"});
        }

        return lumalink::json::serialize<PwmLightOutputVariantSpec,
                         PwmLightOutputVariant,
                         PwmLightOutputVariantBinding>(*parsed, destination);
    }

     json::expected_void emitSchema(JsonVariant destination) const override
    {
        return lumalink::json::generate_schema<PwmLightOutputVariantSpec>(destination);
    }

    std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const override
    {
        const auto* parsed = output.tryAs<PwmLightOutputVariant>();
        if (parsed == nullptr)
        {
            return nullptr;
        }

        typename lw::transports::PlatformDefaultLightDriver<lw::Color>::LightDriverSettingsType settings{};
#if defined(ARDUINO_ARCH_RP2040)
        if (parsed->r.has_value())
        {
            settings.pins['R'] = *parsed->r;
        }
        if (parsed->g.has_value())
        {
            settings.pins['G'] = *parsed->g;
        }
        if (parsed->b.has_value())
        {
            settings.pins['B'] = *parsed->b;
        }
        if (parsed->w.has_value())
        {
            settings.pins['W'] = *parsed->w;
        }
        if (parsed->c.has_value())
        {
            settings.pins['C'] = *parsed->c;
        }
#endif
        auto driver = std::make_unique<lw::transports::PlatformDefaultLightDriver<lw::Color>>(settings);
        auto bus = std::make_unique<lw::busses::ReferenceLightBus<lw::Color>>(std::move(driver));
        bus->begin();
        return bus;
    }
};


} // namespace lumalink


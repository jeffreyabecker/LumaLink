#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "render/BaseEffect.h"

namespace PicoLED::Render
{

using EffectId = std::string;
using EffectInstanceFactory = std::function<BaseEffectPtr()>;
using EffectParameterNumericValue = std::variant<int32_t, float>;

enum class EffectParameterValueType : uint8_t
{
    Integer,
    Float,
    Boolean,
    Enum,
};

enum class EffectPaletteApplicationMode : uint8_t
{
    SampleOnly,
    BlendWithParameters,
    Tint,
};

struct EffectParameterOption
{
    std::string id{};
    std::string displayName{};
};

struct EffectParameterDescriptor
{
    std::string id{};
    std::string displayName{};
    EffectParameterValueType valueType = EffectParameterValueType::Integer;
    EffectParameterValue initialValue = int32_t{0};
    EffectParameterNumericValue minValue = int32_t{0};
    EffectParameterNumericValue maxValue = int32_t{255};
    std::vector<EffectParameterOption> options{};
    std::optional<std::string> unit{};
};

struct EffectPaletteDescriptor
{
    bool required = true;
    EffectPaletteApplicationMode applicationMode = EffectPaletteApplicationMode::SampleOnly;
    bool allowsPaletteSelection = true;
};

struct EffectRegistration
{
    EffectId id{};
    std::string displayName{};
    std::string sourceModule{};
    std::string description{};
    std::string tags{};
    EffectPaletteDescriptor palette{};
    std::vector<EffectParameterDescriptor> parameters{};
    EffectInstanceFactory factory{};

    [[nodiscard]] bool isValid() const
    {
        return !id.empty() && !displayName.empty() && !sourceModule.empty() && static_cast<bool>(factory);
    }

    [[nodiscard]] BaseEffectPtr createInstance() const
    {
        if (!factory)
        {
            return {};
        }

        return factory();
    }
};

} // namespace PicoLED::Render
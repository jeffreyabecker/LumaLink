#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "kernel/EffectRegistration.h"

namespace PicoLED
{

namespace EffectControl
{

[[nodiscard]] inline const char* effectParameterValueTypeName(const Render::EffectParameterValueType type)
{
    switch (type)
    {
        case Render::EffectParameterValueType::Integer:
            return "integer";
        case Render::EffectParameterValueType::Float:
            return "float";
        case Render::EffectParameterValueType::Boolean:
            return "boolean";
        case Render::EffectParameterValueType::Enum:
            return "enum";
        case Render::EffectParameterValueType::Color:
            return "color";
    }

    return "integer";
}

[[nodiscard]] inline Render::EffectParameterValueType effectParameterValueTypeFromString(const std::string_view type)
{
    if (type == "float")
    {
        return Render::EffectParameterValueType::Float;
    }

    if (type == "boolean")
    {
        return Render::EffectParameterValueType::Boolean;
    }

    if (type == "enum")
    {
        return Render::EffectParameterValueType::Enum;
    }

    if (type == "color")
    {
        return Render::EffectParameterValueType::Color;
    }

    return Render::EffectParameterValueType::Integer;
}

[[nodiscard]] inline const char* effectParameterControlTypeName(const Render::EffectParameterControlType type)
{
    switch (type)
    {
        case Render::EffectParameterControlType::Auto:
            return "auto";
        case Render::EffectParameterControlType::Slider:
            return "slider";
        case Render::EffectParameterControlType::Numeric:
            return "numeric";
        case Render::EffectParameterControlType::ColorPicker:
            return "color-picker";
        case Render::EffectParameterControlType::Radio:
            return "radio";
        case Render::EffectParameterControlType::Select:
            return "select";
    }

    return "auto";
}

[[nodiscard]] inline Render::EffectParameterControlType effectParameterControlTypeFromString(
    const std::string_view type)
{
    if (type == "slider")
    {
        return Render::EffectParameterControlType::Slider;
    }

    if (type == "numeric")
    {
        return Render::EffectParameterControlType::Numeric;
    }

    if (type == "color-picker")
    {
        return Render::EffectParameterControlType::ColorPicker;
    }

    if (type == "radio")
    {
        return Render::EffectParameterControlType::Radio;
    }

    if (type == "select")
    {
        return Render::EffectParameterControlType::Select;
    }

    return Render::EffectParameterControlType::Auto;
}

[[nodiscard]] inline const char* effectPaletteApplicationModeName(const Render::EffectPaletteApplicationMode mode)
{
    switch (mode)
    {
        case Render::EffectPaletteApplicationMode::SampleOnly:
            return "sample-only";
        case Render::EffectPaletteApplicationMode::BlendWithParameters:
            return "blend-with-parameters";
        case Render::EffectPaletteApplicationMode::Tint:
            return "tint";
    }

    return "sample-only";
}

[[nodiscard]] inline Render::EffectPaletteApplicationMode
effectPaletteApplicationModeFromString(const std::string_view mode)
{
    if (mode == "blend-with-parameters")
    {
        return Render::EffectPaletteApplicationMode::BlendWithParameters;
    }

    if (mode == "tint")
    {
        return Render::EffectPaletteApplicationMode::Tint;
    }

    return Render::EffectPaletteApplicationMode::SampleOnly;
}

struct EffectCatalogEntryReadModel
{
    std::string id;
    std::string displayName;
    std::string sourceModule;
    std::string description;
    std::string tags;
    Render::EffectPaletteDescriptor palette;
    std::vector<Render::EffectParameterDescriptor> parameters;
};

struct EffectCatalogReadModel
{
    uint32_t schemaVersion = 1;
    uint32_t stateVersion = 0;
    uint32_t catalogVersion = 0;
    std::vector<EffectCatalogEntryReadModel> effects;
};

struct GetEffectCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.effect.catalog";
};

} // namespace EffectControl

} // namespace PicoLED

#include "control/contracts/effects/EffectControlJsonCodecs.h"
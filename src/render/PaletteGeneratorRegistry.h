#pragma once

#include <span>
#include <string_view>

#include "render/RuntimePaletteTypes.h"

namespace PicoLED
{

struct PaletteSourceConfig;

struct PaletteGeneratorParameterDescriptor
{
    std::string_view key;
    std::string_view valueType;
    bool required = false;
    std::string_view defaultValue;
    std::string_view minimumValue;
    std::string_view maximumValue;
};

struct PaletteGeneratorDescriptor
{
    std::string_view id;
    std::string_view displayName;
    std::span<const PaletteGeneratorParameterDescriptor> parameters;
};

[[nodiscard]] std::span<const PaletteGeneratorDescriptor> paletteGeneratorDescriptors();
[[nodiscard]] const PaletteGeneratorDescriptor* findPaletteGeneratorDescriptor(std::string_view generatorId);
[[nodiscard]] bool validatePaletteGeneratorSource(const PaletteSourceConfig& source);
[[nodiscard]] RuntimePaletteHandle buildPaletteGeneratorRuntime(const PaletteSourceConfig& source);

} // namespace PicoLED
#include "render/PaletteFactory.h"

#include "render/PaletteGeneratorRegistry.h"

namespace PicoLED
{

RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteSourceConfig& source)
{
    if (source.kind == PaletteSourceKind::Stops)
    {
        const RuntimePalette palette = RuntimePalette::parse(source.stops.c_str());
        if (palette.stops().empty())
        {
            return nullptr;
        }

        return std::make_unique<RuntimePalette>(palette);
    }

    return buildPaletteGeneratorRuntime(source);
}

RuntimePaletteHandle buildRuntimePaletteFromDefinition(const PaletteDefinitionConfig& definition)
{
    return buildRuntimePaletteFromDefinition(definition.source);
}

} // namespace PicoLED
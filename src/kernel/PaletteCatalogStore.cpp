#include "kernel/PaletteCatalogStore.h"

#include <algorithm>
#include <limits>

#include "colors/palette/Generators.h"
#include "colors/palette/Sampling.h"

namespace PicoLED
{

namespace
{
static constexpr std::string_view DefaultFallbackPaletteStops = "0,000000|255,FFFFFF";

[[nodiscard]] bool isAsciiDigit(const char value)
{
    return value >= '0' && value <= '9';
}

[[nodiscard]] bool isAsciiLower(const char value)
{
    return value >= 'a' && value <= 'z';
}

[[nodiscard]] bool isPaletteIdSeparator(const char value)
{
    return value == '-' || value == '.';
}

[[nodiscard]] bool isValidPaletteId(const std::string_view id)
{
    if (id.empty())
    {
        return false;
    }

    bool previousDash = false;
    for (std::size_t index = 0; index < id.size(); ++index)
    {
        const char current = id[index];
        if (isPaletteIdSeparator(current))
        {
            if (index == 0 || index + 1 == id.size() || previousDash)
            {
                return false;
            }

            previousDash = true;
            continue;
        }

        if (!isAsciiLower(current) && !isAsciiDigit(current))
        {
            return false;
        }

        previousDash = false;
    }

    return true;
}

[[nodiscard]] RuntimePaletteHandle buildStopPalette(const std::string_view stops)
{
    return ::lw::colors::palettes::Palette<Color>::parseDynamic(std::string(stops).c_str());
}

[[nodiscard]] RuntimePaletteHandle buildDefaultPalette()
{
    return buildStopPalette(DefaultFallbackPaletteStops);
}

[[nodiscard]] RuntimePaletteFactory makeRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RainbowPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeTemporalRainbowPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::TemporalRainbowPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomSmoothPaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomSmoothPaletteGenerator<Color>>();
        return palette;
    };
}

[[nodiscard]] RuntimePaletteFactory makeRandomCyclePaletteFactory()
{
    return []() -> RuntimePaletteHandle
    {
        auto palette = std::make_unique<lw::colors::palettes::RandomCyclePaletteGenerator<Color>>();
        return palette;
    };
}

template <typename TPalette> [[nodiscard]] RuntimePaletteInterface::SettingsDescriptorView paletteSettingsMetadata()
{
    return RuntimePaletteInterface::SettingsDescriptorView(TPalette::AllowedSettings.data(),
                                                           TPalette::AllowedSettings.size());
}

[[nodiscard]] RuntimePaletteInterface::SettingsDescriptorView
paletteSettingsMetadataFor(const RuntimePaletteInterface& palette)
{
    switch (palette.typeCode())
    {
        case lw::colors::palettes::RainbowPaletteGenerator<Color>::TypeCode:
            return paletteSettingsMetadata<lw::colors::palettes::RainbowPaletteGenerator<Color>>();

        case lw::colors::palettes::TemporalRainbowPaletteGenerator<Color>::TypeCode:
            return paletteSettingsMetadata<lw::colors::palettes::TemporalRainbowPaletteGenerator<Color>>();

        case lw::colors::palettes::RandomSmoothPaletteGenerator<Color>::TypeCode:
            return paletteSettingsMetadata<lw::colors::palettes::RandomSmoothPaletteGenerator<Color>>();

        case lw::colors::palettes::RandomCyclePaletteGenerator<Color>::TypeCode:
            return paletteSettingsMetadata<lw::colors::palettes::RandomCyclePaletteGenerator<Color>>();

        default:
            return RuntimePaletteInterface::SettingsDescriptorView();
    }
}

[[nodiscard]] std::string titleCaseWordsFromSnakeCase(const std::string_view text)
{
    std::string value;
    value.reserve(text.size());

    bool uppercaseNext = true;
    for (const char character : text)
    {
        if (character == '_')
        {
            if (!value.empty() && value.back() != ' ')
            {
                value.push_back(' ');
            }
            uppercaseNext = true;
            continue;
        }

        if (uppercaseNext && character >= 'a' && character <= 'z')
        {
            value.push_back(static_cast<char>(character - ('a' - 'A')));
            uppercaseNext = false;
            continue;
        }

        value.push_back(character);
        uppercaseNext = false;
    }

    return value;
}

[[nodiscard]] Render::EffectParameterDescriptor
toPaletteParameterDescriptor(const lw::colors::palettes::PaletteSettingDescriptor& setting)
{
    Render::EffectParameterDescriptor descriptor;
    descriptor.id = setting.key != nullptr ? setting.key : "";
    descriptor.displayName = titleCaseWordsFromSnakeCase(descriptor.id);

    switch (setting.valueType)
    {
        case lw::colors::palettes::PaletteSettingValueType::UnsignedColorComponent:
            descriptor.valueType = Render::EffectParameterValueType::Integer;
            descriptor.controlType = Render::EffectParameterControlType::Slider;
            descriptor.initialValue = int32_t{0};
            descriptor.minValue = int32_t{0};
            descriptor.maxValue = int32_t{255};
            break;

        case lw::colors::palettes::PaletteSettingValueType::UInt8:
            descriptor.valueType = Render::EffectParameterValueType::Integer;
            descriptor.controlType = Render::EffectParameterControlType::Slider;
            descriptor.initialValue = int32_t{0};
            descriptor.minValue = int32_t{0};
            descriptor.maxValue = int32_t{255};
            break;

        case lw::colors::palettes::PaletteSettingValueType::UInt32:
            descriptor.valueType = Render::EffectParameterValueType::Integer;
            descriptor.controlType = Render::EffectParameterControlType::Numeric;
            descriptor.initialValue = int32_t{0};
            descriptor.minValue = int32_t{0};
            descriptor.maxValue = std::numeric_limits<int32_t>::max();
            break;

        case lw::colors::palettes::PaletteSettingValueType::UnsignedSize:
        default:
            descriptor.valueType = Render::EffectParameterValueType::Integer;
            descriptor.controlType = Render::EffectParameterControlType::Numeric;
            descriptor.initialValue = int32_t{0};
            descriptor.minValue = int32_t{0};
            descriptor.maxValue = int32_t{255};
            break;
    }

    return descriptor;
}

[[nodiscard]] std::vector<Render::EffectParameterDescriptor>
toPaletteParameterDescriptors(const RuntimePaletteInterface& palette)
{
    const RuntimePaletteInterface::SettingsDescriptorView metadata = paletteSettingsMetadataFor(palette);
    std::vector<Render::EffectParameterDescriptor> parameters;
    parameters.reserve(metadata.size());

    for (const lw::colors::palettes::PaletteSettingDescriptor& setting : metadata)
    {
        parameters.push_back(toPaletteParameterDescriptor(setting));
    }

    return parameters;
}

[[nodiscard]] bool paletteLess(const PaletteCatalogEntry& left, const PaletteCatalogEntry& right)
{
    if (left.displayName != right.displayName)
    {
        return left.displayName < right.displayName;
    }

    return left.id < right.id;
}

void sortPalettes(std::vector<PaletteCatalogEntry>& palettes)
{
    std::sort(palettes.begin(), palettes.end(), paletteLess);
}

[[nodiscard]] PaletteControl::PaletteCatalogEntryReadModel toEntryReadModel(const PaletteCatalogEntry& palette)
{
    PaletteControl::PaletteCatalogEntryReadModel entry;
    entry.id = palette.id;
    entry.displayName = palette.displayName;
    entry.parameters = palette.parameters;
    return entry;
}

[[nodiscard]] PaletteControl::PaletteCatalogReadModel buildCatalogReadModel(const PaletteCatalogStore& paletteStore)
{
    PaletteControl::PaletteCatalogReadModel model;
    model.stateVersion = static_cast<uint32_t>(paletteStore.catalogVersion());

    for (const PaletteCatalogEntry& palette : paletteStore.palettes())
    {
        model.palettes.push_back(toEntryReadModel(palette));
    }

    return model;
}

[[nodiscard]] PaletteControl::PaletteReadModel buildPaletteReadModel(const PaletteCatalogStore& paletteStore,
                                                                     const PaletteCatalogEntry& palette)
{
    PaletteControl::PaletteReadModel model;
    model.stateVersion = static_cast<uint32_t>(paletteStore.catalogVersion());
    model.palette = toEntryReadModel(palette);
    return model;
}

} // namespace

class PaletteCatalogStore::PaletteCatalogQueryHandler
    : public IQueryHandler<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>
{
  public:
    void bind(PaletteCatalogStore* paletteStore) { paletteStore_ = paletteStore; }

    QueryResult<PaletteControl::PaletteCatalogReadModel> execute(const PaletteControl::GetPaletteCatalogQuery&,
                                                                 const QueryContext& context) override
    {
        if (paletteStore_ == nullptr || !paletteStore_->ready())
        {
            return QueryResult<PaletteControl::PaletteCatalogReadModel>::failure(
                context.correlationId, "PALETTE_QUERY_UNAVAILABLE", "Palette catalog query handler is not initialized");
        }

        return QueryResult<PaletteControl::PaletteCatalogReadModel>::success(
            buildCatalogReadModel(*paletteStore_), context.correlationId, "Palette catalog snapshot");
    }

  private:
    PaletteCatalogStore* paletteStore_ = nullptr;
};

class PaletteCatalogStore::PaletteQueryHandler
    : public IQueryHandler<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>
{
  public:
    void bind(PaletteCatalogStore* paletteStore) { paletteStore_ = paletteStore; }

    QueryResult<PaletteControl::PaletteReadModel> execute(const PaletteControl::GetPaletteQuery& query,
                                                          const QueryContext& context) override
    {
        if (paletteStore_ == nullptr || !paletteStore_->ready())
        {
            return QueryResult<PaletteControl::PaletteReadModel>::failure(
                context.correlationId, "PALETTE_QUERY_UNAVAILABLE", "Palette query handler is not initialized");
        }

        const PaletteCatalogEntry* palette = paletteStore_->findPalette(query.paletteId);
        if (palette == nullptr)
        {
            return QueryResult<PaletteControl::PaletteReadModel>::failure(context.correlationId, "PALETTE_NOT_FOUND",
                                                                          "Palette was not found");
        }

        return QueryResult<PaletteControl::PaletteReadModel>::success(buildPaletteReadModel(*paletteStore_, *palette),
                                                                      context.correlationId, "Palette snapshot");
    }

  private:
    PaletteCatalogStore* paletteStore_ = nullptr;
};

PaletteCatalogStore::PaletteCatalogStore() = default;

PaletteCatalogStore::~PaletteCatalogStore() = default;

bool PaletteCatalogStore::begin()
{
    if (initialized_)
    {
        return true;
    }

    palettes_.clear();
    paletteFactoryById_.clear();

    if (!registerPaletteInternal("lw.random-cycle", "Random Cycle", makeRandomCyclePaletteFactory()) ||
        !registerPaletteInternal("lw.random-smooth", "Random Smooth", makeRandomSmoothPaletteFactory()) ||
        !registerPaletteInternal("lw.rainbow", "Rainbow", makeRainbowPaletteFactory()) ||
        !registerPaletteInternal("lw.temporal-rainbow", "Temporal Rainbow", makeTemporalRainbowPaletteFactory()))
    {
        return false;
    }

    catalogVersion_ = 1;
    initialized_ = true;
    return true;
}

bool PaletteCatalogStore::ready() const
{
    return initialized_;
}

std::span<const PaletteCatalogEntry> PaletteCatalogStore::palettes() const
{
    return std::span<const PaletteCatalogEntry>(palettes_.data(), palettes_.size());
}

const PaletteCatalogEntry* PaletteCatalogStore::findPalette(const std::string_view paletteId) const
{
    for (const PaletteCatalogEntry& palette : palettes_)
    {
        if (palette.id == paletteId)
        {
            return &palette;
        }
    }

    return nullptr;
}

uint64_t PaletteCatalogStore::catalogVersion() const
{
    return catalogVersion_;
}

RuntimePaletteHandle PaletteCatalogStore::createRegisteredPalette(const std::string_view paletteId) const
{
    const auto iterator = paletteFactoryById_.find(std::string(paletteId));
    if (iterator == paletteFactoryById_.end())
    {
        return nullptr;
    }

    if (!iterator->second)
    {
        return nullptr;
    }

    return iterator->second();
}

RuntimePaletteHandle PaletteCatalogStore::createPalette(const std::string_view source) const
{
    if (source.empty())
    {
        return buildDefaultPalette();
    }

    if (paletteSourceLooksLikeStops(source))
    {
        RuntimePaletteHandle palette = buildStopPalette(source);
        return palette != nullptr ? std::move(palette) : buildDefaultPalette();
    }

    RuntimePaletteHandle palette = createRegisteredPalette(source);
    if (palette != nullptr)
    {
        return palette;
    }

    return buildDefaultPalette();
}

bool PaletteCatalogStore::registerPalette(std::string id, std::string displayName, RuntimePaletteFactory factory)
{
    if (!initialized_)
    {
        return false;
    }

    if (!registerPaletteInternal(std::move(id), std::move(displayName), std::move(factory)))
    {
        return false;
    }

    ++catalogVersion_;
    return true;
}

void PaletteCatalogStore::bindControlHandlers()
{
    static PaletteCatalogQueryHandler catalogQueryHandler;
    static PaletteQueryHandler paletteQueryHandler;

    catalogQueryHandler.bind(this);
    paletteQueryHandler.bind(this);

    catalogQueryHandler_ = &catalogQueryHandler;
    paletteQueryHandler_ = &paletteQueryHandler;
}

bool PaletteCatalogStore::registerControlHandlers(CommandBus& commands, QueryBus& queries, const std::string_view owner)
{
    (void)commands;
    bindControlHandlers();

    return queries.registerHandler<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
               owner, *catalogQueryHandler_) &&
           queries.registerHandler<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(
               owner, *paletteQueryHandler_);
}

bool PaletteCatalogStore::registerControlCatalog(ControlCatalogProvider& catalog, const std::string_view provider) const
{
    return catalog
               .registerQueryContract<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
                   provider) &&
           catalog.registerQueryContract<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(provider);
}

bool PaletteCatalogStore::registerControlDispatcher(ControlDispatcher& dispatcher,
                                                    const std::string_view provider) const
{
    return dispatcher.registerQuery<PaletteControl::GetPaletteCatalogQuery, PaletteControl::PaletteCatalogReadModel>(
               provider) &&
           dispatcher.registerQuery<PaletteControl::GetPaletteQuery, PaletteControl::PaletteReadModel>(provider);
}

bool PaletteCatalogStore::registerPaletteInternal(std::string id, std::string displayName,
                                                  RuntimePaletteFactory factory)
{
    if (id.empty() || displayName.empty() || !isValidPaletteId(id) || !factory)
    {
        return false;
    }

    RuntimePaletteHandle paletteInstance = factory();
    if (paletteInstance == nullptr)
    {
        return false;
    }

    for (const PaletteCatalogEntry& existing : palettes_)
    {
        if (existing.id == id)
        {
            return false;
        }
    }

    PaletteCatalogEntry palette;
    palette.id = std::move(id);
    palette.displayName = std::move(displayName);
    palette.parameters = toPaletteParameterDescriptors(*paletteInstance);

    const std::string paletteId = palette.id;
    palettes_.push_back(std::move(palette));
    sortPalettes(palettes_);
    paletteFactoryById_[paletteId] = std::move(factory);
    return true;
}

} // namespace PicoLED
#pragma once

#include <ArduinoJson.h>

#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "ColorTypes.h"
#include "colors/palette/Types.h"
#include "render/PaletteGeneratorRegistry.h"

#include "util/Json.h"

namespace PicoLED
{

using RuntimePaletteInterface = ::lw::colors::palettes::IPalette<Color>;
using RuntimePaletteHandle = std::unique_ptr<RuntimePaletteInterface>;

enum class PaletteSourceKind : uint8_t
{
    Stops,
    Generator,
};

enum class PaletteConfigIssueCode : uint8_t
{
    MissingId,
    InvalidId,
    DuplicateId,
    MissingDisplayName,
    InvalidSortOrder,
    MissingSource,
    ConflictingSourceShape,
    MissingStops,
    InvalidStops,
    MissingGeneratorId,
    MissingGeneratorParams,
    InvalidGeneratorParams,
};

struct PaletteConfigIssue
{
    PaletteConfigIssueCode code;
    std::size_t paletteIndex = 0;
};

namespace Detail
{

[[nodiscard]] std::map<std::string, std::string> readPaletteParamsMap(const JsonObjectConst& json);
void writePaletteParamsJson(JsonObject& json, const std::map<std::string, std::string>& params);

} // namespace Detail

struct PaletteSourceConfig
{
    PaletteSourceKind kind = PaletteSourceKind::Stops;
    std::string stops;
    std::string generatorId;
    std::map<std::string, std::string> params;
    bool hasStopsField = false;
    bool hasGeneratorField = false;
    bool hasParamsField = false;
    bool hasParamsObject = false;

    [[nodiscard]] static PaletteSourceConfig fromJsonObject(const JsonObjectConst& json)
    {
        PaletteSourceConfig source;
        source.hasStopsField = !json["stops"].isNull();
        source.hasGeneratorField = !json["generatorId"].isNull();
        source.hasParamsField = !json["params"].isNull();

        if (source.hasStopsField)
        {
            source.stops = json["stops"] | "";
        }

        if (source.hasGeneratorField)
        {
            source.generatorId = json["generatorId"] | "";
        }

        if (source.hasParamsField)
        {
            source.hasParamsObject = json["params"].is<JsonObjectConst>();
            if (source.hasParamsObject)
            {
                source.params = Detail::readPaletteParamsMap(json["params"].as<JsonObjectConst>());
            }
        }

        if (source.hasGeneratorField && !source.hasStopsField)
        {
            source.kind = PaletteSourceKind::Generator;
        }

        return source;
    }

    void writeJsonObject(JsonObject& json) const
    {
        if (kind == PaletteSourceKind::Stops)
        {
            json["stops"] = stops.c_str();
            return;
        }

        json["generatorId"] = generatorId.c_str();
        JsonObject paramsJson = json["params"].to<JsonObject>();
        Detail::writePaletteParamsJson(paramsJson, params);
    }

    [[nodiscard]] bool applyPaletteParams(const std::string& generatorId, RuntimePaletteHandle& palette) const;
    [[nodiscard]] bool operator==(const PaletteSourceConfig& other) const
    {
        return kind == other.kind && stops == other.stops && generatorId == other.generatorId &&
               params == other.params && hasStopsField == other.hasStopsField &&
               hasGeneratorField == other.hasGeneratorField && hasParamsField == other.hasParamsField &&
               hasParamsObject == other.hasParamsObject;
    }
};

struct PaletteDefinitionConfig
{
    std::string id;
    std::string displayName;
    double sortOrder = 0.0;
    PaletteSourceConfig source;

    [[nodiscard]] static PaletteDefinitionConfig fromJsonObject(const JsonObjectConst& json)
    {
        PaletteDefinitionConfig definition;
        definition.id = json["id"] | "";
        definition.displayName = json["displayName"] | "";
        definition.sortOrder = json["sortOrder"] | 0.0;
        definition.source = PaletteSourceConfig::fromJsonObject(json["source"].as<JsonObjectConst>());
        return definition;
    }

    void writeJsonObject(JsonObject& json) const
    {
        json["id"] = id.c_str();
        json["displayName"] = displayName.c_str();
        json["sortOrder"] = sortOrder;

        JsonObject sourceJson = json["source"].to<JsonObject>();
        source.writeJsonObject(sourceJson);
    }
};

namespace Detail
{

[[nodiscard]] inline std::map<std::string, std::string> readPaletteParamsMap(const JsonObjectConst& json)
{
    std::map<std::string, std::string> params;

    for (JsonPairConst pair : json)
    {
        std::string value;
        JsonVariantConst jsonValue = pair.value();
        const char* stringValue = jsonValue.as<const char*>();
        if (stringValue != nullptr)
        {
            value = stringValue;
        }
        else
        {
            serializeJson(jsonValue, value);
        }

        params.emplace(std::string(pair.key().c_str()), std::move(value));
    }

    return params;
}

inline void writePaletteParamsJson(JsonObject& json, const std::map<std::string, std::string>& params)
{
    for (const auto& [key, value] : params)
    {
        JsonDocument valueDocument;
        const DeserializationError error = deserializeJson(valueDocument, value.c_str());
        if (!error)
        {
            json[key.c_str()].set(valueDocument.as<JsonVariantConst>());
            continue;
        }

        json[key.c_str()] = value.c_str();
    }
}

[[nodiscard]] inline bool isAsciiDigit(const char value)
{
    return value >= '0' && value <= '9';
}

[[nodiscard]] inline bool isAsciiLower(const char value)
{
    return value >= 'a' && value <= 'z';
}

[[nodiscard]] inline bool isAsciiUpper(const char value)
{
    return value >= 'A' && value <= 'Z';
}

[[nodiscard]] inline char toAsciiLower(const char value)
{
    if (isAsciiUpper(value))
    {
        return static_cast<char>(value - 'A' + 'a');
    }

    return value;
}

[[nodiscard]] inline bool isValidPaletteId(const std::string_view id)
{
    if (id.empty())
    {
        return false;
    }

    bool previousDash = false;
    for (std::size_t index = 0; index < id.size(); ++index)
    {
        const char current = id[index];
        if (current == '-')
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

[[nodiscard]] inline bool canParseStopsSpec(const std::string& stops)
{
    if (stops.empty())
    {
        return false;
    }

    const auto parsedPalette = ::lw::colors::palettes::Palette<Color>::parse(stops.c_str());
    return !parsedPalette.stops().empty();
}

template <typename TCatalog> void populatePaletteCatalog(TCatalog& catalog, const JsonObject& json)
{
    catalog.version = json["version"] | 1U;
    catalog.palettes.clear();

    JsonArrayConst palettes = json["palettes"].as<JsonArrayConst>();
    for (JsonVariantConst paletteValue : palettes)
    {
        catalog.palettes.push_back(PaletteDefinitionConfig::fromJsonObject(paletteValue.as<JsonObjectConst>()));
    }
}

template <typename TCatalog> void writePaletteCatalogJson(JsonObject& json, const TCatalog& catalog, const char* schema)
{
    json["$schema"] = schema;
    json["version"] = catalog.version;

    JsonArray palettes = json["palettes"].to<JsonArray>();
    for (const PaletteDefinitionConfig& palette : catalog.palettes)
    {
        JsonObject paletteJson = palettes.add<JsonObject>();
        palette.writeJsonObject(paletteJson);
    }
}

[[nodiscard]] inline std::vector<PaletteConfigIssue>
validatePaletteCatalog(const std::vector<PaletteDefinitionConfig>& palettes)
{
    std::vector<PaletteConfigIssue> issues;
    std::unordered_set<std::string> seenIds;

    for (std::size_t index = 0; index < palettes.size(); ++index)
    {
        const PaletteDefinitionConfig& palette = palettes[index];
        const bool hasStopsShape = palette.source.hasStopsField || !palette.source.stops.empty();
        const bool hasGeneratorShape =
            palette.source.hasGeneratorField || !palette.source.generatorId.empty() || palette.source.hasParamsField;

        if (palette.id.empty())
        {
            issues.push_back({PaletteConfigIssueCode::MissingId, index});
        }
        else
        {
            if (!isValidPaletteId(palette.id))
            {
                issues.push_back({PaletteConfigIssueCode::InvalidId, index});
            }

            if (!seenIds.insert(palette.id).second)
            {
                issues.push_back({PaletteConfigIssueCode::DuplicateId, index});
            }
        }

        if (palette.displayName.empty())
        {
            issues.push_back({PaletteConfigIssueCode::MissingDisplayName, index});
        }

        if (!std::isfinite(palette.sortOrder))
        {
            issues.push_back({PaletteConfigIssueCode::InvalidSortOrder, index});
        }

        if (!hasStopsShape && !hasGeneratorShape)
        {
            issues.push_back({PaletteConfigIssueCode::MissingSource, index});
            continue;
        }

        if (hasStopsShape && hasGeneratorShape)
        {
            issues.push_back({PaletteConfigIssueCode::ConflictingSourceShape, index});
            continue;
        }

        if (hasStopsShape)
        {
            if (palette.source.stops.empty())
            {
                issues.push_back({PaletteConfigIssueCode::MissingStops, index});
            }
            else if (!canParseStopsSpec(palette.source.stops))
            {
                issues.push_back({PaletteConfigIssueCode::InvalidStops, index});
            }

            continue;
        }

        if (palette.source.generatorId.empty())
        {
            issues.push_back({PaletteConfigIssueCode::MissingGeneratorId, index});
        }

        if (!palette.source.hasParamsField)
        {
            issues.push_back({PaletteConfigIssueCode::MissingGeneratorParams, index});
            continue;
        }

        if (!palette.source.hasParamsObject)
        {
            issues.push_back({PaletteConfigIssueCode::InvalidGeneratorParams, index});
            continue;
        }

        if (!validatePaletteGeneratorSource(palette.source))
        {
            issues.push_back({PaletteConfigIssueCode::InvalidGeneratorParams, index});
        }
    }

    return issues;
}

} // namespace Detail

struct PaletteCatalogConfig
{
    static constexpr const char* JsonSchema = "./palettes.schema.json";

    uint32_t version = 1;
    std::vector<PaletteDefinitionConfig> palettes;

    [[nodiscard]] static PaletteCatalogConfig fromJsonObject(const JsonObject& json)
    {
        PaletteCatalogConfig config;
        Detail::populatePaletteCatalog(config, json);
        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        Detail::writePaletteCatalogJson(json, *this, JsonSchema);
        return json;
    }

    [[nodiscard]] std::vector<PaletteConfigIssue> validate() const { return Detail::validatePaletteCatalog(palettes); }

  private:
    mutable JsonDocument jsonDocument_;
};

struct DefaultPaletteCatalogConfig
{
    static constexpr const char* JsonSchema = "./default-palettes.schema.json";

    uint32_t version = 1;
    std::vector<PaletteDefinitionConfig> palettes;

    [[nodiscard]] static DefaultPaletteCatalogConfig fromJsonObject(const JsonObject& json)
    {
        DefaultPaletteCatalogConfig config;
        Detail::populatePaletteCatalog(config, json);
        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        JsonObject json = jsonDocument_.to<JsonObject>();
        Detail::writePaletteCatalogJson(json, *this, JsonSchema);
        return json;
    }

    [[nodiscard]] std::vector<PaletteConfigIssue> validate() const { return Detail::validatePaletteCatalog(palettes); }

  private:
    mutable JsonDocument jsonDocument_;
};

} // namespace PicoLED
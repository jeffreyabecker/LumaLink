#pragma once

#include <ArduinoJson.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "util/Json.h"

namespace PicoLED
{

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

struct PaletteSourceConfig
{
    PaletteSourceKind kind = PaletteSourceKind::Stops;
    std::string stops;
    std::string generatorId;
    std::string paramsJson = "{}";
    bool hasStopsField = false;
    bool hasGeneratorField = false;
    bool hasParamsField = false;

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
            JsonVariantConst params = json["params"].as<JsonVariantConst>();
            source.paramsJson.clear();
            serializeJson(params, source.paramsJson);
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

        JsonDocument paramsDocument;
        DeserializationError error = deserializeJson(paramsDocument, paramsJson.c_str());
        if (!error && paramsDocument.is<JsonObject>())
        {
            JsonObject params = json["params"].to<JsonObject>();
            params.set(paramsDocument.as<JsonObjectConst>());
            return;
        }

        (void)json["params"].to<JsonObject>();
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

[[nodiscard]] inline bool isAsciiHexDigit(const char value)
{
    return isAsciiDigit(value) || (value >= 'a' && value <= 'f') || (value >= 'A' && value <= 'F');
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

[[nodiscard]] inline bool isValidHexColor(const std::string_view color)
{
    if (color.size() != 6 && color.size() != 8 && color.size() != 10)
    {
        return false;
    }

    for (const char character : color)
    {
        if (!isAsciiHexDigit(character))
        {
            return false;
        }
    }

    return true;
}

[[nodiscard]] inline bool isValidStopToken(const std::string_view token)
{
    const std::size_t comma = token.find(',');
    if (comma == std::string_view::npos || comma == 0 || comma + 1 >= token.size())
    {
        return false;
    }

    if (token.find(',', comma + 1) != std::string_view::npos)
    {
        return false;
    }

    uint16_t indexValue = 0;
    for (std::size_t index = 0; index < comma; ++index)
    {
        const char character = token[index];
        if (!isAsciiDigit(character))
        {
            return false;
        }

        indexValue = static_cast<uint16_t>((indexValue * 10U) + static_cast<uint16_t>(character - '0'));
        if (indexValue > 255U)
        {
            return false;
        }
    }

    return isValidHexColor(token.substr(comma + 1));
}

[[nodiscard]] inline bool isValidStopString(const std::string_view stops)
{
    if (stops.empty())
    {
        return false;
    }

    std::size_t segmentStart = 0;
    while (segmentStart < stops.size())
    {
        const std::size_t separator = stops.find('|', segmentStart);
        const std::size_t segmentEnd = separator == std::string_view::npos ? stops.size() : separator;
        const std::string_view token = stops.substr(segmentStart, segmentEnd - segmentStart);

        if (token.empty() || !isValidStopToken(token))
        {
            return false;
        }

        if (separator == std::string_view::npos)
        {
            break;
        }

        segmentStart = separator + 1;
    }

    return true;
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
            else if (!isValidStopString(palette.source.stops))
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

        JsonDocument paramsDocument;
        const DeserializationError error = deserializeJson(paramsDocument, palette.source.paramsJson.c_str());
        if (error || !paramsDocument.is<JsonObject>())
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
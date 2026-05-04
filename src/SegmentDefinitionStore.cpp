#include "SegmentDefinitionStore.h"

#include <algorithm>
#include <utility>

namespace
{

constexpr std::string_view SegmentDocumentDirectoryKey = "rendering/segments";

} // namespace

namespace lumalink
{

SegmentDefinitionStore::SegmentDefinitionStore(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

bool SegmentDefinitionStore::begin()
{
    return migrateLegacyDocument();
}

std::vector<SegmentDefinition> SegmentDefinitionStore::list() const
{
    std::vector<SegmentDefinition> definitions;
    const std::vector<std::string> keys = listedKeys();
    definitions.reserve(keys.size());

    for (const std::string& key : keys)
    {
        const std::optional<SegmentDefinition> definition = findByKey(key);
        if (definition.has_value())
        {
            definitions.push_back(*definition);
        }
    }

    return definitions;
}

std::optional<SegmentDefinition> SegmentDefinitionStore::findByKey(const std::string_view segmentKey) const
{
    if (segmentKey.empty())
    {
        return std::nullopt;
    }

    return configurationManager_.readDocumentModel<SegmentDefinition, SegmentDefinitionConfigSpec>(
        documentKey(segmentKey));
}

bool SegmentDefinitionStore::contains(const std::string_view segmentKey) const
{
    return findByKey(segmentKey).has_value();
}

bool SegmentDefinitionStore::upsert(SegmentDefinition segmentDefinition)
{
    if (segmentDefinition.key.empty())
    {
        return false;
    }

    return configurationManager_.writeDocumentModel<SegmentDefinition, SegmentDefinitionConfigSpec>(
        documentKey(segmentDefinition.key), segmentDefinition);
}

bool SegmentDefinitionStore::remove(const std::string_view segmentKey)
{
    if (segmentKey.empty() || !contains(segmentKey))
    {
        return false;
    }

    return configurationManager_.removeDocumentModel(documentKey(segmentKey));
}

std::optional<std::vector<std::string>> SegmentDefinitionStore::removeMappedToOutput(const std::string_view outputKey)
{
    std::vector<std::string> removedSegmentKeys;
    const std::vector<SegmentDefinition> definitions = list();

    for (const SegmentDefinition& definition : definitions)
    {
        const bool referencesOutput =
            std::any_of(definition.runs.begin(), definition.runs.end(),
                        [outputKey](const SegmentRun& run) { return run.outputKey == outputKey; });
        if (referencesOutput)
        {
            removedSegmentKeys.push_back(definition.key);
        }
    }

    if (removedSegmentKeys.empty())
    {
        return removedSegmentKeys;
    }

    for (const std::string& segmentKey : removedSegmentKeys)
    {
        if (!configurationManager_.removeDocumentModel(documentKey(segmentKey)))
        {
            return std::nullopt;
        }
    }

    return removedSegmentKeys;
}

std::string SegmentDefinitionStore::documentKey(const std::string_view segmentKey) const
{
    return std::string(SegmentDocumentDirectoryKey) + "/" + std::string(segmentKey);
}

std::vector<std::string> SegmentDefinitionStore::listedKeys() const
{
    std::vector<std::string> keys;
    for (const std::string& listedDocument : configurationManager_.listDocuments(SegmentDocumentDirectoryKey))
    {
        if (listedDocument.ends_with(".tmp"))
        {
            continue;
        }

        const std::string_view strippedKey = ConfigurationManager::stripExtension(listedDocument);
        if (!strippedKey.empty())
        {
            keys.push_back(std::string(strippedKey));
        }
    }

    return keys;
}

bool SegmentDefinitionStore::migrateLegacyDocument()
{
    const std::optional<SegmentsConfig> legacyConfig =
        configurationManager_.readDocumentModel<SegmentsConfig, SegmentConfigDocumentSpec>(SegmentDocumentDirectoryKey);
    if (!legacyConfig.has_value())
    {
        return true;
    }

    if (listedKeys().empty())
    {
        for (const SegmentDefinition& definition : legacyConfig->segments)
        {
            if (!configurationManager_.writeDocumentModel<SegmentDefinition, SegmentDefinitionConfigSpec>(
                    documentKey(definition.key), definition))
            {
                return false;
            }
        }
    }

    return configurationManager_.removeDocumentModel(SegmentDocumentDirectoryKey);
}

} // namespace lumalink
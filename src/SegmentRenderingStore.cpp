#include "SegmentRenderingStore.h"

#include <algorithm>
#include <utility>

namespace
{

constexpr std::string_view RenderStateDirectoryKey = "rendering/render-state";

bool hasKnownDefinition(const std::vector<lumalink::SegmentDefinition>& definitions, const std::string_view key)
{
    return std::any_of(definitions.begin(), definitions.end(),
                       [key](const lumalink::SegmentDefinition& definition) { return definition.key == key; });
}

bool upsertConfiguredSegment(std::vector<lumalink::SegmentRendering>& segments, lumalink::SegmentRendering segment)
{
    if (segment.segmentKey.empty())
    {
        return false;
    }

    const auto iterator = std::find_if(segments.begin(), segments.end(),
                                       [&segment](const lumalink::SegmentRendering& existingSegment)
                                       { return existingSegment.segmentKey == segment.segmentKey; });
    if (iterator == segments.end())
    {
        segments.push_back(std::move(segment));
        return true;
    }

    if (*iterator == segment)
    {
        return false;
    }

    iterator->renderMode = segment.renderMode;
    iterator->enabled = segment.enabled;
    iterator->paletteSource = std::move(segment.paletteSource);
    iterator->paletteParameters = std::move(segment.paletteParameters);
    iterator->effectStages = std::move(segment.effectStages);
    return true;
}

} // namespace

namespace lumalink
{

SegmentRenderingStore::SegmentRenderingStore(ConfigurationManager& configurationManager)
    : configurationManager_(configurationManager)
{
}

bool SegmentRenderingStore::begin(const std::vector<SegmentDefinition>& knownDefinitions)
{
    if (!migrateLegacyDocument(knownDefinitions))
    {
        return false;
    }

    return clearMissingKnownDefinitions(knownDefinitions);
}

std::vector<SegmentRendering> SegmentRenderingStore::list() const
{
    std::vector<SegmentRendering> segments;
    const std::vector<std::string> keys = listedKeys();
    segments.reserve(keys.size());

    for (const std::string& key : keys)
    {
        const std::optional<SegmentRendering> segment = findByKey(key);
        if (segment.has_value())
        {
            segments.push_back(*segment);
        }
    }

    return segments;
}

std::optional<SegmentRendering> SegmentRenderingStore::findByKey(const std::string_view segmentKey) const
{
    if (segmentKey.empty())
    {
        return std::nullopt;
    }

    return configurationManager_.readDocumentModel<SegmentRendering, ConfiguredRenderSegmentStateSpec>(
        documentKey(segmentKey));
}

bool SegmentRenderingStore::contains(const std::string_view segmentKey) const
{
    return findByKey(segmentKey).has_value();
}

std::vector<std::string> SegmentRenderingStore::activeKeys() const
{
    std::vector<std::string> keys;
    const std::vector<SegmentRendering> segments = list();
    keys.reserve(segments.size());

    for (const SegmentRendering& segment : segments)
    {
        keys.push_back(segment.segmentKey);
    }

    return keys;
}

bool SegmentRenderingStore::upsert(SegmentRendering segment)
{
    if (segment.segmentKey.empty())
    {
        return false;
    }

    const std::optional<SegmentRendering> existingSegment = findByKey(segment.segmentKey);
    if (existingSegment.has_value() && *existingSegment == segment)
    {
        return false;
    }

    return save(segment);
}

bool SegmentRenderingStore::remove(const std::string_view segmentKey)
{
    if (segmentKey.empty() || !contains(segmentKey))
    {
        return false;
    }

    return configurationManager_.removeDocumentModel(documentKey(segmentKey));
}

bool SegmentRenderingStore::removeAll(const std::vector<std::string>& segmentKeys)
{
    if (segmentKeys.empty())
    {
        return true;
    }

    for (const std::string& segmentKey : segmentKeys)
    {
        if (contains(segmentKey) && !configurationManager_.removeDocumentModel(documentKey(segmentKey)))
        {
            return false;
        }
    }

    return true;
}

std::string SegmentRenderingStore::documentKey(const std::string_view segmentKey) const
{
    return std::string(RenderStateDirectoryKey) + "/" + std::string(segmentKey);
}

std::vector<std::string> SegmentRenderingStore::listedKeys() const
{
    std::vector<std::string> keys;
    for (const std::string& listedDocument : configurationManager_.listDocuments(RenderStateDirectoryKey))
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

std::vector<SegmentRendering> SegmentRenderingStore::normalizeSegments(
    const std::vector<SegmentRendering>& segments,
    const std::vector<SegmentDefinition>& knownDefinitions) const
{
    std::vector<SegmentRendering> normalizedSegments;
    normalizedSegments.reserve(segments.size());

    for (const SegmentRendering& persistedSegment : segments)
    {
        if (!knownDefinitions.empty() && !hasKnownDefinition(knownDefinitions, persistedSegment.segmentKey))
        {
            continue;
        }

        (void)upsertConfiguredSegment(normalizedSegments, persistedSegment);
    }

    return normalizedSegments;
}

bool SegmentRenderingStore::save(const SegmentRendering& segment)
{
    if (segment.segmentKey.empty())
    {
        return false;
    }

    return configurationManager_.writeDocumentModel<SegmentRendering, ConfiguredRenderSegmentStateSpec>(
        documentKey(segment.segmentKey), segment);
}

bool SegmentRenderingStore::migrateLegacyDocument(const std::vector<SegmentDefinition>& knownDefinitions)
{
    const std::optional<RenderStateConfig> legacyConfig =
        configurationManager_.readDocumentModel<RenderStateConfig, RenderStateConfigDocumentSpec>(RenderStateDirectoryKey);
    if (!legacyConfig.has_value())
    {
        return true;
    }

    if (listedKeys().empty())
    {
        const std::vector<SegmentRendering> normalizedSegments = normalizeSegments(legacyConfig->segments, knownDefinitions);
        for (const SegmentRendering& segment : normalizedSegments)
        {
            if (!save(segment))
            {
                return false;
            }
        }
    }

    return configurationManager_.removeDocumentModel(RenderStateDirectoryKey);
}

bool SegmentRenderingStore::clearMissingKnownDefinitions(const std::vector<SegmentDefinition>& knownDefinitions)
{
    if (knownDefinitions.empty())
    {
        return true;
    }

    for (const std::string& key : listedKeys())
    {
        if (!hasKnownDefinition(knownDefinitions, key) &&
            !configurationManager_.removeDocumentModel(documentKey(key)))
        {
            return false;
        }
    }

    return true;
}

} // namespace lumalink
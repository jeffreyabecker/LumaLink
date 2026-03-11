#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "output/OutputFactory.h"

namespace PicoLED
{

struct SegmentSurfaceMapping
{
    std::string key;
    std::string outputKey;
    bool enabled = true;
    uint32_t logicalStart = 0;
    uint32_t logicalLength = 0;
};

class OutputRangeResolver
{
  public:
    explicit OutputRangeResolver(OutputBuildResult& buildResult)
    {
        mappings_.reserve(buildResult.outputs.size());
        segmentKeys_.reserve(buildResult.outputs.size());
        entries_.reserve(buildResult.outputs.size());

        for (BuiltOutput& output : buildResult.outputs)
        {
            if (!output.isAddressable())
            {
                continue;
            }

            mappings_.push_back(SegmentSurfaceMapping{
                .key = output.descriptor.key,
                .outputKey = output.descriptor.key,
                .enabled = output.descriptor.enabled,
                .logicalStart = 0,
                .logicalLength = output.addressableLength(),
            });
            segmentKeys_.push_back(mappings_.back().key);
            entries_.push_back(Entry{
                .mapping = &mappings_.back(),
                .output = &output,
            });
        }
    }

    [[nodiscard]] std::span<const std::string_view> segmentKeys() const
    {
        return {segmentKeys_.data(), segmentKeys_.size()};
    }

    [[nodiscard]] std::span<const SegmentSurfaceMapping> segments() const
    {
        return {mappings_.data(), mappings_.size()};
    }

    [[nodiscard]] std::optional<lw::PixelView<OutputSurfaceColor>> pixelsForSegment(std::string_view key) const
    {
        const Entry* entry = findEntry(key);
        if (entry == nullptr)
        {
            return std::nullopt;
        }
        return sliceSegment(*entry, 0, entry->mapping->logicalLength);
    }

  private:
    struct Entry
    {
        const SegmentSurfaceMapping* mapping = nullptr;
        BuiltOutput* output = nullptr;
    };

    [[nodiscard]] const Entry* findEntry(std::string_view key) const
    {
        for (const Entry& entry : entries_)
        {
            if (entry.mapping != nullptr && entry.mapping->key == key)
            {
                return &entry;
            }
        }

        return nullptr;
    }

    [[nodiscard]] std::optional<lw::PixelView<OutputSurfaceColor>> sliceSegment(const Entry& entry, uint32_t start,
                                                                                uint32_t length) const
    {
        if (!entry.mapping->enabled || length == 0)
        {
            return std::nullopt;
        }

        const uint64_t end = static_cast<uint64_t>(start) + static_cast<uint64_t>(length);
        if (start >= entry.mapping->logicalLength || end > entry.mapping->logicalLength)
        {
            return std::nullopt;
        }

        lw::PixelView<OutputSurfaceColor>* pixels = entry.output->pixelsOrNull();
        if (pixels == nullptr)
        {
            return std::nullopt;
        }

        const uint32_t absoluteStart = entry.mapping->logicalStart + start;
        const uint32_t absoluteEnd = entry.mapping->logicalStart + static_cast<uint32_t>(end);
        return pixels->slice(absoluteStart, absoluteEnd);
    }

    std::vector<SegmentSurfaceMapping> mappings_;
    std::vector<std::string_view> segmentKeys_;
    std::vector<Entry> entries_;
};

} // namespace PicoLED
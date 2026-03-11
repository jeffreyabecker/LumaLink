#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "config/SegmentConfig.h"
#include "output/OutputFactory.h"

namespace PicoLED
{

struct SegmentSurfaceRunMapping
{
    std::string outputKey;
    uint32_t physicalStart = 0;
    uint32_t physicalLength = 0;
};

struct SegmentSurfaceMapping
{
    std::string title;
    std::string key;
    bool enabled = true;
    uint32_t logicalLength = 0;
    std::vector<SegmentSurfaceRunMapping> runs;
};

class OutputRangeResolver
{
  public:
    explicit OutputRangeResolver(OutputBuildResult& buildResult) { buildDefaultMappings(buildResult); }

    OutputRangeResolver(OutputBuildResult& buildResult, const SegmentConfig& config)
    {
        if (config.segments.empty())
        {
            buildDefaultMappings(buildResult);
            return;
        }

        mappings_.reserve(config.segments.size());
        segmentKeys_.reserve(config.segments.size());
        entries_.reserve(config.segments.size());

        for (const SegmentDefinitionConfig& segment : config.segments)
        {
            if (segment.key.empty())
            {
                continue;
            }

            SegmentSurfaceMapping mapping{};
            mapping.title = segment.title.empty() ? segment.key : segment.title;
            mapping.key = segment.key;
            mapping.enabled = !segment.runs.empty();
            mapping.runs.reserve(segment.runs.size());

            for (const SegmentRunConfig& run : segment.runs)
            {
                if (run.outputKey.empty() || run.physicalLength == 0)
                {
                    mapping.enabled = false;
                    continue;
                }

                if (hasOverlappingRun(mapping.runs, run))
                {
                    mapping.enabled = false;
                }

                BuiltOutput* output = buildResult.findByKey(run.outputKey);
                if (output == nullptr)
                {
                    mapping.enabled = false;
                }
                else
                {
                    const uint64_t physicalEnd = static_cast<uint64_t>(run.physicalStart) + run.physicalLength;
                    if (physicalEnd > output->addressableLength())
                    {
                        mapping.enabled = false;
                    }

                    if (!output->descriptor.enabled)
                    {
                        mapping.enabled = false;
                    }
                }

                mapping.logicalLength += run.physicalLength;
                mapping.runs.push_back(SegmentSurfaceRunMapping{
                    .outputKey = run.outputKey,
                    .physicalStart = run.physicalStart,
                    .physicalLength = run.physicalLength,
                });
            }

            mappings_.push_back(std::move(mapping));
            segmentKeys_.push_back(mappings_.back().key);

            entries_.push_back(makeEntry(buildResult, mappings_.back()));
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
    struct ResolvedRun
    {
        const SegmentSurfaceRunMapping* mapping = nullptr;
        BuiltOutput* output = nullptr;
    };

    struct Entry
    {
        const SegmentSurfaceMapping* mapping = nullptr;
        std::vector<ResolvedRun> runs;
    };

    static bool rangesOverlap(uint32_t firstStart, uint32_t firstLength, uint32_t secondStart, uint32_t secondLength)
    {
        const uint64_t firstEnd = static_cast<uint64_t>(firstStart) + firstLength;
        const uint64_t secondEnd = static_cast<uint64_t>(secondStart) + secondLength;
        return static_cast<uint64_t>(firstStart) < secondEnd && static_cast<uint64_t>(secondStart) < firstEnd;
    }

    static bool hasOverlappingRun(std::span<const SegmentSurfaceRunMapping> existingRuns, const SegmentRunConfig& run)
    {
        for (const SegmentSurfaceRunMapping& existing : existingRuns)
        {
            if (existing.outputKey != run.outputKey)
            {
                continue;
            }

            if (rangesOverlap(existing.physicalStart, existing.physicalLength, run.physicalStart, run.physicalLength))
            {
                return true;
            }
        }

        return false;
    }

    void buildDefaultMappings(OutputBuildResult& buildResult)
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

            SegmentSurfaceMapping mapping{};
            mapping.title = output.descriptor.key;
            mapping.key = output.descriptor.key;
            mapping.enabled = output.descriptor.enabled;
            mapping.logicalLength = output.addressableLength();
            mapping.runs.push_back(SegmentSurfaceRunMapping{
                .outputKey = output.descriptor.key,
                .physicalStart = 0,
                .physicalLength = output.addressableLength(),
            });

            mappings_.push_back(std::move(mapping));
            segmentKeys_.push_back(mappings_.back().key);
            entries_.push_back(makeEntry(buildResult, mappings_.back()));
        }
    }

    [[nodiscard]] Entry makeEntry(OutputBuildResult& buildResult, const SegmentSurfaceMapping& mapping) const
    {
        Entry entry{};
        entry.mapping = &mapping;
        entry.runs.reserve(mapping.runs.size());

        for (const SegmentSurfaceRunMapping& run : mapping.runs)
        {
            entry.runs.push_back(ResolvedRun{
                .mapping = &run,
                .output = buildResult.findByKey(run.outputKey),
            });
        }

        return entry;
    }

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
        if (entry.mapping == nullptr || !entry.mapping->enabled || length == 0)
        {
            return std::nullopt;
        }

        const uint64_t end = static_cast<uint64_t>(start) + static_cast<uint64_t>(length);
        if (start >= entry.mapping->logicalLength || end > entry.mapping->logicalLength)
        {
            return std::nullopt;
        }

        std::vector<lw::PixelView<OutputSurfaceColor>> slices;
        slices.reserve(entry.runs.size());

        uint32_t logicalOffset = 0;
        for (const ResolvedRun& run : entry.runs)
        {
            if (run.mapping == nullptr)
            {
                return std::nullopt;
            }

            const uint32_t runLogicalStart = logicalOffset;
            const uint32_t runLogicalEnd = logicalOffset + run.mapping->physicalLength;

            const uint32_t intersectionStart = std::max(start, runLogicalStart);
            const uint32_t intersectionEnd = std::min(static_cast<uint32_t>(end), runLogicalEnd);
            if (intersectionStart < intersectionEnd)
            {
                if (run.output == nullptr)
                {
                    return std::nullopt;
                }

                lw::PixelView<OutputSurfaceColor>* pixels = run.output->pixelsOrNull();
                if (pixels == nullptr)
                {
                    return std::nullopt;
                }

                const uint32_t localStart = intersectionStart - runLogicalStart;
                const uint32_t sliceStart = run.mapping->physicalStart + localStart;
                const uint32_t sliceEnd = sliceStart + (intersectionEnd - intersectionStart);
                slices.push_back(pixels->slice(sliceStart, sliceEnd));
            }

            logicalOffset = runLogicalEnd;
            if (logicalOffset >= end)
            {
                break;
            }
        }

        if (slices.empty())
        {
            return std::nullopt;
        }

        if (slices.size() == 1)
        {
            return slices.front();
        }

        std::vector<std::reference_wrapper<lw::PixelView<OutputSurfaceColor>>> sliceRefs;
        sliceRefs.reserve(slices.size());
        for (lw::PixelView<OutputSurfaceColor>& slice : slices)
        {
            sliceRefs.emplace_back(slice);
        }

        return lw::PixelView<OutputSurfaceColor>::concatenate(
            std::span<const std::reference_wrapper<lw::PixelView<OutputSurfaceColor>>>{sliceRefs.data(),
                                                                                       sliceRefs.size()});
    }

    std::vector<SegmentSurfaceMapping> mappings_;
    std::vector<std::string_view> segmentKeys_;
    std::vector<Entry> entries_;
};

} // namespace PicoLED
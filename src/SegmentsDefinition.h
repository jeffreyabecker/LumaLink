#pragma once

#include <LumaLinkJson.h>

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "IdSpec.h"

namespace lumalink
{

struct SegmentRun
{
    std::string outputKey;
    uint32_t physicalStart = 0;
    uint32_t physicalLength = 0;

    bool operator==(const SegmentRun& other) const = default;
};

struct SegmentDefinition
{
    std::string title;
    std::string key;
    bool curated = false;
    std::vector<SegmentRun> runs;

    bool operator==(const SegmentDefinition& other) const = default;
};

struct SegmentsConfig
{
    std::vector<SegmentDefinition> segments;

    bool operator==(const SegmentsConfig& other) const = default;
};

namespace
{

inline bool segmentRunRangesOverlap(const uint32_t firstStart, const uint32_t firstLength, const uint32_t secondStart,
                                    const uint32_t secondLength)
{
    const uint64_t firstEnd = static_cast<uint64_t>(firstStart) + firstLength;
    const uint64_t secondEnd = static_cast<uint64_t>(secondStart) + secondLength;
    return static_cast<uint64_t>(firstStart) < secondEnd && static_cast<uint64_t>(secondStart) < firstEnd;
}

inline json::expected_void validateSegmentDefinitionShape(const SegmentDefinition& definition)
{
    for (std::size_t index = 0; index < definition.runs.size(); ++index)
    {
        const SegmentRun& run = definition.runs[index];
        for (std::size_t previousIndex = 0; previousIndex < index; ++previousIndex)
        {
            const SegmentRun& previous = definition.runs[previousIndex];
            if (previous.outputKey != run.outputKey)
            {
                continue;
            }

            if (segmentRunRangesOverlap(previous.physicalStart, previous.physicalLength, run.physicalStart,
                                        run.physicalLength))
            {
                return std::unexpected(json::error{
                    json::error_code::validation_failed, {}, "segment runs on the same output must not overlap"});
            }
        }
    }

    return {};
}

} // namespace

using SegmentRunConfigSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outputKey", IdSpec>,
    lumalink::json::spec::field<"physicalStart", lumalink::json::spec::integer<>>,
    lumalink::json::spec::field<"physicalLength", lumalink::json::spec::integer<lumalink::json::opts::min_max_value<
                                                      1, std::numeric_limits<uint32_t>::max(),
                                                      "segment run physicalLength must be greater than zero">>>>;

class SegmentDefinitionCodec;

using SegmentDefinitionConfigSchemaSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<
        "title", lumalink::json::spec::string<lumalink::json::opts::not_empty<"segment title is required">>>,
    lumalink::json::spec::field<"key", IdSpec>, lumalink::json::spec::field<"curated", lumalink::json::spec::boolean<>>,
    lumalink::json::spec::field<"runs", lumalink::json::spec::array_of<SegmentRunConfigSpec>>>;

using SegmentDefinitionConfigSpec =
    lumalink::json::spec::with_codec<SegmentDefinitionConfigSchemaSpec, SegmentDefinitionCodec>;

class SegmentDefinitionCodec
{
  public:
    template <typename InnerSpec, typename T>
    static json::expected<T> decode(const JsonVariantConst source, const json::decode_state& state)
    {
        static_assert(std::is_same_v<T, SegmentDefinition>,
                      "SegmentDefinitionConfigCodec only supports SegmentDefinitionConfig");

        auto decoded = json::decoder<InnerSpec, T>::decode(source, state);
        if (!decoded.has_value())
        {
            return decoded;
        }

        const auto validation = validateSegmentDefinitionShape(*decoded);
        if (!validation.has_value())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(validation.error().code, state.context,
                                                                       validation.error().message));
        }

        return decoded;
    }

    template <typename InnerSpec, typename T>
    static json::expected_void encode(const T& value, JsonVariant destination, const json::encode_state& state)
    {
        static_assert(std::is_same_v<T, SegmentDefinition>,
                      "SegmentDefinitionConfigCodec only supports SegmentDefinitionConfig");

        const auto validation = validateSegmentDefinitionShape(value);
        if (!validation.has_value())
        {
            return std::unexpected(json::detail::make_error<InnerSpec>(validation.error().code, state.context,
                                                                       validation.error().message));
        }

        return json::encoder<InnerSpec, T>::encode(value, destination, state);
    }
};

using SegmentConfigDocumentSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"segments", lumalink::json::spec::array_of<SegmentDefinitionConfigSpec>>>;

} // namespace lumalink
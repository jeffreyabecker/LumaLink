#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "modules/frontend_render_stream/firmware/RenderStreamJsonSpecs.h"

namespace
{

template <typename Target, typename Spec> Target deserializeOrFail(const JsonVariantConst source)
{
    const auto decoded = lumalink::json::deserialize<Target, Spec>(source);
    TEST_ASSERT_TRUE(decoded.has_value());
    return *decoded;
}

template <typename Spec, typename Source> JsonDocument serializeOrFail(const Source& value)
{
    JsonDocument document;
    const auto result = lumalink::json::serialize<Spec>(value, document);
    TEST_ASSERT_TRUE(result.has_value());
    return document;
}

JsonDocument roundTripMsgPack(const JsonDocument& document)
{
    const std::size_t size = measureMsgPack(document);
    std::vector<uint8_t> payload(size);
    const std::size_t written = serializeMsgPack(document, payload.data(), payload.size());
    TEST_ASSERT_EQUAL_UINT32(payload.size(), written);

    JsonDocument decoded;
    const DeserializationError error = deserializeMsgPack(decoded, payload.data(), payload.size());
    TEST_ASSERT_TRUE(!error);
    return decoded;
}

static void localSetUp()
{
}

static void localTearDown()
{
}

void test_render_stream_snapshot_specs_round_trip_envelope_and_any_pixels()
{
    JsonDocument pixels;
    JsonArray pixelArray = pixels.to<JsonArray>();
    pixelArray.add(1);
    pixelArray.add(2);
    pixelArray.add(3);

    lumalink::render_stream_json::RenderSnapshotSegment segment;
    segment.segmentKey = "seg-main";
    segment.enabled = true;
    segment.renderMode = "effect";
    segment.nextEligibleFrameIndex = 42;
    segment.outputKeys = {"out-1", "out-2"};
    segment.pixels = pixels.as<JsonVariantConst>();

    lumalink::render_stream_json::RenderSnapshotEnvelope envelope;
    envelope.type = "render.snapshot";
    envelope.sequence = 99;
    envelope.segments.push_back(segment);

    JsonDocument encoded = serializeOrFail<lumalink::render_stream_json::RenderSnapshotEnvelopeSpec>(envelope);
    JsonDocument roundTrip = roundTripMsgPack(encoded);
    const auto decoded =
        deserializeOrFail<lumalink::render_stream_json::RenderSnapshotEnvelope,
                          lumalink::render_stream_json::RenderSnapshotEnvelopeSpec>(roundTrip.as<JsonVariantConst>());

    TEST_ASSERT_EQUAL_STRING("render.snapshot", decoded.type.c_str());
    TEST_ASSERT_EQUAL_UINT64(99, decoded.sequence);
    TEST_ASSERT_EQUAL_UINT32(1, decoded.segments.size());
    TEST_ASSERT_EQUAL_STRING("seg-main", decoded.segments[0].segmentKey.c_str());
    TEST_ASSERT_EQUAL_INT(3, decoded.segments[0].pixels[2] | 0);
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_render_stream_snapshot_specs_round_trip_envelope_and_any_pixels);
    return UNITY_END();
}

} // namespace

int run_test_a3_phase6a_stream_json_specs()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
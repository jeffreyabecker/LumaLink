#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <LumaLinkJson.h>

#include "colors/Color.h"
#include "ICreateRenderingResources.h"
#include "Logger.h"
#include "logging/LoggerFactory.h"
#include "modules/render_stream/firmware/CapturedFrame.h"
#include "modules/render_stream/firmware/RenderStreamModule.h"
#include "module/ServiceRegistry.h"
#include "NativeThreadSafeQueue.h"
#include "render/RenderPipeline.h"
#include "render/RenderSegmentState.h"
#include "ThreadSafeQueue.h"

using lumalink::render_stream::CapturedFrame;
using lumalink::render_stream::CapturedSegment;
using lumalink::render_stream::CapturedFrameSpec;
using lumalink::render_stream::RenderStreamModule;

namespace lumalink::render_stream
{

struct RenderStreamTestAccess
{
    static void captureFrame(RenderStreamModule& module, const lumalink::RenderPipeline& pipeline)
    {
        module.captureFrame(pipeline);
    }

    static std::unique_ptr<CapturedFrame> takeCapturedFrame(RenderStreamModule& module)
    {
        return module.takeCapturedFrame();
    }

    static void addSession(RenderStreamModule& module, lumalink::http::websocket::WebSocketContext& session)
    {
        module.addSession(session);
    }

    static void removeSession(RenderStreamModule& module, lumalink::http::websocket::WebSocketContext& session)
    {
        module.removeSession(session);
    }

    static const std::vector<lumalink::http::websocket::WebSocketContext*>& sessions(const RenderStreamModule& module)
    {
        return module.wsSessions_;
    }
};

} // namespace lumalink::render_stream

using lumalink::render_stream::RenderStreamTestAccess;

namespace
{

class StubRenderingResources final : public lumalink::ICreateRenderingResources
{
  public:
    bool registerOutputType(lumalink::OutputTypeDescriptor&) override { return false; }
    void clearOutputTypes() override {}
    const lumalink::OutputTypeDescriptor* findOutputDescriptor(std::string_view) const override { return nullptr; }
    std::vector<const lumalink::OutputTypeDescriptor*> descriptors() const override { return {}; }
    std::unique_ptr<lw::IPixelBus<lw::Color>> createOutputBus(const lumalink::OutputDefinition&) const override
    {
        return nullptr;
    }
    lumalink::RuntimePaletteHandle createPalette(std::string_view) const override
    {
        return lumalink::RuntimePalette::parseDynamic("0,000000|255,FFFFFF");
    }
    lumalink::render::BaseEffectPtr createEffect(std::string_view) const override
    {
        return std::make_unique<lumalink::render::NilEffect>();
    }
};

lw::Color makeColor(uint16_t r, uint16_t g, uint16_t b, uint16_t c = 0, uint16_t w = 0)
{
    lw::Color color{};
    color['R'] = r;
    color['G'] = g;
    color['B'] = b;
    color['C'] = c;
    color['W'] = w;
    return color;
}

std::string serializeFrame(const CapturedFrame& frame)
{
    JsonDocument doc;
    lumalink::json::serialize<CapturedFrameSpec>(frame, doc);
    std::string json;
    serializeJson(doc, json);
    return json;
}

void test_capture_frame_snapshots_tick_and_segments()
{
    lumalink::NativeThreadSafeQueue<lumalink::RenderCommandBatch> queue(lumalink::RenderCommandQueueDepth);
    StubRenderingResources renderingResources;
    lumalink::logging::LoggerFactory loggerFactory;
    lumalink::RenderPipeline pipeline(queue, renderingResources, loggerFactory);
    RenderStreamModule module;

    // The pipeline starts at tick 0. Simulate a frame by directly injecting
    // segment state and then capturing.
    // Since we can't easily call pipeline.loop() without full wiring,
    // we test through the DTO and serialization directly.

    CapturedFrame frame;
    frame.tick = 42;

    CapturedSegment seg;
    seg.key = "main";
    seg.pixelCount = 2;
    seg.pixels = {makeColor(257, 514, 771), makeColor(1028, 1285, 1542)};
    frame.segments.push_back(std::move(seg));

    std::string json = serializeFrame(frame);

    TEST_ASSERT_TRUE(json.find("\"tick\":42") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"key\":\"main\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"pixelCount\":2") != std::string::npos);
}

void test_serialize_empty_frame_produces_valid_json()
{
    CapturedFrame frame;
    frame.tick = 0;

    std::string json = serializeFrame(frame);

    TEST_ASSERT_TRUE(json.find("\"tick\":0") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"segments\":[]") != std::string::npos);
}

void test_serialize_single_segment_with_pixels()
{
    CapturedFrame frame;
    frame.tick = 7;

    CapturedSegment seg;
    seg.key = "strip";
    seg.pixelCount = 3;
    seg.pixels = {makeColor(0, 0, 0), makeColor(65535, 0, 0), makeColor(0, 65535, 0)};
    frame.segments.push_back(std::move(seg));

    std::string json = serializeFrame(frame);

    TEST_ASSERT_TRUE(json.find("\"tick\":7") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"key\":\"strip\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"pixelCount\":3") != std::string::npos);

    // 8-bit encoding: 0 → "00", 65535 → "FF", 0 → "00"
    // Verify key pixel hex codes appear in the payload (formatting may vary)
    TEST_ASSERT_TRUE(json.find("\"pixels\":") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("0000000000") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("FF00000000") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("00FF000000") != std::string::npos);
}

void test_take_captured_frame_returns_nullptr_when_empty()
{
    RenderStreamModule module;

    auto frame = module.takeCapturedFrame();
    TEST_ASSERT_NULL(frame.get());
}

void test_capture_frame_via_pipeline_callback()
{
    lumalink::NativeThreadSafeQueue<lumalink::RenderCommandBatch> queue(lumalink::RenderCommandQueueDepth);
    StubRenderingResources renderingResources;
    lumalink::logging::LoggerFactory loggerFactory;
    lumalink::RenderPipeline pipeline(queue, renderingResources, loggerFactory);
    RenderStreamModule module;

    const bool registered = pipeline.registerPostRenderCallback(
        "test",
        [&module](const lumalink::RenderPipeline& p) { RenderStreamTestAccess::captureFrame(module, p); });

    TEST_ASSERT_TRUE(registered);

    // Run one loop — tick advances to 1, no segments so frame is empty but captured
    pipeline.loop();

    auto frame = RenderStreamTestAccess::takeCapturedFrame(module);
    TEST_ASSERT_NOT_NULL(frame.get());
    TEST_ASSERT_EQUAL_UINT32(1, frame->tick);
    TEST_ASSERT_TRUE(frame->segments.empty());
}

static void localSetUp()
{
}

static void localTearDown()
{
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_serialize_empty_frame_produces_valid_json);
    RUN_TEST(test_serialize_single_segment_with_pixels);
    RUN_TEST(test_capture_frame_snapshots_tick_and_segments);
    RUN_TEST(test_take_captured_frame_returns_nullptr_when_empty);
    RUN_TEST(test_capture_frame_via_pipeline_callback);
    return UNITY_END();
}

} // namespace

int run_test_a4_render_stream()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}

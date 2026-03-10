#include <unity.h>

#include <memory>
#include <vector>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "output/OutputFactory.h"
#include "output/OutputManager.h"
#include "render/RenderPipeline.h"

using PicoLED::BuiltOutput;
using PicoLED::ConfigurationManager;
using PicoLED::IRenderFrameRenderer;
using PicoLED::OutputBuildResult;
using PicoLED::OutputDescriptor;
using PicoLED::OutputKind;
using PicoLED::OutputManager;
using PicoLED::OutputSurfaceColor;
using PicoLED::RenderPipeline;
using PicoLED::Test::HostFsFixture;

namespace
{

class FakePixelBus : public lw::IPixelBus<OutputSurfaceColor>
{
  public:
    explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    void begin() override {}

    void show() override { ++showCount_; }

    [[nodiscard]] bool isReadyToUpdate() const override { return ready_; }

    lw::PixelView<OutputSurfaceColor>& pixels() override { return view_; }

    const lw::PixelView<OutputSurfaceColor>& pixels() const override { return view_; }

    void setReady(const bool ready) { ready_ = ready; }

    [[nodiscard]] uint32_t showCount() const { return showCount_; }

  private:
    [[nodiscard]] lw::PixelView<OutputSurfaceColor>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<lw::PixelView<OutputSurfaceColor>::ChunkType> makeChunkSpan()
    {
        return {chunks_.data(), chunks_.size()};
    }

    std::vector<OutputSurfaceColor> pixels_;
    std::vector<lw::PixelView<OutputSurfaceColor>::ChunkType> chunks_;
    lw::PixelView<OutputSurfaceColor> view_;
    bool ready_ = true;
    uint32_t showCount_ = 0;
};

class CountingRenderer : public IRenderFrameRenderer
{
  public:
    [[nodiscard]] uint32_t frameIntervalMs() const override { return 10; }

    void renderFrame(OutputManager& outputManager, const uint32_t frameNumber) override
    {
        ++renderCount;
        lastFrameNumber = frameNumber;

        auto pixels = outputManager.pixelsForOutputRange("main", 0, 1);
        TEST_ASSERT_TRUE(pixels.has_value());
        (*pixels)[0] = OutputSurfaceColor{static_cast<uint16_t>(frameNumber + 1U), 0, 0, 0, 0};
    }

    uint32_t renderCount = 0;
    uint32_t lastFrameNumber = 0;
};

OutputDescriptor makeDescriptor(const char* key, const uint32_t length)
{
    OutputDescriptor descriptor;
    descriptor.kind = OutputKind::Strip;
    descriptor.key = key;
    descriptor.length = length;
    descriptor.enabled = true;
    return descriptor;
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_render_pipeline_renders_on_fixed_frame_cadence()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(3);
    FakePixelBus* busPtr = bus.get();
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 3), std::move(bus)));
    TEST_ASSERT_TRUE(outputManager.adoptBuildResult(std::move(buildResult)));

    RenderPipeline pipeline(outputManager);
    CountingRenderer renderer;
    pipeline.setRenderer(&renderer);
    TEST_ASSERT_TRUE(pipeline.begin());

    TEST_ASSERT_TRUE(pipeline.loop(0));
    TEST_ASSERT_FALSE(pipeline.loop(5));
    TEST_ASSERT_TRUE(pipeline.loop(10));
    TEST_ASSERT_FALSE(pipeline.loop(15));
    TEST_ASSERT_TRUE(pipeline.loop(20));

    const PicoLED::RenderPipelineTelemetry telemetry = pipeline.telemetry();
    TEST_ASSERT_EQUAL_UINT32(3, renderer.renderCount);
    TEST_ASSERT_EQUAL_UINT32(2, renderer.lastFrameNumber);
    TEST_ASSERT_EQUAL_UINT32(3, busPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(3, telemetry.renderedFramesTotal);
    TEST_ASSERT_EQUAL_UINT32(30, telemetry.nextFrameDueAtMs);
}

void test_render_pipeline_keeps_rendering_when_output_is_busy()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(2);
    FakePixelBus* busPtr = bus.get();
    busPtr->setReady(false);

    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 2), std::move(bus)));
    TEST_ASSERT_TRUE(outputManager.adoptBuildResult(std::move(buildResult)));

    RenderPipeline pipeline(outputManager);
    CountingRenderer renderer;
    pipeline.setRenderer(&renderer);
    TEST_ASSERT_TRUE(pipeline.begin());

    TEST_ASSERT_TRUE(pipeline.loop(0));
    TEST_ASSERT_TRUE(pipeline.loop(10));

    const PicoLED::OutputTelemetrySnapshot outputTelemetry = outputManager.telemetry();
    TEST_ASSERT_EQUAL_UINT32(2, renderer.renderCount);
    TEST_ASSERT_EQUAL_UINT32(0, busPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(2, outputTelemetry.showSkippedBusyTotal);
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_render_pipeline_renders_on_fixed_frame_cadence);
    RUN_TEST(test_render_pipeline_keeps_rendering_when_output_is_busy);
    return UNITY_END();
}
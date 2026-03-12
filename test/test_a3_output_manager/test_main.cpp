#include <unity.h>

#include <filesystem>
#include <memory>
#include <fstream>
#include <vector>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "output/OutputFactory.h"
#include "output/OutputManager.h"
#include "OutputManagerTestAccess.h"

using PicoLED::BuiltOutput;
using PicoLED::ConfigurationManager;
using PicoLED::OutputBuildResult;
using PicoLED::OutputDescriptor;
using PicoLED::OutputKind;
using PicoLED::OutputManager;
using PicoLED::Test::HostFsFixture;

namespace
{

class FakePixelBus : public lw::IPixelBus<PicoLED::Color>
{
  public:
    explicit FakePixelBus(const uint32_t length) : pixels_(length), chunks_{makeChunk()}, view_(makeChunkSpan()) {}

    void begin() override { began_ = true; }

    void show() override { ++showCount_; }

    [[nodiscard]] bool isReadyToUpdate() const override { return ready_; }

    lw::PixelView<PicoLED::Color>& pixels() override { return view_; }

    const lw::PixelView<PicoLED::Color>& pixels() const override { return view_; }

    void setReady(const bool ready) { ready_ = ready; }

    [[nodiscard]] uint32_t showCount() const { return showCount_; }

    [[nodiscard]] bool began() const { return began_; }

  private:
    [[nodiscard]] lw::PixelView<PicoLED::Color>::ChunkType makeChunk() { return {pixels_.data(), pixels_.size()}; }

    [[nodiscard]] std::span<lw::PixelView<PicoLED::Color>::ChunkType> makeChunkSpan()
    {
        return {chunks_.data(), chunks_.size()};
    }

    std::vector<PicoLED::Color> pixels_;
    std::vector<lw::PixelView<PicoLED::Color>::ChunkType> chunks_;
    lw::PixelView<PicoLED::Color> view_;
    bool began_ = false;
    bool ready_ = true;
    uint32_t showCount_ = 0;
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

void test_output_manager_show_skips_busy_outputs_without_blocking_ready_outputs()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto readyBus = std::make_unique<FakePixelBus>(8);
    auto busyBus = std::make_unique<FakePixelBus>(4);
    FakePixelBus* readyBusPtr = readyBus.get();
    FakePixelBus* busyBusPtr = busyBus.get();
    busyBusPtr->setReady(false);

    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("ready", 8), std::move(readyBus)));
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("busy", 4), std::move(busyBus)));

    TEST_ASSERT_TRUE(PicoLED::OutputManagerTestAccess::adoptOutputsBuildResult(outputManager, std::move(buildResult)));
    TEST_ASSERT_TRUE(outputManager.show());
    TEST_ASSERT_EQUAL_UINT32(1, readyBusPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(0, busyBusPtr->showCount());
    TEST_ASSERT_TRUE(outputManager.isAnyOutputBusy());

    const PicoLED::OutputTelemetrySnapshot telemetry = outputManager.telemetry();
    TEST_ASSERT_EQUAL_UINT32(2, telemetry.outputsTotal);
    TEST_ASSERT_EQUAL_UINT32(2, telemetry.outputsAddressableTotal);
    TEST_ASSERT_EQUAL_UINT32(1, telemetry.showCallsTotal);
    TEST_ASSERT_EQUAL_UINT32(1, telemetry.showSkippedBusyTotal);
}

void test_output_manager_emits_busy_warning_after_skip_budget_is_exceeded()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto busyBus = std::make_unique<FakePixelBus>(6);
    FakePixelBus* busyBusPtr = busyBus.get();
    busyBusPtr->setReady(false);

    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("busy", 6), std::move(busyBus)));
    TEST_ASSERT_TRUE(PicoLED::OutputManagerTestAccess::adoptOutputsBuildResult(outputManager, std::move(buildResult)));

    for (uint32_t index = 0; index <= PicoLED::OutputBusySkipBudget; ++index)
    {
        TEST_ASSERT_TRUE(outputManager.show());
    }

    const PicoLED::OutputTelemetrySnapshot telemetry = outputManager.telemetry();
    TEST_ASSERT_EQUAL_UINT32(0, busyBusPtr->showCount());
    TEST_ASSERT_EQUAL_UINT32(PicoLED::OutputBusySkipBudget + 1U, telemetry.showSkippedBusyTotal);
    TEST_ASSERT_EQUAL_UINT32(1, telemetry.busyWarningTotal);
}

void test_output_manager_counts_mapping_misses_for_missing_segments()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto bus = std::make_unique<FakePixelBus>(5);
    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 5), std::move(bus)));
    TEST_ASSERT_TRUE(PicoLED::OutputManagerTestAccess::adoptOutputsBuildResult(outputManager, std::move(buildResult)));

    TEST_ASSERT_EQUAL_UINT32(1, outputManager.segmentKeys().size());
    TEST_ASSERT_EQUAL_STRING("main", std::string(outputManager.segmentKeys()[0]).c_str());

    std::optional<lw::PixelView<PicoLED::Color>> mainPixels = outputManager.pixelsForSegment("main");
    TEST_ASSERT_TRUE(mainPixels.has_value());
    TEST_ASSERT_EQUAL_UINT32(5, static_cast<uint32_t>(mainPixels->size()));

    std::optional<lw::PixelView<PicoLED::Color>> missingPixels = outputManager.pixelsForSegment("missing");
    TEST_ASSERT_FALSE(missingPixels.has_value());

    const PicoLED::OutputTelemetrySnapshot telemetry = outputManager.telemetry();
    TEST_ASSERT_EQUAL_UINT32(1, telemetry.mappingMissTotal);
}

void test_output_manager_loads_segment_mapping_from_configuration()
{
    HostFsFixture fixture;
    std::filesystem::create_directories(fixture.rootPath() / "config");
    std::ofstream segmentsFile(fixture.rootPath() / "config" / "segments.json", std::ios::binary | std::ios::trunc);
    segmentsFile << R"({
    "segments": [
        {
            "title": "Combined",
            "key": "combo",
            "runs": [
                {
                    "outputKey": "main",
                    "physicalStart": 1,
                    "physicalLength": 2
                },
                {
                    "outputKey": "aux",
                    "physicalStart": 0,
                    "physicalLength": 2
                }
            ]
        }
    ]
})";
    segmentsFile.close();

    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    OutputManager outputManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(outputManager.begin());

    auto mainBus = std::make_unique<FakePixelBus>(5);
    auto auxBus = std::make_unique<FakePixelBus>(3);

    OutputBuildResult buildResult;
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("main", 5), std::move(mainBus)));
    buildResult.outputs.push_back(BuiltOutput::fromBus(makeDescriptor("aux", 3), std::move(auxBus)));

    TEST_ASSERT_TRUE(PicoLED::OutputManagerTestAccess::adoptOutputsBuildResult(outputManager, std::move(buildResult)));
    TEST_ASSERT_EQUAL_UINT32(1, outputManager.segmentKeys().size());
    TEST_ASSERT_EQUAL_STRING("combo", std::string(outputManager.segmentKeys()[0]).c_str());

    std::optional<lw::PixelView<PicoLED::Color>> pixels = outputManager.pixelsForSegment("combo");
    TEST_ASSERT_TRUE(pixels.has_value());
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(pixels->size()));
}

int main(int, char**)
{
    UNITY_BEGIN();
    RUN_TEST(test_output_manager_show_skips_busy_outputs_without_blocking_ready_outputs);
    RUN_TEST(test_output_manager_emits_busy_warning_after_skip_budget_is_exceeded);
    RUN_TEST(test_output_manager_counts_mapping_misses_for_missing_segments);
    RUN_TEST(test_output_manager_loads_segment_mapping_from_configuration);
    return UNITY_END();
}
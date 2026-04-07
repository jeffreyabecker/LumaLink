#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <memory>
#include <string>

#include "LumaLinkBuild.h"
#include "App.h"
#include "HostFsFixture.h"
#include "modules/http/firmware/HttpOpenApiAccessorImpl.h"
#include "modules/http/firmware/HttpRenderingMutationController.h"
#include "modules/http/firmware/HttpRenderingReadController.h"
#include "modules/http/firmware/HttpRenderingServices.h"
#include "modules/http/firmware/HttpSceneController.h"
#include "observability/Logger.h"
#include "platform/native/NativeTaskRuntime.h"
#include "test/support/include/OutputTestBuilders.h"

using lumalink::App;
using lumalink::AppDependencies;
using lumalink::HttpOpenApiAccessorImpl;
using lumalink::HttpRenderingMutationController;
using lumalink::HttpRenderingReadController;
using lumalink::HttpSceneController;
using lumalink::Logger;
using lumalink::NativeTaskRuntime;
using lumalink::SceneAbstractParameterDescriptor;
using lumalink::SceneDefinitionRecord;
using lumalink::SceneExpressionValue;
using lumalink::SceneReferenceValue;
using lumalink::SceneScalarValue;
using lumalink::SceneStageParameter;
using lumalink::SceneStageRecord;
using lumalink::SegmentDefinitionConfig;
using lumalink::SegmentRunConfig;
using lumalink::test::HostFsFixture;
using lumalink::test::StripOutputOptions;

namespace
{

struct HttpResponse
{
    int statusCode = 0;
    std::string body;
};

class HttpRenderingTestFixture
{
  public:
    HttpRenderingTestFixture()
        : logger_(),
          app_(AppDependencies{logger_, hostFs_.filesystem(), hostFs_.configRoot().c_str(), &taskRuntime_, nullptr, 0}),
          readService_(nullptr), mutationService_(nullptr), readController_(nullptr), mutationController_(nullptr),
          sceneController_(nullptr)
    {
        logger_.setSink(lumalink::nilLogSink);
    }

    void setUp()
    {
        TEST_ASSERT_TRUE(hostFs_.filesystem().mkdir(hostFs_.configRoot()));
        app_.setUp();
        seedRenderingTopology();
        readService_ =
            std::make_unique<lumalink::httpRenderingReadService>(app_.renderingManager(), app_.outputFactory());
        mutationService_ = std::make_unique<lumalink::httpRenderingMutationService>(app_.renderingManager());
        readController_ = std::make_unique<HttpRenderingReadController>(*readService_);
        mutationController_ = std::make_unique<HttpRenderingMutationController>(*mutationService_);
        sceneController_ = std::make_unique<HttpSceneController>(app_.scenes(), app_.sceneApplicationService());
    }

    void tearDown()
    {
        sceneController_.reset();
        mutationController_.reset();
        readController_.reset();
        mutationService_.reset();
        readService_.reset();
    }

    [[nodiscard]] HttpRenderingReadController& readController() const
    {
        TEST_ASSERT_NOT_NULL(readController_.get());
        return *readController_;
    }

    [[nodiscard]] HttpRenderingMutationController& mutationController() const
    {
        TEST_ASSERT_NOT_NULL(mutationController_.get());
        return *mutationController_;
    }

    [[nodiscard]] HttpSceneController& sceneController() const
    {
        TEST_ASSERT_NOT_NULL(sceneController_.get());
        return *sceneController_;
    }

    [[nodiscard]] App& app() { return app_; }

    [[nodiscard]] SceneDefinitionRecord makeScene(const std::string_view id) const
    {
        SceneDefinitionRecord record;
        record.id = std::string(id);
        record.displayName = "Temporal Rainbow Breath";
        record.description = "Demo";
        record.tags = {"ambient"};
        record.version = 1;

        SceneAbstractParameterDescriptor speed;
        speed.id = "speed";
        speed.displayName = "Speed";
        speed.type = lumalink::SceneAbstractParameterType::Slider;
        speed.minValue = 1;
        speed.maxValue = 10;
        speed.defaultValue = 5;
        record.abstractParameters.push_back(std::move(speed));

        SceneAbstractParameterDescriptor waveform;
        waveform.id = "waveform";
        waveform.displayName = "Waveform";
        waveform.type = lumalink::SceneAbstractParameterType::Lookup;
        waveform.builtInType = std::string("waveform");
        waveform.defaultChoice = 0U;
        record.abstractParameters.push_back(std::move(waveform));

        SceneStageRecord stage0;
        stage0.stageIndex = 0;
        stage0.effectId = "colorloop";
        stage0.parameters.push_back(SceneStageParameter{"scale_palette", SceneScalarValue{false}});
        stage0.parameters.push_back(SceneStageParameter{"phase_rate", SceneExpressionValue{"speed * -3800 + 42000"}});
        record.stages.push_back(std::move(stage0));

        SceneStageRecord stage1;
        stage1.stageIndex = 1;
        stage1.effectId = "intensity_in_time";
        stage1.parameters.push_back(SceneStageParameter{"waveform", SceneReferenceValue{"waveform"}});
        stage1.parameters.push_back(SceneStageParameter{"cycle_rate", SceneExpressionValue{"6000 / ms_per_tick"}});
        record.stages.push_back(std::move(stage1));

        return record;
    }

  private:
    void seedRenderingTopology()
    {
        TEST_ASSERT_TRUE(app_.renderingManager().addOutput(lumalink::test::makeStripOutputDefinition(StripOutputOptions{
            .key = "main",
            .type = "debug-only",
            .length = 8,
            .pin = 2,
            .colorOrder = "GRB",
            .protocolColorModel = "rgb",
            .frequencyKHz = 800,
        })));

        SegmentDefinitionConfig definition;
        definition.key = "main";
        definition.title = "Main";
        definition.curated = true;
        definition.runs.push_back(SegmentRunConfig{
            .outputKey = "main",
            .physicalStart = 0,
            .physicalLength = 8,
        });
        TEST_ASSERT_TRUE(app_.renderingManager().addSegmentDefinition(std::move(definition)));
    }

    Logger logger_;
    HostFsFixture hostFs_;
    NativeTaskRuntime taskRuntime_{};
    App app_;
    std::unique_ptr<lumalink::httpRenderingReadService> readService_;
    std::unique_ptr<lumalink::httpRenderingMutationService> mutationService_;
    std::unique_ptr<HttpRenderingReadController> readController_;
    std::unique_ptr<HttpRenderingMutationController> mutationController_;
    std::unique_ptr<HttpSceneController> sceneController_;
};

std::unique_ptr<HttpRenderingTestFixture> ActiveFixture;

HttpResponse captureResponse(lumalink::http::handlers::HandlerResult result)
{
    TEST_ASSERT_TRUE(result.isResponse());
    TEST_ASSERT_NOT_NULL(result.get());

    HttpResponse response;
    response.statusCode = static_cast<int>(result.get()->status());

    std::unique_ptr<lumalink::platform::buffers::IByteSource> body = result.get()->getBody();
    if (body != nullptr)
    {
        response.body = lumalink::platform::buffers::ReadAsStdString(*body);
    }

    return response;
}

JsonObjectConst parseResponseRoot(const HttpResponse& response, JsonDocument& storage)
{
    const DeserializationError error = deserializeJson(storage, response.body);
    TEST_ASSERT_FALSE(error);
    return storage.as<JsonObjectConst>();
}

JsonObjectConst parseDocumentRoot(const std::string& document, JsonDocument& storage)
{
    const DeserializationError error = deserializeJson(storage, document);
    TEST_ASSERT_FALSE(error);
    return storage.as<JsonObjectConst>();
}

void assertPathMethodRegistered(JsonObjectConst paths, const char* path, const char* method)
{
    TEST_ASSERT_TRUE(paths[path].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(paths[path][method].is<JsonObjectConst>());
}

static void localSetUp()
{
    ActiveFixture = std::make_unique<HttpRenderingTestFixture>();
    ActiveFixture->setUp();
}

static void localTearDown()
{
    if (ActiveFixture != nullptr)
    {
        ActiveFixture->tearDown();
        ActiveFixture.reset();
    }
}

void test_http_rendering_segment_state_routes_use_staged_projection_and_discard_semantics()
{
    JsonDocument renderModeBody;
    renderModeBody["renderMode"] = "off";

    const HttpResponse updateResponse =
        captureResponse(ActiveFixture->mutationController().updateSegmentRenderMode("main", std::move(renderModeBody)));
    TEST_ASSERT_EQUAL_INT(200, updateResponse.statusCode);

    JsonDocument updateJson;
    JsonObjectConst updateRoot = parseResponseRoot(updateResponse, updateJson);
    TEST_ASSERT_EQUAL_STRING("updated", updateRoot["outcome"] | "");

    const HttpResponse getResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, getResponse.statusCode);

    JsonDocument getJson;
    JsonObjectConst getRoot = parseResponseRoot(getResponse, getJson);
    TEST_ASSERT_EQUAL_STRING("main", getRoot["segment"]["segmentKey"] | "");
    TEST_ASSERT_EQUAL_STRING("off", getRoot["segment"]["renderMode"] | "");

    const HttpResponse discardResponse = captureResponse(ActiveFixture->mutationController().discardDraft());
    TEST_ASSERT_EQUAL_INT(200, discardResponse.statusCode);

    JsonDocument discardJson;
    JsonObjectConst discardRoot = parseResponseRoot(discardResponse, discardJson);
    TEST_ASSERT_EQUAL_STRING("discarded", discardRoot["outcome"] | "");

    const HttpResponse discardAgainResponse = captureResponse(ActiveFixture->mutationController().discardDraft());
    TEST_ASSERT_EQUAL_INT(200, discardAgainResponse.statusCode);

    JsonDocument discardAgainJson;
    JsonObjectConst discardAgainRoot = parseResponseRoot(discardAgainResponse, discardAgainJson);
    TEST_ASSERT_EQUAL_STRING("noChange", discardAgainRoot["outcome"] | "");

    const HttpResponse restoredResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, restoredResponse.statusCode);

    JsonDocument restoredJson;
    JsonObjectConst restoredRoot = parseResponseRoot(restoredResponse, restoredJson);
    TEST_ASSERT_EQUAL_STRING("effect", restoredRoot["segment"]["renderMode"] | "");
}

void test_http_rendering_segment_enabled_creates_state_for_curated_definition()
{
    JsonDocument segmentBody;
    JsonObject segment = segmentBody["segment"].to<JsonObject>();
    segment["segmentKey"] = "accent";
    segment["title"] = "Accent";
    segment["curated"] = true;
    JsonArray runs = segment["runs"].to<JsonArray>();
    JsonObject run = runs.add<JsonObject>();
    run["outputKey"] = "main";
    run["pixelStart"] = 0;
    run["pixelLength"] = 4;

    TEST_ASSERT_EQUAL_INT(
        200, captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(segmentBody)))
                 .statusCode);

    JsonDocument enabledBody;
    enabledBody["enabled"] = true;

    const HttpResponse enabledResponse =
        captureResponse(ActiveFixture->mutationController().updateSegmentEnabled("accent", std::move(enabledBody)));
    TEST_ASSERT_EQUAL_INT(200, enabledResponse.statusCode);

    JsonDocument enabledJson;
    JsonObjectConst enabledRoot = parseResponseRoot(enabledResponse, enabledJson);
    TEST_ASSERT_EQUAL_STRING("created", enabledRoot["outcome"] | "");

    const HttpResponse getSegmentResponse = captureResponse(ActiveFixture->readController().getSegmentState("accent"));
    TEST_ASSERT_EQUAL_INT(200, getSegmentResponse.statusCode);

    JsonDocument getSegmentJson;
    JsonObjectConst getSegmentRoot = parseResponseRoot(getSegmentResponse, getSegmentJson);
    TEST_ASSERT_TRUE(getSegmentRoot["segment"]["enabled"] | false);
}

void test_http_rendering_segment_state_delete_is_idempotent_for_known_topology_keys()
{
    const HttpResponse deleteResponse = captureResponse(ActiveFixture->mutationController().deleteSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, deleteResponse.statusCode);

    JsonDocument deleteJson;
    JsonObjectConst deleteRoot = parseResponseRoot(deleteResponse, deleteJson);
    TEST_ASSERT_EQUAL_STRING("deleted", deleteRoot["outcome"] | "");

    const HttpResponse missingKnownResponse =
        captureResponse(ActiveFixture->mutationController().deleteSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, missingKnownResponse.statusCode);

    JsonDocument missingKnownJson;
    JsonObjectConst missingKnownRoot = parseResponseRoot(missingKnownResponse, missingKnownJson);
    TEST_ASSERT_EQUAL_STRING("noChange", missingKnownRoot["outcome"] | "");

    const HttpResponse unknownKeyResponse =
        captureResponse(ActiveFixture->mutationController().deleteSegmentState("unknown"));
    TEST_ASSERT_EQUAL_INT(404, unknownKeyResponse.statusCode);
}

void test_http_rendering_apply_delete_and_render_mode_routes_preserve_committed_state()
{
    TEST_ASSERT_EQUAL_INT(200,
                          captureResponse(ActiveFixture->mutationController().upsertSegmentState("main")).statusCode);

    JsonDocument renderModeBody;
    renderModeBody["renderMode"] = "off";

    const HttpResponse renderModeResponse =
        captureResponse(ActiveFixture->mutationController().updateSegmentRenderMode("main", std::move(renderModeBody)));
    TEST_ASSERT_EQUAL_INT(200, renderModeResponse.statusCode);

    JsonDocument renderModeJson;
    JsonObjectConst renderModeRoot = parseResponseRoot(renderModeResponse, renderModeJson);
    TEST_ASSERT_EQUAL_STRING("updated", renderModeRoot["outcome"] | "");

    const HttpResponse applyResponse = captureResponse(ActiveFixture->mutationController().applyDraft());
    TEST_ASSERT_EQUAL_INT(200, applyResponse.statusCode);

    JsonDocument applyJson;
    JsonObjectConst applyRoot = parseResponseRoot(applyResponse, applyJson);
    TEST_ASSERT_EQUAL_STRING("applied", applyRoot["outcome"] | "");

    const HttpResponse postApplyResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, postApplyResponse.statusCode);

    JsonDocument postApplyJson;
    JsonObjectConst postApplyRoot = parseResponseRoot(postApplyResponse, postApplyJson);
    TEST_ASSERT_EQUAL_STRING("off", postApplyRoot["segment"]["renderMode"] | "");

    const HttpResponse deleteResponse = captureResponse(ActiveFixture->mutationController().deleteSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, deleteResponse.statusCode);

    JsonDocument deleteJson;
    JsonObjectConst deleteRoot = parseResponseRoot(deleteResponse, deleteJson);
    TEST_ASSERT_EQUAL_STRING("deleted", deleteRoot["outcome"] | "");

    const HttpResponse stagedMissingResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(404, stagedMissingResponse.statusCode);

    const HttpResponse discardResponse = captureResponse(ActiveFixture->mutationController().discardDraft());
    TEST_ASSERT_EQUAL_INT(200, discardResponse.statusCode);

    JsonDocument discardJson;
    JsonObjectConst discardRoot = parseResponseRoot(discardResponse, discardJson);
    TEST_ASSERT_EQUAL_STRING("discarded", discardRoot["outcome"] | "");

    const HttpResponse restoredResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, restoredResponse.statusCode);

    JsonDocument restoredJson;
    JsonObjectConst restoredRoot = parseResponseRoot(restoredResponse, restoredJson);
    TEST_ASSERT_EQUAL_STRING("off", restoredRoot["segment"]["renderMode"] | "");

    const HttpResponse noDraftDiscardResponse = captureResponse(ActiveFixture->mutationController().discardDraft());
    TEST_ASSERT_EQUAL_INT(200, noDraftDiscardResponse.statusCode);

    JsonDocument noDraftDiscardJson;
    JsonObjectConst noDraftDiscardRoot = parseResponseRoot(noDraftDiscardResponse, noDraftDiscardJson);
    TEST_ASSERT_EQUAL_STRING("noChange", noDraftDiscardRoot["outcome"] | "");
}

void test_http_rendering_output_title_round_trips_and_seeds_auto_segment_title()
{
    JsonDocument body;
    JsonObject output = body["output"].to<JsonObject>();
    output["outputKey"] = "accent";
    output["title"] = "Accent Strip";
    output["type"] = "debug-only";
    output["length"] = 6;
    output["config"].to<JsonObject>()["en"] = true;

    const HttpResponse addResponse = captureResponse(ActiveFixture->mutationController().upsertOutput(std::move(body)));
    TEST_ASSERT_EQUAL_INT(200, addResponse.statusCode);

    const HttpResponse getOutputResponse = captureResponse(ActiveFixture->readController().getOutput("accent"));
    TEST_ASSERT_EQUAL_INT(200, getOutputResponse.statusCode);

    JsonDocument outputJson;
    JsonObjectConst outputRoot = parseResponseRoot(getOutputResponse, outputJson);
    TEST_ASSERT_EQUAL_STRING("accent", outputRoot["output"]["outputKey"] | "");
    TEST_ASSERT_EQUAL_STRING("Accent Strip", outputRoot["output"]["title"] | "");

    const HttpResponse getSegmentResponse =
        captureResponse(ActiveFixture->readController().getSegmentDefinition("accent"));
    TEST_ASSERT_EQUAL_INT(200, getSegmentResponse.statusCode);

    JsonDocument segmentJson;
    JsonObjectConst segmentRoot = parseResponseRoot(getSegmentResponse, segmentJson);
    TEST_ASSERT_EQUAL_STRING("accent", segmentRoot["segment"]["segmentKey"] | "");
    TEST_ASSERT_EQUAL_STRING("Accent Strip", segmentRoot["segment"]["title"] | "");
    TEST_ASSERT_TRUE(segmentRoot["segment"]["curated"] | false);
}

void test_http_rendering_segment_definition_round_trips_curated_and_overview_visibility()
{
    JsonDocument body;
    JsonObject segment = body["segment"].to<JsonObject>();
    segment["segmentKey"] = "accent";
    segment["title"] = "Accent";
    segment["curated"] = false;
    JsonArray runs = segment["runs"].to<JsonArray>();
    JsonObject run = runs.add<JsonObject>();
    run["outputKey"] = "main";
    run["pixelStart"] = 0;
    run["pixelLength"] = 4;

    const HttpResponse addResponse =
        captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(body)));
    TEST_ASSERT_EQUAL_INT(200, addResponse.statusCode);

    TEST_ASSERT_EQUAL_INT(200,
                          captureResponse(ActiveFixture->mutationController().upsertSegmentState("accent")).statusCode);

    const HttpResponse getSegmentResponse =
        captureResponse(ActiveFixture->readController().getSegmentDefinition("accent"));
    TEST_ASSERT_EQUAL_INT(200, getSegmentResponse.statusCode);

    JsonDocument getSegmentJson;
    JsonObjectConst getSegmentRoot = parseResponseRoot(getSegmentResponse, getSegmentJson);
    TEST_ASSERT_FALSE(getSegmentRoot["segment"]["curated"] | true);

    const HttpResponse overviewResponse = captureResponse(ActiveFixture->readController().getSegmentsOverview());
    TEST_ASSERT_EQUAL_INT(200, overviewResponse.statusCode);

    JsonDocument overviewJson;
    JsonObjectConst overviewRoot = parseResponseRoot(overviewResponse, overviewJson);
    JsonArrayConst segments = overviewRoot["segments"].as<JsonArrayConst>();

    bool foundAccent = false;
    for (JsonObjectConst item : segments)
    {
        if (std::string_view(item["segment"]["segmentKey"] | "") != "accent")
        {
            continue;
        }

        foundAccent = true;
        TEST_ASSERT_FALSE(item["active"] | true);
        TEST_ASSERT_TRUE(item["activeState"].is<JsonObjectConst>());
        TEST_ASSERT_FALSE(item["segment"]["curated"] | true);
    }

    TEST_ASSERT_TRUE(foundAccent);
}

void test_http_rendering_segment_definition_mutation_discards_stale_render_draft()
{
    JsonDocument renderModeBody;
    renderModeBody["renderMode"] = "off";

    const HttpResponse stagedResponse =
        captureResponse(ActiveFixture->mutationController().updateSegmentRenderMode("main", std::move(renderModeBody)));
    TEST_ASSERT_EQUAL_INT(200, stagedResponse.statusCode);

    JsonDocument body;
    JsonObject segment = body["segment"].to<JsonObject>();
    segment["segmentKey"] = "accent";
    segment["title"] = "Accent";
    JsonArray runs = segment["runs"].to<JsonArray>();
    JsonObject run = runs.add<JsonObject>();
    run["outputKey"] = "main";
    run["pixelStart"] = 0;
    run["pixelLength"] = 4;

    const HttpResponse addResponse =
        captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(body)));
    TEST_ASSERT_EQUAL_INT(200, addResponse.statusCode);

    JsonDocument addJson;
    JsonObjectConst addRoot = parseResponseRoot(addResponse, addJson);
    TEST_ASSERT_EQUAL_STRING("created", addRoot["outcome"] | "");

    const HttpResponse getMainResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, getMainResponse.statusCode);

    JsonDocument getMainJson;
    JsonObjectConst getMainRoot = parseResponseRoot(getMainResponse, getMainJson);
    TEST_ASSERT_EQUAL_STRING("effect", getMainRoot["segment"]["renderMode"] | "");

    const HttpResponse getAccentResponse =
        captureResponse(ActiveFixture->readController().getSegmentDefinition("accent"));
    TEST_ASSERT_EQUAL_INT(200, getAccentResponse.statusCode);
}

void test_http_rendering_output_topology_mutations_discard_stale_render_draft()
{
    JsonDocument renderModeBody;
    renderModeBody["renderMode"] = "off";

    TEST_ASSERT_EQUAL_INT(200, captureResponse(ActiveFixture->mutationController().updateSegmentRenderMode(
                                                   "main", std::move(renderModeBody)))
                                   .statusCode);

    JsonDocument addOutputBody;
    JsonObject output = addOutputBody["output"].to<JsonObject>();
    output["outputKey"] = "accent";
    output["title"] = "Accent Strip";
    output["type"] = "debug-only";
    output["length"] = 6;
    output["config"].to<JsonObject>()["en"] = true;

    const HttpResponse addResponse =
        captureResponse(ActiveFixture->mutationController().upsertOutput(std::move(addOutputBody)));
    TEST_ASSERT_EQUAL_INT(200, addResponse.statusCode);

    JsonDocument addJson;
    JsonObjectConst addRoot = parseResponseRoot(addResponse, addJson);
    TEST_ASSERT_EQUAL_STRING("created", addRoot["outcome"] | "");

    const HttpResponse getMainResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, getMainResponse.statusCode);

    JsonDocument getMainJson;
    JsonObjectConst getMainRoot = parseResponseRoot(getMainResponse, getMainJson);
    TEST_ASSERT_EQUAL_STRING("effect", getMainRoot["segment"]["renderMode"] | "");

    JsonDocument secondRenderModeBody;
    secondRenderModeBody["renderMode"] = "off";
    TEST_ASSERT_EQUAL_INT(200, captureResponse(ActiveFixture->mutationController().updateSegmentRenderMode(
                                                   "main", std::move(secondRenderModeBody)))
                                   .statusCode);

    const HttpResponse removeResponse = captureResponse(ActiveFixture->mutationController().deleteOutput("accent"));
    TEST_ASSERT_EQUAL_INT(200, removeResponse.statusCode);

    JsonDocument removeJson;
    JsonObjectConst removeRoot = parseResponseRoot(removeResponse, removeJson);
    TEST_ASSERT_EQUAL_STRING("deleted", removeRoot["outcome"] | "");

    const HttpResponse missingOutputResponse = captureResponse(ActiveFixture->readController().getOutput("accent"));
    TEST_ASSERT_EQUAL_INT(404, missingOutputResponse.statusCode);

    const HttpResponse stillCommittedResponse =
        captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, stillCommittedResponse.statusCode);

    JsonDocument stillCommittedJson;
    JsonObjectConst stillCommittedRoot = parseResponseRoot(stillCommittedResponse, stillCommittedJson);
    TEST_ASSERT_EQUAL_STRING("effect", stillCommittedRoot["segment"]["renderMode"] | "");
}

void test_http_rendering_segment_definition_topology_mutations_discard_stale_render_draft()
{
    JsonDocument renderModeBody;
    renderModeBody["renderMode"] = "off";

    TEST_ASSERT_EQUAL_INT(200, captureResponse(ActiveFixture->mutationController().updateSegmentRenderMode(
                                                   "main", std::move(renderModeBody)))
                                   .statusCode);

    JsonDocument addBody;
    JsonObject addSegment = addBody["segment"].to<JsonObject>();
    addSegment["segmentKey"] = "accent";
    addSegment["title"] = "Accent";
    addSegment["curated"] = false;
    JsonArray addRuns = addSegment["runs"].to<JsonArray>();
    JsonObject addRun = addRuns.add<JsonObject>();
    addRun["outputKey"] = "main";
    addRun["pixelStart"] = 0;
    addRun["pixelLength"] = 4;

    const HttpResponse addResponse =
        captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(addBody)));
    TEST_ASSERT_EQUAL_INT(200, addResponse.statusCode);

    JsonDocument addJson;
    JsonObjectConst addRoot = parseResponseRoot(addResponse, addJson);
    TEST_ASSERT_EQUAL_STRING("created", addRoot["outcome"] | "");

    const HttpResponse committedStateResponse =
        captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, committedStateResponse.statusCode);

    JsonDocument committedStateJson;
    JsonObjectConst committedStateRoot = parseResponseRoot(committedStateResponse, committedStateJson);
    TEST_ASSERT_EQUAL_STRING("effect", committedStateRoot["segment"]["renderMode"] | "");

    JsonDocument stagedUpdateBody;
    stagedUpdateBody["renderMode"] = "off";
    TEST_ASSERT_EQUAL_INT(200, captureResponse(ActiveFixture->mutationController().updateSegmentRenderMode(
                                                   "main", std::move(stagedUpdateBody)))
                                   .statusCode);

    JsonDocument updateBody;
    JsonObject updateSegment = updateBody["segment"].to<JsonObject>();
    updateSegment["segmentKey"] = "accent";
    updateSegment["title"] = "Accent";
    updateSegment["curated"] = true;
    JsonArray updateRuns = updateSegment["runs"].to<JsonArray>();
    JsonObject updateRun = updateRuns.add<JsonObject>();
    updateRun["outputKey"] = "main";
    updateRun["pixelStart"] = 0;
    updateRun["pixelLength"] = 4;

    const HttpResponse updateResponse =
        captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(updateBody)));
    TEST_ASSERT_EQUAL_INT(200, updateResponse.statusCode);

    JsonDocument updateJson;
    JsonObjectConst updateRoot = parseResponseRoot(updateResponse, updateJson);
    TEST_ASSERT_EQUAL_STRING("updated", updateRoot["outcome"] | "");

    const HttpResponse getAccentResponse =
        captureResponse(ActiveFixture->readController().getSegmentDefinition("accent"));
    TEST_ASSERT_EQUAL_INT(200, getAccentResponse.statusCode);

    JsonDocument getAccentJson;
    JsonObjectConst getAccentRoot = parseResponseRoot(getAccentResponse, getAccentJson);
    TEST_ASSERT_TRUE(getAccentRoot["segment"]["curated"] | false);

    JsonDocument stagedDeleteBody;
    stagedDeleteBody["renderMode"] = "off";
    TEST_ASSERT_EQUAL_INT(200, captureResponse(ActiveFixture->mutationController().updateSegmentRenderMode(
                                                   "main", std::move(stagedDeleteBody)))
                                   .statusCode);

    const HttpResponse deleteResponse =
        captureResponse(ActiveFixture->mutationController().deleteSegmentDefinition("accent"));
    TEST_ASSERT_EQUAL_INT(200, deleteResponse.statusCode);

    JsonDocument deleteJson;
    JsonObjectConst deleteRoot = parseResponseRoot(deleteResponse, deleteJson);
    TEST_ASSERT_EQUAL_STRING("deleted", deleteRoot["outcome"] | "");

    const HttpResponse missingDefinitionResponse =
        captureResponse(ActiveFixture->readController().getSegmentDefinition("accent"));
    TEST_ASSERT_EQUAL_INT(404, missingDefinitionResponse.statusCode);

    const HttpResponse preservedMainResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, preservedMainResponse.statusCode);

    JsonDocument preservedMainJson;
    JsonObjectConst preservedMainRoot = parseResponseRoot(preservedMainResponse, preservedMainJson);
    TEST_ASSERT_EQUAL_STRING("effect", preservedMainRoot["segment"]["renderMode"] | "");
}

void test_http_scene_apply_route_updates_render_state_and_preserves_palette()
{
    TEST_ASSERT_TRUE(ActiveFixture->app().renderingManager().stageSegment(
        lumalink::ConfiguredRenderSegmentState{.segmentKey = "main"}));
    TEST_ASSERT_TRUE(ActiveFixture->app().renderingManager().stageSegmentPalette("main", "lw.rainbow", {}));
    TEST_ASSERT_TRUE(ActiveFixture->app().renderingManager().applyStagedSegments());
    TEST_ASSERT_TRUE(ActiveFixture->app().scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

    JsonDocument body;
    body["sceneId"] = "temporal-rainbow-breath";
    JsonArray segmentKeys = body["segmentKeys"].to<JsonArray>();
    segmentKeys.add("main");
    JsonArray abstractParameters = body["abstractParameters"].to<JsonArray>();
    JsonObject speed = abstractParameters.add<JsonObject>();
    speed["id"] = "speed";
    speed["value"] = 3;
    JsonObject waveform = abstractParameters.add<JsonObject>();
    waveform["id"] = "waveform";
    waveform["value"] = "triangle";

    const HttpResponse applyResponse = captureResponse(ActiveFixture->sceneController().applyScene(std::move(body)));
    TEST_ASSERT_EQUAL_INT(200, applyResponse.statusCode);
    JsonDocument applyJson;
    JsonObjectConst applyRoot = parseResponseRoot(applyResponse, applyJson);
    TEST_ASSERT_EQUAL_STRING("applied", applyRoot["outcome"] | "");

    const HttpResponse getResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, getResponse.statusCode);
    JsonDocument getJson;
    JsonObjectConst getRoot = parseResponseRoot(getResponse, getJson);
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", getRoot["segment"]["paletteSource"] | "");
    TEST_ASSERT_EQUAL_STRING("effect", getRoot["segment"]["renderMode"] | "");
    TEST_ASSERT_EQUAL_STRING("colorloop", getRoot["segment"]["effectStages"][0]["effectId"] | "");
    TEST_ASSERT_EQUAL_STRING("intensity_in_time", getRoot["segment"]["effectStages"][1]["effectId"] | "");

    JsonDocument applyAgainBody;
    applyAgainBody["sceneId"] = "temporal-rainbow-breath";
    JsonArray applyAgainKeys = applyAgainBody["segmentKeys"].to<JsonArray>();
    applyAgainKeys.add("main");
    JsonArray applyAgainParameters = applyAgainBody["abstractParameters"].to<JsonArray>();
    JsonObject applyAgainSpeed = applyAgainParameters.add<JsonObject>();
    applyAgainSpeed["id"] = "speed";
    applyAgainSpeed["value"] = 3;
    JsonObject applyAgainWaveform = applyAgainParameters.add<JsonObject>();
    applyAgainWaveform["id"] = "waveform";
    applyAgainWaveform["value"] = "triangle";
    const HttpResponse applyAgainResponse =
        captureResponse(ActiveFixture->sceneController().applyScene(std::move(applyAgainBody)));
    TEST_ASSERT_EQUAL_INT(200, applyAgainResponse.statusCode);
    JsonDocument applyAgainJson;
    JsonObjectConst applyAgainRoot = parseResponseRoot(applyAgainResponse, applyAgainJson);
    TEST_ASSERT_EQUAL_STRING("noChange", applyAgainRoot["outcome"] | "");
}

void test_http_scene_apply_route_rejects_duplicate_segment_targets()
{
    TEST_ASSERT_TRUE(ActiveFixture->app().scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

    JsonDocument body;
    body["sceneId"] = "temporal-rainbow-breath";
    JsonArray segmentKeys = body["segmentKeys"].to<JsonArray>();
    segmentKeys.add("main");
    segmentKeys.add("main");

    const HttpResponse applyResponse = captureResponse(ActiveFixture->sceneController().applyScene(std::move(body)));
    TEST_ASSERT_EQUAL_INT(400, applyResponse.statusCode);

    JsonDocument errorJson;
    JsonObjectConst errorRoot = parseDocumentRoot(applyResponse.body, errorJson);
    TEST_ASSERT_EQUAL_STRING("invalid_request", errorRoot["code"] | "");
    TEST_ASSERT_TRUE((errorRoot["message"] | "")[0] != '\0');
}

void test_http_segment_definition_route_rejects_unknown_output_references_without_conflict()
{
    JsonDocument segmentBody;
    JsonObject segment = segmentBody["segment"].to<JsonObject>();
    segment["segmentKey"] = "seg0";
    segment["title"] = "Debug Output";
    segment["curated"] = true;
    JsonArray runs = segment["runs"].to<JsonArray>();
    JsonObject run = runs.add<JsonObject>();
    run["outputKey"] = "out0";
    run["pixelStart"] = 0;
    run["pixelLength"] = 600;

    const HttpResponse response =
        captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(segmentBody)));
    TEST_ASSERT_EQUAL_INT(400, response.statusCode);

    JsonDocument errorJson;
    JsonObjectConst errorRoot = parseDocumentRoot(response.body, errorJson);
    TEST_ASSERT_EQUAL_STRING("invalid_request", errorRoot["code"] | "");
}

void test_http_segment_definition_route_rejects_out_of_bounds_runs_without_conflict()
{
    JsonDocument segmentBody;
    JsonObject segment = segmentBody["segment"].to<JsonObject>();
    segment["segmentKey"] = "seg0";
    segment["title"] = "Debug Output";
    segment["curated"] = true;
    JsonArray runs = segment["runs"].to<JsonArray>();
    JsonObject run = runs.add<JsonObject>();
    run["outputKey"] = "main";
    run["pixelStart"] = 0;
    run["pixelLength"] = 600;

    const HttpResponse response =
        captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(segmentBody)));
    TEST_ASSERT_EQUAL_INT(400, response.statusCode);

    JsonDocument errorJson;
    JsonObjectConst errorRoot = parseDocumentRoot(response.body, errorJson);
    TEST_ASSERT_EQUAL_STRING("invalid_request", errorRoot["code"] | "");
}

void test_http_segment_definition_route_discards_stale_draft_and_applies_topology_write()
{
    TEST_ASSERT_TRUE(
        ActiveFixture->app().renderingManager().stageSegmentRenderMode("main", lumalink::SegmentRenderMode::Off));
    TEST_ASSERT_TRUE(ActiveFixture->app().renderingManager().hasStagedSegments());

    JsonDocument segmentBody;
    JsonObject segment = segmentBody["segment"].to<JsonObject>();
    segment["segmentKey"] = "accent";
    segment["title"] = "Accent";
    segment["curated"] = true;
    JsonArray runs = segment["runs"].to<JsonArray>();
    JsonObject run = runs.add<JsonObject>();
    run["outputKey"] = "main";
    run["pixelStart"] = 0;
    run["pixelLength"] = 4;

    const HttpResponse response =
        captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(segmentBody)));
    TEST_ASSERT_EQUAL_INT(200, response.statusCode);

    TEST_ASSERT_FALSE(ActiveFixture->app().renderingManager().hasStagedSegments());

    const HttpResponse getResponse = captureResponse(ActiveFixture->readController().getSegmentDefinition("accent"));
    TEST_ASSERT_EQUAL_INT(200, getResponse.statusCode);
}

void test_http_scene_apply_route_applies_to_multiple_segments_and_reads_back_materialized_state()
{
    JsonDocument segmentBody;
    JsonObject segment = segmentBody["segment"].to<JsonObject>();
    segment["segmentKey"] = "accent";
    segment["title"] = "Accent";
    segment["curated"] = true;
    JsonArray runs = segment["runs"].to<JsonArray>();
    JsonObject run = runs.add<JsonObject>();
    run["outputKey"] = "main";
    run["pixelStart"] = 0;
    run["pixelLength"] = 4;

    TEST_ASSERT_EQUAL_INT(
        200, captureResponse(ActiveFixture->mutationController().upsertSegmentDefinition(std::move(segmentBody)))
                 .statusCode);

    TEST_ASSERT_TRUE(ActiveFixture->app().renderingManager().stageSegment(
        lumalink::ConfiguredRenderSegmentState{.segmentKey = "main"}));
    TEST_ASSERT_TRUE(ActiveFixture->app().renderingManager().stageSegmentPalette("main", "lw.rainbow", {}));
    TEST_ASSERT_TRUE(ActiveFixture->app().renderingManager().applyStagedSegments());
    TEST_ASSERT_TRUE(ActiveFixture->app().scenes().upsertScene(ActiveFixture->makeScene("temporal-rainbow-breath")));

    JsonDocument body;
    body["sceneId"] = "temporal-rainbow-breath";
    JsonArray segmentKeys = body["segmentKeys"].to<JsonArray>();
    segmentKeys.add("main");
    segmentKeys.add("accent");
    JsonArray abstractParameters = body["abstractParameters"].to<JsonArray>();
    JsonObject speed = abstractParameters.add<JsonObject>();
    speed["id"] = "speed";
    speed["value"] = 3;
    JsonObject waveform = abstractParameters.add<JsonObject>();
    waveform["id"] = "waveform";
    waveform["value"] = "triangle";

    const HttpResponse applyResponse = captureResponse(ActiveFixture->sceneController().applyScene(std::move(body)));
    TEST_ASSERT_EQUAL_INT(200, applyResponse.statusCode);

    const HttpResponse mainResponse = captureResponse(ActiveFixture->readController().getSegmentState("main"));
    TEST_ASSERT_EQUAL_INT(200, mainResponse.statusCode);
    JsonDocument mainJson;
    JsonObjectConst mainRoot = parseResponseRoot(mainResponse, mainJson);
    TEST_ASSERT_TRUE(mainRoot["segment"]["enabled"] | false);
    TEST_ASSERT_EQUAL_STRING("effect", mainRoot["segment"]["renderMode"] | "");
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", mainRoot["segment"]["paletteSource"] | "");

    const HttpResponse accentResponse = captureResponse(ActiveFixture->readController().getSegmentState("accent"));
    TEST_ASSERT_EQUAL_INT(200, accentResponse.statusCode);
    JsonDocument accentJson;
    JsonObjectConst accentRoot = parseResponseRoot(accentResponse, accentJson);
    TEST_ASSERT_TRUE(accentRoot["segment"]["enabled"] | false);
    TEST_ASSERT_EQUAL_STRING("effect", accentRoot["segment"]["renderMode"] | "");
    TEST_ASSERT_EQUAL_STRING("colorloop", accentRoot["segment"]["effectStages"][0]["effectId"] | "");
    TEST_ASSERT_EQUAL_STRING("intensity_in_time", accentRoot["segment"]["effectStages"][1]["effectId"] | "");

    const HttpResponse segmentStatesResponse = captureResponse(ActiveFixture->readController().listSegmentStates());
    TEST_ASSERT_EQUAL_INT(200, segmentStatesResponse.statusCode);
    JsonDocument segmentStatesJson;
    JsonObjectConst segmentStatesRoot = parseResponseRoot(segmentStatesResponse, segmentStatesJson);
    JsonArrayConst segments = segmentStatesRoot["segments"].as<JsonArrayConst>();

    bool foundMain = false;
    bool foundAccent = false;
    for (JsonObjectConst item : segments)
    {
        const std::string_view segmentKey = item["segmentKey"] | "";
        if (segmentKey == "main")
        {
            foundMain = true;
        }
        else if (segmentKey == "accent")
        {
            foundAccent = true;
        }
    }

    TEST_ASSERT_TRUE(foundMain);
    TEST_ASSERT_TRUE(foundAccent);
}

void test_rendering_openapi_registrations_cover_all_routes()
{
#if !LUMALINK_ENABLE_HTTP_OPENAPI
    TEST_IGNORE_MESSAGE("Backend OpenAPI is compiled out for this build.");
#endif

    HttpOpenApiAccessorImpl accessor;
    TEST_ASSERT_TRUE(ActiveFixture->readController().registerOpenApi(&accessor));
    TEST_ASSERT_TRUE(ActiveFixture->mutationController().registerOpenApi(&accessor));

    JsonDocument json;
    JsonObjectConst root = parseDocumentRoot(accessor.getComposedOpenApiDocument(), json);
    JsonObjectConst paths = root["paths"].as<JsonObjectConst>();

    assertPathMethodRegistered(paths, "/api/rendering/output-capabilities", "get");
    assertPathMethodRegistered(paths, "/api/rendering/outputs", "get");
    assertPathMethodRegistered(paths, "/api/rendering/outputs", "post");
    assertPathMethodRegistered(paths, "/api/rendering/outputs/{outputKey}", "get");
    assertPathMethodRegistered(paths, "/api/rendering/outputs/{outputKey}", "delete");
    assertPathMethodRegistered(paths, "/api/rendering/segment-definitions", "post");
    assertPathMethodRegistered(paths, "/api/rendering/segment-definitions/{segmentKey}", "get");
    assertPathMethodRegistered(paths, "/api/rendering/segment-definitions/{segmentKey}", "delete");
    assertPathMethodRegistered(paths, "/api/rendering/segment-states", "get");
    assertPathMethodRegistered(paths, "/api/rendering/segments/overview", "get");
    assertPathMethodRegistered(paths, "/api/rendering/segment-states/{segmentKey}", "get");
    assertPathMethodRegistered(paths, "/api/rendering/segment-states/{segmentKey}", "put");
    assertPathMethodRegistered(paths, "/api/rendering/segment-states/{segmentKey}", "delete");
    assertPathMethodRegistered(paths, "/api/rendering/segment-states/{segmentKey}/enabled", "put");
    TEST_ASSERT_FALSE(paths["/api/rendering/segment-states/{segmentKey}/render-mode"].is<JsonObjectConst>());
    TEST_ASSERT_FALSE(paths["/api/rendering/segment-states/{segmentKey}/palette"].is<JsonObjectConst>());
    TEST_ASSERT_FALSE(paths["/api/rendering/segment-states/{segmentKey}/display"].is<JsonObjectConst>());
    TEST_ASSERT_FALSE(paths["/api/rendering/segment-states/{segmentKey}/effect-stages"].is<JsonObjectConst>());
    TEST_ASSERT_FALSE(
        paths["/api/rendering/segment-states/{segmentKey}/effect-stages/{stageIndex}"].is<JsonObjectConst>());
    TEST_ASSERT_FALSE(paths["/api/rendering/draft/apply"].is<JsonObjectConst>());
    TEST_ASSERT_FALSE(paths["/api/rendering/draft/discard"].is<JsonObjectConst>());

    TEST_ASSERT_TRUE(root["components"]["schemas"]["OutputDefinition"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(root["components"]["schemas"]["SegmentDefinition"]["properties"]["curated"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(root["components"]["schemas"]["SegmentState"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(root["components"]["schemas"]["ConfiguredRenderEffectStage"].is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/OutputDefinitionRequest",
        paths["/api/rendering/outputs"]["post"]["requestBody"]["content"]["application/json"]["schema"]["$ref"] | "");
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/MutationEnvelope",
        paths["/api/rendering/outputs"]["post"]["responses"]["200"]["content"]["application/json"]["schema"]["$ref"] |
            "");
    TEST_ASSERT_EQUAL_STRING("#/components/schemas/SegmentStateResponse",
                             paths["/api/rendering/segment-states/{segmentKey}"]["get"]["responses"]["200"]["content"]
                                  ["application/json"]["schema"]["$ref"] |
                                 "");
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_http_rendering_segment_state_routes_use_staged_projection_and_discard_semantics);
    RUN_TEST(test_http_rendering_segment_enabled_creates_state_for_curated_definition);
    RUN_TEST(test_http_rendering_segment_state_delete_is_idempotent_for_known_topology_keys);
    RUN_TEST(test_http_rendering_apply_delete_and_render_mode_routes_preserve_committed_state);
    RUN_TEST(test_http_rendering_output_title_round_trips_and_seeds_auto_segment_title);
    RUN_TEST(test_http_rendering_segment_definition_round_trips_curated_and_overview_visibility);
    RUN_TEST(test_http_rendering_segment_definition_mutation_discards_stale_render_draft);
    RUN_TEST(test_http_rendering_output_topology_mutations_discard_stale_render_draft);
    RUN_TEST(test_http_rendering_segment_definition_topology_mutations_discard_stale_render_draft);
    RUN_TEST(test_http_scene_apply_route_updates_render_state_and_preserves_palette);
    RUN_TEST(test_http_scene_apply_route_rejects_duplicate_segment_targets);
    RUN_TEST(test_http_segment_definition_route_rejects_unknown_output_references_without_conflict);
    RUN_TEST(test_http_segment_definition_route_rejects_out_of_bounds_runs_without_conflict);
    RUN_TEST(test_http_segment_definition_route_discards_stale_draft_and_applies_topology_write);
    RUN_TEST(test_http_scene_apply_route_applies_to_multiple_segments_and_reads_back_materialized_state);
    RUN_TEST(test_rendering_openapi_registrations_cover_all_routes);
    return UNITY_END();
}

} // namespace

int run_test_a9_http_rendering()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
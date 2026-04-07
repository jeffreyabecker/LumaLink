#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <memory>
#include <string>

#include "PicoLedBuild.h"
#include "App.h"
#include "HostFsFixture.h"
#include "modules/http/firmware/HttpCatalogController.h"
#include "modules/http/firmware/HttpOpenApiAccessorImpl.h"
#include "modules/http/firmware/HttpOpenApiController.h"
#include "modules/http/firmware/HttpPresetController.h"
#include "modules/http/firmware/HttpSceneController.h"
#include "modules/http/firmware/HttpSystemController.h"
#include "observability/Logger.h"

#include <httpadv/v1/transport/ByteStream.h>

using PicoLED::App;
using PicoLED::AppDependencies;
using PicoLED::HttpCatalogController;
using PicoLED::HttpOpenApiAccessorImpl;
using PicoLED::HttpOpenApiController;
using PicoLED::HttpPresetController;
using PicoLED::HttpSceneController;
using PicoLED::HttpSystemController;
using PicoLED::Logger;
using PicoLED::SceneAbstractParameterDescriptor;
using PicoLED::SceneDefinitionRecord;
using PicoLED::SceneManager;
using PicoLED::SceneScalarValue;
using PicoLED::SceneStageParameter;
using PicoLED::SceneStageRecord;
using PicoLED::Test::HostFsFixture;

namespace
{

struct HttpResponse
{
    int statusCode = 0;
    std::string body;
};

class HttpNonRenderingTestFixture
{
  public:
    class RuntimeControlStub : public PicoLED::IRuntimeControlSurface
    {
      public:
        [[nodiscard]] PicoLED::RuntimeControlSnapshot getRuntimeControlSnapshot() const override { return snapshot_; }

        bool requestOrderlyShutdown() override
        {
            ++snapshot_.stateVersion;
            snapshot_.lifecycleState = "stopping";
            return true;
        }

        bool requestReboot() override
        {
            ++snapshot_.stateVersion;
            snapshot_.lifecycleState = "stopping";
            return true;
        }

      private:
        PicoLED::RuntimeControlSnapshot snapshot_{};
    };

    HttpNonRenderingTestFixture()
        : logger_(), app_(AppDependencies{.logger = logger_,
                                          .filesystem = hostFs_.filesystem(),
                                          .configPath = hostFs_.configRoot().c_str(),
                                          .runtimeControl = &runtimeControl_})
    {
        logger_.setSink(PicoLED::nilLogSink);
    }

    void setUp()
    {
        TEST_ASSERT_TRUE(hostFs_.filesystem().mkdir(hostFs_.configRoot()));
        app_.setUp();
        systemController_ = std::make_unique<HttpSystemController>(app_.systemControlService());
        catalogController_ = std::make_unique<HttpCatalogController>(app_.effects(), app_.palettes());
        sceneController_ = std::make_unique<HttpSceneController>(app_.scenes(), app_.sceneApplicationService());
        presetController_ = std::make_unique<HttpPresetController>(app_.presetValueStore());
    }

    [[nodiscard]] HttpSystemController& systemController() const { return *systemController_; }
    [[nodiscard]] HttpCatalogController& catalogController() const { return *catalogController_; }
    [[nodiscard]] HttpSceneController& sceneController() const { return *sceneController_; }
    [[nodiscard]] HttpPresetController& presetController() const { return *presetController_; }

  private:
    Logger logger_;
    HostFsFixture hostFs_;
    RuntimeControlStub runtimeControl_{};
    App app_;
    std::unique_ptr<HttpSystemController> systemController_;
    std::unique_ptr<HttpCatalogController> catalogController_;
    std::unique_ptr<HttpSceneController> sceneController_;
    std::unique_ptr<HttpPresetController> presetController_;
};

std::unique_ptr<HttpNonRenderingTestFixture> ActiveFixture;

HttpResponse captureResponse(lumalink::http::HandlerResult result)
{
    TEST_ASSERT_TRUE(result.isResponse());
    TEST_ASSERT_NOT_NULL(result.get());

    HttpResponse response;
    response.statusCode = static_cast<int>(result.get()->status());

    std::unique_ptr<lumalink::http::transport::IByteSource> body = result.get()->getBody();
    if (body != nullptr)
    {
        response.body = lumalink::http::transport::ReadAsStdString(*body);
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

SceneDefinitionRecord makeSceneRecord(const std::string_view id, const std::string_view displayName,
                                      const std::string_view effectId = "colorloop")
{
    SceneDefinitionRecord record;
    record.id = std::string(id);
    record.displayName = std::string(displayName);
    record.description = "Demo scene";
    record.tags = {"ambient"};
    record.version = 1;

    SceneAbstractParameterDescriptor speed;
    speed.id = "speed";
    speed.displayName = "Speed";
    speed.type = PicoLED::SceneAbstractParameterType::Slider;
    speed.minValue = 1;
    speed.maxValue = 10;
    speed.defaultValue = 5;
    record.abstractParameters.push_back(std::move(speed));

    SceneStageRecord stage;
    stage.stageIndex = 0;
    stage.effectId = std::string(effectId);
    stage.parameters.push_back(SceneStageParameter{"scale_palette", SceneScalarValue{false}});
    record.stages.push_back(std::move(stage));

    return record;
}

JsonDocument makeSceneDocument(const std::string_view id, const std::string_view displayName,
                               const std::string_view effectId = "colorloop")
{
    JsonDocument document;
    const SceneDefinitionRecord record = makeSceneRecord(id, displayName, effectId);
    TEST_ASSERT_TRUE(SceneManager::serializeSceneDocument(record, document));
    return document;
}

void assertPathMethodRegistered(JsonObjectConst paths, const char* path, const char* method)
{
    TEST_ASSERT_TRUE(paths[path].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(paths[path][method].is<JsonObjectConst>());
}

static void localSetUp()
{
    ActiveFixture = std::make_unique<HttpNonRenderingTestFixture>();
    ActiveFixture->setUp();
}

static void localTearDown()
{
    ActiveFixture.reset();
}

void test_http_system_global_light_routes_return_committed_snapshot_and_accept_idempotent_writes()
{
    const HttpResponse initial = captureResponse(ActiveFixture->systemController().getGlobalLight());
    TEST_ASSERT_EQUAL_INT(200, initial.statusCode);

    JsonDocument initialJson;
    JsonObjectConst initialRoot = parseResponseRoot(initial, initialJson);
    TEST_ASSERT_EQUAL_STRING("on", initialRoot["power"] | "");
    TEST_ASSERT_EQUAL(static_cast<uint32_t>(lw::Color::MaxComponent), initialRoot["brightness"] | 0);

    JsonDocument powerBody;
    powerBody["state"] = "on";
    const HttpResponse power =
        captureResponse(ActiveFixture->systemController().setGlobalLightPower(std::move(powerBody)));
    TEST_ASSERT_EQUAL_INT(200, power.statusCode);

    JsonDocument powerJson;
    JsonObjectConst powerRoot = parseResponseRoot(power, powerJson);
    TEST_ASSERT_EQUAL_STRING("on", powerRoot["power"] | "");

    JsonDocument brightnessBody;
    brightnessBody["brightness"] = 42;
    const HttpResponse brightness =
        captureResponse(ActiveFixture->systemController().setGlobalBrightness(std::move(brightnessBody)));
    TEST_ASSERT_EQUAL_INT(200, brightness.statusCode);

    JsonDocument brightnessJson;
    JsonObjectConst brightnessRoot = parseResponseRoot(brightness, brightnessJson);
    TEST_ASSERT_EQUAL(42, brightnessRoot["brightness"] | 0);
}

void test_http_catalog_scene_and_preset_routes_expose_expected_shapes()
{
    const HttpResponse effects = captureResponse(ActiveFixture->catalogController().getEffects());
    TEST_ASSERT_EQUAL_INT(200, effects.statusCode);
    JsonDocument effectsJson;
    JsonObjectConst effectsRoot = parseResponseRoot(effects, effectsJson);
    TEST_ASSERT_TRUE(effectsRoot["effects"].is<JsonArrayConst>());

    const HttpResponse palettes = captureResponse(ActiveFixture->catalogController().getPalettes());
    TEST_ASSERT_EQUAL_INT(200, palettes.statusCode);
    JsonDocument palettesJson;
    JsonObjectConst palettesRoot = parseResponseRoot(palettes, palettesJson);
    TEST_ASSERT_TRUE(palettesRoot["palettes"].is<JsonArrayConst>());

    const HttpResponse paletteLibrary = captureResponse(ActiveFixture->catalogController().listStoppedPalettes());
    TEST_ASSERT_EQUAL_INT(200, paletteLibrary.statusCode);
    JsonDocument paletteLibraryJson;
    JsonObjectConst paletteLibraryRoot = parseResponseRoot(paletteLibrary, paletteLibraryJson);
    TEST_ASSERT_TRUE(paletteLibraryRoot["palettes"].is<JsonArrayConst>());

    JsonDocument palettePutBody;
    palettePutBody["id"] = "custom-dawn";
    palettePutBody["displayName"] = "Custom Dawn";
    palettePutBody["stops"] = "0,010203|255,FDFCFB";
    const HttpResponse palettePut =
        captureResponse(ActiveFixture->catalogController().upsertStoppedPalette(std::move(palettePutBody)));
    TEST_ASSERT_EQUAL_INT(200, palettePut.statusCode);

    const HttpResponse paletteGet =
        captureResponse(ActiveFixture->catalogController().getStoppedPalette("custom-dawn"));
    TEST_ASSERT_EQUAL_INT(200, paletteGet.statusCode);
    JsonDocument paletteGetJson;
    JsonObjectConst paletteGetRoot = parseResponseRoot(paletteGet, paletteGetJson);
    TEST_ASSERT_EQUAL_STRING("Custom Dawn", paletteGetRoot["palette"]["displayName"] | "");

    JsonDocument homepagePutBody;
    JsonArray homepageIds = homepagePutBody["paletteIds"].to<JsonArray>();
    homepageIds.add("custom-dawn");
    homepageIds.add("lw.rainbow");
    homepageIds.add("lw.random-cycle");
    const HttpResponse homepagePut =
        captureResponse(ActiveFixture->catalogController().setHomepagePaletteIds(std::move(homepagePutBody)));
    TEST_ASSERT_EQUAL_INT(200, homepagePut.statusCode);
    JsonDocument homepagePutJson;
    JsonObjectConst homepagePutRoot = parseResponseRoot(homepagePut, homepagePutJson);
    TEST_ASSERT_EQUAL_STRING("custom-dawn", homepagePutRoot["paletteIds"][0] | "");
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", homepagePutRoot["paletteIds"][1] | "");
    TEST_ASSERT_EQUAL_STRING("lw.random-cycle", homepagePutRoot["paletteIds"][2] | "");

    JsonDocument homepageReorderBody;
    JsonArray reorderedHomepageIds = homepageReorderBody["paletteIds"].to<JsonArray>();
    reorderedHomepageIds.add("lw.random-cycle");
    reorderedHomepageIds.add("custom-dawn");
    reorderedHomepageIds.add("lw.rainbow");
    const HttpResponse homepageReorder =
        captureResponse(ActiveFixture->catalogController().setHomepagePaletteIds(std::move(homepageReorderBody)));
    TEST_ASSERT_EQUAL_INT(200, homepageReorder.statusCode);
    JsonDocument homepageReorderJson;
    JsonObjectConst homepageReorderRoot = parseResponseRoot(homepageReorder, homepageReorderJson);
    TEST_ASSERT_EQUAL_STRING("lw.random-cycle", homepageReorderRoot["paletteIds"][0] | "");
    TEST_ASSERT_EQUAL_STRING("custom-dawn", homepageReorderRoot["paletteIds"][1] | "");
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", homepageReorderRoot["paletteIds"][2] | "");

    const HttpResponse paletteRemove =
        captureResponse(ActiveFixture->catalogController().removeStoppedPalette("custom-dawn"));
    TEST_ASSERT_EQUAL_INT(200, paletteRemove.statusCode);

    const HttpResponse paletteRemoveMissing =
        captureResponse(ActiveFixture->catalogController().removeStoppedPalette("custom-dawn"));
    TEST_ASSERT_EQUAL_INT(404, paletteRemoveMissing.statusCode);

    const HttpResponse sceneLibrary = captureResponse(ActiveFixture->sceneController().listScenes());
    TEST_ASSERT_EQUAL_INT(200, sceneLibrary.statusCode);
    JsonDocument sceneLibraryJson;
    JsonObjectConst sceneLibraryRoot = parseResponseRoot(sceneLibrary, sceneLibraryJson);
    TEST_ASSERT_TRUE(sceneLibraryRoot["scenes"].is<JsonArrayConst>());

    JsonDocument scenePutBody = makeSceneDocument("aurora-slow-rise", "Aurora Slow Rise");
    const HttpResponse scenePut =
        captureResponse(ActiveFixture->sceneController().upsertScene(std::move(scenePutBody)));
    TEST_ASSERT_EQUAL_INT(200, scenePut.statusCode);

    const HttpResponse sceneGet = captureResponse(ActiveFixture->sceneController().getScene("aurora-slow-rise"));
    TEST_ASSERT_EQUAL_INT(200, sceneGet.statusCode);
    JsonDocument sceneGetJson;
    JsonObjectConst sceneGetRoot = parseResponseRoot(sceneGet, sceneGetJson);
    TEST_ASSERT_EQUAL_STRING("Aurora Slow Rise", sceneGetRoot["scene"]["displayName"] | "");
    TEST_ASSERT_EQUAL_STRING("scene-definition", sceneGetRoot["scene"]["kind"] | "");

    const HttpResponse sceneLookups = captureResponse(ActiveFixture->sceneController().listBuiltInLookups());
    TEST_ASSERT_EQUAL_INT(200, sceneLookups.statusCode);
    JsonDocument sceneLookupsJson;
    JsonObjectConst sceneLookupsRoot = parseResponseRoot(sceneLookups, sceneLookupsJson);
    TEST_ASSERT_TRUE(sceneLookupsRoot["builtInLookups"].is<JsonArrayConst>());
    TEST_ASSERT_EQUAL_STRING("waveform", sceneLookupsRoot["builtInLookups"][0]["builtInType"] | "");
    TEST_ASSERT_EQUAL_STRING("triangle", sceneLookupsRoot["builtInLookups"][0]["choices"][1]["value"] | "");

    JsonDocument homepageScenePutBody;
    JsonArray homepageSceneIds = homepageScenePutBody["sceneIds"].to<JsonArray>();
    homepageSceneIds.add("aurora-slow-rise");
    const HttpResponse homepageScenePut =
        captureResponse(ActiveFixture->sceneController().setHomepageSceneIds(std::move(homepageScenePutBody)));
    TEST_ASSERT_EQUAL_INT(200, homepageScenePut.statusCode);
    JsonDocument homepageScenePutJson;
    JsonObjectConst homepageScenePutRoot = parseResponseRoot(homepageScenePut, homepageScenePutJson);
    TEST_ASSERT_EQUAL_STRING("aurora-slow-rise", homepageScenePutRoot["sceneIds"][0] | "");

    const HttpResponse sceneRemove = captureResponse(ActiveFixture->sceneController().removeScene("aurora-slow-rise"));
    TEST_ASSERT_EQUAL_INT(200, sceneRemove.statusCode);

    const HttpResponse sceneRemoveMissing =
        captureResponse(ActiveFixture->sceneController().removeScene("aurora-slow-rise"));
    TEST_ASSERT_EQUAL_INT(404, sceneRemoveMissing.statusCode);

    JsonDocument putBody;
    putBody["key"] = "rooms/living/movie-night";
    putBody["value"] = R"json({"scene":"movie-night"})json";
    const HttpResponse put = captureResponse(ActiveFixture->presetController().setValue(std::move(putBody)));
    TEST_ASSERT_EQUAL_INT(200, put.statusCode);

    const HttpResponse get = captureResponse(ActiveFixture->presetController().getValue("rooms/living/movie-night"));
    TEST_ASSERT_EQUAL_INT(200, get.statusCode);
    JsonDocument getJson;
    JsonObjectConst getRoot = parseResponseRoot(get, getJson);
    TEST_ASSERT_TRUE(getRoot["found"] | false);

    const HttpResponse remove =
        captureResponse(ActiveFixture->presetController().removeValue("rooms/living/movie-night"));
    TEST_ASSERT_EQUAL_INT(200, remove.statusCode);

    const HttpResponse removeMissing =
        captureResponse(ActiveFixture->presetController().removeValue("rooms/living/movie-night"));
    TEST_ASSERT_EQUAL_INT(404, removeMissing.statusCode);
}

void test_http_palette_library_routes_reject_invalid_requests()
{
    const HttpResponse missingPaletteId = captureResponse(ActiveFixture->catalogController().getStoppedPalette(""));
    TEST_ASSERT_EQUAL_INT(400, missingPaletteId.statusCode);

    JsonDocument missingFieldsBody;
    missingFieldsBody["displayName"] = "Missing Id";
    missingFieldsBody["stops"] = "0,010203|255,FDFCFB";
    const HttpResponse missingFields =
        captureResponse(ActiveFixture->catalogController().upsertStoppedPalette(std::move(missingFieldsBody)));
    TEST_ASSERT_EQUAL_INT(400, missingFields.statusCode);

    JsonDocument invalidHomepageBody;
    JsonArray invalidHomepageIds = invalidHomepageBody["paletteIds"].to<JsonArray>();
    invalidHomepageIds.add("lw.rainbow");
    invalidHomepageIds.add(17);
    const HttpResponse invalidHomepage =
        captureResponse(ActiveFixture->catalogController().setHomepagePaletteIds(std::move(invalidHomepageBody)));
    TEST_ASSERT_EQUAL_INT(400, invalidHomepage.statusCode);

    const HttpResponse missingDelete =
        captureResponse(ActiveFixture->catalogController().removeStoppedPalette("missing"));
    TEST_ASSERT_EQUAL_INT(404, missingDelete.statusCode);
}

void test_http_scene_library_routes_reject_invalid_requests()
{
    const HttpResponse missingSceneId = captureResponse(ActiveFixture->sceneController().getScene(""));
    TEST_ASSERT_EQUAL_INT(400, missingSceneId.statusCode);

    JsonDocument invalidSceneBody;
    invalidSceneBody["schemaVersion"] = 1;
    invalidSceneBody["kind"] = "scene-definition";
    invalidSceneBody["id"] = "Bad Id";
    invalidSceneBody["displayName"] = "Bad";
    invalidSceneBody["description"] = "Bad";
    invalidSceneBody["version"] = 1;
    invalidSceneBody["tags"].to<JsonArray>();
    invalidSceneBody["abstractParameters"].to<JsonArray>();
    invalidSceneBody["stages"].to<JsonArray>();
    const HttpResponse invalidScenePut =
        captureResponse(ActiveFixture->sceneController().upsertScene(std::move(invalidSceneBody)));
    TEST_ASSERT_EQUAL_INT(400, invalidScenePut.statusCode);

    JsonDocument invalidHomepageBody;
    JsonArray invalidHomepageIds = invalidHomepageBody["sceneIds"].to<JsonArray>();
    invalidHomepageIds.add("aurora-slow-rise");
    invalidHomepageIds.add(17);
    const HttpResponse invalidHomepage =
        captureResponse(ActiveFixture->sceneController().setHomepageSceneIds(std::move(invalidHomepageBody)));
    TEST_ASSERT_EQUAL_INT(400, invalidHomepage.statusCode);

    const HttpResponse missingDelete = captureResponse(ActiveFixture->sceneController().removeScene("missing"));
    TEST_ASSERT_EQUAL_INT(404, missingDelete.statusCode);

    JsonDocument invalidApplyBody;
    invalidApplyBody["sceneId"] = "aurora-slow-rise";
    invalidApplyBody["segmentKeys"].to<JsonArray>().add("main");
    invalidApplyBody["abstractParameters"].to<JsonArray>().add(12);
    const HttpResponse invalidApply =
        captureResponse(ActiveFixture->sceneController().applyScene(std::move(invalidApplyBody)));
    TEST_ASSERT_EQUAL_INT(400, invalidApply.statusCode);
}

void test_http_palette_library_routes_reload_persisted_state_across_app_restart()
{
    HostFsFixture hostFs;
    Logger logger;
    logger.setSink(PicoLED::nilLogSink);
    HttpNonRenderingTestFixture::RuntimeControlStub runtimeControl;

    TEST_ASSERT_TRUE(hostFs.filesystem().mkdir(hostFs.configRoot()));

    {
        App app(AppDependencies{.logger = logger,
                                .filesystem = hostFs.filesystem(),
                                .configPath = hostFs.configRoot().c_str(),
                                .runtimeControl = &runtimeControl});
        app.setUp();
        HttpCatalogController catalogController(app.effects(), app.palettes());

        JsonDocument paletteBody;
        paletteBody["id"] = "custom-dawn";
        paletteBody["displayName"] = "Custom Dawn";
        paletteBody["stops"] = "0,010203|255,FDFCFB";
        const HttpResponse palettePut = captureResponse(catalogController.upsertStoppedPalette(std::move(paletteBody)));
        TEST_ASSERT_EQUAL_INT(200, palettePut.statusCode);

        JsonDocument homepageBody;
        JsonArray homepageIds = homepageBody["paletteIds"].to<JsonArray>();
        homepageIds.add("lw.random-cycle");
        homepageIds.add("custom-dawn");
        homepageIds.add("lw.rainbow");
        const HttpResponse homepagePut =
            captureResponse(catalogController.setHomepagePaletteIds(std::move(homepageBody)));
        TEST_ASSERT_EQUAL_INT(200, homepagePut.statusCode);
    }

    {
        App reloadedApp(AppDependencies{.logger = logger,
                                        .filesystem = hostFs.filesystem(),
                                        .configPath = hostFs.configRoot().c_str(),
                                        .runtimeControl = &runtimeControl});
        reloadedApp.setUp();
        HttpCatalogController reloadedCatalogController(reloadedApp.effects(), reloadedApp.palettes());

        const HttpResponse paletteGet = captureResponse(reloadedCatalogController.getStoppedPalette("custom-dawn"));
        TEST_ASSERT_EQUAL_INT(200, paletteGet.statusCode);
        JsonDocument paletteGetJson;
        JsonObjectConst paletteGetRoot = parseResponseRoot(paletteGet, paletteGetJson);
        TEST_ASSERT_EQUAL_STRING("Custom Dawn", paletteGetRoot["palette"]["displayName"] | "");
        TEST_ASSERT_EQUAL_STRING("0,010203|255,FDFCFB", paletteGetRoot["palette"]["stops"] | "");

        const HttpResponse homepageGet = captureResponse(reloadedCatalogController.getHomepagePaletteIds());
        TEST_ASSERT_EQUAL_INT(200, homepageGet.statusCode);
        JsonDocument homepageGetJson;
        JsonObjectConst homepageGetRoot = parseResponseRoot(homepageGet, homepageGetJson);
        TEST_ASSERT_EQUAL_STRING("lw.random-cycle", homepageGetRoot["paletteIds"][0] | "");
        TEST_ASSERT_EQUAL_STRING("custom-dawn", homepageGetRoot["paletteIds"][1] | "");
        TEST_ASSERT_EQUAL_STRING("lw.rainbow", homepageGetRoot["paletteIds"][2] | "");

        const HttpResponse libraryList = captureResponse(reloadedCatalogController.listStoppedPalettes());
        TEST_ASSERT_EQUAL_INT(200, libraryList.statusCode);
        JsonDocument libraryListJson;
        JsonObjectConst libraryListRoot = parseResponseRoot(libraryList, libraryListJson);
        TEST_ASSERT_EQUAL_STRING("custom-dawn", libraryListRoot["palettes"][0]["id"] | "");
    }
}

void test_http_scene_library_routes_reload_persisted_state_across_app_restart()
{
    HostFsFixture hostFs;
    Logger logger;
    logger.setSink(PicoLED::nilLogSink);
    HttpNonRenderingTestFixture::RuntimeControlStub runtimeControl;

    TEST_ASSERT_TRUE(hostFs.filesystem().mkdir(hostFs.configRoot()));

    {
        App app(AppDependencies{.logger = logger,
                                .filesystem = hostFs.filesystem(),
                                .configPath = hostFs.configRoot().c_str(),
                                .runtimeControl = &runtimeControl});
        app.setUp();
        HttpSceneController sceneController(app.scenes(), app.sceneApplicationService());

        JsonDocument sceneBody = makeSceneDocument("aurora-slow-rise", "Aurora Slow Rise");
        const HttpResponse scenePut = captureResponse(sceneController.upsertScene(std::move(sceneBody)));
        TEST_ASSERT_EQUAL_INT(200, scenePut.statusCode);

        JsonDocument homepageBody;
        JsonArray homepageIds = homepageBody["sceneIds"].to<JsonArray>();
        homepageIds.add("aurora-slow-rise");
        const HttpResponse homepagePut = captureResponse(sceneController.setHomepageSceneIds(std::move(homepageBody)));
        TEST_ASSERT_EQUAL_INT(200, homepagePut.statusCode);
    }

    {
        App reloadedApp(AppDependencies{.logger = logger,
                                        .filesystem = hostFs.filesystem(),
                                        .configPath = hostFs.configRoot().c_str(),
                                        .runtimeControl = &runtimeControl});
        reloadedApp.setUp();
        HttpSceneController reloadedSceneController(reloadedApp.scenes(), reloadedApp.sceneApplicationService());

        const HttpResponse sceneGet = captureResponse(reloadedSceneController.getScene("aurora-slow-rise"));
        TEST_ASSERT_EQUAL_INT(200, sceneGet.statusCode);
        JsonDocument sceneGetJson;
        JsonObjectConst sceneGetRoot = parseResponseRoot(sceneGet, sceneGetJson);
        TEST_ASSERT_EQUAL_STRING("Aurora Slow Rise", sceneGetRoot["scene"]["displayName"] | "");
        TEST_ASSERT_EQUAL_STRING("colorloop", sceneGetRoot["scene"]["stages"][0]["effectId"] | "");

        const HttpResponse homepageGet = captureResponse(reloadedSceneController.getHomepageSceneIds());
        TEST_ASSERT_EQUAL_INT(200, homepageGet.statusCode);
        JsonDocument homepageGetJson;
        JsonObjectConst homepageGetRoot = parseResponseRoot(homepageGet, homepageGetJson);
        TEST_ASSERT_EQUAL_STRING("aurora-slow-rise", homepageGetRoot["sceneIds"][0] | "");

        const HttpResponse libraryList = captureResponse(reloadedSceneController.listScenes());
        TEST_ASSERT_EQUAL_INT(200, libraryList.statusCode);
        JsonDocument libraryListJson;
        JsonObjectConst libraryListRoot = parseResponseRoot(libraryList, libraryListJson);
        TEST_ASSERT_EQUAL_STRING("aurora-slow-rise", libraryListRoot["scenes"][0]["id"] | "");
    }
}

void test_http_openapi_route_returns_emitted_contract_document()
{
#if !LUMALINK_ENABLE_HTTP_OPENAPI
    TEST_IGNORE_MESSAGE("Backend OpenAPI is compiled out for this build.");
#endif

    const HttpOpenApiController controller;
    const HttpResponse response = captureResponse(controller.getOpenApiDocument());
    TEST_ASSERT_EQUAL_INT(200, response.statusCode);

    JsonDocument json;
    JsonObjectConst root = parseResponseRoot(response, json);
    TEST_ASSERT_EQUAL_STRING("3.1.0", root["openapi"] | "");
    TEST_ASSERT_TRUE(root["paths"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(root["paths"]["/api/openapi.json"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(root["paths"]["/api/system/runtime"].is<JsonObjectConst>());
}

void test_http_openapi_accessor_merges_methods_and_components_into_composed_document()
{
#if !LUMALINK_ENABLE_HTTP_OPENAPI
    TEST_IGNORE_MESSAGE("Backend OpenAPI is compiled out for this build.");
#endif

    HttpOpenApiAccessorImpl accessor;

    JsonDocument getRoute;
    getRoute["get"].to<JsonObject>()["operationId"] = "testGet";
    TEST_ASSERT_TRUE(accessor.registerRoute("/api/test", getRoute));

    JsonDocument postRoute;
    postRoute["post"].to<JsonObject>()["operationId"] = "testPost";
    TEST_ASSERT_TRUE(accessor.registerRoute("/api/test", postRoute));

    JsonDocument component;
    JsonObject exampleOne = component["ExampleOne"].to<JsonObject>();
    exampleOne["type"] = "object";
    exampleOne["properties"].to<JsonObject>()["name"].to<JsonObject>()["type"] = "string";
    TEST_ASSERT_TRUE(accessor.registerComponent("schemas", component));

    JsonDocument secondComponent;
    JsonObject exampleTwo = secondComponent["ExampleTwo"].to<JsonObject>();
    exampleTwo["type"] = "object";
    exampleTwo["required"].to<JsonArray>().add("enabled");
    exampleTwo["properties"].to<JsonObject>()["enabled"].to<JsonObject>()["type"] = "boolean";
    TEST_ASSERT_TRUE(accessor.registerComponent("schemas", secondComponent));

    JsonDocument json;
    JsonObjectConst root = parseDocumentRoot(accessor.getComposedOpenApiDocument(), json);
    JsonObjectConst paths = root["paths"].as<JsonObjectConst>();
    assertPathMethodRegistered(paths, "/api/test", "get");
    assertPathMethodRegistered(paths, "/api/test", "post");
    TEST_ASSERT_TRUE(root["components"]["schemas"].is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("string", root["components"]["schemas"]["ExampleOne"]["properties"]["name"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("boolean",
                             root["components"]["schemas"]["ExampleTwo"]["properties"]["enabled"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("enabled", root["components"]["schemas"]["ExampleTwo"]["required"][0] | "");
}

void test_non_rendering_openapi_registrations_cover_all_routes()
{
#if !LUMALINK_ENABLE_HTTP_OPENAPI
    TEST_IGNORE_MESSAGE("Backend OpenAPI is compiled out for this build.");
#endif

    HttpOpenApiAccessorImpl accessor;
    TEST_ASSERT_TRUE(ActiveFixture->catalogController().registerOpenApi(&accessor));
    TEST_ASSERT_TRUE(ActiveFixture->sceneController().registerOpenApi(&accessor));
    TEST_ASSERT_TRUE(ActiveFixture->presetController().registerOpenApi(&accessor));
    TEST_ASSERT_TRUE(ActiveFixture->systemController().registerOpenApi(&accessor));

    JsonDocument json;
    JsonObjectConst root = parseDocumentRoot(accessor.getComposedOpenApiDocument(), json);
    JsonObjectConst paths = root["paths"].as<JsonObjectConst>();

    assertPathMethodRegistered(paths, "/api/openapi.json", "get");
    assertPathMethodRegistered(paths, "/api/system/runtime", "get");
    assertPathMethodRegistered(paths, "/api/system/runtime/shutdown", "post");
    assertPathMethodRegistered(paths, "/api/system/reboot", "post");
    assertPathMethodRegistered(paths, "/api/system/global-light", "get");
    assertPathMethodRegistered(paths, "/api/system/global-light/power", "put");
    assertPathMethodRegistered(paths, "/api/system/global-light/brightness", "put");
    assertPathMethodRegistered(paths, "/api/system/hardware", "get");
    assertPathMethodRegistered(paths, "/api/effects", "get");
    assertPathMethodRegistered(paths, "/api/palettes", "get");
    assertPathMethodRegistered(paths, "/api/palettes/library", "get");
    assertPathMethodRegistered(paths, "/api/palettes/library/item", "get");
    assertPathMethodRegistered(paths, "/api/palettes/library/item", "put");
    assertPathMethodRegistered(paths, "/api/palettes/library/item", "delete");
    assertPathMethodRegistered(paths, "/api/palettes/curation/homepage", "get");
    assertPathMethodRegistered(paths, "/api/palettes/curation/homepage", "put");
    assertPathMethodRegistered(paths, "/api/scenes/library", "get");
    assertPathMethodRegistered(paths, "/api/scenes/library/item", "get");
    assertPathMethodRegistered(paths, "/api/scenes/library/item", "put");
    assertPathMethodRegistered(paths, "/api/scenes/library/item", "delete");
    assertPathMethodRegistered(paths, "/api/scenes/lookups", "get");
    assertPathMethodRegistered(paths, "/api/scenes/apply", "post");
    assertPathMethodRegistered(paths, "/api/scenes/curation/homepage", "get");
    assertPathMethodRegistered(paths, "/api/scenes/curation/homepage", "put");
    assertPathMethodRegistered(paths, "/api/presets/keys", "get");
    assertPathMethodRegistered(paths, "/api/presets/value", "get");
    assertPathMethodRegistered(paths, "/api/presets/value", "put");
    assertPathMethodRegistered(paths, "/api/presets/value", "delete");

    TEST_ASSERT_TRUE(root["components"]["schemas"]["ProblemResponse"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(root["components"]["schemas"]["GlobalLightSnapshot"].is<JsonObjectConst>());
    TEST_ASSERT_EQUAL_STRING("#/components/schemas/GlobalBrightnessRequest",
                             paths["/api/system/global-light/brightness"]["put"]["requestBody"]["content"]
                                  ["application/json"]["schema"]["$ref"] |
                                 "");
    TEST_ASSERT_EQUAL_STRING("#/components/schemas/GlobalLightSnapshot",
                             paths["/api/system/global-light/brightness"]["put"]["responses"]["200"]["content"]
                                  ["application/json"]["schema"]["$ref"] |
                                 "");
    TEST_ASSERT_EQUAL_STRING("#/components/schemas/AcceptedEnvelope",
                             paths["/api/system/runtime/shutdown"]["post"]["responses"]["202"]["content"]
                                  ["application/json"]["schema"]["$ref"] |
                                 "");
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/PresetMutationRequest",
        paths["/api/presets/value"]["put"]["requestBody"]["content"]["application/json"]["schema"]["$ref"] | "");
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/StoppedPaletteMutationRequest",
        paths["/api/palettes/library/item"]["put"]["requestBody"]["content"]["application/json"]["schema"]["$ref"] |
            "");
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/PresetMutationResponse",
        paths["/api/presets/value"]["put"]["responses"]["200"]["content"]["application/json"]["schema"]["$ref"] | "");
    TEST_ASSERT_EQUAL_STRING("#/components/schemas/HomepagePaletteCurationResponse",
                             paths["/api/palettes/curation/homepage"]["put"]["responses"]["200"]["content"]
                                  ["application/json"]["schema"]["$ref"] |
                                 "");
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/SceneDefinitionRecord",
        paths["/api/scenes/library/item"]["put"]["requestBody"]["content"]["application/json"]["schema"]["$ref"] | "");
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/SceneBuiltInLookupListResponse",
        paths["/api/scenes/lookups"]["get"]["responses"]["200"]["content"]["application/json"]["schema"]["$ref"] | "");
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/SceneApplyRequest",
        paths["/api/scenes/apply"]["post"]["requestBody"]["content"]["application/json"]["schema"]["$ref"] | "");
    TEST_ASSERT_EQUAL_STRING(
        "#/components/schemas/MutationEnvelope",
        paths["/api/scenes/apply"]["post"]["responses"]["200"]["content"]["application/json"]["schema"]["$ref"] | "");
    TEST_ASSERT_EQUAL_STRING("#/components/schemas/HomepageSceneCurationResponse",
                             paths["/api/scenes/curation/homepage"]["put"]["responses"]["200"]["content"]
                                  ["application/json"]["schema"]["$ref"] |
                                 "");
    TEST_ASSERT_TRUE(root["components"]["schemas"]["SceneBuiltInLookupDefinition"].is<JsonObjectConst>());
    TEST_ASSERT_TRUE(root["components"]["schemas"]["SceneApplyRequest"].is<JsonObjectConst>());
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_http_system_global_light_routes_return_committed_snapshot_and_accept_idempotent_writes);
    RUN_TEST(test_http_catalog_scene_and_preset_routes_expose_expected_shapes);
    RUN_TEST(test_http_palette_library_routes_reject_invalid_requests);
    RUN_TEST(test_http_scene_library_routes_reject_invalid_requests);
    RUN_TEST(test_http_palette_library_routes_reload_persisted_state_across_app_restart);
    RUN_TEST(test_http_scene_library_routes_reload_persisted_state_across_app_restart);
    RUN_TEST(test_http_openapi_route_returns_emitted_contract_document);
    RUN_TEST(test_http_openapi_accessor_merges_methods_and_components_into_composed_document);
    RUN_TEST(test_non_rendering_openapi_registrations_cover_all_routes);
    return UNITY_END();
}

} // namespace

int run_test_a9_http_non_rendering()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
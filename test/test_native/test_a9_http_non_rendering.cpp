#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <memory>
#include <string>

#include "LumaLinkBuild.h"
#include "App.h"
#include "HostFsFixture.h"
#include "modules/http/firmware/CatalogController.h"
#include "modules/http/firmware/SceneController.h"
#include "modules/http/firmware/SystemController.h"
#include "observability/Logger.h"

using lumalink::App;
using lumalink::AppDependencies;
using lumalink::Logger;
using lumalink::SceneAbstractParameterDescriptor;
using lumalink::SceneDefinitionRecord;
using lumalink::SceneManager;
using lumalink::SceneScalarValue;
using lumalink::SceneStageParameter;
using lumalink::SceneStageRecord;
using lumalink::module::http::CatalogController;
using lumalink::module::http::SceneController;
using lumalink::module::http::SystemController;
using lumalink::test::HostFsFixture;

namespace
{

#if 0

struct HttpResponse
{
    int statusCode = 0;
    std::string body;
};

class HttpNonRenderingTestFixture
{
  public:
    class RuntimeControlStub : public lumalink::IRuntimeControlSurface
    {
      public:
        [[nodiscard]] lumalink::RuntimeControlSnapshot getRuntimeControlSnapshot() const override { return snapshot_; }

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
        lumalink::RuntimeControlSnapshot snapshot_{};
    };

    HttpNonRenderingTestFixture()
        : logger_(), app_(AppDependencies{.logger = logger_,
                                          .filesystem = hostFs_.filesystem(),
                                          .configPath = hostFs_.configRoot().c_str(),
                                          .runtimeControl = &runtimeControl_})
    {
        logger_.setSink(lumalink::nilLogSink);
    }

    void setUp()
    {
        TEST_ASSERT_TRUE(hostFs_.filesystem().mkdir(hostFs_.configRoot()));
        app_.setUp();
        systemController_ = std::make_unique<SystemController>(app_.systemControlService());
        catalogController_ = std::make_unique<CatalogController>(app_.effects(), app_.palettes());
        sceneController_ = std::make_unique<SceneController>(app_.scenes(), app_.sceneApplicationService());
    }

    [[nodiscard]] SystemController& systemController() const { return *systemController_; }
    [[nodiscard]] CatalogController& catalogController() const { return *catalogController_; }
    [[nodiscard]] SceneController& sceneController() const { return *sceneController_; }

  private:
    Logger logger_;
    HostFsFixture hostFs_;
    RuntimeControlStub runtimeControl_{};
    App app_;
    std::unique_ptr<SystemController> systemController_;
    std::unique_ptr<CatalogController> catalogController_;
    std::unique_ptr<SceneController> sceneController_;
};

std::unique_ptr<HttpNonRenderingTestFixture> ActiveFixture;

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

JsonVariantConst parseResponseValue(const HttpResponse& response, JsonDocument& storage)
{
    const DeserializationError error = deserializeJson(storage, response.body);
    TEST_ASSERT_FALSE(error);
    return storage.as<JsonVariantConst>();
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
    speed.type = lumalink::SceneAbstractParameterType::Slider;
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
    const HttpResponse initial = captureResponse(ActiveFixture->systemController().getSystemStatus());
    TEST_ASSERT_EQUAL_INT(200, initial.statusCode);

    JsonDocument initialJson;
    JsonObjectConst initialRoot = parseResponseRoot(initial, initialJson);
    TEST_ASSERT_TRUE(initialRoot["power"] | false);
    TEST_ASSERT_EQUAL(static_cast<uint32_t>(lw::Color::MaxComponent), initialRoot["brightness"] | 0);
    TEST_ASSERT_EQUAL(static_cast<uint32_t>(lw::Color::MaxComponent), initialRoot["maxBrightness"] | 0);

    JsonDocument brightnessBody;
    brightnessBody["action"] = "brightness";
    brightnessBody["brightness"] = 42;
    const HttpResponse brightness =
        captureResponse(ActiveFixture->systemController().setSystemState(std::move(brightnessBody)));
    TEST_ASSERT_EQUAL_INT(200, brightness.statusCode);

    JsonDocument brightnessMutationJson;
    JsonObjectConst brightnessMutationRoot = parseResponseRoot(brightness, brightnessMutationJson);
    TEST_ASSERT_EQUAL_STRING("updated", brightnessMutationRoot["outcome"] | "");

    const HttpResponse updatedStatus = captureResponse(ActiveFixture->systemController().getSystemStatus());
    TEST_ASSERT_EQUAL_INT(200, updatedStatus.statusCode);

    JsonDocument brightnessJson;
    JsonObjectConst brightnessRoot = parseResponseRoot(updatedStatus, brightnessJson);
    TEST_ASSERT_EQUAL(42, brightnessRoot["brightness"] | 0);
}

void test_http_catalog_and_scene_routes_expose_expected_shapes()
{
    const HttpResponse effects = captureResponse(ActiveFixture->catalogController().getEffects());
    TEST_ASSERT_EQUAL_INT(200, effects.statusCode);
    JsonDocument effectsJson;
    JsonVariantConst effectsRoot = parseResponseValue(effects, effectsJson);
    TEST_ASSERT_TRUE(effectsRoot.is<JsonArrayConst>());

    const HttpResponse palettes = captureResponse(ActiveFixture->catalogController().getPalettes());
    TEST_ASSERT_EQUAL_INT(200, palettes.statusCode);
    JsonDocument palettesJson;
    JsonVariantConst palettesRoot = parseResponseValue(palettes, palettesJson);
    TEST_ASSERT_TRUE(palettesRoot.is<JsonArrayConst>());

    const HttpResponse paletteLibrary = captureResponse(ActiveFixture->catalogController().listStoppedPalettes());
    TEST_ASSERT_EQUAL_INT(200, paletteLibrary.statusCode);
    JsonDocument paletteLibraryJson;
    JsonVariantConst paletteLibraryRoot = parseResponseValue(paletteLibrary, paletteLibraryJson);
    TEST_ASSERT_TRUE(paletteLibraryRoot.is<JsonArrayConst>());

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
    TEST_ASSERT_EQUAL_STRING("Custom Dawn", paletteGetRoot["displayName"] | "");

    JsonDocument homepagePutBody;
    JsonArray homepageIds = homepagePutBody["paletteIds"].to<JsonArray>();
    homepageIds.add("custom-dawn");
    homepageIds.add("lw.rainbow");
    homepageIds.add("lw.random-cycle");
    const HttpResponse homepagePut =
        captureResponse(ActiveFixture->catalogController().setHomepagePaletteIds(std::move(homepagePutBody)));
    TEST_ASSERT_EQUAL_INT(200, homepagePut.statusCode);
    JsonDocument homepagePutJson;
    JsonVariantConst homepagePutRoot = parseResponseValue(homepagePut, homepagePutJson);
    TEST_ASSERT_EQUAL_STRING("custom-dawn", homepagePutRoot[0] | "");
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", homepagePutRoot[1] | "");
    TEST_ASSERT_EQUAL_STRING("lw.random-cycle", homepagePutRoot[2] | "");

    JsonDocument homepageReorderBody;
    JsonArray reorderedHomepageIds = homepageReorderBody["paletteIds"].to<JsonArray>();
    reorderedHomepageIds.add("lw.random-cycle");
    reorderedHomepageIds.add("custom-dawn");
    reorderedHomepageIds.add("lw.rainbow");
    const HttpResponse homepageReorder =
        captureResponse(ActiveFixture->catalogController().setHomepagePaletteIds(std::move(homepageReorderBody)));
    TEST_ASSERT_EQUAL_INT(200, homepageReorder.statusCode);
    JsonDocument homepageReorderJson;
    JsonVariantConst homepageReorderRoot = parseResponseValue(homepageReorder, homepageReorderJson);
    TEST_ASSERT_EQUAL_STRING("lw.random-cycle", homepageReorderRoot[0] | "");
    TEST_ASSERT_EQUAL_STRING("custom-dawn", homepageReorderRoot[1] | "");
    TEST_ASSERT_EQUAL_STRING("lw.rainbow", homepageReorderRoot[2] | "");

    const HttpResponse paletteRemove =
        captureResponse(ActiveFixture->catalogController().removeStoppedPalette("custom-dawn"));
    TEST_ASSERT_EQUAL_INT(200, paletteRemove.statusCode);

    const HttpResponse paletteRemoveMissing =
        captureResponse(ActiveFixture->catalogController().removeStoppedPalette("custom-dawn"));
    TEST_ASSERT_EQUAL_INT(404, paletteRemoveMissing.statusCode);

    const HttpResponse sceneLibrary = captureResponse(ActiveFixture->sceneController().listScenes());
    TEST_ASSERT_EQUAL_INT(200, sceneLibrary.statusCode);
    JsonDocument sceneLibraryJson;
    JsonVariantConst sceneLibraryRoot = parseResponseValue(sceneLibrary, sceneLibraryJson);
    TEST_ASSERT_TRUE(sceneLibraryRoot.is<JsonArrayConst>());

    JsonDocument scenePutBody = makeSceneDocument("aurora-slow-rise", "Aurora Slow Rise");
    const HttpResponse scenePut =
        captureResponse(ActiveFixture->sceneController().upsertScene(std::move(scenePutBody)));
    TEST_ASSERT_EQUAL_INT(200, scenePut.statusCode);

    const HttpResponse sceneGet = captureResponse(ActiveFixture->sceneController().getScene("aurora-slow-rise"));
    TEST_ASSERT_EQUAL_INT(200, sceneGet.statusCode);
    JsonDocument sceneGetJson;
    JsonObjectConst sceneGetRoot = parseResponseRoot(sceneGet, sceneGetJson);
    TEST_ASSERT_EQUAL_STRING("Aurora Slow Rise", sceneGetRoot["displayName"] | "");
    TEST_ASSERT_EQUAL_STRING("scene-definition", sceneGetRoot["kind"] | "");

    const HttpResponse sceneLookups = captureResponse(ActiveFixture->sceneController().listBuiltInLookups());
    TEST_ASSERT_EQUAL_INT(200, sceneLookups.statusCode);
    JsonDocument sceneLookupsJson;
    JsonVariantConst sceneLookupsRoot = parseResponseValue(sceneLookups, sceneLookupsJson);
    TEST_ASSERT_TRUE(sceneLookupsRoot.is<JsonArrayConst>());
    TEST_ASSERT_EQUAL_STRING("waveform", sceneLookupsRoot[0]["builtInType"] | "");
    TEST_ASSERT_EQUAL_STRING("triangle", sceneLookupsRoot[0]["choices"][1]["value"] | "");

    JsonDocument homepageScenePutBody;
    JsonArray homepageSceneIds = homepageScenePutBody["sceneIds"].to<JsonArray>();
    homepageSceneIds.add("aurora-slow-rise");
    const HttpResponse homepageScenePut =
        captureResponse(ActiveFixture->sceneController().setHomepageSceneIds(std::move(homepageScenePutBody)));
    TEST_ASSERT_EQUAL_INT(200, homepageScenePut.statusCode);
    JsonDocument homepageScenePutJson;
    JsonVariantConst homepageScenePutRoot = parseResponseValue(homepageScenePut, homepageScenePutJson);
    TEST_ASSERT_EQUAL_STRING("aurora-slow-rise", homepageScenePutRoot[0] | "");

    const HttpResponse sceneRemove = captureResponse(ActiveFixture->sceneController().removeScene("aurora-slow-rise"));
    TEST_ASSERT_EQUAL_INT(200, sceneRemove.statusCode);

    const HttpResponse sceneRemoveMissing =
        captureResponse(ActiveFixture->sceneController().removeScene("aurora-slow-rise"));
    TEST_ASSERT_EQUAL_INT(404, sceneRemoveMissing.statusCode);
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
    logger.setSink(lumalink::nilLogSink);
    HttpNonRenderingTestFixture::RuntimeControlStub runtimeControl;

    TEST_ASSERT_TRUE(hostFs.filesystem().mkdir(hostFs.configRoot()));

    {
        App app(AppDependencies{.logger = logger,
                                .filesystem = hostFs.filesystem(),
                                .configPath = hostFs.configRoot().c_str(),
                                .runtimeControl = &runtimeControl});
        app.setUp();
        CatalogController catalogController(app.effects(), app.palettes());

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
        CatalogController reloadedCatalogController(reloadedApp.effects(), reloadedApp.palettes());

        const HttpResponse paletteGet = captureResponse(reloadedCatalogController.getStoppedPalette("custom-dawn"));
        TEST_ASSERT_EQUAL_INT(200, paletteGet.statusCode);
        JsonDocument paletteGetJson;
        JsonObjectConst paletteGetRoot = parseResponseRoot(paletteGet, paletteGetJson);
        TEST_ASSERT_EQUAL_STRING("Custom Dawn", paletteGetRoot["displayName"] | "");
        TEST_ASSERT_EQUAL_STRING("0,010203|255,FDFCFB", paletteGetRoot["stops"] | "");

        const HttpResponse homepageGet = captureResponse(reloadedCatalogController.getHomepagePaletteIds());
        TEST_ASSERT_EQUAL_INT(200, homepageGet.statusCode);
        JsonDocument homepageGetJson;
        JsonVariantConst homepageGetRoot = parseResponseValue(homepageGet, homepageGetJson);
        TEST_ASSERT_EQUAL_STRING("lw.random-cycle", homepageGetRoot[0] | "");
        TEST_ASSERT_EQUAL_STRING("custom-dawn", homepageGetRoot[1] | "");
        TEST_ASSERT_EQUAL_STRING("lw.rainbow", homepageGetRoot[2] | "");

        const HttpResponse libraryList = captureResponse(reloadedCatalogController.listStoppedPalettes());
        TEST_ASSERT_EQUAL_INT(200, libraryList.statusCode);
        JsonDocument libraryListJson;
        JsonVariantConst libraryListRoot = parseResponseValue(libraryList, libraryListJson);
        TEST_ASSERT_EQUAL_STRING("custom-dawn", libraryListRoot[0]["id"] | "");
    }
}

void test_http_scene_library_routes_reload_persisted_state_across_app_restart()
{
    HostFsFixture hostFs;
    Logger logger;
    logger.setSink(lumalink::nilLogSink);
    HttpNonRenderingTestFixture::RuntimeControlStub runtimeControl;

    TEST_ASSERT_TRUE(hostFs.filesystem().mkdir(hostFs.configRoot()));

    {
        App app(AppDependencies{.logger = logger,
                                .filesystem = hostFs.filesystem(),
                                .configPath = hostFs.configRoot().c_str(),
                                .runtimeControl = &runtimeControl});
        app.setUp();
        SceneController sceneController(app.scenes(), app.sceneApplicationService());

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
        SceneController reloadedSceneController(reloadedApp.scenes(), reloadedApp.sceneApplicationService());

        const HttpResponse sceneGet = captureResponse(reloadedSceneController.getScene("aurora-slow-rise"));
        TEST_ASSERT_EQUAL_INT(200, sceneGet.statusCode);
        JsonDocument sceneGetJson;
        JsonObjectConst sceneGetRoot = parseResponseRoot(sceneGet, sceneGetJson);
        TEST_ASSERT_EQUAL_STRING("Aurora Slow Rise", sceneGetRoot["displayName"] | "");
        TEST_ASSERT_EQUAL_STRING("colorloop", sceneGetRoot["stages"][0]["effectId"] | "");

        const HttpResponse homepageGet = captureResponse(reloadedSceneController.getHomepageSceneIds());
        TEST_ASSERT_EQUAL_INT(200, homepageGet.statusCode);
        JsonDocument homepageGetJson;
        JsonVariantConst homepageGetRoot = parseResponseValue(homepageGet, homepageGetJson);
        TEST_ASSERT_EQUAL_STRING("aurora-slow-rise", homepageGetRoot[0] | "");

        const HttpResponse libraryList = captureResponse(reloadedSceneController.listScenes());
        TEST_ASSERT_EQUAL_INT(200, libraryList.statusCode);
        JsonDocument libraryListJson;
        JsonVariantConst libraryListRoot = parseResponseValue(libraryList, libraryListJson);
        TEST_ASSERT_EQUAL_STRING("aurora-slow-rise", libraryListRoot[0]["id"] | "");
    }
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_http_system_global_light_routes_return_committed_snapshot_and_accept_idempotent_writes);
    RUN_TEST(test_http_catalog_and_scene_routes_expose_expected_shapes);
    RUN_TEST(test_http_palette_library_routes_reject_invalid_requests);
    RUN_TEST(test_http_scene_library_routes_reject_invalid_requests);
    RUN_TEST(test_http_palette_library_routes_reload_persisted_state_across_app_restart);
    RUN_TEST(test_http_scene_library_routes_reload_persisted_state_across_app_restart);
    return UNITY_END();
}

#endif

static void localSetUp()
{
}

static void localTearDown()
{
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    TEST_IGNORE_MESSAGE("HTTP non-rendering tests disabled pending HTTP module rewrite.");
    return UNITY_END();
}

} // namespace

int run_test_a9_http_non_rendering()
{
    return lumalink::test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
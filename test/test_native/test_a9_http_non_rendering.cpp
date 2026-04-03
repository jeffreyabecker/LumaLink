#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <memory>
#include <string>

#include "App.h"
#include "HostFsFixture.h"
#include "modules/http/firmware/HttpCatalogController.h"
#include "modules/http/firmware/HttpCatalogService.h"
#include "modules/http/firmware/HttpOpenApiController.h"
#include "modules/http/firmware/HttpPresetController.h"
#include "modules/http/firmware/HttpPresetService.h"
#include "modules/http/firmware/HttpSystemController.h"
#include "modules/http/firmware/HttpSystemService.h"
#include "observability/Logger.h"

#include <httpadv/v1/transport/ByteStream.h>

using PicoLED::App;
using PicoLED::AppDependencies;
using PicoLED::HttpCatalogController;
using PicoLED::HttpCatalogService;
using PicoLED::HttpOpenApiController;
using PicoLED::HttpPresetController;
using PicoLED::HttpPresetService;
using PicoLED::HttpSystemController;
using PicoLED::HttpSystemService;
using PicoLED::Logger;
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
        systemService_ =
            std::make_unique<HttpSystemService>(app_.renderingManager(), app_.hardwareManager(), &runtimeControl_);
        catalogService_ = std::make_unique<HttpCatalogService>(app_.effects(), app_.palettes());
        presetService_ = std::make_unique<HttpPresetService>(app_.presetValueStore());
        systemController_ = std::make_unique<HttpSystemController>(*systemService_);
        catalogController_ = std::make_unique<HttpCatalogController>(*catalogService_);
        presetController_ = std::make_unique<HttpPresetController>(*presetService_);
    }

    [[nodiscard]] HttpSystemController& systemController() const { return *systemController_; }
    [[nodiscard]] HttpCatalogController& catalogController() const { return *catalogController_; }
    [[nodiscard]] HttpPresetController& presetController() const { return *presetController_; }

  private:
    Logger logger_;
    HostFsFixture hostFs_;
    RuntimeControlStub runtimeControl_{};
    App app_;
    std::unique_ptr<HttpSystemService> systemService_;
    std::unique_ptr<HttpCatalogService> catalogService_;
    std::unique_ptr<HttpPresetService> presetService_;
    std::unique_ptr<HttpSystemController> systemController_;
    std::unique_ptr<HttpCatalogController> catalogController_;
    std::unique_ptr<HttpPresetController> presetController_;
};

std::unique_ptr<HttpNonRenderingTestFixture> ActiveFixture;

HttpResponse captureResponse(HttpServerAdvanced::HandlerResult result)
{
    TEST_ASSERT_TRUE(result.isResponse());
    TEST_ASSERT_NOT_NULL(result.get());

    HttpResponse response;
    response.statusCode = static_cast<int>(result.get()->status());

    std::unique_ptr<httpadv::v1::transport::IByteSource> body = result.get()->getBody();
    if (body != nullptr)
    {
        response.body = httpadv::v1::transport::ReadAsStdString(*body);
    }

    return response;
}

JsonObjectConst parseResponseRoot(const HttpResponse& response, JsonDocument& storage)
{
    const DeserializationError error = deserializeJson(storage, response.body);
    TEST_ASSERT_FALSE(error);
    return storage.as<JsonObjectConst>();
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
    TEST_ASSERT_EQUAL(static_cast<uint32_t>(PicoLED::Color::MaxComponent), initialRoot["brightness"] | 0);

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

void test_http_catalog_and_preset_routes_expose_expected_shapes()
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

void test_http_openapi_route_returns_emitted_contract_document()
{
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

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_http_system_global_light_routes_return_committed_snapshot_and_accept_idempotent_writes);
    RUN_TEST(test_http_catalog_and_preset_routes_expose_expected_shapes);
    RUN_TEST(test_http_openapi_route_returns_emitted_contract_document);
    return UNITY_END();
}

} // namespace

int run_test_a9_http_non_rendering()
{
    return PicoLED::Test::runConsolidatedSuite(localSetUp, localTearDown, runUnitySuite);
}
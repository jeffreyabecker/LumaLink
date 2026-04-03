#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <memory>
#include <string>

#include "App.h"
#include "HostFsFixture.h"
#include "modules/http/firmware/HttpCatalogController.h"
#include "modules/http/firmware/HttpCatalogService.h"
#include "modules/http/firmware/HttpOpenApiAccessorImpl.h"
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
using PicoLED::HttpOpenApiAccessorImpl;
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

void test_http_openapi_accessor_merges_methods_and_components_into_composed_document()
{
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
    HttpOpenApiAccessorImpl accessor;
    TEST_ASSERT_TRUE(ActiveFixture->catalogController().registerOpenApi(&accessor));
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
        "#/components/schemas/PresetMutationResponse",
        paths["/api/presets/value"]["put"]["responses"]["200"]["content"]["application/json"]["schema"]["$ref"] | "");
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_http_system_global_light_routes_return_committed_snapshot_and_accept_idempotent_writes);
    RUN_TEST(test_http_catalog_and_preset_routes_expose_expected_shapes);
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
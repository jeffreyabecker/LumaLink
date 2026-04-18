#include "ConsolidatedNativeSuite.h"

#include <unity.h>

#include <ArduinoJson.h>

#include <limits>
#include <memory>

#include "ConfigurationManager.h"
#include "HostFsFixture.h"
#include "modules/effects_core/firmware/CatalogManager.h"

using lumalink::effects::CatalogManager;
using lumalink::effects::EffectRegistration;
using lumalink::render::BaseEffect;
using lumalink::test::HostFsFixture;

namespace
{

struct TestSettings
{
    int32_t speed = 0;
    bool enabled = false;
};

using TestSettingsSpec =
    lumalink::json::spec::object<lumalink::json::spec::field<"speed", lumalink::json::spec::integer<>>,
                                 lumalink::json::spec::field<"enabled", lumalink::json::spec::boolean<>>>;

class TestEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x54454646u;

        explicit TestEffect(const uint32_t scheduleHint) : scheduleHint_(scheduleHint) {}

    uint32_t typeCode() const override { return SyncTypeCode; }

    uint32_t computeScheduleHint(const lumalink::render::EffectRenderingContext&) const override
    {
        return scheduleHint_;
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>&, lumalink::RuntimePaletteInterface&,
                      const lumalink::render::EffectRenderingContext&) override
    {
    }

  private:
        uint32_t scheduleHint_ = std::numeric_limits<uint32_t>::max();
};

EffectRegistration makeRegistration()
{
    EffectRegistration registration;
    registration.id = "effects.test.solid";
    registration.displayName = "Test Solid";
    registration.sourceModule = "effects.test";
    registration.description = "Simple test registration";
    registration.tags = "core,test,solid";
    registration.getJsonSchema = []() -> JsonDocument
    {
        JsonDocument schema;
        JsonObject root = schema.to<JsonObject>();
        root["type"] = "object";
        root["additionalProperties"] = false;

        JsonObject properties = root["properties"].to<JsonObject>();

        JsonObject speed = properties["speed"].to<JsonObject>();
        speed["type"] = "integer";
        speed["title"] = "Speed";
        speed["icon"] = "gauge";
        speed["default"] = 64;
        speed["minimum"] = 1;
        speed["maximum"] = 255;
        speed["unit"] = "ticks";

        JsonObject blendAmount = properties["blendAmount"].to<JsonObject>();
        blendAmount["type"] = "number";
        blendAmount["title"] = "Blend Amount";
        blendAmount["icon"] = "blend";
        blendAmount["default"] = 0.5F;
        blendAmount["minimum"] = 0.0F;
        blendAmount["maximum"] = 1.0F;
        blendAmount["unit"] = "ratio";

        JsonObject mode = properties["mode"].to<JsonObject>();
        mode["type"] = "string";
        mode["title"] = "Mode";
        mode["icon"] = "switches";
        mode["default"] = "steady";
        JsonArray modeEnum = mode["enum"].to<JsonArray>();
        modeEnum.add("steady");
        modeEnum.add("pulse");

        JsonObject accentColor = properties["accentColor"].to<JsonObject>();
        accentColor["type"] = "string";
        accentColor["title"] = "Accent Color";
        accentColor["icon"] = "palette";
        accentColor["default"] = "#FF8800";

        return schema;
    };
    registration.validateParameters = lumalink::effects::makeTypedParameterValidator<TestSettings, TestSettingsSpec>();
    registration.factory = []() -> lumalink::render::BaseEffectPtr { return std::make_unique<TestEffect>(17); };
    return registration;
}

} // namespace

void test_effect_manager_registers_effects_and_exposes_factories()
{
    HostFsFixture fixture;
    lumalink::ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    CatalogManager catalogManager(configurationManager);

    EffectRegistration registration = makeRegistration();
    TEST_ASSERT_TRUE(catalogManager.registerEffect(registration));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(catalogManager.effects().size()));

    const EffectRegistration* stored = catalogManager.findEffect("effects.test.solid");
    TEST_ASSERT_NOT_NULL(stored);
    TEST_ASSERT_EQUAL_STRING("Test Solid", stored->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.test", stored->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,test,solid", stored->tags.c_str());
    JsonDocument schemaDocument = stored->getJsonSchema();
    const JsonObjectConst schema = schemaDocument.as<JsonObjectConst>();
    TEST_ASSERT_TRUE(!schema.isNull());
    TEST_ASSERT_EQUAL_STRING("object", schema["type"] | "");
    TEST_ASSERT_FALSE(schema["additionalProperties"] | true);

    const JsonObjectConst properties = schema["properties"].as<JsonObjectConst>();
    TEST_ASSERT_EQUAL_UINT32(4, properties.size());
    TEST_ASSERT_EQUAL_STRING("gauge", properties["speed"]["icon"] | "");
    TEST_ASSERT_EQUAL_STRING("integer", properties["speed"]["type"] | "");
    TEST_ASSERT_EQUAL_INT32(64, properties["speed"]["default"] | 0);
    TEST_ASSERT_EQUAL_STRING("number", properties["blendAmount"]["type"] | "");
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.5F, properties["blendAmount"]["default"] | 0.0F);
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.0F, properties["blendAmount"]["minimum"] | 0.0F);
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 1.0F, properties["blendAmount"]["maximum"] | 0.0F);
    TEST_ASSERT_EQUAL_STRING("string", properties["mode"]["type"] | "");
    TEST_ASSERT_EQUAL_STRING("palette", properties["accentColor"]["icon"] | "");
    TEST_ASSERT_EQUAL_STRING("#FF8800", properties["accentColor"]["default"] | "");

    auto effectA = stored->createInstance();
    auto effectB = stored->createInstance();
    TEST_ASSERT_NOT_NULL(effectA.get());
    TEST_ASSERT_NOT_NULL(effectB.get());
    TEST_ASSERT_NOT_EQUAL(effectA.get(), effectB.get());
}

void test_effect_registration_validates_typed_parameter_payloads()
{
    const EffectRegistration registration = makeRegistration();

    JsonDocument validParameters;
    JsonObject validObject = validParameters.to<JsonObject>();
    validObject["speed"] = 120;
    validObject["enabled"] = true;
    TEST_ASSERT_TRUE(registration.validateParameters(validParameters.as<JsonVariantConst>()).has_value());

    JsonDocument invalidParameters;
    JsonObject invalidObject = invalidParameters.to<JsonObject>();
    invalidObject["speed"] = "fast";
    invalidObject["enabled"] = true;
    TEST_ASSERT_FALSE(registration.validateParameters(invalidParameters.as<JsonVariantConst>()).has_value());
}

void test_default_object_validator_rejects_non_object_payloads()
{
    const auto validator = lumalink::effects::makeObjectParameterValidator();

    JsonDocument validParameters;
    validParameters.to<JsonObject>();
    TEST_ASSERT_TRUE(validator(validParameters.as<JsonVariantConst>()).has_value());

    JsonDocument invalidParameters;
    invalidParameters.set(7);
    TEST_ASSERT_FALSE(validator(invalidParameters.as<JsonVariantConst>()).has_value());
}

void test_effect_manager_rejects_invalid_and_duplicate_registrations()
{
    HostFsFixture fixture;
    lumalink::ConfigurationManager configurationManager(fixture.filesystem(), fixture.configRoot().c_str());
    CatalogManager catalogManager(configurationManager);

    EffectRegistration invalid;
    invalid.id = "effects.invalid";
    invalid.displayName = "Invalid";
    TEST_ASSERT_FALSE(catalogManager.registerEffect(std::move(invalid)));

    EffectRegistration missingSourceModule = makeRegistration();
    missingSourceModule.sourceModule.clear();
    TEST_ASSERT_FALSE(catalogManager.registerEffect(std::move(missingSourceModule)));

    EffectRegistration registration = makeRegistration();
    TEST_ASSERT_TRUE(catalogManager.registerEffect(registration));
    TEST_ASSERT_FALSE(catalogManager.registerEffect(std::move(registration)));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(catalogManager.effects().size()));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_effect_manager_registers_effects_and_exposes_factories);
    RUN_TEST(test_effect_registration_validates_typed_parameter_payloads);
    RUN_TEST(test_default_object_validator_rejects_non_object_payloads);
    RUN_TEST(test_effect_manager_rejects_invalid_and_duplicate_registrations);
    return UNITY_END();
}

int run_test_a4_effect_manager()
{
    return lumalink::test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
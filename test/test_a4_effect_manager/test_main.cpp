#include <unity.h>

#include <memory>
#include <variant>

#include "HostFsFixture.h"
#include "kernel/ConfigurationManager.h"
#include "kernel/EffectManager.h"

using PicoLED::ConfigurationManager;
using PicoLED::EffectManager;
using PicoLED::PixelView;
using PicoLED::Render::BaseEffect;
using PicoLED::Render::EffectPaletteApplicationMode;
using PicoLED::Render::EffectParameterControlType;
using PicoLED::Render::EffectParameterDescriptor;
using PicoLED::Render::EffectParameterNumericValue;
using PicoLED::Render::EffectParameterOption;
using PicoLED::Render::EffectParameterValue;
using PicoLED::Render::EffectParameterValueType;
using PicoLED::Render::EffectRegistration;
using PicoLED::Test::HostFsFixture;

namespace
{

class TestEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x54454646u;

    explicit TestEffect(const uint32_t defaultFrameDelayMs) : BaseEffect(defaultFrameDelayMs) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

  protected:
    uint32_t renderEffect(PixelView&, PicoLED::RuntimePaletteInterface&, uint32_t) override
    {
        return defaultFrameDelayMs();
    }
};

EffectRegistration makeRegistration()
{
    EffectRegistration registration;
    registration.id = "effects.test.solid";
    registration.displayName = "Test Solid";
    registration.sourceModule = "effects.test";
    registration.description = "Simple test registration";
    registration.tags = "core,test,solid";
    registration.palette.required = true;
    registration.palette.applicationMode = EffectPaletteApplicationMode::BlendWithParameters;
    registration.palette.allowsPaletteSelection = true;

    EffectParameterDescriptor speed;
    speed.id = "speed";
    speed.displayName = "Speed";
    speed.icon = "gauge";
    speed.valueType = EffectParameterValueType::Integer;
    speed.controlType = EffectParameterControlType::Slider;
    speed.initialValue = EffectParameterValue{int32_t{64}};
    speed.minValue = 1;
    speed.maxValue = 255;
    speed.unit = "ticks";

    EffectParameterDescriptor blendAmount;
    blendAmount.id = "blendAmount";
    blendAmount.displayName = "Blend Amount";
    blendAmount.icon = "blend";
    blendAmount.valueType = EffectParameterValueType::Float;
    blendAmount.controlType = EffectParameterControlType::Numeric;
    blendAmount.initialValue = EffectParameterValue{0.5F};
    blendAmount.minValue = EffectParameterNumericValue{0.0F};
    blendAmount.maxValue = EffectParameterNumericValue{1.0F};
    blendAmount.unit = "ratio";

    EffectParameterDescriptor mode;
    mode.id = "mode";
    mode.displayName = "Mode";
    mode.icon = "switches";
    mode.valueType = EffectParameterValueType::Enum;
    mode.controlType = EffectParameterControlType::Select;
    mode.initialValue = EffectParameterValue{std::string{"steady"}};
    mode.options = {
        EffectParameterOption{.id = "steady", .displayName = "Steady"},
        EffectParameterOption{.id = "pulse", .displayName = "Pulse"},
    };

    EffectParameterDescriptor accentColor;
    accentColor.id = "accentColor";
    accentColor.displayName = "Accent Color";
    accentColor.icon = "palette";
    accentColor.valueType = EffectParameterValueType::Color;
    accentColor.controlType = EffectParameterControlType::ColorPicker;
    accentColor.initialValue = EffectParameterValue{std::string{"#FF8800"}};

    registration.parameters.push_back(std::move(speed));
    registration.parameters.push_back(std::move(blendAmount));
    registration.parameters.push_back(std::move(mode));
    registration.parameters.push_back(std::move(accentColor));
    registration.factory = []() -> PicoLED::Render::BaseEffectPtr { return std::make_unique<TestEffect>(17); };
    return registration;
}

EffectRegistration makeRegistrationWithId(const char* effectId, const char* sourceModule)
{
    EffectRegistration registration = makeRegistration();
    registration.id = effectId;
    registration.sourceModule = sourceModule;
    registration.displayName = effectId;
    return registration;
}

} // namespace

void setUp()
{
}

void tearDown()
{
}

void test_effect_manager_requires_configuration_manager_ready_before_begin()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);

    TEST_ASSERT_FALSE(effectManager.begin());
    TEST_ASSERT_FALSE(effectManager.ready());
    TEST_ASSERT_FALSE(effectManager.registerEffect(makeRegistration()));
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(effectManager.registrationCount()));
    TEST_ASSERT_NULL(effectManager.find("effects.test.solid"));
    TEST_ASSERT_FALSE(effectManager.unregisterEffect("effects.test.solid"));
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(effectManager.unregisterEffectsFromModule("effects.test")));
}

void test_effect_manager_registers_effects_and_exposes_factories()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(effectManager.ready());

    EffectRegistration registration = makeRegistration();
    TEST_ASSERT_TRUE(effectManager.registerEffect(registration));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectManager.registrationCount()));
    TEST_ASSERT_EQUAL_UINT32(1, effectManager.catalogVersion());

    const EffectRegistration* stored = effectManager.find("effects.test.solid");
    TEST_ASSERT_NOT_NULL(stored);
    TEST_ASSERT_EQUAL_STRING("Test Solid", stored->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("core,test,solid", stored->tags.c_str());
    TEST_ASSERT_TRUE(stored->palette.required);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectPaletteApplicationMode::BlendWithParameters),
                            static_cast<uint8_t>(stored->palette.applicationMode));
    TEST_ASSERT_EQUAL_UINT32(4, static_cast<uint32_t>(stored->parameters.size()));
    TEST_ASSERT_EQUAL_STRING("gauge", stored->parameters[0].icon.c_str());
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterControlType::Slider),
                            static_cast<uint8_t>(stored->parameters[0].controlType));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterValueType::Float),
                            static_cast<uint8_t>(stored->parameters[1].valueType));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterControlType::Numeric),
                            static_cast<uint8_t>(stored->parameters[1].controlType));
    TEST_ASSERT_TRUE(std::holds_alternative<float>(stored->parameters[1].initialValue));
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.5F, std::get<float>(stored->parameters[1].initialValue));
    TEST_ASSERT_TRUE(std::holds_alternative<float>(stored->parameters[1].minValue));
    TEST_ASSERT_TRUE(std::holds_alternative<float>(stored->parameters[1].maxValue));
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.0F, std::get<float>(stored->parameters[1].minValue));
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 1.0F, std::get<float>(stored->parameters[1].maxValue));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterControlType::Select),
                            static_cast<uint8_t>(stored->parameters[2].controlType));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterValueType::Color),
                            static_cast<uint8_t>(stored->parameters[3].valueType));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(EffectParameterControlType::ColorPicker),
                            static_cast<uint8_t>(stored->parameters[3].controlType));
    TEST_ASSERT_EQUAL_STRING("palette", stored->parameters[3].icon.c_str());
    TEST_ASSERT_TRUE(std::holds_alternative<std::string>(stored->parameters[3].initialValue));
    TEST_ASSERT_EQUAL_STRING("#FF8800", std::get<std::string>(stored->parameters[3].initialValue).c_str());

    auto effectA = stored->createInstance();
    auto effectB = stored->createInstance();
    TEST_ASSERT_NOT_NULL(effectA.get());
    TEST_ASSERT_NOT_NULL(effectB.get());
    TEST_ASSERT_NOT_EQUAL(effectA.get(), effectB.get());
}

void test_effect_manager_register_effect_from_module_stamps_source_module_and_rejects_mismatch()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());

    EffectRegistration registration = makeRegistration();
    registration.id = "effects.test.module-owned";
    registration.displayName = "Module Owned";
    registration.sourceModule.clear();

    TEST_ASSERT_TRUE(effectManager.registerEffectFromModule("effects.alpha", registration));

    const EffectRegistration* stored = effectManager.find("effects.test.module-owned");
    TEST_ASSERT_NOT_NULL(stored);
    TEST_ASSERT_EQUAL_STRING("effects.alpha", stored->sourceModule.c_str());

    EffectRegistration mismatched = makeRegistration();
    mismatched.id = "effects.test.mismatch";
    mismatched.displayName = "Mismatch";
    mismatched.sourceModule = "effects.beta";
    TEST_ASSERT_FALSE(effectManager.registerEffectFromModule("effects.alpha", std::move(mismatched)));
    TEST_ASSERT_NULL(effectManager.find("effects.test.mismatch"));
}

void test_effect_manager_rejects_invalid_and_duplicate_registrations()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());

    EffectRegistration invalid;
    invalid.id = "effects.invalid";
    invalid.displayName = "Invalid";
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(invalid)));
    TEST_ASSERT_EQUAL_UINT32(0, effectManager.catalogVersion());

    EffectRegistration missingSourceModule = makeRegistration();
    missingSourceModule.sourceModule.clear();
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(missingSourceModule)));
    TEST_ASSERT_EQUAL_UINT32(0, effectManager.catalogVersion());

    EffectRegistration invalidControlMetadata = makeRegistration();
    invalidControlMetadata.id = "effects.invalid.control";
    invalidControlMetadata.displayName = "Invalid Control";
    invalidControlMetadata.parameters[0].controlType = EffectParameterControlType::ColorPicker;
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(invalidControlMetadata)));
    TEST_ASSERT_EQUAL_UINT32(0, effectManager.catalogVersion());

    EffectRegistration missingPaletteParticipation = makeRegistration();
    missingPaletteParticipation.id = "effects.invalid.palette";
    missingPaletteParticipation.displayName = "Invalid Palette";
    missingPaletteParticipation.palette.required = false;
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(missingPaletteParticipation)));
    TEST_ASSERT_EQUAL_UINT32(0, effectManager.catalogVersion());

    EffectRegistration registration = makeRegistration();
    TEST_ASSERT_TRUE(effectManager.registerEffect(registration));
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(registration)));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectManager.registrationCount()));
    TEST_ASSERT_EQUAL_UINT32(1, effectManager.catalogVersion());
}

void test_effect_manager_unregister_updates_catalog_version()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeRegistration()));

    TEST_ASSERT_FALSE(effectManager.unregisterEffect("effects.missing"));
    TEST_ASSERT_EQUAL_UINT32(1, effectManager.catalogVersion());
    TEST_ASSERT_TRUE(effectManager.unregisterEffect("effects.test.solid"));
    TEST_ASSERT_EQUAL_UINT32(2, effectManager.catalogVersion());
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(effectManager.registrationCount()));
    TEST_ASSERT_NULL(effectManager.find("effects.test.solid"));
}

void test_effect_manager_unregisters_module_slice_with_single_version_bump()
{
    HostFsFixture fixture;
    ConfigurationManager configurationManager(fixture.filesystem(), "/config");
    EffectManager effectManager(configurationManager);

    TEST_ASSERT_TRUE(configurationManager.begin());
    TEST_ASSERT_TRUE(effectManager.begin());
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeRegistrationWithId("effects.test.one", "effects.alpha")));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeRegistrationWithId("effects.test.two", "effects.alpha")));
    TEST_ASSERT_TRUE(effectManager.registerEffect(makeRegistrationWithId("effects.test.three", "effects.beta")));
    TEST_ASSERT_EQUAL_UINT32(3, static_cast<uint32_t>(effectManager.registrationCount()));
    TEST_ASSERT_EQUAL_UINT32(3, effectManager.catalogVersion());

    TEST_ASSERT_EQUAL_UINT32(2, static_cast<uint32_t>(effectManager.unregisterEffectsFromModule("effects.alpha")));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectManager.registrationCount()));
    TEST_ASSERT_NULL(effectManager.find("effects.test.one"));
    TEST_ASSERT_NULL(effectManager.find("effects.test.two"));
    TEST_ASSERT_NOT_NULL(effectManager.find("effects.test.three"));
    TEST_ASSERT_EQUAL_UINT32(4, effectManager.catalogVersion());

    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(effectManager.unregisterEffectsFromModule("effects.missing")));
    TEST_ASSERT_EQUAL_UINT32(4, effectManager.catalogVersion());
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_effect_manager_requires_configuration_manager_ready_before_begin);
    RUN_TEST(test_effect_manager_registers_effects_and_exposes_factories);
    RUN_TEST(test_effect_manager_register_effect_from_module_stamps_source_module_and_rejects_mismatch);
    RUN_TEST(test_effect_manager_rejects_invalid_and_duplicate_registrations);
    RUN_TEST(test_effect_manager_unregister_updates_catalog_version);
    RUN_TEST(test_effect_manager_unregisters_module_slice_with_single_version_bump);
    return UNITY_END();
}
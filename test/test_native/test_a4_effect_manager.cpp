#include "../support/include/ConsolidatedNativeSuite.h"

#include <unity.h>

#include <memory>
#include <variant>

#include "kernel/EffectManager.h"

using LumaLink::EffectManager;
using LumaLink::Render::BaseEffect;
using LumaLink::Render::EffectParameterControlType;
using LumaLink::Render::EffectParameterDescriptor;
using LumaLink::Render::EffectParameterNumericValue;
using LumaLink::Render::EffectParameterOption;
using LumaLink::Render::EffectParameterValue;
using LumaLink::Render::EffectParameterValueType;
using LumaLink::Render::EffectRegistration;

namespace
{

class TestEffect : public BaseEffect
{
  public:
    static constexpr uint32_t SyncTypeCode = 0x54454646u;

    explicit TestEffect(const uint32_t scheduleHint = 1) : scheduleHint_(scheduleHint) {}

    [[nodiscard]] uint32_t typeCode() const override { return SyncTypeCode; }

    [[nodiscard]] uint32_t computeScheduleHint(const LumaLink::Render::EffectRenderingContext&) const override
    {
        return scheduleHint_;
    }

  protected:
    void renderEffect(lw::PixelView<lw::Color>&, LumaLink::RuntimePaletteInterface&,
                      const LumaLink::Render::EffectRenderingContext&) override
    {
    }

  private:
    uint32_t scheduleHint_ = 1;
};

EffectRegistration makeRegistration()
{
    EffectRegistration registration;
    registration.id = "effects.test.solid";
    registration.displayName = "Test Solid";
    registration.sourceModule = "effects.test";
    registration.description = "Simple test registration";
    registration.tags = "core,test,solid";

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
        EffectParameterOption{"steady", "Steady"},
        EffectParameterOption{"pulse", "Pulse"},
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
    registration.factory = []() -> LumaLink::Render::BaseEffectPtr { return std::make_unique<TestEffect>(17); };
    return registration;
}

} // namespace

void test_effect_manager_starts_empty_and_returns_missing_lookup()
{
    EffectManager effectManager;

    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(effectManager.registrations().size()));
    TEST_ASSERT_NULL(effectManager.find("effects.test.missing"));
}

void test_effect_manager_registers_effects_and_exposes_factories()
{
    EffectManager effectManager;

    EffectRegistration registration = makeRegistration();
    TEST_ASSERT_TRUE(effectManager.registerEffect(registration));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectManager.registrations().size()));

    const EffectRegistration* stored = effectManager.find("effects.test.solid");
    TEST_ASSERT_NOT_NULL(stored);
    TEST_ASSERT_EQUAL_STRING("Test Solid", stored->displayName.c_str());
    TEST_ASSERT_EQUAL_STRING("effects.test", stored->sourceModule.c_str());
    TEST_ASSERT_EQUAL_STRING("core,test,solid", stored->tags.c_str());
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

void test_effect_manager_rejects_invalid_and_duplicate_registrations()
{
    EffectManager effectManager;

    EffectRegistration invalid;
    invalid.id = "effects.invalid";
    invalid.displayName = "Invalid";
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(invalid)));

    EffectRegistration missingSourceModule = makeRegistration();
    missingSourceModule.sourceModule.clear();
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(missingSourceModule)));

    EffectRegistration invalidControlMetadata = makeRegistration();
    invalidControlMetadata.id = "effects.invalid.control";
    invalidControlMetadata.displayName = "Invalid Control";
    invalidControlMetadata.parameters[0].controlType = EffectParameterControlType::ColorPicker;
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(invalidControlMetadata)));

    EffectRegistration registration = makeRegistration();
    TEST_ASSERT_TRUE(effectManager.registerEffect(registration));
    TEST_ASSERT_FALSE(effectManager.registerEffect(std::move(registration)));
    TEST_ASSERT_EQUAL_UINT32(1, static_cast<uint32_t>(effectManager.registrations().size()));
}

static int runUnitySuite()
{
    UNITY_BEGIN();
    RUN_TEST(test_effect_manager_starts_empty_and_returns_missing_lookup);
    RUN_TEST(test_effect_manager_registers_effects_and_exposes_factories);
    RUN_TEST(test_effect_manager_rejects_invalid_and_duplicate_registrations);
    return UNITY_END();
}

int run_test_a4_effect_manager()
{
    return LumaLink::Test::runConsolidatedSuite(nullptr, nullptr, runUnitySuite);
}
# JSON Enum Spec Modernization Backlog

Purpose: index every legacy `lumalink::json` enum spec in the repo and define the concrete migration work needed to move them to the new inline `enum_string<Enum, enum_value<...>>` style.

This backlog is intentionally separate from the broader parameter-schema migration work. It is a mechanical contract-modernization pass for enum specs across firmware, runtime, HTTP, and scene/catalog seams.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency

## Target Pattern

Canonical pattern for this pass:

```cpp
using endpoint_mode_spec = lumalink::json::spec::enum_string<
    endpoint_mode,
    lumalink::json::spec::enum_value<
        endpoint_mode::automatic,
        "auto",
        lumalink::json::schema_meta::title<"Automatic">,
        lumalink::json::schema_meta::vendor<"x-ui-icon", "wand">
    >,
    lumalink::json::spec::enum_value<
        endpoint_mode::manual,
        "manual",
        lumalink::json::schema_meta::title<"Manual">,
        lumalink::json::schema_meta::vendor<"x-ui-icon", "hand">
    >
>;
```

Migration rules for this repo:

- replace `json::enum_codec<...>` structs with `using ...Spec = json::spec::enum_string<Enum, ...>;`
- replace `json::traits::enum_strings<T>` specializations with a direct `...Spec` alias
- add `json::schema_meta::title<...>` for each emitted enum choice
- do not add vendor metadata unless the enum already has a concrete consumer for that metadata
- where an old codec type name was used as the inner argument to `json::spec::enum_string<OldCodec>`, keep the public `...Spec` alias name stable and update use sites to reference the alias directly

## Inventory

Indexed migration targets: 18 enum specs across 12 files.

| ID | Status | File | Enum | Current Shape |
|---|---|---|---|---|
| EN-01 | todo | `src/Logger.h` | `LogLevel` | `json::enum_codec` struct used through `json::spec::enum_string<LogLevelSpec>` |
| EN-02 | todo | `src/RenderingConfigs.h` | `SegmentRenderMode` | `json::traits::enum_strings` specialization plus `json::spec::enum_string<SegmentRenderMode>` |
| EN-03 | todo | `src/SystemControlService.h` | `SystemControlMutationOutcome` | `json::enum_codec` struct |
| EN-04 | todo | `src/render/EffectParameterDescriptor.h` | `EffectParameterValueType` | `json::enum_codec` struct |
| EN-05 | todo | `src/render/EffectParameterDescriptor.h` | `EffectParameterControlType` | `json::enum_codec` struct |
| EN-06 | todo | `modules/http/firmware/SystemController.h` | `SystemRequestAction` | `json::enum_codec` struct |
| EN-07 | todo | `modules/effects_core/firmware/PaletteCatalogStore.h` | `PaletteKind` | `json::enum_codec` struct |
| EN-08 | todo | `modules/effects_core/firmware/scenes/SceneJsonSpecs.h` | `SceneAbstractParameterType` | `json::enum_codec` struct |
| EN-09 | todo | `modules/effects_core/firmware/effects/BackgroundMode.h` | `BackgroundMode` | `json::enum_codec` struct |
| EN-10 | todo | `modules/effects_core/firmware/effects/TravelMode.h` | `TravelMode` | `json::enum_codec` struct |
| EN-11 | todo | `modules/effects_core/firmware/effects/SampleOptionsSpec.h` | `lw::colors::palettes::TieBreakPolicy` | `json::enum_codec` struct |
| EN-12 | todo | `modules/effects_core/firmware/effects/SampleOptionsSpec.h` | `lw::colors::palettes::WrapMode` | `json::enum_codec` struct |
| EN-13 | todo | `modules/effects_core/firmware/effects/SampleOptionsSpec.h` | `lw::colors::palettes::BlendMode` | `json::enum_codec` struct |
| EN-14 | todo | `modules/effects_core/firmware/effects/Waveform.h` | `Waveform` | `json::enum_codec` struct |
| EN-15 | todo | `modules/fire/firmware/FireBrightnessOverlay.h` | `fire::HotspotSourceMode` | `json::enum_codec` struct used inline |
| EN-16 | todo | `modules/native_runtime/firmware/NativeRuntimeHost.h` | `NativeLifecycleState` | `json::enum_codec` struct with helper |
| EN-17 | todo | `modules/native_runtime/firmware/NativeRuntimeHost.h` | `NativeRuntimeOutcome` | `json::enum_codec` struct |
| EN-18 | todo | `modules/native_runtime/firmware/NativeRuntimeHost.h` | `NativeExitCode` | `json::enum_codec` struct |

## Tasks

## EN-01 `src/Logger.h`

Status: `todo`

Replace the codec struct with a direct enum spec alias. Because the old `LogLevelSpec` type also carried `get_token` and `get_enum_value`, this file has a follow-up caller sweep in `modules/arduino_runtime/main_arduino.cpp` and `modules/native_runtime/firmware/NativeRuntimeHost.cpp`.

Replacement snippet:

```cpp
using LogLevelSpec = json::spec::enum_string<
    LogLevel,
    json::spec::enum_value<LogLevel::Trace, "trace", json::schema_meta::title<"Trace">>,
    json::spec::enum_value<LogLevel::Debug, "debug", json::schema_meta::title<"Debug">>,
    json::spec::enum_value<LogLevel::Info, "info", json::schema_meta::title<"Info">>,
    json::spec::enum_value<LogLevel::Warn, "warn", json::schema_meta::title<"Warn">>,
    json::spec::enum_value<LogLevel::Error, "error", json::schema_meta::title<"Error">>,
    json::spec::enum_value<LogLevel::Critical, "critical", json::schema_meta::title<"Critical">>
>;

using LogEventSpec = json::spec::object<json::spec::field<"level", LogLevelSpec>,
                                        json::spec::field<"message", json::spec::string<>>,
                                        json::spec::field<"scope", json::spec::array_of<json::spec::string<>>>,
                                        json::spec::field<"tsMs", MonotonicMillisSpec>>;
```

Follow-up note:

- replace direct `LogLevelSpec::get_token(...)` callers with the new library lookup helper if one exists, or a small dedicated local token helper if the enum-spec API is intentionally schema-only

## EN-02 `src/RenderingConfigs.h`

Status: `todo`

Delete the `template <> struct lumalink::json::traits::enum_strings<lumalink::SegmentRenderMode>` specialization and keep the public spec name as a direct alias.

Replacement snippet:

```cpp
using SegmentRenderModeSpec = lumalink::json::spec::enum_string<
    SegmentRenderMode,
    lumalink::json::spec::enum_value<
        SegmentRenderMode::Off,
        "off",
        lumalink::json::schema_meta::title<"Off">
    >,
    lumalink::json::spec::enum_value<
        SegmentRenderMode::Effect,
        "effect",
        lumalink::json::schema_meta::title<"Effect">
    >,
    lumalink::json::spec::enum_value<
        SegmentRenderMode::External,
        "external",
        lumalink::json::schema_meta::title<"External">
    >
>;
```

## EN-03 `src/SystemControlService.h`

Status: `todo`

Replacement snippet:

```cpp
using SystemControlMutationOutcomeSpec = json::spec::enum_string<
    SystemControlMutationOutcome,
    json::spec::enum_value<
        SystemControlMutationOutcome::Updated,
        "updated",
        json::schema_meta::title<"Updated">
    >,
    json::spec::enum_value<
        SystemControlMutationOutcome::Accepted,
        "accepted",
        json::schema_meta::title<"Accepted">
    >,
    json::spec::enum_value<
        SystemControlMutationOutcome::InvalidRequest,
        "invalid_request",
        json::schema_meta::title<"Invalid Request">
    >,
    json::spec::enum_value<
        SystemControlMutationOutcome::Conflict,
        "conflict",
        json::schema_meta::title<"Conflict">
    >
>;
```

## EN-04 and EN-05 `src/render/EffectParameterDescriptor.h`

Status: `todo`

Replacement snippet:

```cpp
using EffectParameterValueTypeSpec = json::spec::enum_string<
    EffectParameterValueType,
    json::spec::enum_value<
        EffectParameterValueType::Integer,
        "integer",
        json::schema_meta::title<"Integer">
    >,
    json::spec::enum_value<
        EffectParameterValueType::Float,
        "float",
        json::schema_meta::title<"Float">
    >,
    json::spec::enum_value<
        EffectParameterValueType::Boolean,
        "boolean",
        json::schema_meta::title<"Boolean">
    >,
    json::spec::enum_value<
        EffectParameterValueType::Enum,
        "enum",
        json::schema_meta::title<"Enum">
    >,
    json::spec::enum_value<
        EffectParameterValueType::Color,
        "color",
        json::schema_meta::title<"Color">
    >
>;

using EffectParameterControlTypeSpec = json::spec::enum_string<
    EffectParameterControlType,
    json::spec::enum_value<
        EffectParameterControlType::Auto,
        "auto",
        json::schema_meta::title<"Auto">
    >,
    json::spec::enum_value<
        EffectParameterControlType::Slider,
        "slider",
        json::schema_meta::title<"Slider">
    >,
    json::spec::enum_value<
        EffectParameterControlType::Numeric,
        "numeric",
        json::schema_meta::title<"Numeric">
    >,
    json::spec::enum_value<
        EffectParameterControlType::ColorPicker,
        "color-picker",
        json::schema_meta::title<"Color Picker">
    >,
    json::spec::enum_value<
        EffectParameterControlType::Radio,
        "radio",
        json::schema_meta::title<"Radio">
    >,
    json::spec::enum_value<
        EffectParameterControlType::Select,
        "select",
        json::schema_meta::title<"Select">
    >
>;
```

## EN-06 `modules/http/firmware/SystemController.h`

Status: `todo`

Replacement snippet:

```cpp
using SystemRequestActionSpec = json::spec::enum_string<
    SystemRequestAction,
    json::spec::enum_value<
        SystemRequestAction::SetGlobalLightBrightness,
        "brightness",
        json::schema_meta::title<"Brightness">
    >,
    json::spec::enum_value<
        SystemRequestAction::Shutdown,
        "shutdown",
        json::schema_meta::title<"Shutdown">
    >,
    json::spec::enum_value<
        SystemRequestAction::Reboot,
        "reboot",
        json::schema_meta::title<"Reboot">
    >
>;
```

## EN-07 `modules/effects_core/firmware/PaletteCatalogStore.h`

Status: `todo`

Replacement snippet:

```cpp
using PaletteKindSpec = json::spec::enum_string<
    PaletteKind,
    json::spec::enum_value<
        PaletteKind::Generator,
        "generator",
        json::schema_meta::title<"Generator">
    >,
    json::spec::enum_value<
        PaletteKind::Stopped,
        "stopped",
        json::schema_meta::title<"Stopped">
    >
>;
```

## EN-08 `modules/effects_core/firmware/scenes/SceneJsonSpecs.h`

Status: `todo`

Replacement snippet:

```cpp
using SceneAbstractParameterTypeSpec = json::spec::enum_string<
    SceneAbstractParameterType,
    json::spec::enum_value<
        SceneAbstractParameterType::Slider,
        "Slider",
        json::schema_meta::title<"Slider">
    >,
    json::spec::enum_value<
        SceneAbstractParameterType::Toggle,
        "Toggle",
        json::schema_meta::title<"Toggle">
    >,
    json::spec::enum_value<
        SceneAbstractParameterType::Select,
        "Select",
        json::schema_meta::title<"Select">
    >,
    json::spec::enum_value<
        SceneAbstractParameterType::Lookup,
        "Lookup",
        json::schema_meta::title<"Lookup">
    >
>;
```

## EN-09 `modules/effects_core/firmware/effects/BackgroundMode.h`

Status: `todo`

Replacement snippet:

```cpp
using BackgroundModeSpec = json::spec::enum_string<
    BackgroundMode,
    json::spec::enum_value<BackgroundMode::Black, "black", json::schema_meta::title<"Black">>,
    json::spec::enum_value<BackgroundMode::White, "white", json::schema_meta::title<"White">>,
    json::spec::enum_value<BackgroundMode::Fill, "fill", json::schema_meta::title<"Fill">>,
    json::spec::enum_value<
        BackgroundMode::FillComplimentary,
        "fill_complimentary",
        json::schema_meta::title<"Fill Complimentary">
    >,
    json::spec::enum_value<
        BackgroundMode::Brightest,
        "brightest",
        json::schema_meta::title<"Brightest">
    >,
    json::spec::enum_value<BackgroundMode::Darkest, "darkest", json::schema_meta::title<"Darkest">>,
    json::spec::enum_value<BackgroundMode::Average, "average", json::schema_meta::title<"Average">>,
    json::spec::enum_value<
        BackgroundMode::BrightestComplimentary,
        "brightest_complimentary",
        json::schema_meta::title<"Brightest Complimentary">
    >,
    json::spec::enum_value<
        BackgroundMode::DarkestComplimentary,
        "darkest_complimentary",
        json::schema_meta::title<"Darkest Complimentary">
    >,
    json::spec::enum_value<
        BackgroundMode::AverageComplimentary,
        "average_complimentary",
        json::schema_meta::title<"Average Complimentary">
    >
>;
```

## EN-10 `modules/effects_core/firmware/effects/TravelMode.h`

Status: `todo`

Replacement snippet:

```cpp
using TravelModeSpec = json::spec::enum_string<
    TravelMode,
    json::spec::enum_value<
        TravelMode::OneWayReset,
        "one_way_reset",
        json::schema_meta::title<"One Way Reset">
    >,
    json::spec::enum_value<
        TravelMode::BounceRefill,
        "bounce_refill",
        json::schema_meta::title<"Bounce Refill">
    >
>;
```

## EN-11 through EN-13 `modules/effects_core/firmware/effects/SampleOptionsSpec.h`

Status: `todo`

Replacement snippet:

```cpp
using TieBreakPolicySpec = json::spec::enum_string<
    lw::colors::palettes::TieBreakPolicy,
    json::spec::enum_value<
        lw::colors::palettes::TieBreakPolicy::Stable,
        "stable",
        json::schema_meta::title<"Stable">
    >,
    json::spec::enum_value<
        lw::colors::palettes::TieBreakPolicy::Left,
        "left",
        json::schema_meta::title<"Left">
    >,
    json::spec::enum_value<
        lw::colors::palettes::TieBreakPolicy::Right,
        "right",
        json::schema_meta::title<"Right">
    >
>;

using PaletteSampleWrapModeSpec = json::spec::enum_string<
    lw::colors::palettes::WrapMode,
    json::spec::enum_value<
        lw::colors::palettes::WrapMode::Clamp,
        "clamp",
        json::schema_meta::title<"Clamp">
    >,
    json::spec::enum_value<
        lw::colors::palettes::WrapMode::Circular,
        "circular",
        json::schema_meta::title<"Circular">
    >,
    json::spec::enum_value<
        lw::colors::palettes::WrapMode::Mirror,
        "mirror",
        json::schema_meta::title<"Mirror">
    >,
    json::spec::enum_value<
        lw::colors::palettes::WrapMode::HoldFirst,
        "hold_first",
        json::schema_meta::title<"Hold First">
    >,
    json::spec::enum_value<
        lw::colors::palettes::WrapMode::HoldLast,
        "hold_last",
        json::schema_meta::title<"Hold Last">
    >,
    json::spec::enum_value<
        lw::colors::palettes::WrapMode::Blackout,
        "blackout",
        json::schema_meta::title<"Blackout">
    >
>;

using PaletteSampleBlendModeSpec = json::spec::enum_string<
    lw::colors::palettes::BlendMode,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::Linear,
        "linear",
        json::schema_meta::title<"Linear">
    >,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::Nearest,
        "nearest",
        json::schema_meta::title<"Nearest">
    >,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::Step,
        "step",
        json::schema_meta::title<"Step">
    >,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::HoldMidpoint,
        "hold_midpoint",
        json::schema_meta::title<"Hold Midpoint">
    >,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::Smoothstep,
        "smoothstep",
        json::schema_meta::title<"Smoothstep">
    >,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::Cubic,
        "cubic",
        json::schema_meta::title<"Cubic">
    >,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::Cosine,
        "cosine",
        json::schema_meta::title<"Cosine">
    >,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::GammaLinear,
        "gamma_linear",
        json::schema_meta::title<"Gamma Linear">
    >,
    json::spec::enum_value<
        lw::colors::palettes::BlendMode::DitheredLinear,
        "dithered_linear",
        json::schema_meta::title<"Dithered Linear">
    >
>;
```

## EN-14 `modules/effects_core/firmware/effects/Waveform.h`

Status: `todo`

Replacement snippet:

```cpp
using WaveformSpec = json::spec::enum_string<
    Waveform,
    json::spec::enum_value<Waveform::Sine, "sine", json::schema_meta::title<"Sine">>,
    json::spec::enum_value<Waveform::Triangle, "triangle", json::schema_meta::title<"Triangle">>,
    json::spec::enum_value<Waveform::Saw, "saw", json::schema_meta::title<"Saw">>,
    json::spec::enum_value<Waveform::Pulse, "pulse", json::schema_meta::title<"Pulse">>,
    json::spec::enum_value<
        Waveform::EasedBreathe,
        "eased_breathe",
        json::schema_meta::title<"Eased Breathe">
    >
>;
```

## EN-15 `modules/fire/firmware/FireBrightnessOverlay.h`

Status: `todo`

Replacement snippet:

```cpp
using FireHotspotSourceSpec = lumalink::json::spec::enum_string<
    fire::HotspotSourceMode,
    lumalink::json::spec::enum_value<
        fire::HotspotSourceMode::Auto,
        fire::HotspotSourceAuto.data(),
        lumalink::json::schema_meta::title<"Auto">
    >,
    lumalink::json::spec::enum_value<
        fire::HotspotSourceMode::EncodedOnly,
        fire::HotspotSourceEncodedOnly.data(),
        lumalink::json::schema_meta::title<"Encoded Only">
    >,
    lumalink::json::spec::enum_value<
        fire::HotspotSourceMode::DerivedOnly,
        fire::HotspotSourceDerivedOnly.data(),
        lumalink::json::schema_meta::title<"Derived Only">
    >
>;

using FireBrightnessOverlaySettingsPublicSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"minimumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"maximumLevel", lumalink::json::spec::number<>>,
    lumalink::json::spec::field<"hotspotSource", FireHotspotSourceSpec>>;
```

## EN-16 through EN-18 `modules/native_runtime/firmware/NativeRuntimeHost.h`

Status: `todo`

Replacement snippet:

```cpp
using NativeLifecycleStateSpec = json::spec::enum_string<
    NativeLifecycleState,
    json::spec::enum_value<
        NativeLifecycleState::Constructed,
        "Constructed",
        json::schema_meta::title<"Constructed">
    >,
    json::spec::enum_value<
        NativeLifecycleState::Configuring,
        "Configuring",
        json::schema_meta::title<"Configuring">
    >,
    json::spec::enum_value<
        NativeLifecycleState::SettingUp,
        "SettingUp",
        json::schema_meta::title<"Setting Up">
    >,
    json::spec::enum_value<
        NativeLifecycleState::Starting,
        "Starting",
        json::schema_meta::title<"Starting">
    >,
    json::spec::enum_value<
        NativeLifecycleState::Running,
        "Running",
        json::schema_meta::title<"Running">
    >,
    json::spec::enum_value<
        NativeLifecycleState::Degraded,
        "Degraded",
        json::schema_meta::title<"Degraded">
    >,
    json::spec::enum_value<
        NativeLifecycleState::Stopping,
        "Stopping",
        json::schema_meta::title<"Stopping">
    >,
    json::spec::enum_value<
        NativeLifecycleState::Stopped,
        "Stopped",
        json::schema_meta::title<"Stopped">
    >,
    json::spec::enum_value<
        NativeLifecycleState::Faulted,
        "Faulted",
        json::schema_meta::title<"Faulted">
    >
>;

using NativeRuntimeOutcomeSpec = json::spec::enum_string<
    NativeRuntimeOutcome,
    json::spec::enum_value<
        NativeRuntimeOutcome::InvalidCli,
        "invalid-cli",
        json::schema_meta::title<"Invalid CLI">
    >,
    json::spec::enum_value<
        NativeRuntimeOutcome::BootstrapPathFailure,
        "bootstrap-path-failure",
        json::schema_meta::title<"Bootstrap Path Failure">
    >,
    json::spec::enum_value<
        NativeRuntimeOutcome::StartupDependencyFailure,
        "startup-dependency-failure",
        json::schema_meta::title<"Startup Dependency Failure">
    >,
    json::spec::enum_value<
        NativeRuntimeOutcome::DegradedButRunning,
        "degraded-but-running",
        json::schema_meta::title<"Degraded But Running">
    >,
    json::spec::enum_value<
        NativeRuntimeOutcome::Running,
        "running",
        json::schema_meta::title<"Running">
    >,
    json::spec::enum_value<
        NativeRuntimeOutcome::RuntimeFatalFault,
        "runtime-fatal-fault",
        json::schema_meta::title<"Runtime Fatal Fault">
    >,
    json::spec::enum_value<
        NativeRuntimeOutcome::CleanStop,
        "clean-stop",
        json::schema_meta::title<"Clean Stop">
    >
>;

using NativeExitCodeSpec = json::spec::enum_string<
    NativeExitCode,
    json::spec::enum_value<
        NativeExitCode::Success,
        "success",
        json::schema_meta::title<"Success">
    >,
    json::spec::enum_value<
        NativeExitCode::InvalidCli,
        "invalid-cli",
        json::schema_meta::title<"Invalid CLI">
    >,
    json::spec::enum_value<
        NativeExitCode::BootstrapPathFailure,
        "bootstrap-path-failure",
        json::schema_meta::title<"Bootstrap Path Failure">
    >,
    json::spec::enum_value<
        NativeExitCode::StartupDependencyFailure,
        "startup-dependency-failure",
        json::schema_meta::title<"Startup Dependency Failure">
    >,
    json::spec::enum_value<
        NativeExitCode::RuntimeFatalFault,
        "runtime-fatal-fault",
        json::schema_meta::title<"Runtime Fatal Fault">
    >
>;

using NativeRuntimeReportSpec = json::spec::object<
    json::spec::field<"outcome", NativeRuntimeOutcomeSpec>,
    json::spec::field<"state", NativeLifecycleStateSpec>,
    json::spec::field<"exitCode", NativeExitCodeSpec>,
    json::spec::field<"diagnostics", json::spec::array_of<json::spec::string<>>>>;
```

Follow-up note:

- `modules/native_runtime/firmware/NativeRuntimeHost.cpp` currently calls `NativeLifecycleStateSpec::get_token(...)`; that needs a small follow-up migration once the old codec struct goes away

## Execution Order

Recommended sequence:

1. Convert direct alias-only sites with no helper-method baggage: `SystemControlService.h`, `EffectParameterDescriptor.h`, `SystemController.h`, `PaletteCatalogStore.h`, `SceneJsonSpecs.h`, `BackgroundMode.h`, `TravelMode.h`, `SampleOptionsSpec.h`, `Waveform.h`, `FireBrightnessOverlay.h`.
2. Convert `RenderingConfigs.h` and delete the legacy `traits::enum_strings` specialization.
3. Convert `Logger.h` and `NativeRuntimeHost.h`, then immediately sweep helper-method callers in the corresponding `.cpp` files.
4. Regenerate or revalidate schema-facing tests that assert enum schema output, especially `test/test_native/integration/test_a3_phase1_json_specs.cpp`.

## Definition Of Done

- no live enum spec uses `json::enum_codec<...>`
- no live enum spec uses `json::traits::enum_strings<T>`
- every migrated enum spec uses inline `enum_value<...>` entries with explicit titles
- wrapper sites use the final alias directly instead of `json::spec::enum_string<OldCodec>`
- helper-method callers that previously depended on codec structs have a replacement path
- schema tests pass with the new enum emission shape
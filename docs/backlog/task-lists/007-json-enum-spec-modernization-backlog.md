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

Implementation note:

- the current vendored `lumalink-json` version in this repo requires `lumalink::json::spec::enum_string<Enum, lumalink::json::spec::enum_values<...>>`
- the implementation work completed in this backlog uses that concrete `enum_values<...>` wrapper while preserving the same `enum_value<...>` metadata model

Migration rules for this repo:

- replace `lumalink::json::enum_codec<...>` structs with `using ...Spec = lumalink::json::spec::enum_string<Enum, ...>;`
- replace `lumalink::json::traits::enum_strings<T>` specializations with a direct `...Spec` alias
- use fully qualified `lumalink::json::spec::enum_string`, `lumalink::json::spec::enum_value`, and `lumalink::json::schema_meta::*` forms in the migration snippets
- add `lumalink::json::schema_meta::title<...>` for every emitted enum choice
- when vendor metadata is needed, append it after `title<...>` in the same `enum_value<...>` entry
- do not add `lumalink::json::schema_meta::vendor<...>` unless the enum already has a concrete consumer for that metadata
- where an old codec type name was used as the inner argument to `lumalink::json::spec::enum_string<OldCodec>`, keep the public `...Spec` alias name stable and update use sites to reference the alias directly

## Inventory

Indexed migration targets: 18 enum specs across 12 files.

| ID | Status | File | Enum | Current Shape |
|---|---|---|---|---|
| EN-01 | done | `src/Logger.h` | `LogLevel` | migrated to direct `enum_string` alias; token helper replaced locally |
| EN-02 | done | `src/RenderingConfigs.h` | `SegmentRenderMode` | migrated; removed `json::traits::enum_strings` specialization |
| EN-03 | done | `src/SystemControlService.h` | `SystemControlMutationOutcome` | migrated to direct `enum_string` alias |
| EN-04 | done | `src/render/EffectParameterDescriptor.h` | `EffectParameterValueType` | migrated to direct `enum_string` alias |
| EN-05 | done | `src/render/EffectParameterDescriptor.h` | `EffectParameterControlType` | migrated to direct `enum_string` alias |
| EN-06 | done | `modules/http/firmware/SystemController.h` | `SystemRequestAction` | migrated to direct `enum_string` alias |
| EN-07 | done | `modules/effects_core/firmware/PaletteCatalogStore.h` | `PaletteKind` | migrated to direct `enum_string` alias |
| EN-08 | done | `modules/effects_core/firmware/scenes/SceneJsonSpecs.h` | `SceneAbstractParameterType` | migrated to direct `enum_string` alias |
| EN-09 | done | `modules/effects_core/firmware/effects/BackgroundMode.h` | `BackgroundMode` | migrated to direct `enum_string` alias |
| EN-10 | done | `modules/effects_core/firmware/effects/TravelMode.h` | `TravelMode` | migrated to direct `enum_string` alias |
| EN-11 | done | `modules/effects_core/firmware/effects/SampleOptionsSpec.h` | `lw::colors::palettes::TieBreakPolicy` | migrated to direct `enum_string` alias |
| EN-12 | done | `modules/effects_core/firmware/effects/SampleOptionsSpec.h` | `lw::colors::palettes::WrapMode` | migrated to direct `enum_string` alias |
| EN-13 | done | `modules/effects_core/firmware/effects/SampleOptionsSpec.h` | `lw::colors::palettes::BlendMode` | migrated to direct `enum_string` alias |
| EN-14 | done | `modules/effects_core/firmware/effects/Waveform.h` | `Waveform` | migrated to direct `enum_string` alias |
| EN-15 | done | `modules/fire/firmware/FireBrightnessOverlay.h` | `fire::HotspotSourceMode` | migrated to dedicated `FireHotspotSourceSpec` alias |
| EN-16 | done | `modules/native_runtime/firmware/NativeRuntimeHost.h` | `NativeLifecycleState` | migrated; token helper replaced locally |
| EN-17 | done | `modules/native_runtime/firmware/NativeRuntimeHost.h` | `NativeRuntimeOutcome` | migrated to direct `enum_string` alias |
| EN-18 | done | `modules/native_runtime/firmware/NativeRuntimeHost.h` | `NativeExitCode` | migrated to direct `enum_string` alias |

## Tasks

## EN-01 `src/Logger.h`

Status: `done`

Replace the codec struct with a direct enum spec alias. Because the old `LogLevelSpec` type also carried `get_token` and `get_enum_value`, this file has a follow-up caller sweep in `modules/arduino_runtime/main_arduino.cpp` and `modules/native_runtime/firmware/NativeRuntimeHost.cpp`.

Replacement snippet:

```cpp
using LogLevelSpec = lumalink::json::spec::enum_string<
    LogLevel,
    lumalink::json::spec::enum_value<
        LogLevel::Trace,
        "trace",
        lumalink::json::schema_meta::title<"Trace">
    >,
    lumalink::json::spec::enum_value<
        LogLevel::Debug,
        "debug",
        lumalink::json::schema_meta::title<"Debug">
    >,
    lumalink::json::spec::enum_value<
        LogLevel::Info,
        "info",
        lumalink::json::schema_meta::title<"Info">
    >,
    lumalink::json::spec::enum_value<
        LogLevel::Warn,
        "warn",
        lumalink::json::schema_meta::title<"Warn">
    >,
    lumalink::json::spec::enum_value<
        LogLevel::Error,
        "error",
        lumalink::json::schema_meta::title<"Error">
    >,
    lumalink::json::spec::enum_value<
        LogLevel::Critical,
        "critical",
        lumalink::json::schema_meta::title<"Critical">
    >
>;

using LogEventSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"level", LogLevelSpec>,
    lumalink::json::spec::field<"message", lumalink::json::spec::string<>>,
    lumalink::json::spec::field<"scope", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>,
    lumalink::json::spec::field<"tsMs", MonotonicMillisSpec>>;
```

Follow-up note:

- replace direct `LogLevelSpec::get_token(...)` callers with the new library lookup helper if one exists, or a small dedicated local token helper if the enum-spec API is intentionally schema-only

## EN-02 `src/RenderingConfigs.h`

Status: `done`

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

Status: `done`

Replacement snippet:

```cpp
using SystemControlMutationOutcomeSpec = lumalink::json::spec::enum_string<
    SystemControlMutationOutcome,
    lumalink::json::spec::enum_value<
        SystemControlMutationOutcome::Updated,
        "updated",
        lumalink::json::schema_meta::title<"Updated">
    >,
    lumalink::json::spec::enum_value<
        SystemControlMutationOutcome::Accepted,
        "accepted",
        lumalink::json::schema_meta::title<"Accepted">
    >,
    lumalink::json::spec::enum_value<
        SystemControlMutationOutcome::InvalidRequest,
        "invalid_request",
        lumalink::json::schema_meta::title<"Invalid Request">
    >,
    lumalink::json::spec::enum_value<
        SystemControlMutationOutcome::Conflict,
        "conflict",
        lumalink::json::schema_meta::title<"Conflict">
    >
>;
```

## EN-04 and EN-05 `src/render/EffectParameterDescriptor.h`

Status: `done`

Replacement snippet:

```cpp
using EffectParameterValueTypeSpec = lumalink::json::spec::enum_string<
    EffectParameterValueType,
    lumalink::json::spec::enum_value<
        EffectParameterValueType::Integer,
        "integer",
        lumalink::json::schema_meta::title<"Integer">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterValueType::Float,
        "float",
        lumalink::json::schema_meta::title<"Float">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterValueType::Boolean,
        "boolean",
        lumalink::json::schema_meta::title<"Boolean">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterValueType::Enum,
        "enum",
        lumalink::json::schema_meta::title<"Enum">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterValueType::Color,
        "color",
        lumalink::json::schema_meta::title<"Color">
    >
>;

using EffectParameterControlTypeSpec = lumalink::json::spec::enum_string<
    EffectParameterControlType,
    lumalink::json::spec::enum_value<
        EffectParameterControlType::Auto,
        "auto",
        lumalink::json::schema_meta::title<"Auto">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterControlType::Slider,
        "slider",
        lumalink::json::schema_meta::title<"Slider">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterControlType::Numeric,
        "numeric",
        lumalink::json::schema_meta::title<"Numeric">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterControlType::ColorPicker,
        "color-picker",
        lumalink::json::schema_meta::title<"Color Picker">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterControlType::Radio,
        "radio",
        lumalink::json::schema_meta::title<"Radio">
    >,
    lumalink::json::spec::enum_value<
        EffectParameterControlType::Select,
        "select",
        lumalink::json::schema_meta::title<"Select">
    >
>;
```

## EN-06 `modules/http/firmware/SystemController.h`

Status: `done`

Replacement snippet:

```cpp
using SystemRequestActionSpec = lumalink::json::spec::enum_string<
    SystemRequestAction,
    lumalink::json::spec::enum_value<
        SystemRequestAction::SetGlobalLightBrightness,
        "brightness",
        lumalink::json::schema_meta::title<"Brightness">
    >,
    lumalink::json::spec::enum_value<
        SystemRequestAction::Shutdown,
        "shutdown",
        lumalink::json::schema_meta::title<"Shutdown">
    >,
    lumalink::json::spec::enum_value<
        SystemRequestAction::Reboot,
        "reboot",
        lumalink::json::schema_meta::title<"Reboot">
    >
>;
```

## EN-07 `modules/effects_core/firmware/PaletteCatalogStore.h`

Status: `done`

Replacement snippet:

```cpp
using PaletteKindSpec = lumalink::json::spec::enum_string<
    PaletteKind,
    lumalink::json::spec::enum_value<
        PaletteKind::Generator,
        "generator",
        lumalink::json::schema_meta::title<"Generator">
    >,
    lumalink::json::spec::enum_value<
        PaletteKind::Stopped,
        "stopped",
        lumalink::json::schema_meta::title<"Stopped">
    >
>;
```

## EN-08 `modules/effects_core/firmware/scenes/SceneJsonSpecs.h`

Status: `done`

Replacement snippet:

```cpp
using SceneAbstractParameterTypeSpec = lumalink::json::spec::enum_string<
    SceneAbstractParameterType,
    lumalink::json::spec::enum_value<
        SceneAbstractParameterType::Slider,
        "Slider",
        lumalink::json::schema_meta::title<"Slider">
    >,
    lumalink::json::spec::enum_value<
        SceneAbstractParameterType::Toggle,
        "Toggle",
        lumalink::json::schema_meta::title<"Toggle">
    >,
    lumalink::json::spec::enum_value<
        SceneAbstractParameterType::Select,
        "Select",
        lumalink::json::schema_meta::title<"Select">
    >,
    lumalink::json::spec::enum_value<
        SceneAbstractParameterType::Lookup,
        "Lookup",
        lumalink::json::schema_meta::title<"Lookup">
    >
>;
```

## EN-09 `modules/effects_core/firmware/effects/BackgroundMode.h`

Status: `done`

Replacement snippet:

```cpp
using BackgroundModeSpec = lumalink::json::spec::enum_string<
    BackgroundMode,
    lumalink::json::spec::enum_value<
        BackgroundMode::Black,
        "black",
        lumalink::json::schema_meta::title<"Black">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::White,
        "white",
        lumalink::json::schema_meta::title<"White">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::Fill,
        "fill",
        lumalink::json::schema_meta::title<"Fill">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::FillComplimentary,
        "fill_complimentary",
        lumalink::json::schema_meta::title<"Fill Complimentary">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::Brightest,
        "brightest",
        lumalink::json::schema_meta::title<"Brightest">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::Darkest,
        "darkest",
        lumalink::json::schema_meta::title<"Darkest">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::Average,
        "average",
        lumalink::json::schema_meta::title<"Average">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::BrightestComplimentary,
        "brightest_complimentary",
        lumalink::json::schema_meta::title<"Brightest Complimentary">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::DarkestComplimentary,
        "darkest_complimentary",
        lumalink::json::schema_meta::title<"Darkest Complimentary">
    >,
    lumalink::json::spec::enum_value<
        BackgroundMode::AverageComplimentary,
        "average_complimentary",
        lumalink::json::schema_meta::title<"Average Complimentary">
    >
>;
```

## EN-10 `modules/effects_core/firmware/effects/TravelMode.h`

Status: `done`

Replacement snippet:

```cpp
using TravelModeSpec = lumalink::json::spec::enum_string<
    TravelMode,
    lumalink::json::spec::enum_value<
        TravelMode::OneWayReset,
        "one_way_reset",
        lumalink::json::schema_meta::title<"One Way Reset">
    >,
    lumalink::json::spec::enum_value<
        TravelMode::BounceRefill,
        "bounce_refill",
        lumalink::json::schema_meta::title<"Bounce Refill">
    >
>;
```

## EN-11 through EN-13 `modules/effects_core/firmware/effects/SampleOptionsSpec.h`

Status: `done`

Replacement snippet:

```cpp
using TieBreakPolicySpec = lumalink::json::spec::enum_string<
    lw::colors::palettes::TieBreakPolicy,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::TieBreakPolicy::Stable,
        "stable",
        lumalink::json::schema_meta::title<"Stable">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::TieBreakPolicy::Left,
        "left",
        lumalink::json::schema_meta::title<"Left">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::TieBreakPolicy::Right,
        "right",
        lumalink::json::schema_meta::title<"Right">
    >
>;

using PaletteSampleWrapModeSpec = lumalink::json::spec::enum_string<
    lw::colors::palettes::WrapMode,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::WrapMode::Clamp,
        "clamp",
        lumalink::json::schema_meta::title<"Clamp">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::WrapMode::Circular,
        "circular",
        lumalink::json::schema_meta::title<"Circular">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::WrapMode::Mirror,
        "mirror",
        lumalink::json::schema_meta::title<"Mirror">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::WrapMode::HoldFirst,
        "hold_first",
        lumalink::json::schema_meta::title<"Hold First">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::WrapMode::HoldLast,
        "hold_last",
        lumalink::json::schema_meta::title<"Hold Last">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::WrapMode::Blackout,
        "blackout",
        lumalink::json::schema_meta::title<"Blackout">
    >
>;

using PaletteSampleBlendModeSpec = lumalink::json::spec::enum_string<
    lw::colors::palettes::BlendMode,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::Linear,
        "linear",
        lumalink::json::schema_meta::title<"Linear">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::Nearest,
        "nearest",
        lumalink::json::schema_meta::title<"Nearest">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::Step,
        "step",
        lumalink::json::schema_meta::title<"Step">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::HoldMidpoint,
        "hold_midpoint",
        lumalink::json::schema_meta::title<"Hold Midpoint">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::Smoothstep,
        "smoothstep",
        lumalink::json::schema_meta::title<"Smoothstep">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::Cubic,
        "cubic",
        lumalink::json::schema_meta::title<"Cubic">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::Cosine,
        "cosine",
        lumalink::json::schema_meta::title<"Cosine">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::GammaLinear,
        "gamma_linear",
        lumalink::json::schema_meta::title<"Gamma Linear">
    >,
    lumalink::json::spec::enum_value<
        lw::colors::palettes::BlendMode::DitheredLinear,
        "dithered_linear",
        lumalink::json::schema_meta::title<"Dithered Linear">
    >
>;
```

## EN-14 `modules/effects_core/firmware/effects/Waveform.h`

Status: `done`

Replacement snippet:

```cpp
using WaveformSpec = lumalink::json::spec::enum_string<
    Waveform,
    lumalink::json::spec::enum_value<
        Waveform::Sine,
        "sine",
        lumalink::json::schema_meta::title<"Sine">
    >,
    lumalink::json::spec::enum_value<
        Waveform::Triangle,
        "triangle",
        lumalink::json::schema_meta::title<"Triangle">
    >,
    lumalink::json::spec::enum_value<
        Waveform::Saw,
        "saw",
        lumalink::json::schema_meta::title<"Saw">
    >,
    lumalink::json::spec::enum_value<
        Waveform::Pulse,
        "pulse",
        lumalink::json::schema_meta::title<"Pulse">
    >,
    lumalink::json::spec::enum_value<
        Waveform::EasedBreathe,
        "eased_breathe",
        lumalink::json::schema_meta::title<"Eased Breathe">
    >
>;
```

## EN-15 `modules/fire/firmware/FireBrightnessOverlay.h`

Status: `done`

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

Status: `done`

Validation note:

- source migration is complete
- build and test validation are currently blocked by an unrelated CMake configure failure: duplicate `boost_pfr` target registration in the existing dependency graph during `windows-msvc-debug` configure

Replacement snippet:

```cpp
using NativeLifecycleStateSpec = lumalink::json::spec::enum_string<
    NativeLifecycleState,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::Constructed,
        "Constructed",
        lumalink::json::schema_meta::title<"Constructed">
    >,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::Configuring,
        "Configuring",
        lumalink::json::schema_meta::title<"Configuring">
    >,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::SettingUp,
        "SettingUp",
        lumalink::json::schema_meta::title<"Setting Up">
    >,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::Starting,
        "Starting",
        lumalink::json::schema_meta::title<"Starting">
    >,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::Running,
        "Running",
        lumalink::json::schema_meta::title<"Running">
    >,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::Degraded,
        "Degraded",
        lumalink::json::schema_meta::title<"Degraded">
    >,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::Stopping,
        "Stopping",
        lumalink::json::schema_meta::title<"Stopping">
    >,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::Stopped,
        "Stopped",
        lumalink::json::schema_meta::title<"Stopped">
    >,
    lumalink::json::spec::enum_value<
        NativeLifecycleState::Faulted,
        "Faulted",
        lumalink::json::schema_meta::title<"Faulted">
    >
>;

using NativeRuntimeOutcomeSpec = lumalink::json::spec::enum_string<
    NativeRuntimeOutcome,
    lumalink::json::spec::enum_value<
        NativeRuntimeOutcome::InvalidCli,
        "invalid-cli",
        lumalink::json::schema_meta::title<"Invalid CLI">
    >,
    lumalink::json::spec::enum_value<
        NativeRuntimeOutcome::BootstrapPathFailure,
        "bootstrap-path-failure",
        lumalink::json::schema_meta::title<"Bootstrap Path Failure">
    >,
    lumalink::json::spec::enum_value<
        NativeRuntimeOutcome::StartupDependencyFailure,
        "startup-dependency-failure",
        lumalink::json::schema_meta::title<"Startup Dependency Failure">
    >,
    lumalink::json::spec::enum_value<
        NativeRuntimeOutcome::DegradedButRunning,
        "degraded-but-running",
        lumalink::json::schema_meta::title<"Degraded But Running">
    >,
    lumalink::json::spec::enum_value<
        NativeRuntimeOutcome::Running,
        "running",
        lumalink::json::schema_meta::title<"Running">
    >,
    lumalink::json::spec::enum_value<
        NativeRuntimeOutcome::RuntimeFatalFault,
        "runtime-fatal-fault",
        lumalink::json::schema_meta::title<"Runtime Fatal Fault">
    >,
    lumalink::json::spec::enum_value<
        NativeRuntimeOutcome::CleanStop,
        "clean-stop",
        lumalink::json::schema_meta::title<"Clean Stop">
    >
>;

using NativeExitCodeSpec = lumalink::json::spec::enum_string<
    NativeExitCode,
    lumalink::json::spec::enum_value<
        NativeExitCode::Success,
        "success",
        lumalink::json::schema_meta::title<"Success">
    >,
    lumalink::json::spec::enum_value<
        NativeExitCode::InvalidCli,
        "invalid-cli",
        lumalink::json::schema_meta::title<"Invalid CLI">
    >,
    lumalink::json::spec::enum_value<
        NativeExitCode::BootstrapPathFailure,
        "bootstrap-path-failure",
        lumalink::json::schema_meta::title<"Bootstrap Path Failure">
    >,
    lumalink::json::spec::enum_value<
        NativeExitCode::StartupDependencyFailure,
        "startup-dependency-failure",
        lumalink::json::schema_meta::title<"Startup Dependency Failure">
    >,
    lumalink::json::spec::enum_value<
        NativeExitCode::RuntimeFatalFault,
        "runtime-fatal-fault",
        lumalink::json::schema_meta::title<"Runtime Fatal Fault">
    >
>;

using NativeRuntimeReportSpec = lumalink::json::spec::object<
    lumalink::json::spec::field<"outcome", NativeRuntimeOutcomeSpec>,
    lumalink::json::spec::field<"state", NativeLifecycleStateSpec>,
    lumalink::json::spec::field<"exitCode", NativeExitCodeSpec>,
    lumalink::json::spec::field<"diagnostics", lumalink::json::spec::array_of<lumalink::json::spec::string<>>>>;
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

- no live enum spec uses `lumalink::json::enum_codec<...>`
- no live enum spec uses `lumalink::json::traits::enum_strings<T>`
- every migrated enum spec uses inline `enum_value<...>` entries with explicit titles
- wrapper sites use the final alias directly instead of `lumalink::json::spec::enum_string<OldCodec>`
- helper-method callers that previously depended on codec structs have a replacement path
- schema tests pass with the new enum emission shape
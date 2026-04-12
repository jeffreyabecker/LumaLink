# LumaLink — Build System

## Overview

LumaLink is documented as a CMake-first project. Native validation, local development, and CI execution should run through CMake targets and presets. The web UI is built with Vite and emitted into the runtime web root.

## Build Phases

```
┌─────────────────────────────────────────────────────────────────┐
│  1. Conditional Web UI Build (only if web_frontend enabled)     │
│     web/** + modules/*/web/** ──Vite──► data/www/**             │
│     skipped entirely when web_frontend is disabled              │
├─────────────────────────────────────────────────────────────────┤
│  2. Native Configuration                                         │
│     CMakePresets.json ──cmake --preset──► out/build/*           │
├─────────────────────────────────────────────────────────────────┤
│  3. Native Compilation                                           │
│     src/** + modules/** ──cmake --build──► host executables     │
├─────────────────────────────────────────────────────────────────┤
│  4. Test / Runtime Verification                                  │
│     ctest / native app smoke ──► validation feedback            │
└─────────────────────────────────────────────────────────────────┘
```

## Primary Files

```
CMakeLists.txt          # Root build definition
CMakePresets.json       # Named configure, build, and test presets
compile_commands.json   # Generated translation-unit database
web/                    # Vite-based web source
data/www/               # Emitted web assets / runtime web root
```

## Canonical Build Defines

Use target compile definitions to choose one canonical platform define and one canonical entry define per target:

| Category | Define | Meaning |
|---|---|---|
| Platform | `LUMALINK_PLATFORM_ARDUINO=1` | Embedded Arduino-core firmware build |
| Platform | `LUMALINK_PLATFORM_NATIVE=1` | Host-native build |
| Entry | `LUMALINK_ENTRY_ARDUINO=1` | Arduino `setup()`/`loop()` entrypoint |
| Entry | `LUMALINK_ENTRY_NATIVE_APP=1` | Native process entrypoint |
| Entry | `LUMALINK_ENTRY_NATIVE_TESTS=1` | Native test harness entrypoint |

Additional selectors provided by `src/LumaLinkBuild.h`:

| Category | Define | Meaning |
|---|---|---|
| Modules | `LUMALINK_ENABLE_MODULE_*` | Per-module compile-time include or exclude switch for built-in registry entries |
| HTTP | `LUMALINK_ENABLE_HTTP_OPENAPI` | Enable or disable backend OpenAPI route registration, document composition, and in-firmware schema contributions |

Guidance:

- New code should include `LumaLinkBuild.h` and use `LUMALINK_PLATFORM_*`, `LUMALINK_ENTRY_*`, and `LUMALINK_ENABLE_MODULE_*` rather than raw environment-specific macros.
- Treat toolchain or environment macros as build-system-owned inputs only; do not extend new code with compatibility-style macro bridges.
- Exactly one platform define and one entry define should be enabled per compiled target.
- `LUMALINK_PLATFORM_ARDUINO` implies the firmware runtime bindings, including the task runtime and render command queue.
- `LUMALINK_PLATFORM_NATIVE` implies the host-native runtime bindings.
- Built-in modules may be removed from the compiled registry with target-owned compile definitions such as `LUMALINK_ENABLE_MODULE_HTTP=0`.

## Include Path Policy

- Firmware-owned headers (`.h` / `.hpp`) may live under `src/**`.
- The `include/` directory is reserved for imported or external headers and C++23 backport headers.
- CMake target include paths should make both `src/` and `include/` available where needed.
- Third-party HTTP and platform imports must use `LumaLinkHttp.h` and `LumaLinkPlatform.h`; do not include dependency-internal headers.

## Native Validation

The current checked-in native validation path is CMake-based.

Representative workflow:

1. Configure with a named preset from `CMakePresets.json`.
2. Build the required native targets.
3. Run `ctest` for native verification.
4. Start the native app directly when a smoke test or runtime check is needed.

Representative native targets in the current repo state:

- `lumalink_native_app`
- `lumalink_native_tests`

## Web Build Integration

The web UI remains Vite-based and emits static assets for the runtime web root.

- Source lives under `web/`.
- Built assets land under `data/www/`.
- Native runtime development may also mirror assets into `.app_runtime_data/www/` for host serving.

## CI Guidance

CI should use the same CMake-first contract as local development:

- configure with a named preset
- build the required native targets
- run `ctest` for native verification
- build the web UI separately when frontend changes require it

## Design Intent

The build system should stay:

- explicit rather than toolchain-magical
- target-oriented rather than environment-file-driven
- reproducible in CI and locally
- consistent with the repo's checked-in CMake tasks and presets

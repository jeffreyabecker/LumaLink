# PicoLED — Project Structure

## Repository Layout

```
picoled/
├── platformio.ini              # Root PIO config — minimal, imports env files
├── package.json                # Web UI build tooling
├── tsconfig.json               # TypeScript config for web UI
├── vite.config.ts              # Vite bundler config
├── CMakeLists.txt              # Optional: for CLion / raw CMake users
│
├── boards/                     # Custom board definitions
│   ├── pico_w.json
│   └── pico2_w.json
│
├── pio/                        # Modular PlatformIO configs
│   ├── env_pico_w.ini          # RP2040 Pico W target
│   ├── env_pico2_w.ini         # RP2350 Pico 2 W target
│   ├── env_debug.ini           # Debug overrides
│   ├── env_test.ini            # Test/native target
│   └── common.ini              # Shared flags, lib_deps, build settings
│
├── include/                    # Imported/external headers + C++23 compatibility shims
│   ├── user_config.h           # User compile-time overrides (optional)
│   ├── nanorange.hpp           # std::ranges-compatible polyfill for C++23 builds
│   ├── span.hpp                # std::span polyfill for C++23 builds
│   └── expected.hpp            # std::expected polyfill for C++23 builds
│
├── lib/                        # Local libraries (PlatformIO lib convention)
│   └── README.md
│
├── native_render_simulator/    # Host-only render simulator sources and headers
│   ├── include/
│   └── src/
│
├── src/                        # Firmware source (including project-owned .h/.hpp headers)
│   ├── main.cpp                # Entry point — wires up kernel and boots modules
│   │
│   ├── config/                 # Typed configuration DTOs
│   │   ├── DeviceConfig.h
│   │   └── HardwareConfig.h
│   │
│   ├── kernel/                 # The 5 core services
│   │   ├── ConfigurationManager.h
│   │   ├── ConfigurationManager.cpp
│   │   ├── HardwareManager.h   # Coordinates which System Components and Modules have access to which pieces of hardware (pins, pios, DMAs, etc)
│   │   ├── HardwareManager.cpp
│   │   └── Kernel.h            # Forward-declares + aggregates kernel refs
│   │
│   ├── platform/               # Project-owned platform abstraction seams
│   │   ├── IByteStream.h       # Compatibility aliases for the shared HttpServerAdvanced byte-channel seam
│   │   ├── IFileSystem.h       # Compatibility aliases for the shared HttpServerAdvanced filesystem seam
│   │   ├── RuntimeBootstrap.h
│   │   ├── arduino/            # Firmware-side platform adapters
│   │   │   ├── ArduinoBoardIndicator.h
│   │   │   ├── ArduinoBoardIndicator.cpp
│   │   │   ├── ArduinoByteStreamAdapter.h
│   │   │   ├── ArduinoByteStreamAdapter.cpp
│   │   │   ├── ArduinoFileSystemAdapter.h
│   │   │   ├── ArduinoFileSystemAdapter.cpp
│   │   │   ├── FreeRTOSRenderCommandQueue.h
│   │   │   ├── FreeRTOSTaskRuntime.h
│   │   │   ├── FreeRTOSTaskRuntime.cpp
│   │   │   ├── ArduinoRuntimeBootstrap.cpp
│   │   │   ├── ArduinoSerialTransport.h
│   │   │   └── ArduinoSerialTransport.cpp
│   │   └── native/             # Host-side platform adapters
│   │       └── NativeRuntimeBootstrap.cpp
│   │
│   ├── rendering/              # Rendering runtime and effect system
│   │   ├── RenderingManager.h  # Kernel-owned render/output runtime owner
│   │   ├── RenderingManager.cpp
│   │   ├── OutputFactory.h     # Rendering-owned output build path
│   │   ├── OutputFactory.cpp
│   │   ├── PaletteDefinitions.h # Render-owned palette source and catalog entry DTOs
│   │   ├── OutputSurface.h     # Abstract output surface base
│   │   ├── DigitalStripOutput.h # LumaWave IPixelBus-backed strip output
│   │   ├── DigitalStripOutput.cpp
│   │   ├── LightOutputPwm.h    # Analog PWM light output
│   │   ├── LightOutputPwm.cpp
│   │   ├── OutputConfig.h      # Output configuration structs
│   │   ├── ColorOrder.h        # Color order mapping
│   │   ├── Segment.h
│   │   ├── Segment.cpp
│   ├── kernel/
│   │   ├── PaletteCatalogStore.h    # Startup catalog registration and runtime palette resolution
│   │   ├── PaletteCatalogStore.cpp
│   │   ├── RenderPipeline.h    # Minimal runtime entry surface; primarily loop()
│   │   ├── RenderPipeline.cpp
│   │   ├── Color.h             # Blend, fade, gamma utilities
│   │   ├── Palette.h            #Palettes, 
│   │   ├── Effect.h            # Effect base class / concept
│   │   ├── EffectFactory.h     # Rendering-owned effect instance creation
│   │   ├── EffectFactory.cpp
│   │   ├── EffectManager.h     # Effect registration/catalog only
│   │   ├── EffectManager.cpp
│   │   ├── EffectInstance.h     # Base class for live effect state
│   │   ├── EffectParameter.h   # Rich parameter descriptors
│   │   └── builtin/            # Built-in effects
│   │       ├── DefaultEffect.h
│   │       ├── BlinkEffect.h
│   │       ├── RainbowEffect.h
│   │       ├── FireEffect.h
│   │       ├── ChaseEffect.h
│   │       └── ...
│   │
│   ├── module/                 # Module framework
│   │   ├── ModuleManager.h     # Module registration, ordering, and lifecycle/contribution dispatch
│   │   ├── ModuleManager.cpp
│   │   ├── PaletteModule.h     # Startup-time palette contribution seam
│   │   ├── PaletteModule.cpp
│   │   ├── Module.h            # Abstract base class
│   │   ├── ModuleEvent.h       # Event types and bus
│   │   ├── ModuleData.h        # Typed data exchange
│   │   └── ModuleRegistry.h    # Compile-time module list
│   │
│   ├── modules/                # Built-in modules (each module directory is expected to be a Git submodule)
│   │   ├── wifi/
│   │   │   ├── WiFiModule.h
│   │   │   └── WiFiModule.cpp
│   │   ├── http/
│   │   │   ├── HttpModule.h
│   │   │   ├── HttpModule.cpp
│   │   │   └── api/            # JSON API route handlers
│   │   │       ├── StateApi.h
│   │   │       ├── StateApi.cpp
│   │   │       ├── ConfigApi.h
│   │   │       ├── ConfigApi.cpp
│   │   │       ├── InfoApi.h
│   │   │       └── PaletteApi.h
│   │   ├── mqtt/
│   │   │   ├── MqttModule.h
│   │   │   └── MqttModule.cpp
│   │   ├── mdns/
│   │   │   ├── MdnsModule.h
│   │   │   └── MdnsModule.cpp
│   │   ├── presets/
│   │   │   ├── PresetModule.h
│   │   │   └── PresetModule.cpp
│   │   ├── buttons/
│   │   │   ├── ButtonModule.h
│   │   │   └── ButtonModule.cpp
│   │   ├── ota/
│   │   │   ├── OtaModule.h
│   │   │   └── OtaModule.cpp
│   │   └── ntp/
│   │       ├── NtpModule.h
│   │       └── NtpModule.cpp
│   │
│   └── util/                   # Shared utilities
│       ├── Math.h              # Integer trig, perlin noise
│       ├── Color.h             # RGBW color type, conversions
│       ├── Json.h              # ArduinoJson helpers
│       ├── FreeRTOS.h          # RAII wrappers for mutexes, queues
│       └── Log.h               # Structured logging
│
├── data/                       # LittleFS filesystem image
│   ├── www/                    # Web UI build output (generated)
│   │   ├── index.html
│   │   ├── assets/
│   │   └── manifest.json
│   └── cfg.json                # Default configuration (template)
│
├── web/                        # Web UI source (vanilla JavaScript)
│   ├── src/
│   │   ├── main.js
│   │   ├── app.js
│   │   ├── api/                # API client
│   │   ├── components/         # Reusable UI components (Web Components)
│   │   ├── pages/              # Route-level pages
│   │   └── modules/            # Module-contributed UI panels
│   ├── public/
│   │   └── favicon.ico
│   └── index.html
│
├── test/                       # Test suite
│   ├── test_config_manager.cpp
│   ├── test_pin_manager.cpp
│   ├── test_module_events.cpp
│   ├── test_effect_registry.cpp
│   └── test_color_utils.cpp
│
├── tools/                      # Build scripts
│   ├── build_littlefs.py       # Pack data/ into LittleFS image
│   └── gen_module_list.py      # Auto-generate module registry header
│
└── docs/                       # Documentation
    ├── getting-started.md
    ├── creating-modules.md
    ├── creating-effects.md
    └── api-reference.md
```

Render/runtime convergence note:

- The current repository still has a separate `src/output/` implementation area.
- The intended end-state is to fold that area into the rendering domain, rename `OutputManager` to `RenderingManager`, move `OutputFactory` into rendering, move runtime palette construction into `PaletteFactory`, and keep `RenderPipeline`'s public runtime surface as small as possible.

## Key Differences from WLED Layout

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **Source root** | `wled00/` (Arduino sketch folder) | `src/` (PlatformIO standard) |
| **Includes** | Everything in one flat directory | Organized by domain (`kernel/`, `output/`, `rendering/`, etc.) |
| **Modules** | `usermods/` outside main source tree | `src/modules/` — first-class, inside the build, expected as Git submodules |
| **Web UI source** | `wled00/data/` (raw HTML/JS) | `web/` (TypeScript project with its own build) |
| **Web UI output** | `wled00/html_*.h` (compiled-in PROGMEM) | `data/www/` (LittleFS filesystem) |
| **PIO config** | Single 1600-line `platformio.ini` | Split into `pio/*.ini` with `extra_configs` |
| **Generated files** | `html_*.h` headers in source tree | `data/www/` build output, gitignored |
| **Tests** | Single `tools/cdata-test.js` | `test/` directory with native unit tests |

## Header Placement Convention

- Place firmware-owned headers (`.h` / `.hpp`) under `src/**`, typically next to their `.cpp` files.
- Place shared platform abstraction interfaces under `src/platform/`.
- Place concrete firmware adapters, firmware bootstrap bindings, and firmware transport bindings under `src/platform/arduino/`, and concrete host adapters and host bootstrap bindings under `src/platform/native/`.
- Reserve `include/` for imported/external headers and compatibility shims (`expected.hpp`, `span.hpp`, `nanorange.hpp`).
- Prefer explicit project-relative include paths for firmware code (example: `#include "module/ModuleRegistry.h"`).

## PlatformIO Configuration Strategy

### Root `platformio.ini`

```ini
[platformio]
default_envs = pico_w
src_dir = src
include_dir = include
extra_configs =
    pio/common.ini
    pio/env_pico_w.ini
    pio/env_pico2_w.ini
    pio/env_debug.ini
    pio/env_test.ini
```

### `pio/common.ini`

```ini
[common]
framework = arduino
platform = https://github.com/maxgerhardt/platform-raspberrypi.git
platform_packages = framework-arduinopico @ https://github.com/earlephilhower/arduino-pico.git

build_flags =
    -std=gnu++23
    -DARDUINO_ARCH_RP2040
    -DUSE_FREERTOS
    -DPIO_FRAMEWORK_ARDUINO_ENABLE_RTTI
    -Isrc
    -Iinclude
    -Wall
    -Wextra
    -Wno-unused-parameter

lib_deps =
    C:\\ode\\NpbNext
    bblanchon/ArduinoJson @ ^7.0.0
    https://github.com/jeffreyabecker/adv-http.git

board_build.filesystem = littlefs
board_build.f_cpu = 133000000L

monitor_speed = 115200
```

### `pio/env_pico_w.ini`

```ini
[env:pico_w]
extends = common
board = rpipicow

build_flags =
    ${common.build_flags}
    -DPICO_W
    -DWIFI_ENABLED

lib_deps =
    ${common.lib_deps}
```

### `pio/env_pico2_w.ini`

```ini
[env:pico2_w]
extends = common
board = rpipico2w

build_flags =
    ${common.build_flags}
    -DPICO2_W
    -DWIFI_ENABLED
    -DRISCV_CORE
```

### Adding a Custom Board

Users create a new `.ini` file in `pio/` — e.g. `pio/env_my_board.ini`:

```ini
[env:my_board]
extends = common
board = my_custom_board
board_build.variant = my_variant

build_flags =
    ${common.build_flags}
    -DMY_CUSTOM_FLAG
    -DMODULE_DISABLE_MQTT
```

This keeps the root config clean and each target self-contained.

## Module Inclusion at Build Time

Modules are included by default. To exclude a module, define a build flag:

```ini
build_flags =
    -DMODULE_DISABLE_MQTT
    -DMODULE_DISABLE_ALEXA
```

A build script (`tools/gen_module_list.py`) or a header (`src/module/ModuleRegistry.h`) uses `#ifndef` guards:

```cpp
// ModuleRegistry.h — auto-generated or manually maintained
#include "modules/wifi/WiFiModule.h"
#include "modules/http/HttpModule.h"

#ifndef MODULE_DISABLE_MQTT
#include "modules/mqtt/MqttModule.h"
#endif

#ifndef MODULE_DISABLE_OTA
#include "modules/ota/OtaModule.h"
#endif

inline void registerModules(ModuleManager& mm, Kernel& k) {
    mm.add<WiFiModule>(k);
    mm.add<HttpModule>(k);
#ifndef MODULE_DISABLE_MQTT
    mm.add<MqttModule>(k);
#endif
#ifndef MODULE_DISABLE_OTA
    mm.add<OtaModule>(k);
#endif
}
```

## Module Source Management

Module directories under `src/modules/` are expected to be managed as Git submodules so they can be versioned and updated independently.

After cloning, initialize/update module sources with:

```bash
git submodule update --init --recursive
```

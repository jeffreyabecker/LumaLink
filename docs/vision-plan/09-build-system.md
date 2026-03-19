# PicoLED — Build System

## Overview

PicoLED uses PlatformIO with the Earlephilhower Arduino-Pico core. The build system is designed for modularity, fast iteration, and CI reproducibility.

---

## Build Phases

```
┌─────────────────────────────────────────────────────────────────┐
│  1. Web UI Build (npm run build)                                │
│     web/src/** ──Vite──► data/www/**                            │
│     ~5 seconds                                                   │
├─────────────────────────────────────────────────────────────────┤
│  2. LittleFS Image (automatic via PIO)                          │
│     data/** ──mklittlefs──► .pio/build/*/littlefs.bin           │
│     ~2 seconds                                                   │
├─────────────────────────────────────────────────────────────────┤
│  3. Firmware Compilation (pio run)                               │
│     src/** ──gcc-arm──► .pio/build/*/firmware.uf2               │
│     ~60-120 seconds (first build), ~10-30 seconds (incremental) │
├─────────────────────────────────────────────────────────────────┤
│  4. Upload (pio run --target upload)                             │
│     firmware.uf2 + littlefs.bin ──USB/OTA──► Pico               │
└─────────────────────────────────────────────────────────────────┘
```

---

## PlatformIO Configuration

### File Structure

```
platformio.ini          # Root — minimal, imports pio/*.ini
pio/
├── common.ini          # Shared settings: framework, flags, lib_deps
├── env_pico_w.ini      # Pico W (RP2040) target
├── env_pico2_w.ini     # Pico 2 W (RP2350) target
├── env_debug.ini       # Debug overrides
└── env_test.ini        # Native test runner
```

### Root `platformio.ini`

```ini
; PicoLED — Root PlatformIO Configuration
; Target-specific settings are in pio/*.ini
; See docs/09-build-system.md for build instructions.

[platformio]
default_envs = pico_w
src_dir = src
include_dir = include
data_dir = data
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
platform_packages =
    framework-arduinopico @ https://github.com/earlephilhower/arduino-pico.git

build_flags =
    -std=gnu++17
    -DARDUINO_ARCH_RP2040
    -DUSE_TINYUSB
    -Isrc
    -Iinclude
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-missing-field-initializers
    -fno-exceptions
    -fno-rtti

build_unflags =
    -std=gnu++14
    -std=gnu++11

lib_deps =
    C:\\ode\\NpbNext
    bblanchon/ArduinoJson @ ^7.0.0
    https://github.com/jeffreyabecker/adv-http.git

board_build.filesystem = littlefs
board_build.filesystem_size = 1m

monitor_speed = 115200
monitor_filters = direct, esp32_exception_decoder

; FreeRTOS configuration
build_flags_freertos =
    -DUSE_FREERTOS
    -DFREE_RTOS
    -DconfigUSE_PREEMPTION=1
    -DconfigMAX_PRIORITIES=8
    -DconfigMINIMAL_STACK_SIZE=256
    -DconfigTOTAL_HEAP_SIZE=196608
```

### Header Search Paths

- Firmware-owned headers (`.h` / `.hpp`) may live under `src/**`.
- The `include/` directory is reserved for imported/external headers and compatibility shims.
- `pio/common.ini` sets `-Isrc` and `-Iinclude` so both locations are available to all environments.

### `pio/env_pico_w.ini`

```ini
[env:pico_w]
extends = common
board = rpipicow

build_flags =
    ${common.build_flags}
    ${common.build_flags_freertos}
    -DPICO_W
    -DWIFI_ENABLED
    -DCYW43_ARCH_FREERTOS
    -DPICOLED_VERSION=\"0.1.0\"

lib_deps =
    ${common.lib_deps}

; Upload via USB (BOOTSEL mode)
upload_protocol = picotool

; Filesystem upload
extra_scripts =
    pre:tools/build_web_ui.py
```

### `pio/env_pico2_w.ini`

```ini
[env:pico2_w]
extends = common
board = rpipico2w

build_flags =
    ${common.build_flags}
    ${common.build_flags_freertos}
    -DPICO2_W
    -DWIFI_ENABLED
    -DRISCV_AVAILABLE
    -DPICOLED_VERSION=\"0.1.0\"

lib_deps =
    ${common.lib_deps}

upload_protocol = picotool
extra_scripts =
    pre:tools/build_web_ui.py
```

### `pio/env_debug.ini`

```ini
[env:pico_w_debug]
extends = env:pico_w

build_type = debug

build_flags =
    ${env:pico_w.build_flags}
    -DPICOLED_DEBUG
    -DCORE_DEBUG_LEVEL=4
    -Og
    -g3

; SWD debug probe
debug_tool = cmsis-dap
debug_init_break = tbreak setup
```

### `pio/env_test.ini`

```ini
[env:native]
platform = native
framework =
test_framework = unity

build_flags =
    -std=c++23
    -DUNIT_TEST
    -DNATIVE_BUILD

lib_deps =
    bblanchon/ArduinoJson @ ^7.0.0

; Run tests on the host machine, no hardware needed
test_filter = test_*
```

---

## Build Scripts

### `tools/build_web_ui.py` — Pre-build Hook

Automatically builds the web UI before firmware compilation:

```python
#!/usr/bin/env python3
"""Pre-build script: ensures web UI is built before firmware compilation."""

import subprocess
import os
import sys
from pathlib import Path

Import("env")  # PlatformIO SCons import

def build_web_ui(source, target, env):
    project_dir = Path(env["PROJECT_DIR"])
    web_dir = project_dir / "web"
    output_dir = project_dir / "data" / "www"

    # Check if web source is newer than output
    if output_dir.exists():
        src_mtime = max(
            f.stat().st_mtime
            for f in web_dir.rglob("*")
            if f.is_file() and "node_modules" not in str(f)
        )
        out_mtime = max(
            (f.stat().st_mtime for f in output_dir.rglob("*") if f.is_file()),
            default=0,
        )
        if out_mtime >= src_mtime:
            print("Web UI is up to date, skipping build")
            return

    print("Building web UI...")

    # Install dependencies if needed
    if not (web_dir / "node_modules").exists():
        subprocess.check_call(["npm", "ci"], cwd=str(project_dir))

    # Build
    subprocess.check_call(["npm", "run", "build"], cwd=str(project_dir))
    print("Web UI built successfully")

env.AddPreAction("buildfs", build_web_ui)
```

### `tools/gen_module_list.py` — Module Auto-Discovery

Scans `src/modules/` for module classes and generates the registry header:

```python
#!/usr/bin/env python3
"""Generate ModuleRegistry.h by scanning src/modules/ for Module subclasses."""

import re
from pathlib import Path

def find_modules(modules_dir: Path) -> list[dict]:
    modules = []
    for header in modules_dir.rglob("*Module.h"):
        content = header.read_text()
        # Find class declarations that extend Module
        match = re.search(
            r'class\s+(\w+Module)\s*:\s*public\s+Module', content
        )
        if match:
            class_name = match.group(1)
            rel_path = header.relative_to(modules_dir.parent)
            modules.append({
                "class": class_name,
                "header": str(rel_path).replace("\\", "/"),
                "guard": class_name.upper().replace("MODULE", ""),
            })
    return modules

# ... generates ModuleRegistry.h
```

---

## npm Scripts

### `package.json`

```json
{
    "name": "picoled",
    "version": "0.1.0",
    "private": true,
    "scripts": {
        "build": "cd web && npm run build",
        "dev": "cd web && npm run dev",
        "test": "pio test -e native",
        "build:firmware": "pio run -e pico_w",
        "build:all": "npm run build && npm run build:firmware",
        "upload": "pio run -e pico_w --target upload",
        "upload:fs": "pio run -e pico_w --target uploadfs",
        "clean": "pio run --target clean && rm -rf data/www"
    },
    "engines": {
        "node": ">=20.0.0"
    }
}
```

### `web/package.json`

```json
{
    "name": "picoled-ui",
    "version": "0.1.0",
    "private": true,
    "scripts": {
        "dev": "vite",
        "build": "vite build",
        "preview": "vite preview"
    },
    "dependencies": {
    },
    "devDependencies": {
        "vite": "^5.4.0"
    }
}
```

---

## Testing Strategy

### Native Unit Tests

Run on the host machine (no hardware needed):

```
pio test -e native
```

Native test runs serialize access to the shared native build directory and emit a distinct executable per suite, so overlapping native commands do not compete for the same `program.exe` path.

Tests live in `test/` and use the Unity framework. They test:
- `ConfigurationManager` — raw document persistence semantics and owner-side codec roundtrips
- `PinManager` — allocation/deallocation/conflict detection
- `ModuleManager` — lifecycle, events, data exchange
- `EffectManager` — registration, instance lifecycle, metadata serialization
- `Color` — blend, fade, gamma, conversions
- `Segment` — virtual length calculation, coordinate mapping

### On-Device Integration Tests

For testing actual hardware (GPIO, LumaWave `IPixelBus`, WiFi):

```
pio test -e pico2w -f test_smoke
```

The `pico2w` environment is intentionally constrained to the device smoke lane. Broader control and render suites are native-only and should run under `pio test -e native`.
If a non-smoke suite is requested explicitly against `pico2w`, the build now fails immediately with a configuration error instead of attempting an invalid embedded compile.

### Web UI Tests

```
cd web && npm test
```

Uses Vitest for component and API client tests.

---

## CI/CD Pipeline

### GitHub Actions Workflow

```yaml
name: Build & Test

on: [push, pull_request]

jobs:
  test-native:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-python@v5
        with: { python-version: '3.12' }
      - run: pip install platformio
      - run: pio test -e native

  build-web:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-node@v4
        with: { node-version: '20' }
      - run: cd web && npm ci && npm run build
      - uses: actions/upload-artifact@v4
        with:
          name: web-ui
          path: data/www/

  build-firmware:
    needs: [test-native, build-web]
    runs-on: ubuntu-latest
    strategy:
      matrix:
        env: [pico_w, pico2_w]
    steps:
      - uses: actions/checkout@v4
      - uses: actions/download-artifact@v4
        with:
          name: web-ui
          path: data/www/
      - uses: actions/setup-python@v5
        with: { python-version: '3.12' }
      - run: pip install platformio
      - run: pio run -e ${{ matrix.env }}
      - uses: actions/upload-artifact@v4
        with:
          name: firmware-${{ matrix.env }}
          path: |
            .pio/build/${{ matrix.env }}/firmware.uf2
            .pio/build/${{ matrix.env }}/littlefs.bin
```

---

## User Build Workflow

### Quick Start

```bash
# 1. Install dependencies
npm ci
cd web && npm ci && cd ..
pip install platformio

# 2. Build everything
npm run build:all

# 3. Upload (hold BOOTSEL button on Pico, then plug in USB)
npm run upload
npm run upload:fs
```

### Development Iteration

```bash
# Terminal 1: Firmware
pio run -e pico_w --target upload  # Upload firmware once

# Terminal 2: Web UI dev server
cd web && npm run dev              # HMR with API proxy to device

# Terminal 3: Serial monitor
pio device monitor
```

---

## Comparison: WLED vs. PicoLED Build System

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **PIO config** | Single 1600-line `platformio.ini` | Split into `pio/*.ini` (~50 lines each) |
| **Targets** | ~30 ESP8266/ESP32 variants | 2-3 RP2040/RP2350 targets |
| **Web build** | Custom Node.js script → C header arrays | Vite → LittleFS filesystem |
| **Web rebuild** | Requires firmware rebuild | Independent — upload files only |
| **Tests** | `cdata-test.js` (build system only) | Unity native tests + Vitest web tests |
| **CI** | Build all targets + artifacts | Test → build web → build firmware matrix |
| **Module inclusion** | `#ifdef` guards in `usermods_list.cpp` | `#ifndef MODULE_DISABLE_*` or auto-generated registry |
| **Custom boards** | Edit the monolithic `platformio.ini` | Add a new `pio/env_*.ini` file |
| **Dev experience** | Edit → `npm run build` → `pio run` → flash → test | Edit → HMR (web) or incremental build (firmware) |

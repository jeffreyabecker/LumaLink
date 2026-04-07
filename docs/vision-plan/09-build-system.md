# LumaLink — Build System

## Overview

LumaLink uses PlatformIO with the Earlephilhower Arduino-Pico core. The build system is designed for modularity, fast iteration, and CI reproducibility.

---

## Build Phases

```
┌─────────────────────────────────────────────────────────────────┐
│  1. Conditional Web UI Build (only if web_frontend enabled)     │
│     web/** + modules/*/web/** ──Vite──► data/www/**             │
│     skipped entirely when web_frontend is disabled              │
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
├── common.ini                 # Shared settings: flags, lib_deps, include paths
├── env_pico2w.ini             # Embedded firmware target
├── env_native_app.ini         # Host native-app runtime target
└── env_native_tests.ini       # Host unit-test target
```

### Root `platformio.ini`

```ini
; LumaLink — Root PlatformIO Configuration
; Target-specific settings are in pio/*.ini
; See docs/09-build-system.md for build instructions.

[platformio]
default_envs = pico2w
src_dir = src
include_dir =
    include
    src/util
extra_configs =
    pio/common.ini
    pio/env_native_app.ini
    pio/env_pico2w.ini
    pio/env_native_tests.ini
```

### Canonical Build Defines

Use the PlatformIO environment files to choose one canonical platform define and one canonical entry define per build:

| Category | Define | Meaning |
|---|---|---|
| Platform | `LUMALINK_PLATFORM_ARDUINO=1` | Embedded Arduino-core firmware build |
| Platform | `LUMALINK_PLATFORM_NATIVE=1` | Host-native build |
| Entry | `LUMALINK_ENTRY_ARDUINO=1` | Arduino `setup()`/`loop()` entrypoint |
| Entry | `LUMALINK_ENTRY_NATIVE_APP=1` | `native_app` process entrypoint |
| Entry | `LUMALINK_ENTRY_NATIVE_TESTS=1` | Native Unity test harness entrypoint |

Additional selectors provided by `src/LumaLinkBuild.h`:

| Category | Define | Meaning |
|---|---|---|
| Modules | `LUMALINK_ENABLE_MODULE_*` | Per-module compile-time include or exclude switch for built-in registry entries |
| HTTP | `LUMALINK_ENABLE_HTTP_OPENAPI` | Enable or disable backend OpenAPI route registration, document composition, and in-firmware schema contributions |

Guidance:

- New code should include `LumaLinkBuild.h` and use `LUMALINK_PLATFORM_*`, `LUMALINK_ENTRY_*`, and `LUMALINK_ENABLE_MODULE_*` rather than raw `ARDUINO_BUILD`, `NATIVE_BUILD`, `NATIVE_APP`, or `NATIVE_TESTS` checks.
- Treat raw environment macros as environment-owned build inputs only; do not extend new code with compatibility-style macro bridges.
- Exactly one platform define and one entry define must be enabled for each compiled target.
- `LUMALINK_PLATFORM_ARDUINO` implies the FreeRTOS-backed Arduino platform bindings, including the task runtime and render command queue; `LUMALINK_PLATFORM_NATIVE` implies the host-native runtime bindings.
- Built-in modules may be removed from the compiled registry with flags such as `-DLUMALINK_ENABLE_MODULE_HTTP=0` in the owning environment.
- Backend OpenAPI stays enabled by default for development-oriented builds.
- Production-oriented firmware environments may override `-DLUMALINK_ENABLE_HTTP_OPENAPI=0` to remove `/api/openapi.json` and the in-firmware OpenAPI registration work.
- The HTTP dependency cutover is direct: use the canonical `lumalink::http` package name and add the separate `lumalink::platform` dependency. Do not keep compatibility packages, alias libraries, or dual dependency wiring.
- Import those dependencies through `LumaLinkHttp.h` and `LumaLinkPlatform.h` only.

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
    ; use the canonical lumalink::http package source for your environment
    symlink://C:/ode/lumalink-platform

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
- The `include/` directory is reserved for imported/external headers and C++23 backport headers.
- `pio/common.ini` sets `-Isrc` and `-Iinclude` so both locations are available to all environments.
- Third-party HTTP and platform imports must use `LumaLinkHttp.h` and `LumaLinkPlatform.h`; do not include dependency-internal headers.

### `pio/env_pico2w.ini`

```ini
[env:pico2w]
platform = https://github.com/maxgerhardt/platform-raspberrypi.git
board = rpipico2w
framework = arduino
board_build.core = earlephilhower

build_flags =
    ${common.build_flags}
    -DARDUINO_BUILD
    -DLUMALINK_PLATFORM_ARDUINO=1
    -DLUMALINK_ENTRY_ARDUINO=1
    -DARDUINO_ARCH_RP2040
    -DPICO2_W
    -DWIFI_ENABLED
    -DLUMALINK_VERSION=\"0.1.0\"
```

### `pio/env_native_app.ini`

```ini
[env:native_app]
platform = native
framework =

build_flags =
    ${common.build_flags}
    -DNATIVE_BUILD
    -DNATIVE_APP
    -DLUMALINK_PLATFORM_NATIVE=1
    -DLUMALINK_ENTRY_NATIVE_APP=1
```

### `pio/env_native_tests.ini`

```ini
[env:native_tests]
platform = native
framework =
test_framework = unity

build_flags =
    ${common.build_flags}
    -DUNIT_TEST
    -DNATIVE_BUILD
    -DNATIVE_TESTS
    -DLUMALINK_PLATFORM_NATIVE=1
    -DLUMALINK_ENTRY_NATIVE_TESTS=1

; Example module override:
;   -DLUMALINK_ENABLE_MODULE_HTTP=0
; removes the http module from the compiled registry for this target.
```

OpenAPI-disabled verification variant:

```ini
[env:native_tests_no_openapi]
extends = env:native_tests

build_flags =
    ${env:native_tests.build_flags}
    -DLUMALINK_ENABLE_HTTP_OPENAPI=0
```

Production-oriented firmware variant:

```ini
[env:pico2w_prod]
extends = env:pico2w

build_flags =
    ${env:pico2w.build_flags}
    -DLUMALINK_ENABLE_HTTP_OPENAPI=0
```

---

## Build Scripts

### Browser Frontend Build Gate

The browser frontend build is controlled by the `web_frontend` module entry in `modules.json`.

Build-location rule:

- build-only generated metadata and staging HTML live under `web/build-generated/`,
- shipped browser assets live under `data/www/`,
- runtime code should not depend on files in `web/build-generated/`.

Required rule:

- if `web_frontend` is enabled, the web build pipeline may run and emit browser frontend assets into `data/www`,
- if `web_frontend` is disabled, the browser frontend build should be skipped intentionally,
- builds that omit `web_frontend` should not be treated as failed simply because browser assets were not emitted.

Other modules may contribute frontend code or navigation metadata only in builds where `web_frontend` is enabled.

### `tools/build_web_ui.py` — Pre-build Hook

The browser frontend pre-build hook should check the selected module set before invoking npm or Vite. If `web_frontend` is disabled, it should skip browser asset generation and return successfully.

Illustrative target behavior:

```python
#!/usr/bin/env python3
"""Pre-build script: builds browser UI only when web_frontend is enabled."""

import subprocess
import os
import sys
from pathlib import Path

Import("env")  # PlatformIO SCons import

def build_web_ui(source, target, env):
    project_dir = Path(env["PROJECT_DIR"])
    web_dir = project_dir / "web"
    output_dir = project_dir / "data" / "www"
    modules_path = project_dir / "modules.json"

    modules = json.loads(modules_path.read_text(encoding="utf-8")).get("modules", [])
    web_frontend_enabled = any(
        item.get("name") == "web_frontend" and item.get("enabled") is True
        for item in modules
        if isinstance(item, dict)
    )

    if not web_frontend_enabled:
        print("web_frontend disabled, skipping browser frontend build")
        return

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

Current implementation note:

- the checked-in `tools/build_web_ui.py` hook and direct `web/package.json` build flows now honor the `web_frontend` gate,
- browser-frontend build flows now generate aliases, navigation, and diagnostics artifacts and apply shell-owned HTML transforms during Vite entry processing,
- later backlog work should focus on runtime enhancement of the pre-rendered shell rather than adding a second composition path.

### `tools/gen_module_list.py` — Build-Time Module Discovery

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
    "name": "lumalink",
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
    "name": "lumalink-ui",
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

## Comparison: WLED vs. LumaLink Build System

| Aspect | WLED | LumaLink |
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

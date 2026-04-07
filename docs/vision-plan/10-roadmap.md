# PicoLED — Implementation Roadmap

## Phased Approach

The project is built in four phases. Each phase produces a working system that can be tested on hardware. No phase depends on a future phase being complete.

---

## Phase 1: Kernel Bootstrap

**Goal**: Minimal firmware that boots on a Pico W, lights up an LED strip with a solid color, and serves a "hello world" web page from LittleFS.

**Duration**: ~2 weeks

### Deliverables

- [ ] **Project scaffold** — Directory structure, `platformio.ini` split, `package.json`, CI workflow
- [ ] **`ConfigurationManager`** — Raw document persistence from LittleFS with atomic writes
- [ ] **`Color`, `Palette` and `PaletteManager` type** — RGBW struct with blend/fade/gamma
- [ ] **`PinManager`** — GPIO allocation with ownership tracking (RP2040 pin set)
- [ ] **`OutputManager`** — Single digital strip output implementation wrapping LumaWave `IPixelBus` with PIO
- [ ] **`ModuleManager`** — Registration, lifecycle dispatch (configure → setup → loop → teardown)
- [ ] **`Kernel` aggregate** — Holds references to all 5 services, passed to modules
- [ ] **`main.cpp`** — Boots kernel, registers modules, starts FreeRTOS tasks
- [ ] **`WiFiModule`** — Connects to AP, reconnects on disconnect, emits events
- [ ] **`HttpModule`** — Serves static files from LittleFS, basic `/api/info` route
- [ ] **Minimal web UI** — Single HTML page showing device name and connection status
- [ ] **Native unit tests** — `PinManager`, `ConfigurationManager`, `Color`

### Acceptance Criteria

1. Pico W boots, connects to WiFi, serves a web page
2. A strip of WS2812 LEDs lights up solid white
3. `/api/info` returns JSON with device name, uptime, free memory
4. `/api/config` returns and accepts the configuration JSON
5. All native tests pass

---

## Phase 2: Rendering Pipeline & Effects

**Goal**: Multi-segment rendering with a small library of effects, palette support, and a real web UI with color/effect controls.

**Duration**: ~3 weeks

### Deliverables

- [ ] **`Segment` model** — Virtual pixels, grouping, spacing, mirror, reverse
- [ ] **`RenderPipeline`** — FreeRTOS render task on Core 1, frame timing, FPS tracking
- [ ] **`PaletteManager`** — Built-in palettes, custom palette storage, palette sampling
- [ ] **`Effect` base class** — With `EffectParameterDescriptor` system
- [ ] **`EffectManager`** — Registration, instance lifecycle, metadata serialization to JSON
- [ ] **`EffectInstance`** — Base class with owned data buffer, params, frame counters
- [ ] **Built-in effects** (10-15):
  - Solid, Blink, Breathe, Rainbow, Color Wipe
  - Chase, Twinkle, Fire, Sparkle, Gradient
  - Pride, Pacifica, Noise, Scanner
- [ ] **`/api/state`** — Full state GET/POST with segments, brightness, effects
- [ ] **`/api/effects`** — Effect list with full parameter metadata
- [ ] **`/api/palettes`** — Palette list
- [ ] **Transition system** — Crossfade between effects/colors
- [ ] **Power limiting** — Max power estimation and brightness scaling
- [ ] **Web UI v1** — Vanilla JS app with:
  - Brightness slider
  - Color picker
  - Effect selector with auto-generated parameter controls
  - Palette selector
  - Segment list (view/select)
- [ ] **Vite build pipeline** — Dev server with API proxy, production build to `data/www/`

### Acceptance Criteria

1. Multiple segments running different effects simultaneously
2. Smooth transitions when changing effects/colors
3. Effects expose typed parameters that auto-generate UI controls
4. Web UI connects, displays state, and can change brightness/color/effect
5. FPS stays at target (60) under normal conditions
6. Power limiting prevents exceeding configured max power

---

## Phase 3: Full Module Ecosystem

**Goal**: Feature parity with WLED's core functionality through the module system.

**Duration**: ~4 weeks

### Deliverables

- [ ] **`PresetModule`** — Save/load presets to LittleFS, preset cycling
- [ ] **`MqttModule`** — Connect to broker, publish state, subscribe to commands, auto-discovery
- [ ] **`MdnsModule`** — Advertise `lumalink.local`
- [ ] **`ButtonModule`** — Configurable GPIO buttons with short/long press, preset cycling
- [ ] **`OtaModule`** — Over-the-air firmware update via HTTP upload
- [ ] **`NtpModule`** — Time synchronization, timezone support, timed actions
- [ ] **Event bus** — Full pub/sub working across tasks (FreeRTOS queues)
- [ ] **`/api/presets`** — CRUD for presets
- [ ] **`/api/modules`** — Module list with status
- [ ] **Web UI v2** — Full settings pages:
  - WiFi configuration
  - LED hardware configuration (strip/light output setup)
  - Module-specific settings (auto-generated from config schemas)
  - Preset manager
  - Device info page
  - OTA update page
- [ ] **Module manifest** — Composes module UI panels from the build-selected module set

### Acceptance Criteria

1. Presets save and load correctly, survive reboot
2. MQTT publishes state and processes commands
3. Buttons toggle on/off and cycle presets
4. OTA update uploads new firmware via web UI
5. All module settings configurable through the web UI
6. Module-contributed UI panels render correctly

---

## Phase 4: Polish & Community

**Goal**: Documentation, developer experience, and community contribution support.

**Duration**: ~2 weeks

### Deliverables

- [ ] **Developer documentation**:
  - Getting started guide
  - "Creating a Module" tutorial
  - "Creating an Effect" tutorial
  - API reference
  - Architecture decision records
- [ ] **`.clang-format`** and formatting CI check
- [ ] **Example external module** — Demonstrates creating a module outside the main repo
- [ ] **Additional effects** (20+) — Port well-known WLED effects
- [ ] **E1.31 / Art-Net** module — For DMX-over-network integration
- [ ] **Performance profiling** — Memory usage report, FPS benchmarks, task stack watermarks
- [ ] **Release workflow** — GitHub Releases with firmware binaries and LittleFS images

### Acceptance Criteria

1. A new developer can follow the guide and create a working module in < 1 hour
2. All public APIs have Doxygen documentation
3. CI runs tests, builds firmware, and produces release artifacts
4. Memory usage documented and within RP2040 constraints (~264KB SRAM)

---

## Resource Budget (RP2040)

| Resource | Budget | Notes |
|----------|--------|-------|
| **Flash** | 2MB total | ~1MB firmware + ~1MB LittleFS |
| **SRAM** | 264KB total | ~50KB FreeRTOS + stacks, ~100KB LumaWave pixel buffers, ~114KB application |
| **PIO state machines** | 8 total (2 PIO × 4 SM) | Each LumaWave output channel uses 1 SM |
| **CPU** | Dual-core 133MHz | Core 0: network + modules, Core 1: rendering |

### Memory Constraints vs. WLED

WLED targets ESP32 which has:
- 520KB SRAM + optional 4-8MB PSRAM
- 4-16MB flash

The RP2040 has less SRAM (264KB) but no PSRAM. This means:
- JSON documents must use `StaticJsonDocument` with bounded sizes
- Effect data buffers must be kept small
- LumaWave pixel buffers are typically the largest consumer (default internal color storage is RGBW-like, often ~4 bytes/pixel for 8-bit RGB interfaces, plus optional shader/protocol scratch regions)
- Web UI is served from flash (LittleFS) not compiled into SRAM

The RP2350 (Pico 2) improves to 520KB SRAM and runs at 150MHz, providing more headroom.

---

## Risk Mitigation

| Risk | Mitigation |
|------|------------|
| **LumaWave RP2040 support** | LumaWave `IPixelBus` backends use RP2040 PIO support. Test early with physical hardware. |
| **`lumalink::http` stability** | The library is authored by the project owner; issues can be fixed directly. |
| **FreeRTOS complexity** | Start with 2 tasks (render + everything else), add the third only when needed. |
| **SRAM pressure** | Profile from Phase 1. Use `uxTaskGetStackHighWaterMark()` and `xPortGetFreeHeapSize()`. |
| **Web UI size** | Vanilla JS + Vite produces small bundles. Budget 50KB gzipped. Treeshake aggressively. |
| **C++23 compiler lock** | Lock project builds to C++23 for consistency across toolchains. Verify with `-std=gnu++23`. |

---

## Definition of Done (Project-Level)

The project is complete when:
- A Pico W boots, connects to WiFi, and serves a responsive web UI
- 15+ effects run smoothly at 60 FPS on a 300-LED strip
- Modules for WiFi, HTTP, MQTT, mDNS, buttons, presets, OTA, and NTP all work
- Configuration persists across reboots
- A developer can create and build an external module using documentation only
- CI produces release-ready firmware artifacts for Pico W and Pico 2 W

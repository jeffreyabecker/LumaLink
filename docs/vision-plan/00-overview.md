# LumaLink — Architecture Overview

## Vision

LumaLink is a from-scratch LED controller platform targeting the **Raspberry Pi Pico (RP2040/RP2350)** using the **Earlephilhower Arduino core**, **FreeRTOS**, and **C++23**. It draws inspiration from WLED's feature set but reimagines the architecture to be modular, type-safe, and maintainable.

The project's core philosophy is **radical modularity**: the kernel is kept intentionally minimal, and all domain functionality is delivered through a first-class **Module** system. This allows the platform to be extended, customized, and tested in isolation.

---

## Lessons from WLED

### What WLED Does Well
| Strength | Detail |
|----------|--------|
| **Hardware abstraction** | `OutputManager` / `PinManager` cleanly separate hardware from effects |
| **UserMod extensibility** | The plugin pattern allows community contributions without forking |
| **LumaWave integration** | Supports a vast array of LED chipsets through a single bus interface (`IPixelBus<Color>`), with protocol/transport/shader composition |
| **ArduinoJson APIs** | Clean, self-describing JSON APIs for state and configuration |
| **Palette system** | Rich palette library with smooth blending and transitions |

### What WLED Gets Wrong
| Problem | Detail |
|---------|--------|
| **200+ mutable globals** | `wled.h` uses a macro trick to define/extern ~200 global variables; no encapsulation |
| **Monolithic main loop** | `wled.cpp::loop()` is ~200 lines of sequential calls with volatile flags for coordination |
| **Second-class plugin model** | UserMods are `#ifdef`-guarded with no lifecycle, no boundaries, and a hard cap of 4-6; they bolt onto the monolithic core rather than being first-class architectural units |
| **Monolithic build config** | One oversized target-definition surface covering every hardware profile; unmaintainable |
| **Rigid effect parameters** | Effects limited to 2 sliders + 3 custom sliders + 3 checkboxes; metadata encoded in cryptic PROGMEM strings |
| **Hand-coded web UI** | HTML/CSS/JS manually coded, embedded as gzipped C arrays; no framework, no component model |
| **No task isolation** | All code runs on the main loop; long operations block rendering |
| **Inconsistent code style** | Mix of C and C++ idioms, tabs and spaces, header-only and split implementations |

---

## Core Architecture

The system is organized into five **kernel services** and an extensible **module layer**:

```
┌─────────────────────────────────────────────────────────┐
│                     Module Layer                         │
│  ┌─────────┐ ┌─────────┐ ┌─────────┐ ┌──────────────┐  │
│  │  WiFi   │ │  HTTP   │ │  MQTT   │ │  Effects     │  │
│  │ Module  │ │ Module  │ │ Module  │ │  Modules...  │  │
│  └────┬────┘ └────┬────┘ └────┬────┘ └──────┬───────┘  │
├───────┼──────────┼──────────┼──────────────┼────────────┤
│       │     Kernel Services  │              │            │
│  ┌────┴──────────┴──────────┴──────────────┴─────────┐  │
│  │              ModuleManager                         │  │
│  │   (lifecycle, events, typed data exchange)         │  │
│  ├────────────────────────────────────────────────────┤  │
│  │  ConfigManager  │ HardwareManager │ CatalogManager │  │
│  │  (LittleFS r/w) │ (resource alloc) │ (palette/effect catalog) │  │
│  ├─────────────────┴──────────────┴──────────────────┤  │
│  │             OutputManager                          │  │
│  │  (rendering pipeline, segment model, output I/O)  │  │
│  └────────────────────────────────────────────────────┘  │
├──────────────────────────────────────────────────────────┤
│  FreeRTOS  │  Earlephilhower Arduino Core  │  RP2040 HW │
└──────────────────────────────────────────────────────────┘
```

### Kernel Services (5 total)

| Service | Responsibility |
|---------|---------------|
| **ConfigurationManager** | Centralized raw document persistence gateway for `/config` on LittleFS. Owning managers or modules handle serialization, defaults, validation, and change notification at the domain boundary. |
| **HardwareManager** | Enumerates platform resources, tracks current allocations, and arbitrates ownership across modules and system components to prevent GPIO/PIO/DMA/bus contention. |
| **OutputManager** | Owns the LED strip/light outputs (via LumaWave `IPixelBus<Color>` implementations where applicable), the segment model, and the rendering pipeline. Provides the `Segment` as the rendering target abstraction. |
| **ModuleManager** | Lifecycle orchestration, event bus, and typed inter-module data exchange. The backbone of extensibility. |
| **CatalogManager** | Control-side owner of effect registrations plus persisted palette definitions, ordering, and catalog versioning. Render-owned code materializes runtime palettes from committed definitions through the palette factory and generator registry. |

### Everything Else Is a Module

WiFi, HTTP server, mDNS, MQTT, Alexa, buttons, IR, presets, OTA updates, DMX — all implemented as modules. The kernel boots, initializes the five services, then hands off to modules for all domain behavior.

---

## FreeRTOS Task Model

Unlike WLED's single-loop architecture, LumaLink uses FreeRTOS tasks to isolate concerns:

| Task | Core | Priority | Purpose |
|------|------|----------|---------|
| **Render** | Core 1 | High | Runs the rendering pipeline: iterates segments, calls effect functions, pushes to strip/light outputs |
| **Network** | Core 0 | Medium | Handles HTTP server (`handleClient()`), WebSocket, MQTT, mDNS |
| **Module Tasks** | Core 0 | Low | Runs module-owned recurring tasks registered during `start()` (sensor polling, button debounce, etc.) |

Inter-task communication uses FreeRTOS queues and event groups — no volatile flags or busy-wait loops.

---

## Key Design Decisions

### 1. C++23 Throughout
- `std::array` and `std::vector` for safer container access instead of raw arrays
- `std::optional` for nullable returns instead of sentinel values
- `std::string_view` for non-owning string references
- `if constexpr` and type traits for template constraints
- `constexpr` for compile-time constants and LUT generation
- Structured bindings where they improve readability

### 2. No Global State
Every service is instantiated in `main()` and passed by reference to modules. No singletons, no `extern` globals, no macro tricks.

### 3. ArduinoJson 7
All configuration, state APIs, and inter-module data exchange use ArduinoJson 7's `JsonDocument` with stack-friendly `StaticJsonDocument` where sizes are known.

### 4. LumaWave as the LED Output Layer
No FastLED, no Adafruit NeoPixel. LumaWave is the LED output layer, accessed through `OutputManager` via `IPixelBus<Color>`. The concrete `PixelBus<Color>` composes per-strand protocol (`IProtocol`), transport (`ITransport`), and optional shader (`IShader`) stages, with explicit readiness gating (`isReadyToUpdate()`) and optional 2D topology metadata (`topologyOrNull()`).

For RP2040 targets, PIO-backed transports remain the primary path for WS2812-family timing.

### 5. LumaLink HTTP for HTTP
The `lumalink::http` library provides a pipeline-based HTTP server with:
- Fluent route registration (`server.cfg().on<GetRequest>("/api/state", handler)`)
- Typed handler types (GET, JSON POST, Form POST, Multipart, Raw)
- Middleware/interceptor pattern for auth, CORS, logging
- Static file serving from LittleFS
- ArduinoJson integration for JSON request/response

Import rule:
- Use `LumaLinkHttp.h` for HTTP-library imports and `LumaLinkPlatform.h` for platform-library imports.
- Do not include dependency-internal headers from either library.
- Do not keep compatibility layers, aliases, or shims for the old dependency names.

Modules register their own routes through a `configureRoutes()` lifecycle hook.

### 6. Modern Web UI
The web UI uses a proper build toolchain (Vite + vanilla JavaScript) producing optimized bundles served from LittleFS. Modules can contribute UI components that are compiled into the build and composed at startup.

---

## Table of Contents

| Document | Contents |
|----------|----------|
| [00-overview.md](00-overview.md) | Architecture vision, kernel services, and design principles |
| [01-project-structure.md](01-project-structure.md) | Directory layout, build configuration, target organization |
| [02-coding-guidelines.md](02-coding-guidelines.md) | C++23 style guide, naming conventions, patterns |
| [03-module-system.md](03-module-system.md) | Module base class, lifecycle, events, data exchange |
| [04-configuration-system.md](04-configuration-system.md) | ConfigurationManager design, schema registration, persistence |
| [05-output-management.md](05-output-management.md) | OutputManager architecture, output surfaces, aggregation, and color policy |
| [06-rendering-and-effects.md](06-rendering-and-effects.md) | Rendering pipeline, segments, effect registration/instances, variable-size palette |
| [07-web-and-http.md](07-web-and-http.md) | HTTP server integration, API design, web UI build system |
| [08-control-interfaces.md](08-control-interfaces.md) | Peer-level control interfaces (REST, Serial, DDP) and CQRS control model |
| [09-build-system.md](09-build-system.md) | CMake-first build configuration, native validation, CI/CD |
| [10-roadmap.md](10-roadmap.md) | Implementation phases and milestones |
| [11-freertos-tasks.md](11-freertos-tasks.md) | FreeRTOS task architecture, inter-task communication, thread safety |
| [12-effects-implementation-reference.md](12-effects-implementation-reference.md) | Detailed effect implementation references and patterns |
| [13-power-limiting-abl.md](13-power-limiting-abl.md) | ABL/power-limiting model and LumaLink mapping |
| [docs/backlog/plan/detailed-architecture-plan.md](../backlog/plan/detailed-architecture-plan.md) | Low-level architectural decomposition, interfaces, integration points, and backlog seed |

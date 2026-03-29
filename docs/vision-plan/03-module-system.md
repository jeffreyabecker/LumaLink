# PicoLED — Module System

## Current Build-Time Module Model

Module enablement and registration are config-driven.

- `modules.json` at repo root is the global module list and enablement source.
- Each module directory provides `module.json` metadata.
- `tools/gen_module_list.py` reads both files and generates `src/module/ModuleRegistry.h`.
- `tools/gen_web_module_aliases.py` generates `web/src/modules/module-aliases.generated.json` for Vite alias resolution.

`modules.json` entries support both local module paths and external git sources:

- Local module:
    - `name`, `path`, `enabled`, optional `platforms`
- External module:
    - `name`, `git`, optional `ref` (defaults to `main`), `enabled`, optional `platforms`

Per-module `module.json` metadata defines:

- `name`, `displayName`, `description`, `rank`
- `dependencies` for dependency ordering and validation
- `firmware` metadata (`header`, `className`, `namespace`) when firmware code exists
- `web` metadata (`entry`) for web alias generation

Build tooling guarantees:

- Dependency validation (missing dependency, disabled dependency, and cycle detection)
- Deterministic dependency-safe module registration order
- Platform gating for platform-specific modules (`arduino` or `native`)

External module support:

- Modules with a `git` field are fetched into `.modules/<name>/`.
- The selected `ref` is checked out and treated the same as a local module path for generation.

## Overview

The Module is the fundamental unit of extensibility in PicoLED. Unlike WLED's "UserMod" which is a second-class plugin bolted onto a monolithic core, PicoLED modules are **the primary way to add functionality**. WiFi, HTTP, MQTT, buttons, OTA — these are all modules.

---

## Design Goals

1. **First-class lifecycle** — Modules have well-defined stages: initialize, configure, start, shutdown.
2. **Priority-ordered execution** — Modules declare a priority; lifecycle hooks execute in ascending order (shutdown in reverse).
3. **Typed data exchange** — Modules expose and consume typed data, not `void*` arrays.
4. **Event-driven communication** — A publish/subscribe event bus replaces tight coupling.
5. **Self-contained configuration** — Each module owns its config schema and persistence.
6. **Web UI participation** — Modules declare their routes and UI components through lifecycle hooks.
7. **No limit on count** — Dynamic `std::vector` storage, not a fixed-size array.

---

## Module Base Class

```cpp
namespace PicoLED
{

// Forward declarations
class Kernel;
class ModuleManager;
struct ModuleEvent;

class Module
{
public:

    explicit Module(std::string_view name, int16_t priority = 0,
                     bool enabledByDefault = true)
        : name_(name), priority_(priority), enabled_(enabledByDefault)
    {}

    virtual ~Module() = default;

    // Non-copyable, non-movable (registered by pointer)
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    // ─── Identity ──────────────────────────────────────────────
    [[nodiscard]] std::string_view name() const { return name_; }
    [[nodiscard]] int16_t priority() const { return priority_; }
    [[nodiscard]] bool enabled() const { return enabled_; }
    void setEnabled(bool e) { enabled_ = e; }

    // ─── Lifecycle Hooks ───────────────────────────────────────

    /// Called once after all modules are registered but before setup.
    /// Use this to read configuration and declare dependencies.
    virtual void configure(Kernel& kernel) {}

    /// Called once at boot. Hardware init, pin allocation, etc.
    virtual void setup(Kernel& kernel) {}

    /// Called once when the app is starting. Register recurring tasks here.
    virtual void start(Kernel& kernel) {}

    /// Called when the system is shutting down or the module is disabled.
    virtual void teardown(Kernel& kernel) {}

    // ─── Event Hooks ───────────────────────────────────────────

    /// Called when any event is broadcast on the event bus.
    /// Network and button events are delivered here — there are no
    /// separate hooks. Filter on event.type:
    ///   EventId::WiFiConnected / EventId::WiFiDisconnected
    ///   EventId::ButtonPressed / EventId::ButtonLongPressed
    virtual void onEvent(Kernel& kernel, const ModuleEvent& event) {}

    // ─── Web Integration ───────────────────────────────────────

    /// Called during HTTP server setup. Register your routes here.
    /// Modules are expected to implement their own config / state / info
    /// endpoints as HTTP route handlers rather than relying on kernel-level
    /// serialization hooks.
    virtual void configureRoutes(Kernel& kernel, WebServerConfig& server) {}


    // ─── Rendering Hooks ───────────────────────────────────────

    /// Called after effects render but before strip/light output. Use for overlays.
    virtual void onOverlayDraw(Kernel& kernel) {}

    // ─── Typed Data Exchange ───────────────────────────────────

    /// Override to provide typed data to other modules.
    /// Default implementation returns nullptr.
    virtual void* getModuleData(std::string_view dataType) { return nullptr; }

protected:
    std::string_view name_;
    int16_t priority_ = 0;
    bool enabled_;
};

} // namespace PicoLED
```

---

## Effect Module Contribution Contract

Effect catalog ownership remains kernel-owned through `EffectManager`, but concrete effect packs should be implemented as ordinary modules with names under the `effects.*` namespace.

- Effect modules should derive from `EffectModule` rather than calling `kernel.effects().registerEffect(...)` directly.
- `EffectModule` keeps contribution inside the normal module lifecycle and supports registration during either `configure` or `setup`.
- Effect implementations should contribute registrations through `EffectRegistrar`, which stamps `sourceModule` from the owning module name before forwarding to `EffectManager`.
- Boot-time effect packs should treat their module name as the stable ownership boundary for every effect id they contribute.
- `EffectRegistration::tags` is a public comma-separated string used by the UI to organize and filter effect families inside a module's catalog slice.

This keeps first-party and future extension effect packs on the same lifecycle path as every other PicoLED module.

The initial default-built first-party effect-pack wave is a single `effects.core` module.

- `effects.core` owns the shipped fallback/default effect plus the planned first-party 1D catalog.
- Motion, sparkle, atmosphere, and showcase families should be organized for the UI with effect-registration tags rather than separate built-in module boundaries.

## Typed Data Exchange

WLED's `um_data_t` uses a `void**` array with type tags — error-prone and untyped. PicoLED uses **a template method on ModuleManager** that returns a typed pointer:

```cpp
// Module that provides data declares a known struct:
namespace PicoLED::AudioData
{
    struct FrequencyData
    {
        static constexpr std::string_view TypeId = "audio.frequency";
        float* fftBins;
        size_t binCount;
        float volumeRms;
    };
}

// Provider module overrides getModuleData:
class AudioReactiveModule : public Module
{
public:
    void* getModuleData(std::string_view dataType) override
    {
        if (dataType == AudioData::FrequencyData::TypeId)
            return &freqData_;
        return nullptr;
    }

private:
    AudioData::FrequencyData freqData_;
};

// Consumer module gets typed data:
void SpectrumEffect::render(Kernel& kernel, Segment& seg)
{
    auto* audio = kernel.modules().getData<AudioData::FrequencyData>();
    if (!audio) return; // no audio module, graceful fallback

    for (int i = 0; i < seg.virtualLength(); ++i)
    {
        float amplitude = audio->fftBins[i % audio->binCount];
        seg.setPixelColor(i, heatColor(amplitude));
    }
}
```

### ModuleManager Template Method

```cpp
class ModuleManager
{
public:
    /// Find a module's typed data by the data struct's TypeId.
    template <typename TData>
    [[nodiscard]] TData* getData() const
    {
        for (auto& mod : modules_)
        {
            if (!mod->enabled()) continue;
            void* raw = mod->getModuleData(TData::TypeId);
            if (raw) return static_cast<TData*>(raw);
        }
        return nullptr;
    }

    /// Find a module by name.
    [[nodiscard]] Module* find(std::string_view name) const
    {
        for (auto& mod : modules_)
        {
            if (mod->name() == name) return mod.get();
        }
        return nullptr;
    }

    /// Find a module by type.
    template <typename TModule>
    [[nodiscard]] TModule* find() const
    {
        for (auto& mod : modules_)
        {
            auto* typed = dynamic_cast<TModule*>(mod.get());
            if (typed) return typed;
        }
        return nullptr;
    }
    // ...
};
```

---

## Event Bus

Modules communicate through a lightweight event bus. Events are value types dispatched synchronously within the startup/control task, or queued across tasks.

```cpp
// ModuleEvent.h

namespace PicoLED
{

namespace EventId
{
    // Kernel events
    static constexpr uint32_t ConfigChanged = 1;
    static constexpr uint32_t StateChanged = 2;
    static constexpr uint32_t PresetApplied = 3;
    static constexpr uint32_t RebootRequested = 4;

    // Network events
    static constexpr uint32_t WiFiConnected = 100;
    static constexpr uint32_t WiFiDisconnected = 101;
    static constexpr uint32_t MqttConnected = 102;
    static constexpr uint32_t MqttMessage = 103;

    // Rendering events
    static constexpr uint32_t FrameRendered = 200;
    static constexpr uint32_t SegmentsChanged = 201;
    static constexpr uint32_t BusesChanged = 202;

    // User interaction
    static constexpr uint32_t ButtonPressed = 300;
    static constexpr uint32_t ButtonLongPressed = 301;

    // Module-defined events start here
    static constexpr uint32_t UserDefined = 1000;
}

struct ModuleEvent
{
    uint32_t type;
    std::string_view source;      // Name of the module that emitted it

    // Optional payload — small inline storage
    union
    {
        uint32_t u32;
        int32_t  i32;
        float    f32;
        void*    ptr;
    } payload{};
};

} // namespace PicoLED
```

### Broadcasting & Receiving

```cpp
// Broadcasting an event:
void WiFiModule::onConnect()
{
    kernel.modules().broadcast(ModuleEvent {
        .type = EventId::WiFiConnected,
        .source = name(),
    });
}

// Receiving an event:
void MqttModule::onEvent(Kernel& kernel, const ModuleEvent& event)
{
    if (event.type == EventId::WiFiConnected)
    {
        reconnectMqtt();
    }
}
```

### Cross-Task Events

Events that need to cross task boundaries (e.g., from the network task to the render task) are sent via a FreeRTOS queue:

For the explicit render-task queue contract (producer tasks, payload, FIFO/overflow behavior), see [11-freertos-tasks.md](11-freertos-tasks.md#render-task-ingress-queues-explicit).

```cpp
class ModuleManager
{
public:
    /// Broadcast synchronously to all modules (same task).
    void broadcast(const ModuleEvent& event);

    /// Queue for delivery on another task's next iteration.
    void post(const ModuleEvent& event);

private:
    QueueHandle_t eventQueue_;
    std::vector<std::unique_ptr<Module>> modules_;
};
```

---

## ModuleManager

```cpp
class ModuleManager
{
public:
    ModuleManager();
    ~ModuleManager();

    // ─── Registration ─────────────────────────────────────
    template <typename TModule, typename... Args>
    TModule& add(Args&&... args)
    {
        auto mod = std::make_unique<TModule>(std::forward<Args>(args)...);
        auto& ref = *mod;
        modules_.push_back(std::move(mod));
        sortDirty_ = true;
        return ref;
    }

    // ─── Lifecycle dispatch ───────────────────────────────
    // configure, setup, and loop process modules in ascending priority order.
    // teardown processes in descending (reverse) priority order.
    // Modules with equal priority are processed in registration order.
    void configure(Kernel& kernel);
    void setup(Kernel& kernel);
    void loop(Kernel& kernel);
    void teardown(Kernel& kernel);

    // ─── Events ───────────────────────────────────────────
    void broadcast(const ModuleEvent& event);
    void post(const ModuleEvent& event);
    void drainEventQueue(Kernel& kernel); // called at start of loop

    // ─── Lookup ───────────────────────────────────────────
    [[nodiscard]] Module* find(std::string_view name) const;

    template <typename TModule>
    [[nodiscard]] TModule* find() const;

    template <typename TData>
    [[nodiscard]] TData* getData() const;

    // ─── Iteration ────────────────────────────────────────
    [[nodiscard]] std::span<const std::unique_ptr<Module>> all() const
    {
        return modules_;
    }

private:
    /// Stable-sort modules by ascending priority. Called once before
    /// the first lifecycle dispatch if sortDirty_ is set.
    void ensureSorted();

    std::vector<std::unique_ptr<Module>> modules_;
    bool sortDirty_ = false;
    QueueHandle_t eventQueue_;
};
```

---

## Lifecycle Sequencing

Compatibility note: API examples that use `std::span` assume the project C++23 compatibility header `include/span.hpp`.

```
Boot
  │
    ├─ 1. Kernel services constructed (Config, Pin, Output, Palette, Module managers)
  │
  ├─ 2. registerModules(moduleManager, kernel)  // from ModuleRegistry.h
  │
    ├─ 3. ConfigurationManager::begin()            // mounts LittleFS and ensures `/config` exists
  │
    ├─ 4. moduleManager.configure(kernel)          // owners load and normalize config as needed
  │          │
    │          └─ Each owner: reads raw document bytes, decodes with its own codec, and applies defaults
  │
  ├─ 5. moduleManager.setup(kernel)              // hardware init
  │          │
  │          └─ Each enabled module: setup()
  │                 • Pin allocation
    │                 • Strip/light output configuration  
  │                 • Effect registration
  │
  ├─ 5b. httpServer.configureModuleRoutes(kernel) // modules register endpoints
  │          │
  │          └─ Each enabled module: configureRoutes(kernel, server)
  │                 • GET/POST /api/<module>/config
  │                 • GET /api/<module>/info or /api/<module>/status
  │
  ├─ 6. Start FreeRTOS tasks
  │     ├─ Render task  → renderPipeline.run()
  │     ├─ Network task → httpServer.handleClient()
  │     │     (WiFi events posted via moduleManager.post() → delivered as events)
  │     └─ Module task  → moduleManager.loop(kernel)
  │
  └─ Running...
         │
         ├─ moduleManager.start(kernel) registers module-owned tasks:
         │    • drainEventQueue() → onEvent() for cross-task events
         │    • recurring module work lives inside tasks registered by start()
         │
         ├─ On config save:
         │    • Owning domain encodes its authoritative DTO and calls ConfigurationManager::writeDocument()
         │    • Broadcast EventId::ConfigChanged
         │    • Modules react in onEvent() if needed (e.g., reconnect MQTT)
         │
         └─ On shutdown/reboot:
              • moduleManager.teardown(kernel)
              • Each module: teardown()
```

---

## Example: A Complete Module

```cpp
// modules/buttons/ButtonModule.h
#pragma once

#include "module/Module.h"

namespace PicoLED
{

class ButtonModule : public Module
{
public:
    ButtonModule()
        : Module("buttons", /* priority */ 10)
    {}

    void configure(Kernel& kernel) override
    {
        auto cfg = kernel.config().getModule(name());
        pin_ = cfg["pin"] | 15;
        longPressMs_ = cfg["long_press_ms"] | 600;
    }

    void setup(Kernel& kernel) override
    {
        if (!kernel.pins().allocate(pin_, PinMode::InputPullup, PinOwner::Button))
        {
            setEnabled(false);
            return;
        }
        pinMode(pin_, INPUT_PULLUP);
    }

    void loop(Kernel& kernel) override
    {
        bool pressed = (digitalRead(pin_) == LOW);

        if (pressed && !wasPressed_)
        {
            pressStart_ = millis();
            wasPressed_ = true;
        }
        else if (!pressed && wasPressed_)
        {
            uint32_t duration = millis() - pressStart_;
            auto eventId = (duration >= longPressMs_)
                ? EventId::ButtonLongPressed
                : EventId::ButtonPressed;

            kernel.modules().broadcast(ModuleEvent {
                .type = eventId,
                .source = name(),
                .payload = { .u32 = 0 }, // button index
            });
            wasPressed_ = false;
        }
    }

    void teardown(Kernel& kernel) override
    {
        kernel.pins().release(pin_, PinOwner::Button);
    }

    void configureRoutes(Kernel& kernel, WebServerConfig& server) override
    {
        server.on<GetRequest>("/api/buttons/info",
            [this](HttpRequest& req) -> Response
            {
                JsonDocument doc;
                doc["pin"] = pin_;
                doc["state"] = wasPressed_ ? "pressed" : "released";
                return JsonResponse::create(doc);
            });

        server.on<GetRequest>("/api/buttons/config",
            [this](HttpRequest& req) -> Response
            {
                JsonDocument doc;
                doc["pin"] = pin_;
                doc["long_press_ms"] = longPressMs_;
                return JsonResponse::create(doc);
            });

        server.on<Json>("/api/buttons/config",
            [this, &kernel](HttpRequest& req, JsonDocument&& body) -> Response
            {
                pin_ = body["pin"] | pin_;
                longPressMs_ = body["long_press_ms"] | longPressMs_;

                // Persist changes
                auto cfg = kernel.config().getModuleForWrite(name());
                cfg["pin"] = pin_;
                cfg["long_press_ms"] = longPressMs_;
                kernel.config().markDirty();

                return StringResponse::create(HttpStatus::Ok(),
                    "application/json", "{\"status\":\"ok\"}");
            });
    }

private:
    uint8_t pin_ = 15;
    uint32_t longPressMs_ = 600;
    bool wasPressed_ = false;
    uint32_t pressStart_ = 0;
};

} // namespace PicoLED
```

---

## Comparison: WLED UserMod vs. PicoLED Module

| Aspect | WLED UserMod | PicoLED Module |
|--------|-------------|----------------|
| **Max count** | 4-6 (fixed array) | Unlimited (`std::vector`) |
| **Registration** | `#ifdef` + `usermods.add(new ...)` | `mm.add<T>(args...)` with RTTI |
| **Lifecycle** | `setup()`, `loop()`, `connected()` | `configure()`, `setup()`, `loop()`, `teardown()` + `onEvent()` + rendering overlay hook |
| **Data exchange** | `void**` + type tags | Template `getData<T>()` with compile-time safety |
| **Events** | None — tight coupling | `broadcast()` / `onEvent()` pub-sub |
| **Config** | `addToConfig(JsonObject)` — manual | Each module owns its config endpoints via `configureRoutes()` |
| **Web routes** | None — must hack `wled_server.cpp` | `configureRoutes(server)` lifecycle hook |
| **Web UI** | `appendConfigData()` appending raw HTML | Module-contributed UI components via manifest |
| **State / info** | Centralized `addToState()` / `addToInfo()` callbacks | Modules register their own `/api/<module>/...` endpoints |
| **Teardown** | None | `teardown()` with RAII pin/resource release |
| **Dependencies** | Access all globals | Explicit `Kernel&` reference, `find<T>()` for inter-module |
| **Ordering** | Registration order only | `configure` → `setup` stages allow dependency resolution |

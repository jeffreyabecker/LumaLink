# LumaLink — Module System

## Current Build-Time Module Model

Module selection and registration are CMake-driven.

- Root `CMakeLists.txt` owns the enabled-module lists per build profile (`LUMALINK_ENABLED_MODULES_NATIVE_APP`, `_NATIVE_TESTS`, `_PICO2W`). These lists are the sole authority for which modules are active.
- Every module provides `modules/<name>/Module.cmake` declaring sources, include roots, optional `TARGETS` restriction, and optional `WEB_DIRECTORY`.
- Modules that own native host suites may also declare `TEST_SOURCE_ROOTS` and optional `TEST_INCLUDE_ROOTS` in `Module.cmake`.
- `cmake/ModuleMetadata.cmake` aggregates all declarations and emits per-target selected-module manifests at configure time under `.out/build/<preset>/generated/<target>/module/module-selection.generated.json`.
- `tools/gen_module_list.py` reads the manifest to emit `ModuleRegistry.h`.
- For the `native_tests` target, CMake also gathers selected module-owned native test sources and emits `NativeTestRegistry.h` for the consolidated test runner.
- `tools/gen_web_module_aliases.py` reads the manifest to emit `web/build-generated/module-aliases.generated.json` for Vite alias resolution.

`modules.json` at repo root is the module catalog and compatibility metadata source. It is validated at configure time for parity with `Module.cmake` declarations. It is not the active build-selection authority.

Per-module `module.json` metadata defines:

- `name`, `displayName`, `description`
- `dependencies` for dependency ordering in `gen_module_list.py`
- `firmware` metadata (`header`, `className`, `namespace`) when firmware code exists
- `web` metadata (`navigation`) for shell-facing navigation contributions when needed

Selected modules that provide a `modules/<name>/web/` directory are included in the web build automatically.

Build tooling guarantees:

- Dependency validation (missing dependency, disabled dependency, and cycle detection) enforced at configure time by CMake
- Deterministic dependency-safe module registration order produced by `lumalink_collect_modules()` and preserved in the manifest
- Build-target gating for target-specific modules via `TARGETS` restrictions in `Module.cmake`
- Configure-time parity validation between `Module.cmake` declarations and `modules.json`
- Native host test participation that follows the selected module set when modules declare `TEST_SOURCE_ROOTS`

Native host test ownership rules:

- Module-owned native suites belong under `modules/<name>/tests/native/` and should be declared through `TEST_SOURCE_ROOTS`.
- App-owned and kernel-owned suites belong under `test/test_native/app/`.
- Cross-module integration suites belong under `test/test_native/integration/`.
- `test/test_native/test_main.cpp` is the shared harness entrypoint, not the long-term home for module-specific suite bodies.

See `docs/usage/selected-module-manifest-contract.md` for the full manifest schema and consumer contracts.
See `docs/vision-plan/09-build-system.md` for the complete build pipeline and workflow reference.

## Overview

The Module is the fundamental organizational and extensibility unit in LumaLink. Unlike WLED's "UserMod" which is a second-class plugin bolted onto a monolithic core, LumaLink modules are **the primary way to add functionality**. WiFi, HTTP, MQTT, buttons, OTA — these are all modules.

Module selection is entirely a **build-time concern**. One of the primary targets is embedded devices (Raspberry Pi Pico 2 W) which do not support dynamic module load/unload. Changing the module set requires producing a different build; the active CMake profile owns compiled-module selection and generator inputs, while `modules.json` remains module catalog metadata rather than a target-selection authority.

---

## Design Goals

1. **First-class lifecycle** — Modules have well-defined stages: initialize, configure, start, shutdown.
2. **Dependency-ordered execution** — Modules declare dependencies; lifecycle hooks execute in dependency-safe order (shutdown in reverse).
3. **Service-mediated communication** — Modules interact through kernel-owned services and the message bus rather than tight coupling.
4. **Self-contained configuration** — Each module owns its config schema and persistence.
5. **Web UI participation** — Modules declare their routes and UI contributions through lifecycle hooks and build-time metadata.
6. **No artificial limit on count** — `std::vector` storage, not a fixed-size array.

---

## Module Base Class

The module base class defines identity, criticality, and lifecycle hooks. There is no runtime enable/disable mechanism — module presence is determined at build time by the CMake enabled-module lists and `Module.cmake` declarations.

```cpp
namespace lumalink
{

class Module
{
public:
    explicit Module(std::string_view name, bool critical = false)
        : name_(name), critical_(critical)
    {}

    virtual ~Module() = default;

    // Non-copyable, non-movable (registered by pointer)
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    // ─── Identity ──────────────────────────────────────────────
     std::string_view name() const { return name_; }
     bool isCritical() const { return critical_; }

    // ─── Lifecycle Hooks ───────────────────────────────────────

    /// Called once after all modules are registered. Resolve service
    /// references from the ServiceRegistry here.
    virtual bool initialize(ServiceRegistry& services) { return true; }

    /// Called once after all modules have initialized. Read configuration
    /// and prepare derived state here.
    virtual bool configure(ServiceRegistry& services) { return true; }

    /// Called once when the kernel is starting. Register recurring tasks,
    /// routes, and runtime callbacks here.
    virtual bool start(ServiceRegistry& services) { return true; }

    /// Called when the system is shutting down.
    virtual void shutdown(ServiceRegistry& services) {}

private:
    std::string_view name_;
    bool critical_ = false;
};

} // namespace lumalink
```

---

## Effect Module Contribution Contract

Effect catalog ownership remains kernel-owned through `EffectManager`, but concrete effect packs should be implemented as ordinary modules with names under the `effects.*` namespace.

- Effect modules should derive from `EffectModule` rather than calling `kernel.effects().registerEffect(...)` directly.
- `EffectModule` keeps contribution inside the normal module lifecycle and supports registration during either `configure` or `setup`.
- Effect implementations should contribute registrations through `EffectRegistrar`, which stamps `sourceModule` from the owning module name before forwarding to `EffectManager`.
- Boot-time effect packs should treat their module name as the stable ownership boundary for every effect id they contribute.
- `EffectRegistration::tags` is a public comma-separated string used by the UI to organize and filter effect families inside a module's catalog slice.

This keeps first-party and future extension effect packs on the same lifecycle path as every other LumaLink module.

The initial default-built first-party effect-pack wave is a single `effects.core` module.

- `effects.core` owns the shipped fallback/default effect plus the planned first-party 1D catalog.
- Motion, sparkle, atmosphere, and showcase families should be organized for the UI with effect-registration tags rather than separate built-in module boundaries.

## Typed Data Exchange

> **Note:** The API examples in the remaining sections below are illustrative of each pattern's intent. The actual Module base class and lifecycle signatures are defined in `src/module/Module.h`; code shown here may reference aspirational hooks (e.g. `getModuleData`, `enabledByDefault`, `configureRoutes`, `teardown`, `loop`, `onEvent`) that are not part of the current implementation.

WLED's `um_data_t` uses a `void**` array with type tags — error-prone and untyped. LumaLink uses **a template method on ModuleManager** that returns a typed pointer:

```cpp
// Module that provides data declares a known struct:
namespace lumalink::audio_data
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
     TData* getData() const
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
     Module* find(std::string_view name) const
    {
        for (auto& mod : modules_)
        {
            if (mod->name() == name) return mod.get();
        }
        return nullptr;
    }

    /// Find a module by type.
    template <typename TModule>
     TModule* find() const
    {
        for (auto& mod : modules_)
## Event Bus

Modules communicate through a lightweight event bus. Events are value types dispatched synchronously within the startup/control task, or queued across tasks.
{
namespace EventId
{
    static constexpr uint32_t PresetApplied = 3;
    static constexpr uint32_t RebootRequested = 4;
    static constexpr uint32_t MqttMessage = 103;

    // User interaction
    static constexpr uint32_t ButtonPressed = 300;
    static constexpr uint32_t ButtonLongPressed = 301;
    uint32_t type;
    std::string_view source;      // Name of the module that emitted it

    ## Current Build-Time Module Model
        void*    ptr;
    } payload{};
};

```cpp
// Broadcasting an event:
void WiFiModule::onConnect()
{
}

// Receiving an event:
void MqttModule::onEvent(Kernel& kernel, const ModuleEvent& event)
{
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
     Module* find(std::string_view name) const;

    template <typename TModule>
     TModule* find() const;

    template <typename TData>
     TData* getData() const;

    // ─── Iteration ────────────────────────────────────────
     std::span<const std::unique_ptr<Module>> all() const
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
  │          └─ Each module: setup()
  │                 • Pin allocation
    │                 • Strip/light output configuration  
  │                 • Effect registration
  │
  ├─ 5b. httpServer.configureModuleRoutes(kernel) // modules register endpoints
  │          │
  │          └─ Each module: configureRoutes(kernel, server)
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

namespace lumalink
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

} // namespace lumalink
```

---

## Comparison: WLED UserMod vs. LumaLink Module

Both WLED and LumaLink determine the module set at build time. The difference is architectural quality, not runtime dynamism.

| Aspect | WLED UserMod | LumaLink Module |
|--------|-------------|----------------|
| **Max count** | 4-6 (fixed array) | Unlimited (`std::vector`) |
| **Registration** | `#ifdef` + `usermods.add(new ...)` | `modules.json` + generated registry (`ModuleRegistry.h`) |
| **Lifecycle** | `setup()`, `loop()`, `connected()` | `initialize()`, `configure()`, `start()`, `shutdown()` |
| **Config** | `addToConfig(JsonObject)` — manual | Each module owns its config domain and endpoints |
| **Web routes** | None — must hack `wled_server.cpp` | Routes registered during module lifecycle |
| **Web UI** | `appendConfigData()` appending raw HTML | Module-contributed UI components via build-time metadata |
| **State / info** | Centralized `addToState()` / `addToInfo()` callbacks | Modules register their own `/api/<module>/...` endpoints |
| **Shutdown** | None | `shutdown()` with RAII resource release |
| **Dependencies** | Access all globals | `ServiceRegistry&` reference, explicit service resolution |
| **Ordering** | Registration order only | Rank-ordered lifecycle with dependency-safe generation |


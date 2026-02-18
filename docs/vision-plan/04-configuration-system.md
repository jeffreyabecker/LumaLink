# PicoLED — Configuration System

## Overview

PicoLED centralizes all persistent configuration through a `ConfigurationManager` service. Unlike WLED's approach — where configuration is scattered across 200+ globals and manually serialized in a 500-line `cfg.cpp` — PicoLED treats configuration as a structured, module-owned resource managed by the kernel.

---

## Design Principles

1. **Single source of truth** — All config lives in `/cfg.json` on LittleFS.
2. **Module-owned** — Each module declares and manages its own config section.
3. **Schema-aware** — Modules can declare defaults, types, and constraints.
4. **Change notification** — Config changes emit events so modules can react.
5. **Atomic writes** — Config is written to a temp file and renamed to prevent corruption.
6. **ArduinoJson 7** — All serialization uses ArduinoJson's `JsonDocument`.

---

## Configuration File Structure

```json
{
    "device": {
        "name": "PicoLED-001",
        "mdns": "picoled"
    },
    "hw": {
        "led": {
            "buses": [
                {
                    "type": "WS2812",
                    "pin": 16,
                    "length": 60,
                    "color_order": "GRB"
                }
            ],
            "max_power_mw": 5000,
            "target_fps": 60
        }
    },
    "modules": {
        "wifi": {
            "enabled": true,
            "ssid": "MyNetwork",
            "password": "***",
            "hostname": "picoled"
        },
        "mqtt": {
            "enabled": false,
            "broker": "192.168.1.100",
            "port": 1883,
            "topic": "picoled"
        },
        "buttons": {
            "enabled": true,
            "pin": 15,
            "long_press_ms": 600
        },
        "http": {
            "enabled": true,
            "port": 80
        }
    }
}
```

### Key Design Choices

- **WiFi credentials** are stored in a **separate** file (`/wsec.json`) with restrictive access, not returned by the info API.
- Module configs are scoped under `"modules".<name>` — the manager routes the correct sub-object to each module.
- Hardware config (`"hw"`) is managed by the kernel's BusManager and PinManager, not by modules.

---

## ConfigurationManager API

```cpp
namespace PicoLED
{

class ConfigurationManager
{
public:
    explicit ConfigurationManager(const char* configPath = "/cfg.json");

    // ─── Lifecycle ──────────────────────────────────────

    /// Load configuration from LittleFS. Called once at boot.
    bool load();

    /// Save current configuration to LittleFS atomically.
    bool save();

    /// Reset to factory defaults (delete cfg.json and reboot).
    void resetToDefaults();

    // ─── Root Access ────────────────────────────────────

    /// Read-only access to the full document.
    [[nodiscard]] JsonObjectConst root() const;

    /// Mutable access (for kernel services during initial config).
    [[nodiscard]] JsonObject root();

    // ─── Module Config ──────────────────────────────────

    /// Get a module's config section (read-only).
    [[nodiscard]] JsonObjectConst getModule(std::string_view moduleName) const;

    /// Get a module's config section (mutable, for route handlers to write back).
    [[nodiscard]] JsonObject getModuleForWrite(std::string_view moduleName);

    // ─── Device Config ──────────────────────────────────

    [[nodiscard]] std::string_view deviceName() const;
    void setDeviceName(std::string_view name);

    // ─── Hardware Config ────────────────────────────────

    [[nodiscard]] JsonObjectConst hardware() const;

    // ─── Change Tracking ────────────────────────────────

    /// Mark config as dirty. The main loop will persist it.
    void markDirty();

    /// Check if config needs saving.
    [[nodiscard]] bool isDirty() const;

    // ─── Secure Storage ─────────────────────────────────

    /// Read a secure value (e.g., WiFi password). Not included in API responses.
    [[nodiscard]] std::optional<String> getSecure(std::string_view key) const;

    /// Write a secure value.
    void setSecure(std::string_view key, std::string_view value);

private:
    JsonDocument doc_;
    const char* configPath_;
    bool dirty_ = false;

    bool loadSecureValues();
    bool saveSecureValues();
};

} // namespace PicoLED
```

---

## Module Config Lifecycle

### Boot Sequence

```
1. ConfigurationManager::load()  →  reads /cfg.json into JsonDocument
2. moduleManager.configure(kernel)
     → Each module reads kernel.config().getModule(name()) in its configure() method
     → Modules apply defaults with the | operator and write back via
       kernel.config().getModuleForWrite(name()) + markDirty() if needed
3. If dirty → ConfigurationManager::save()  →  writes /cfg.json
```

### Runtime Config Update (from HTTP API)

Modules handle their own config endpoints. A typical pattern:

```
1. HTTP POST /api/<module>/config  →  handled by module's route handler
2. Module updates its internal state from the JSON body
3. Module writes back to config: kernel.config().getModuleForWrite(name())
4. kernel.config().markDirty()
5. ConfigurationManager detects dirty flag and saves on next loop iteration
6. Optional: module broadcasts EventType::ConfigChanged
```

---

## Atomic File Writes

To prevent config corruption from power loss during writes:

```cpp
bool ConfigurationManager::save()
{
    // 1. Write to temp file
    File tmp = LittleFS.open("/cfg.tmp", "w");
    if (!tmp) return false;

    serializeJsonPretty(doc_, tmp);
    tmp.close();

    // 2. Remove old file
    LittleFS.remove(configPath_);

    // 3. Rename temp to final
    LittleFS.rename("/cfg.tmp", configPath_);

    dirty_ = false;
    return true;
}
```

---

## Config Defaults Pattern

Modules read their config in `configure()` and write it back in their route handlers using the `value | default` pattern:

```cpp
void WiFiModule::configure(Kernel& kernel)
{
    auto cfg = kernel.config().getModule(name());
    ssid_     = cfg["ssid"] | "";
    hostname_ = cfg["hostname"] | "picoled";
    channel_  = cfg["channel"] | 0;
    hidden_   = cfg["hidden"] | false;

    // If essential config is missing, write defaults
    if (ssid_.length() == 0)
    {
        auto w = kernel.config().getModuleForWrite(name());
        w["hostname"] = hostname_;
        w["channel"] = channel_;
        w["hidden"] = hidden_;
        kernel.config().markDirty();
    }
}

void WiFiModule::configureRoutes(Kernel& kernel, WebServerConfig& server)
{
    server.on<GetRequest>("/api/wifi/config",
        [this](HttpRequest& req) -> Response
        {
            JsonDocument doc;
            doc["ssid"]     = ssid_;
            doc["hostname"] = hostname_;
            doc["channel"]  = channel_;
            doc["hidden"]   = hidden_;
            // Note: password stored in secure storage, not here
            return JsonResponse::create(doc);
        });

    server.on<Json>("/api/wifi/config",
        [this, &kernel](HttpRequest& req, JsonDocument&& body) -> Response
        {
            ssid_     = body["ssid"] | ssid_;
            hostname_ = body["hostname"] | hostname_;
            channel_  = body["channel"] | channel_;
            hidden_   = body["hidden"] | hidden_;

            auto cfg = kernel.config().getModuleForWrite(name());
            cfg["ssid"]     = ssid_;
            cfg["hostname"] = hostname_;
            cfg["channel"]  = channel_;
            cfg["hidden"]   = hidden_;
            kernel.config().markDirty();

            return StringResponse::create(HttpStatus::Ok(),
                "application/json", "{\"status\":\"ok\"}");
        });
}
```

---

## Comparison: WLED vs. PicoLED Configuration

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **Storage** | `/cfg.json` on SPIFFS/LittleFS | `/cfg.json` on LittleFS |
| **Write safety** | Direct overwrite | Atomic write-rename |
| **State ownership** | 200+ global variables | Module-scoped fields |
| **Serialization** | ~500-line `serializeConfig()` manually listing every var | Modules serialize in their own route handlers |
| **Deserialization** | ~500-line `deserializeConfig()` with `CJSON()` macro | Modules deserialize in their own route handlers |
| **Secrets** | WiFi PSK in separate `/wsec.json` | Same pattern, generalized to any secure value |
| **Change notification** | Flag `doSerializeConfig` checked in main loop | `EventType::ConfigChanged` broadcast |
| **Defaults** | Hardcoded in variable declarations, re-applied by deserialize | Codified in `configure()` with `|` operator |
| **Access pattern** | Any code reads/writes globals directly | Module reads its section via `kernel.config().getModule(name())` |
| **API pattern** | Centralized `addToConfig`/`readFromConfig` callbacks | Each module owns its `/api/<module>/config` endpoints |

# PicoLED — Configuration System

## Overview

PicoLED centralizes persistence through `ConfigurationManager`, but **ownership is fully module-scoped**. Each module stores and loads its own JSON document at `/config/<module>.json` on LittleFS. Unlike WLED's approach — where configuration is scattered across globals and manually serialized in large central functions — PicoLED keeps config isolated per module.

---

## Design Principles

1. **Single source of truth** — Each module's config lives in `/config/<module_name>.json` on LittleFS.
2. **Module-owned** — Each module owns its schema, defaults, and persistence lifecycle.
3. **Schema-aware** — Modules can declare defaults, types, and constraints.
4. **Change notification** — Config changes emit events so modules can react.
5. **Atomic writes** — Config is written to a temp file and renamed to prevent corruption.
6. **ArduinoJson 7** — All serialization uses ArduinoJson's `JsonDocument`.

---

## Configuration File Structure

Configuration is stored as one file per module under `/config`:

| Module | Path | Example Fields |
|--------|------|----------------|
| Device | `/config/device.json` | `name`, `version` |
| Hardware | `/config/hardware.json` | `outputs[]` with `kind: "strip" | "light" | "aggregateStrip"` |
| WiFi | `/config/wifi.json` | `ssid`, `hostname`, `channel`, `hidden` |
| MQTT | `/config/mqtt.json` | `enabled`, `broker`, `port`, `topic` |
| Buttons | `/config/buttons.json` | `enabled`, `pin`, `long_press_ms` |
| HTTP | `/config/http.json` | `enabled`, `port` |

Example module file (`/config/wifi.json`):

```json
{
    "enabled": true,
    "ssid": "MyNetwork",
    "hostname": "picoled",
    "channel": 0,
    "hidden": false
}
```

### Key Design Choices

- **WiFi credentials** are stored in the same module config file (`/config/wifi.json`). They are not exposed over HTTP because the web server serves only `/www/`, while `ConfigurationManager` reads/writes only `/config/`.
- `WiFiModule` is responsible for redacting sensitive fields (for example `password`) from API responses.
- There is no shared root `cfg.json` object; each module file is independent.
- Hardware-related settings are stored in the owning module's file (for example strip/light output settings in the hardware/LED module file).

---

## ConfigurationManager API

```cpp
namespace PicoLED
{

class ConfigurationManager
{
public:
    explicit ConfigurationManager(FS& filesystem, const char* configPath = "/config");

    // ─── Lifecycle ──────────────────────────────────────

    /// Mount filesystem and ensure config folder exists.
    bool begin();

    // ─── Module Config ──────────────────────────────────

    /// Read a module file from /config/<module>.json.
    [[nodiscard]] JsonObject read(const char* moduleName);

    /// Write a module file atomically to /config/<module>.json.
    bool write(const char* moduleName, JsonObject moduleConfig);

private:
    JsonDocument doc_;
    FS& filesystem_;
    const char* configPath_;
};

} // namespace PicoLED
```

---

## Module Config Lifecycle

### Boot Sequence

```
1. ConfigurationManager::begin()  →  mounts FS and ensures `/config` exists
2. moduleManager.configure(kernel)
    → Each module reads kernel.config().read(name()) in its configure() method
    → Modules apply defaults with the `|` operator and call `write(name(), cfg)` if needed
3. Updated module config is persisted immediately to `/config/<module>.json`
```

### Runtime Config Update (from HTTP API)

Modules handle their own config endpoints. A typical pattern:

```
1. HTTP POST /api/<module>/config  →  handled by module's route handler
2. Module updates its internal state from the JSON body
3. Module writes back to config: `kernel.config().write(name(), moduleCfg)`
4. `ConfigurationManager` writes `/config/<module>.json` atomically
5. Optional: module broadcasts `EventId::ConfigChanged`
```

---

## Atomic File Writes

To prevent config corruption from power loss during writes:

```cpp
bool ConfigurationManager::write(const char* moduleName, JsonObject moduleConfig)
{
    const String path = moduleFilePath(moduleName);

    // 1. Write to temp file
    File tmp = filesystem_.open(path + ".tmp", "w");
    if (!tmp) return false;

    serializeJsonPretty(moduleConfig, tmp);
    tmp.close();

    // 2. Remove old file
    filesystem_.remove(path);

    // 3. Rename temp to final
    filesystem_.rename(path + ".tmp", path);

    return true;
}
```

Typed config preference:

- When a config slice has a stable, named shape, model it as a dedicated class or struct that implements `IsJsonSerializable`.
- Prefer `ConfigurationManager::read<T>(...)` and `write<T>(...)` for those typed configs instead of open-coded `JsonObject` field access.
- Reserve direct `JsonObject` reads and writes for genuinely dynamic or schema-less payloads.
- Hardware/output config falls into the typed category: prefer `HardwareConfig`, `StripOutputConfig`, `LightOutputConfig`, and `AggregateStripOutputConfig` over ad-hoc field access.

---

## Config Defaults Pattern

Prefer typed config objects for stable config slices:

```cpp
struct DeviceConfig
{
    String name = "picoled";
    String version = ProjectVersion;

    [[nodiscard]] static DeviceConfig fromJsonObject(const JsonObject& json)
    {
        DeviceConfig config;
        config.name = json["name"] | "picoled";
        config.version = json["version"] | ProjectVersion;
        return config;
    }

    [[nodiscard]] JsonObject toJsonObject() const;
};

DeviceConfig deviceConfig = kernel.config().read("device", DeviceConfig{});
kernel.config().write("device", deviceConfig);
```

Use raw `JsonObject` access only when the schema is intentionally dynamic.

Modules read their config in `configure()` and write it back in their route handlers using the `value | default` pattern:

```cpp
void WiFiModule::configure(Kernel& kernel)
{
    auto cfg = kernel.config().read(name());
    ssid_     = cfg["ssid"] | "";
    hostname_ = cfg["hostname"] | "picoled";
    channel_  = cfg["channel"] | 0;
    hidden_   = cfg["hidden"] | false;

    // If essential config is missing, write defaults
    if (ssid_.length() == 0)
    {
        cfg["hostname"] = hostname_;
        cfg["channel"] = channel_;
        cfg["hidden"] = hidden_;
        kernel.config().write(name(), cfg);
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
            // Note: password is persisted in /config/wifi.json but intentionally omitted from API output.
            return JsonResponse::create(doc);
        });

    server.on<Json>("/api/wifi/config",
        [this, &kernel](HttpRequest& req, JsonDocument&& body) -> Response
        {
            ssid_     = body["ssid"] | ssid_;
            hostname_ = body["hostname"] | hostname_;
            channel_  = body["channel"] | channel_;
            hidden_   = body["hidden"] | hidden_;

            auto cfg = kernel.config().read(name());
            cfg["ssid"]     = ssid_;
            cfg["hostname"] = hostname_;
            cfg["channel"]  = channel_;
            cfg["hidden"]   = hidden_;
            kernel.config().write(name(), cfg);

            return StringResponse::create(HttpStatus::Ok(),
                "application/json", "{\"status\":\"ok\"}");
        });
}
```

---

## Comparison: WLED vs. PicoLED Configuration

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **Storage** | `/cfg.json` on SPIFFS/LittleFS | `/config/<module>.json` on LittleFS |
| **Write safety** | Direct overwrite | Atomic write-rename |
| **State ownership** | 200+ global variables | Module-scoped fields |
| **Serialization** | ~500-line `serializeConfig()` manually listing every var | Modules serialize in their own route handlers |
| **Deserialization** | ~500-line `deserializeConfig()` with `CJSON()` macro | Modules deserialize in their own route handlers |
| **Secrets** | WiFi PSK in separate `/wsec.json` | WiFi secrets stored in `/config/wifi.json`; `WiFiModule` redacts sensitive fields from API responses and `/config` is not served by HTTP |
| **Change notification** | Flag `doSerializeConfig` checked in main loop | `EventId::ConfigChanged` broadcast by the owning module |
| **Defaults** | Hardcoded in variable declarations, re-applied by deserialize | Codified in `configure()` with `|` operator |
| **Access pattern** | Any code reads/writes globals directly | Module reads/writes its own file via `kernel.config().read(name())` / `write(name(), cfg)` |
| **API pattern** | Centralized `addToConfig`/`readFromConfig` callbacks | Each module owns its `/api/<module>/config` endpoints |

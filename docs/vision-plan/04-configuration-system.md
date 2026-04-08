# PicoLED — Configuration System

## Overview

PicoLED centralizes persistence through `ConfigurationManager`, but **ownership is fully domain-scoped**. `ConfigurationManager` is a raw document store for `/config`; each owning manager or module decides how a document is encoded, decoded, validated, defaulted, and migrated. Unlike WLED's approach, where configuration is scattered across globals and large central serialization functions, PicoLED keeps config isolated per owning service.

---

## Design Principles

1. **Single source of truth** — Each config domain lives under `/config` on LittleFS through `ConfigurationManager`.
2. **Owner-owned** — Each persisted domain owns its schema, defaults, and persistence lifecycle.
3. **Schema-aware** — Owners declare defaults, types, and validation rules in their own free codec functions or stores.
4. **Change notification** — Config changes emit events so modules can react.
5. **Atomic writes** — Config is written to a temp file and renamed to prevent corruption.
6. **Codec-neutral persistence gateway** — `ConfigurationManager` only moves owned byte payloads; JSON or MessagePack parsing happens in owner-side code.

---

## Configuration File Structure

Configuration is stored as one file per persisted domain under `/config`:

| Module | Path | Example Fields |
|--------|------|----------------|
| Outputs | `/config/outputs.msgpack` | Rendering-owned MessagePack document containing `outputs[]` with compact persisted keys |
| WiFi | `/config/wifi.json` | `ssid`, `hostname`, `channel`, `hidden` |
| MQTT | `/config/mqtt.json` | `enabled`, `broker`, `port`, `topic` |
| Buttons | `/config/buttons.json` | `enabled`, `pin`, `long_press_ms` |
| HTTP | `/config/http.json` | `enabled`, `port` |

Example domain-owned JSON file (`/config/wifi.json`):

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

- **WiFi credentials** are stored in the same domain-owned config file (`/config/wifi.json`). They are not exposed over HTTP because the web server serves only `/www/`, while `ConfigurationManager` reads and writes only `/config/`.
- `WiFiModule` is responsible for redacting sensitive fields (for example `password`) from API responses.
- There is no shared root `cfg.json` object; each module file is independent.
- Hardware-related settings are stored in the owning module's file, while logical output endpoint definitions live in the outputs module file.
- Device identity is not currently persisted; it comes from one compile-time configured static `DeviceConfig` instance.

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

    // ─── Raw Document Access ───────────────────────────

    [[nodiscard]] ConfigDocument readDocument(std::string_view documentKey);
    bool writeDocument(std::string_view documentKey, std::span<const uint8_t> content);
    bool removeDocument(std::string_view documentKey);

private:
    FS& filesystem_;
    std::string configPath_;
};

} // namespace PicoLED
```

`ConfigurationManager` is intentionally a raw-byte persistence gateway only.

- Domain owners should build named free functions around it, such as `readWifiConfigDocument(...)`, `writeWifiConfigDocument(...)`, `parseWifiConfigPayload(...)`, or `serializeWifiConfigPayload(...)`.
- Spec definitions and codec free functions should live next to the owning config DTO, manager-owned document model, or transport DTO they serialize or deserialize.
- Do not create a repo-wide central registry of persisted specs. Keep custom decoders and encode or decode rules owner-local.
- When a domain persists MessagePack, that owner seam should perform the spec-backed JSON-tree to MessagePack handoff immediately around `readDocument()` and `writeDocument()`.
- Any typed, templated, or trait-based helper API layered onto `ConfigurationManager` is deprecated and out of bounds, including historical or hypothetical helpers such as `readConfig<T>(...)`, `writeConfig<T>(...)`, `readJson<T>(...)`, `writeJson<T>(...)`, or wrappers backed by `JsonContractTraits<T>` or `DocumentTraits`.
- If such helpers exist in a legacy branch or old example, treat them as deprecated compatibility shims and migrate call sites to well-named owner-side free functions.

---

## Module Config Lifecycle

### Boot Sequence

```
1. ConfigurationManager::begin()  →  mounts FS and ensures `/config` exists
2. Owning managers or modules read raw config documents through `readDocument()`
3. Each owner decodes, validates, and applies defaults in its own free codec functions or store
4. Any normalized or migrated document is re-encoded by the owner and persisted through `writeDocument()`
```

### Runtime Config Update (from HTTP API)

Modules handle their own config endpoints. A typical pattern:

```
1. HTTP POST /api/<module>/config  →  handled by module's route handler
2. Module updates its internal state from the JSON body
3. Module or service snapshots its authoritative DTO and encodes it into the chosen on-disk format
4. `ConfigurationManager` writes the owning domain's target document atomically via `writeDocument()`
5. Optional: module broadcasts `EventId::ConfigChanged`
```

---

## Atomic File Writes

To prevent config corruption from power loss during writes:

```cpp
bool ConfigurationManager::writeDocument(std::string_view documentKey, std::span<const uint8_t> content)
{
    const std::string path = documentPath(documentKey);
    const std::string tempPath = path + ".tmp";

    // 1. Write to temp file
    File tmp = filesystem_.open(tempPath.c_str(), "w");
    if (!tmp) return false;

    const size_t bytesWritten = content.empty() ? 0 : tmp.write(content.data(), content.size());
    if (!content.empty() && bytesWritten != content.size())
    {
        tmp.close();
        filesystem_.remove(tempPath.c_str());
        return false;
    }

    tmp.close();

    // 2. Remove old file
    filesystem_.remove(path.c_str());

    // 3. Rename temp to final
    filesystem_.rename(tempPath.c_str(), path.c_str());

    return true;
}
```

Typed config preference:

- When a config slice has a stable, named shape, model it as a dedicated class or struct with owner-side free codec functions.
- Prefer owner-side free codec functions over open-coded `JsonObject` field access, even when the current on-disk format is still JSON.
- Keep the spec definition and any owner-local custom decoder next to that dedicated type or the owner boundary that persists it.
- Reserve direct `JsonObject` access for codec free functions or genuinely dynamic payloads, not for `ConfigurationManager` itself.
- Hardware/output config falls into the typed category: prefer `HardwareConfig`, `StripOutputConfig`, and `LightOutputConfig` over ad-hoc field access.
- Rendering-owned persistence codecs for `OutputsConfig`, `SegmentConfig`, and `RenderStateConfig` are centralized in `src/control/contracts/rendering/RenderingJsonPersistence.h`, with rendering field/shape helpers in `src/control/contracts/rendering/RenderingJsonCodecDetail.h`; the DTO definitions are consolidated in `src/config/RenderingConfigs.h`.
- `RenderingManager` persists `outputs`, `segments`, and `render-state` through raw `ConfigurationManager::readDocument()` and `writeDocument()` byte payloads using MessagePack documents (`outputs.msgpack`, `segments.msgpack`, `render-state.msgpack`).
- Do not use trait-based serialization systems or member-owned DTO codec methods for persisted config models. Prefer named free functions owned by the domain.

---

## Config Defaults Pattern

Prefer typed config objects or owner-side static configuration for stable config slices:

```cpp
const DeviceConfig& deviceConfig = StaticDeviceConfig;
```

Use owner-side free codec functions when the schema is stable, and reserve raw `JsonObject` access for intentionally dynamic payloads.

Owners should decode immediately after `readDocument()` and persist by re-encoding their authoritative DTO:

```cpp
WifiConfig readWifiConfig(ConfigurationManager& configurationManager, const WifiConfig& fallback)
{
    const ConfigDocument document = configurationManager.readDocument("wifi.json");
    if (!document.exists || document.content.empty())
    {
        return fallback;
    }

    JsonDocument jsonDocument;
    const DeserializationError error =
        deserializeJson(jsonDocument, document.content.data(), document.content.size());
    if (error)
    {
        return fallback;
    }

    return parseWifiConfigDocument(jsonDocument.as<JsonObjectConst>(), fallback);
}
```

---

## Comparison: WLED vs. PicoLED Configuration

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **Storage** | `/cfg.json` on SPIFFS/LittleFS | `/config/<domain>.*` on LittleFS for persisted domains; compile-time static config where persistence is unnecessary |
| **Write safety** | Direct overwrite | Atomic write-rename |
| **State ownership** | 200+ global variables | Module-scoped fields |
| **Serialization** | ~500-line `serializeConfig()` manually listing every var | Each owning domain serializes through its own well-named free codec functions |
| **Deserialization** | ~500-line `deserializeConfig()` with `CJSON()` macro | Each owning domain deserializes through its own well-named free codec functions |
| **Secrets** | WiFi PSK in separate `/wsec.json` | WiFi secrets stored in `/config/wifi.json`; `WiFiModule` redacts sensitive fields from API responses and `/config` is not served by HTTP |
| **Change notification** | Flag `doSerializeConfig` checked in main loop | `EventId::ConfigChanged` broadcast by the owning module |
| **Defaults** | Hardcoded in variable declarations, re-applied by deserialize | Codified in owner-side DTOs plus named free codec functions |
| **Access pattern** | Any code reads/writes globals directly | Owning domain reads or writes its own document through `ConfigurationManager::readDocument()` / `writeDocument()` |
| **API pattern** | Centralized `addToConfig`/`readFromConfig` callbacks | Each module owns its `/api/<module>/config` endpoints |

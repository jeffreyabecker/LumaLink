# LumaLink — Web Server & Web UI

## Overview

LumaLink replaces WLED's ESPAsyncWebServer with `lumalink::http`, a pipeline-based HTTP server library for the Pico Arduino platform. Platform-owned transport and filesystem contracts come from `lumalink::platform`. The web UI is rebuilt from scratch using modern frontend tooling (Vite + vanilla JavaScript), producing optimized bundles served from LittleFS.

Dependency import rules:

- Use `LumaLinkHttp.h` for HTTP-library imports.
- Use `LumaLinkPlatform.h` for platform-library imports.
- Do not include dependency-internal headers from either library.
- Do not keep compatibility layers, aliases, or shims for the old dependency names.

Architecture rule:

- The HTTP/REST control surface is hosted by the `http` module.
- Runtime/bootstrap owns the transport factory and listen-port publication consumed by that module.
- The `http` module owns HTTP server composition, route registration, OpenAPI publication, and HTTP task registration over those runtime-owned transport inputs.
- Static web content serving and frontend-serving middleware configuration are owned by the `web_frontend` module.
- The entire browser frontend build is gated by the `web_frontend` module; if it is not enabled in `modules.json`, browser frontend asset generation should be skipped.
- The browser UI is a peer client of the same command/query contracts and should be extended through module metadata and `ui.extensions.*` contributions.
- Frontend extension contracts for navigation, component registration, and theming are defined in [../usage/web-ui-module-integration-architecture.md](../usage/web-ui-module-integration-architecture.md).
- Serial, DDP, HTTP, and web-facing control surfaces all participate through the module system rather than through a special out-of-band control path.
- REST routes should remain explicit and readable in the HTTP layer rather than being generated from hidden runtime metadata.
- Prefer a static client shell built into `data/www`; the server should serve assets, APIs, websockets, and only minimal runtime bootstrap JSON when device-specific values are required.

Backend OpenAPI rule:

- `LUMALINK_ENABLE_HTTP_OPENAPI` controls backend OpenAPI route registration, document composition, and in-firmware schema contribution wiring.
- Development-oriented builds keep backend OpenAPI enabled by default.
- Production-oriented firmware builds may disable backend OpenAPI entirely, which removes `/api/openapi.json` while leaving the ordinary REST routes intact.

---

## HTTP Server Architecture

### LumaLink HTTP Integration

The `lumalink::http` library provides:
- **Pipeline-based request handling** — inspired by ASP.NET/Express middleware patterns
- **Typed handler types** — `GetRequest`, `Json`, `Form`, `Multipart`, `BufferedString`, `RawBody`
- **Fluent route registration** — `server.cfg().on<GetRequest>("/path", handler)`
- **Middleware** — interceptors, request filters, response filters
- **Response filters** — useful for narrow transport concerns; not the primary frontend composition mechanism
- **Static file serving** — built-in `StaticFiles` handler for LittleFS
- **JSON support** — `JsonResponse::create()` for ArduinoJson documents
- **CORS** — built-in `CrossOriginRequestSharing` middleware
- **Basic Auth** — built-in `BasicAuth` middleware
- **Parameterized routes** — `/api/segments/:id` with typed extraction

### HttpModule

The HTTP server is itself a module. All modules present in a build are compiled in and participate in lifecycle; there is no runtime enable/disable gate.

> **Note:** The code example below is illustrative of the HTTP module's role. The actual Module base class and lifecycle signatures are defined in `src/module/Module.h` and documented in [03-module-system.md](03-module-system.md).

```cpp
class HttpModule : public Module
{
public:
    HttpModule() : Module("http") {}

    void configure(Kernel& kernel) override
    {
        auto cfg = kernel.config().getModule(name());
        port_ = cfg["port"] | 80;
    }

    void setup(Kernel& kernel) override
    {
        auto handlers = server_.cfg();

        // ─── Core API Routes ───────────────────────────────
        registerCoreRoutes(handlers, kernel);

        // ─── Module Routes ─────────────────────────────────
        for (auto& mod : kernel.modules().all())
        {
            mod->configureRoutes(kernel, handlers);
        }

        // ─── CORS ──────────────────────────────────────────
        handlers.apply(CrossOriginRequestSharing::allowAll());

        // ─── Fallback ──────────────────────────────────────
        handlers.onNotFound([](HttpRequest& req) {
            return StringResponse::create(HttpStatus::NotFound(),
                "text/plain", "Not Found");
        });

        server_.begin();
    }

    void loop(Kernel& kernel) override
    {
        server_.handleClient();
    }

private:
    WebServer server_;
    uint16_t port_ = 80;

    void registerCoreRoutes(WebServerConfig& handlers, Kernel& kernel);
};
```

### FreeRTOS Threading

The `HttpModule` owns a recurring HTTP service task on the **Network Task** path (Core 0), while rendering runs on Core 1. Route handlers that modify segment state must go through the event queue or use the segment mutex.

```
Core 0 (Network Task):
  └─ httpModule.start() registers the HTTP service task
      └─ server.handleClient()
            └─ Route handler executes
                 └─ For state changes: kernel.modules().post(event)
                    or: MutexGuard lock(segmentMutex)

Core 1 (Render Task):
  └─ renderPipeline.run()
       └─ drainEventQueue() → apply state changes
       └─ render segments
       └─ show()
```

---

## API Design

### Core REST API

The core API covers the rendering pipeline and discovery. Everything else — device info, network config, MQTT, buttons, OTA — is served by the owning module at its own `/api/<module>/...` prefix.

Even these core routes are hosted by the `http` module. They remain "core" in data ownership, but their transport surface is still module-hosted and should follow the same discovery and lifecycle rules as other module APIs.

Current adapter rule:

- The shipped repo no longer generates REST routes from msgbus metadata.
- The `http` module owns the explicit baseline API routes that remain in-tree and should continue to mount them under the shared `/api` prefix.
- The current in-tree structure keeps controllers as the HTTP adapter boundary while routing system behavior through the kernel `SystemControlService`, rendering behavior through rendering-owned service seams, and catalog or preset reads and writes directly through their authoritative owners where a separate service seam would only forward calls.
- Browser callers should depend on checked-in HTTP API clients or generated manifests, not runtime control-catalog discovery.

Preset note:

- The current baseline HTTP surface includes a narrow presets key or value API backed by `PresetValueStore`.
- Higher-level scene-apply and richer preset-management flows remain separate backlog work and should not be conflated with the current low-level preset value endpoints.

| Method | Path | Description |
|--------|------|-------------|
| `GET` | `/api/state` | Current LED state (brightness, segments, effects) |
| `POST` | `/api/state` | Update LED state |
| `GET` | `/api/effects` | List of effects with full metadata |
| `GET` | `/api/palettes` | List of palettes |
| `GET` | `/api/palettes` | List the full palette catalog, including built-in and persisted saved palettes |
| `PUT` | `/api/palettes/{paletteId}` | Create or update one persisted saved palette |
| `DELETE` | `/api/palettes/{paletteId}` | Remove one persisted saved palette |
| `GET` | `/api/palettes/homepage` | Read homepage palette curation ids |
| `PUT` | `/api/palettes/homepage` | Replace homepage palette curation ids |
| `GET` | `/api/scenes/saved` | List persisted Scene-definition library records |
| `GET` | `/api/scenes/saved/{sceneId}` | Read one persisted Scene definition by id |
| `PUT` | `/api/scenes/saved/{sceneId}` | Create or update one persisted Scene definition |
| `DELETE` | `/api/scenes/saved/{sceneId}` | Remove one persisted Scene definition |
| `GET` | `/api/scenes/lookups` | List built-in Scene lookup types and their concrete choices |
| `POST` | `/api/scenes/apply` | Apply one Scene definition to one or more render segments |
| `GET` | `/api/scenes/homepage` | Read homepage Scene curation ids |
| `PUT` | `/api/scenes/homepage` | Replace homepage Scene curation ids |
| `GET` | `/api/presets/keys` | List persisted preset-store keys |
| `GET` | `/api/presets/value` | Read a preset-store value by key |
| `PUT` | `/api/presets/value` | Create or update a preset-store value |
| `DELETE` | `/api/presets/value` | Remove a preset-store value |
| `GET` | `/api/modules` | List of build-selected modules with endpoint prefixes |

### Module Endpoint Convention

Every module that exposes an HTTP API registers its routes under `/api/<module>/...` in `configureRoutes()`. The `/api/modules` endpoint returns the build-selected module set and their endpoint prefixes so the web UI can compose module-aware surfaces without hardcoding which modules are present in a given build.

Control-interface implication:

- `http` hosts the REST adapter and baseline API transport.
- `web_frontend` owns static web-shell serving configuration and optional SPA fallback behavior for browser routes.
- `ddp.control` remains the only non-HTTP peer control surface described in the current architecture; legacy serial control is intentionally removed.
- `ui.extensions.*` modules should extend the web control experience through build-time metadata and generated manifests rather than by patching a monolithic page.

Frontend delivery rule:

- Do not rely on server-generated frontend routes or page templates.
- Prefer a static shell plus ordinary JSON/bootstrap payloads for device-specific values such as display name, transport paths, or feature availability.
- Only build and ship browser frontend assets for module sets that include `web_frontend`.
- Keep frontend composition in the browser runtime.

```json
// GET /api/modules
{
    "modules": [
        {
            "name": "wifi",
            "label": "WiFi",
            "present": true,
            "priority": -500,
            "endpoints": ["/api/wifi/config", "/api/wifi/status"]
        },
        {
            "name": "http",
            "label": "HTTP Server",
            "present": true,
            "priority": -400,
            "endpoints": []
        },
        {
            "name": "mqtt",
            "label": "MQTT",
            "present": true,
            "priority": 0,
            "endpoints": ["/api/mqtt/config", "/api/mqtt/status"]
        },
        {
            "name": "buttons",
            "label": "Buttons",
            "present": true,
            "priority": 10,
            "endpoints": ["/api/buttons/config", "/api/buttons/info"]
        }
    ]
}
```

Typical module endpoints follow a consistent pattern:

| Endpoint | Purpose |
|----------|--------|
| `GET /api/<module>/config` | Read the module's current configuration |
| `POST /api/<module>/config` | Update the module's configuration |
| `GET /api/<module>/status` | Read the module's runtime state / health |
| `GET /api/<module>/info` | Static info (pin assignments, version, etc.) |

Modules are free to add additional endpoints beyond these (e.g., `POST /api/ota/upload`).

### State JSON Structure

```json
{
    "on": true,
    "bri": 128,
    "transition": 700,
    "segments": [
        {
            "id": 0,
            "start": 0,
            "stop": 60,
            "effect": "fire",
            "palette": 6,
            "colors": ["FF6600", "000000", "000000"],
            "params": {
                "cooling": 55,
                "sparking": 120,
                "speed": 128,
                "reversed": false
            },
            "on": true,
            "bri": 255,
            "mirror": false,
            "reverse": false,
            "grouping": 1,
            "spacing": 0
        }
    ]
}
```

Module-specific state and config are served by each module's own endpoints (e.g., `GET /api/mqtt/status`, `GET /api/buttons/info`) rather than being aggregated into a central state object.

### Key Improvements Over WLED's API

| Aspect | WLED | LumaLink |
|--------|------|---------|
| **Effect reference** | Numeric index (fragile, changes with builds) | String ID `"fire"` (stable) |
| **Effect params** | Fixed keys `sx`, `ix`, `c1`, `c2`, `c3`, `o1`, `o2`, `o3` | Dynamic `params` object keyed by param ID |
| **Colors** | Array `[r,g,b,w]` or hex string or Kelvin | Consistently hex strings `"FF6600"` |
| **Config API** | Monolithic `/json/cfg` with every setting | Each module serves `/api/<module>/config` |
| **Info API** | Monolithic `/json/info` | Modules serve `/api/<module>/status` or `/info` |
| **Module state** | Modules inject into root state via `addToState()` callback | Each module owns its own `/api/<module>/...` endpoints |
| **Discovery** | None — client must know all endpoints | `GET /api/modules` enumerates the build-selected module set + endpoint prefixes |
| **Errors** | Silent failure or 200 with no body | Proper HTTP status codes + JSON error body |

### Route Handler Example

```cpp
void HttpModule::registerCoreRoutes(WebServerConfig& handlers, Kernel& kernel)
{
    // GET /api/state
    handlers.on<GetRequest>("/api/state",
        [&kernel](HttpRequest& req) -> Response
        {
            JsonDocument doc;
            auto state = doc.to<JsonObject>();
            auto& pipeline = kernel.rendering();

            state["on"] = pipeline.brightness() > 0;
            state["bri"] = pipeline.brightness();

            auto segs = state["segments"].to<JsonArray>();
            for (auto& seg : pipeline.segments())
            {
                auto s = segs.add<JsonObject>();
                s["start"] = seg.start;
                s["stop"] = seg.stop;
                if (seg.effectInstance)
                {
                    auto* reg = kernel.effects().findRegistration(/* instance's effect id */);
                    s["effect"] = reg ? reg->id() : "";
                    // Instance params serialized inline
                    auto p = s["params"].to<JsonObject>();
                    for (auto& pv : seg.effectInstance->params)
                    {
                        p[pv.id] = pv.value;
                    }
                }
                s["palette"] = seg.paletteId;
                // ...
            }

            // Module state is NOT aggregated here.
            // Each module serves its own state via its own endpoints
            // (e.g., GET /api/mqtt/status, GET /api/buttons/info).

            return JsonResponse::create(doc);
        });

    // POST /api/state (JSON body)
    handlers.on<Json>("/api/state",
        [&kernel](HttpRequest& req, JsonDocument&& body) -> Response
        {
            auto state = body.as<JsonObject>();
            // Apply brightness, segment changes, etc.
            // ...
            return JsonResponse::create(HttpStatus::Ok(), body);
        });

    // GET /api/modules — module enumeration endpoint
    handlers.on<GetRequest>("/api/modules",
        [&kernel](HttpRequest& req) -> Response
        {
            JsonDocument doc;
            auto arr = doc["modules"].to<JsonArray>();
            for (auto& mod : kernel.modules().all())
            {
                auto m = arr.add<JsonObject>();
                m["name"] = mod->name();
                m["present"] = true;
                m["rank"] = mod->rank();
                // Endpoint list populated by module metadata
            }
            return JsonResponse::create(doc);
        });
}
```

### Module Route Registration

Modules register their own routes via the `configureRoutes()` hook:

```cpp
class MqttModule : public Module
{
public:
    void configureRoutes(Kernel& kernel, WebServerConfig& server) override
    {
        server.on<GetRequest>("/api/mqtt/status",
            [this](HttpRequest& req) -> Response
            {
                JsonDocument doc;
                doc["connected"] = connected_;
                doc["broker"] = broker_;
                doc["messages_sent"] = messagesSent_;
                return JsonResponse::create(doc);
            });

        server.on<Json>("/api/mqtt/config",
            [this, &kernel](HttpRequest& req, JsonDocument&& body) -> Response
            {
                broker_ = body["broker"] | broker_;
                port_ = body["port"] | port_;
                kernel.config().markDirty();
                return StringResponse::create(HttpStatus::Ok(),
                    "application/json", "{\"status\":\"ok\"}");
            });
    }
};
```

---

## Web UI Architecture

### Build Toolchain

| Tool | Role |
|------|------|
| **Vite** | Bundler for the static shell and module-owned frontend code |
| **Vanilla JS** | Framework-free browser runtime using standard Web APIs |
| **Generated manifests** | Build-time navigation, route, alias, and theme integration metadata |
| **PostCSS** | Deterministic CSS processing with `autoprefixer` |

### Build-Time Frontend Position

The frontend is a static shell compiled from the build-selected module set.

- Module-owned frontend code is pulled into the bundle at build time.
- Navigation, route ownership, and theme baselines should be generated before the bundle is built.
- The browser composes UI from build-generated manifests plus ordinary runtime API/bootstrap data.
- The server serves assets, APIs, websockets, and optional SPA fallback behavior. It is not a frontend composition engine.

This keeps the web architecture compatible with embedded deployment while still allowing strong module boundaries in frontend source ownership.

### Why Vanilla JS Over Hand-Built HTML

WLED's web UI is ~4000 lines of hand-crafted HTML/JS/CSS in a single `index.htm`. This makes:
- Adding features painful (no component reuse)
- Module UI integration impossible without source modification
- Responsive design ad-hoc
- State management manual

Vanilla JS with standard browser primitives gives us:
- **Native browser primitives** — reusable UI without introducing a heavy framework runtime
- **No framework overhead** — zero dependency weight, runs directly in the browser
- **Module composition** — build-generated manifests and module-owned code selected into the current build
- **Tiny output** — no framework runtime to ship; only application code

WLED's active UI is also often hard to use in practice. Interactions between effects, palettes, segments, and per-effect settings can feel coupled in ways that are not obvious to users, which increases trial-and-error and makes quick edits frustrating on small screens.

LumaLink should treat this as a primary UX problem to solve, not just a cosmetic issue.

### Build Pipeline

```
modules.json + module metadata
module-owned web sources   ─┐
web/build-generated/**     ─┼─Vite──► data/www/
web/src shell sources      ─┘         ├── index.html
                                        └── assets/
```

The output goes to `data/www/` and is packed into the LittleFS image at build time.

### Vite Config

```javascript
// vite.config.js
import fs from 'node:fs';
import path from 'node:path';
import { defineConfig } from 'vite';

function loadModuleAliases()
{
    const repoRoot = path.resolve(__dirname, '..');
    const generatedAliasesPath = path.resolve(__dirname, 'build-generated/module-aliases.generated.json');
    if (!fs.existsSync(generatedAliasesPath))
    {
        return [];
    }

    const document = JSON.parse(fs.readFileSync(generatedAliasesPath, 'utf8'));
    const aliases = document?.aliases ?? {};
    return Object.entries(aliases).map(([name, relativePath]) => ({
        find: `@modules/${name}`,
        replacement: path.resolve(repoRoot, relativePath)
    }));
}

export default defineConfig({
    resolve: {
        alias: loadModuleAliases(),
    },
    build: {
        outDir: '../data/www',
        emptyOutDir: true,
        rollupOptions: {
            output: {
                manualChunks: undefined,
            },
        },
    },
    server: {
        proxy: {
            '/api': 'http://lumalink.local',
        },
    },
});
```

### Module UI Contribution

Modules contribute frontend integration metadata at build time. The shell then consumes generated manifests at startup:

```json
// navigation.generated.json or similar build artifact
{
    "entries": [
        {
            "id": "settings.mqtt",
            "label": "MQTT",
            "route": "/settings/mqtt",
            "sourceModule": "mqtt",
            "order": 30
        }
    ]
}
```

The shell should not wait for the server to tell it which navigation entries or routes exist. That knowledge belongs in the selected module `web/` folders plus any generated frontend manifests needed for the current build. Runtime APIs are still used for live config, status, and device-specific values.

For settings-oriented flows, the UI can still fetch module config/status endpoints and render forms from those responses. The important boundary is that page structure and route ownership are build-time concerns, while live values remain runtime concerns.

### Effect Parameter UI

WLED's model of routing all effects through a shared, fixed control surface (speed/intensity + a small fixed set of generic sliders/toggles) is a major design problem. It forces unrelated effects into the same parameter shape, creates ambiguous labels, and limits UI expressiveness.

LumaLink must avoid this model.

Design rule:

- Every effect defines its own UI contract through one JSON Schema settings document, and the UI renderer builds controls from that schema.
- There is no global hard cap based on a fixed shared slot model.

The schema-first contract should be richer than WLED and support (at minimum):

- Standard schema semantics for identity and validation such as `type`, `title`, `description`, `default`, numeric bounds, `required`, and `additionalProperties`.
- Labeled enum choices emitted through `oneOf` plus `const` so clients do not need a parallel enum-label descriptor.
- A minimal vendor-extension vocabulary for truly non-standard UI hints.

Current frontend contract note:

- JSON Schema shape should map cleanly to standard HTML form primitives so the framework-free web UI can render controls without per-effect branching.
- The baseline supported forms are `input[type=range]`, `input[type=number]`, `input[type=color]`, radio groups built from `input[type=radio]`, and `select` with `option` elements.
- The initial approved vendor-extension vocabulary is field-local `x-ui-icon` only.
- Scene binding legality and abstract-parameter semantics remain Scene-owned metadata rather than effect-owned schema extensions.

To reduce confusion from cross-cutting state (effect/palette/segment/settings), the UI should also follow these rules:

- Prefer explicit ownership in the UI (clearly indicate whether a change applies globally, per segment, or per effect instance).
- Keep dependency chains visible (show when one setting constrains or overrides another).
- Minimize hidden coupling (avoid implicit side effects when switching effects or palettes).
- Default to phone-first interaction patterns (single-column layouts, large touch targets, and short interaction paths).
- Prioritize fast “common edits” flows (power, brightness, segment select, effect select, palette select) with advanced controls progressively disclosed.

Because effects publish schema-backed settings contracts, the UI can auto-generate appropriate controls:

```javascript
// Auto-generated from effect schema using standard HTML elements
function renderEffectParams(container, effect, segment, onChange) {
    container.innerHTML = '';
    const wrapper = document.createElement('div');
    wrapper.className = 'effect-params';

    const properties = effect.parameters?.properties ?? {};

    for (const [id, param] of Object.entries(properties)) {
        const label = document.createElement('label');
        label.textContent = param.title ?? id;

        if (param.type === 'number' || param.type === 'integer') {
                const input = document.createElement('input');
                input.type = Number.isFinite(param.minimum) && Number.isFinite(param.maximum) ? 'range' : 'number';
                if (Number.isFinite(param.minimum)) input.min = String(param.minimum);
                if (Number.isFinite(param.maximum)) input.max = String(param.maximum);
                input.value = segment.params[id] ?? param.default ?? '';
                input.addEventListener('input', () => onChange(id, Number(input.value)));
                label.appendChild(input);
        } else if (param.type === 'boolean') {
                const input = document.createElement('input');
                input.type = 'checkbox';
                input.checked = Boolean(segment.params[id] ?? param.default);
                input.addEventListener('change', () => onChange(id, input.checked));
                label.appendChild(input);
        } else if (Array.isArray(param.oneOf)) {
                const select = document.createElement('select');
                for (const opt of param.oneOf) {
                    const option = document.createElement('option');
                    option.value = opt.const;
                    option.textContent = opt.title ?? opt.const;
                    select.appendChild(option);
                }
                select.value = segment.params[id] ?? param.default ?? '';
                select.addEventListener('change', () => onChange(id, select.value));
                label.appendChild(select);
        } else if (param.type === 'string' && /^([0-9A-Fa-f]{6})$/.test(segment.params[id] ?? param.default ?? '')) {
                const input = document.createElement('input');
                input.type = 'color';
                input.value = `#${segment.params[id] ?? param.default ?? '000000'}`;
                input.addEventListener('input', () => onChange(id, input.value.slice(1)));
                label.appendChild(input);
        }
        wrapper.appendChild(label);
    }
    container.appendChild(wrapper);
}
```

---

## Static File Serving Strategy

### WLED Approach (Replaced)
- Web files compiled into PROGMEM as gzipped C byte arrays
- Served from flash, with filesystem override for customization
- Requires full firmware rebuild for any UI change

### LumaLink Approach
- Web files served from **LittleFS** via `lumalink::http`'s `StaticFiles` handler
- UI updates only require uploading new files to the filesystem
- No firmware rebuild needed for UI changes
- Development mode: Vite dev server proxies API calls to the device
- Frontend browser routes may use a minimal SPA fallback to `index.html`, but route ownership still comes from build-generated frontend metadata

### Caching

```cpp
StaticFilesBuilder::configure(builder)
    .serveFrom("/www")
    .mountAt("/")
    .defaultFile("index.html")
    .cacheControl("public, max-age=31536000, immutable")  // Hashed filenames
    .addMimeType(".woff2", "font/woff2")
    .build();
```

Files with content hashes in their names (e.g., `index-a1b2c3.js`) get long cache headers. `index.html` gets `no-cache` so it always fetches the latest entry point.

---

## Comparison: WLED vs. LumaLink Web Architecture

| Aspect | WLED | LumaLink |
|--------|------|---------|
| **HTTP server** | ESPAsyncWebServer | `lumalink::http` (pipeline-based) |
| **Web framework** | None (raw HTML/JS) | Vanilla JS + Web Components + Vite |
| **Content serving** | PROGMEM gzip arrays + FS override | LittleFS via StaticFiles handler |
| **UI rebuild** | Full runtime rebuild after asset regeneration | `npm run build` only (or upload files) |
| **Route registration** | Centralized in `wled_server.cpp` | Modules register via `configureRoutes()` |
| **JSON handling** | Raw string building + ArduinoJson | `JsonResponse::create()` + ArduinoJson 7 |
| **Settings pages** | 10+ separate HTML files with `GetV()` JS injection | Static shell with generated route/navigation metadata and data-driven forms |
| **Module UI** | `appendConfigData()` appending raw HTML strings | Build-generated manifests + module-owned web code |
| **Effect params UI** | Shared fixed control model (speed/intensity + limited generic slots) parsed from PROGMEM strings | Per-effect metadata-driven controls with rich parameter schemas |
| **Active UX clarity** | Confusing cross-dependencies between effects, palettes, segments, and settings | Explicit ownership + visible dependencies + phone-first simplified flows |
| **Dev experience** | Edit HTML → rebuild → flash → test | Vite HMR → proxy to device API |
| **Auth** | OTA lock + PIN | Built-in `BasicAuth` middleware |
| **CORS** | Manual headers in `initServer()` | Built-in `CrossOriginRequestSharing` filter |

# PicoLED — Web Server & Web UI

## Overview

PicoLED replaces WLED's ESPAsyncWebServer with [HttpServerAdvanced](https://github.com/jeffreyabecker/adv-http) (`adv-http`), a pipeline-based HTTP server designed for the Pico Arduino platform. The web UI is rebuilt from scratch using modern frontend tooling (Vite + vanilla JavaScript), producing optimized bundles served from LittleFS.

Architecture rule:

- The HTTP/REST control surface is hosted by the `http` module.
- Static web content serving and frontend-serving middleware configuration are owned by the `web_frontend` module.
- The browser UI is a peer client of the same command/query contracts and should be extended through module metadata and `ui.extensions.*` contributions.
- Frontend extension contracts for navigation, component registration, and theming are defined in [../usage/web-ui-module-integration-architecture.md](../usage/web-ui-module-integration-architecture.md).
- Serial, DDP, HTTP, and web-facing control surfaces all participate through the module system rather than through a special out-of-band control path.
- Generated REST routes should come from shared msgbus transport-binding metadata rather than accumulating handwritten per-route boilerplate for baseline control operations.
- Frontend-facing descriptor/context payloads should use `HttpServerAdvanced::ReplaceVariables` response filtering so clients consume resolved values without bespoke frontend replacement code.

---

## HTTP Server Architecture

### HttpServerAdvanced Integration

The `adv-http` library provides:
- **Pipeline-based request handling** — inspired by ASP.NET/Express middleware patterns
- **Typed handler types** — `GetRequest`, `Json`, `Form`, `Multipart`, `BufferedString`, `RawBody`
- **Fluent route registration** — `server.cfg().on<GetRequest>("/path", handler)`
- **Middleware** — interceptors, request filters, response filters
- **Response variable substitution** — `ReplaceVariables` filter for template-style response expansion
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

Generated-adapter rule:

- The `http` module should enumerate `MessageBus::registeredMessages()` and project only bindings whose `transportId` is `http`.
- The `http` module owns the HTTP binding metadata for built-in/core catalog operations such as `control.catalog.get`; the core msgbus runtime should not hardcode HTTP exposure for builds that omit network transports.
- Binding `addressTemplate` values are transport-local and must be mounted under the shared `/api` prefix by the adapter. Registrations should use `/system/reboot`, not `/api/system/reboot`.
- The first generated pass should stay narrow: `rest.GET`, `rest.POST`, `rest.PUT`, and `rest.DELETE`; query-bound GET parameters; JSON-body dispatch for write routes; skip unsupported binding shapes rather than inventing adapter-specific behavior.
- The stable vocabulary for `transportId`, `bindingKind`, `sourceKind`, and `successSemantic` is defined in [../usage/msgbus-transport-bindings.md](../usage/msgbus-transport-bindings.md).

Preset note:

- Preset endpoints are intentionally out of the current core HTTP surface until preset work is explicitly scheduled. The first-pass REST surface should focus on live state, effect metadata, palette metadata, and module discovery.

| Method | Path | Description |
|--------|------|-------------|
| `GET` | `/api/state` | Current LED state (brightness, segments, effects) |
| `POST` | `/api/state` | Update LED state |
| `GET` | `/api/effects` | List of effects with full metadata |
| `GET` | `/api/palettes` | List of palettes |
| `GET` | `/api/modules` | List of loaded modules with endpoint prefixes |

### Module Endpoint Convention

Every module that exposes an HTTP API registers its routes under `/api/<module>/...` in `configureRoutes()`. The `/api/modules` endpoint returns the list of active modules and their endpoint prefixes so the web UI can discover them at runtime.

Control-interface implication:

- `http` hosts the REST adapter and baseline API transport.
- `web_frontend` owns static web-shell serving configuration and frontend-facing pipeline middleware.
- `serial.control` and `ddp.control` are peer module-hosted control surfaces, not second-class side channels.
- `ui.extensions.*` modules should extend the web control experience through discovery metadata rather than by patching a monolithic page.

Frontend response-filter rule:

- Any endpoint returning frontend runtime descriptors/context with placeholders should run through `ReplaceVariables` in the response pipeline before data is sent to the browser.

```json
// GET /api/modules
{
    "modules": [
        {
            "name": "wifi",
            "label": "WiFi",
            "enabled": true,
            "priority": -500,
            "endpoints": ["/api/wifi/config", "/api/wifi/status"]
        },
        {
            "name": "http",
            "label": "HTTP Server",
            "enabled": true,
            "priority": -400,
            "endpoints": []
        },
        {
            "name": "mqtt",
            "label": "MQTT",
            "enabled": true,
            "priority": 0,
            "endpoints": ["/api/mqtt/config", "/api/mqtt/status"]
        },
        {
            "name": "buttons",
            "label": "Buttons",
            "enabled": true,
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

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **Effect reference** | Numeric index (fragile, changes with builds) | String ID `"fire"` (stable) |
| **Effect params** | Fixed keys `sx`, `ix`, `c1`, `c2`, `c3`, `o1`, `o2`, `o3` | Dynamic `params` object keyed by param ID |
| **Colors** | Array `[r,g,b,w]` or hex string or Kelvin | Consistently hex strings `"FF6600"` |
| **Config API** | Monolithic `/json/cfg` with every setting | Each module serves `/api/<module>/config` |
| **Info API** | Monolithic `/json/info` | Modules serve `/api/<module>/status` or `/info` |
| **Module state** | Modules inject into root state via `addToState()` callback | Each module owns its own `/api/<module>/...` endpoints |
| **Discovery** | None — client must know all endpoints | `GET /api/modules` lists modules + endpoint prefixes |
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

    // GET /api/modules — discovery endpoint
    handlers.on<GetRequest>("/api/modules",
        [&kernel](HttpRequest& req) -> Response
        {
            JsonDocument doc;
            auto arr = doc["modules"].to<JsonArray>();
            for (auto& mod : kernel.modules().all())
            {
                auto m = arr.add<JsonObject>();
                m["name"] = mod->name();
                m["enabled"] = mod->enabled();
                m["priority"] = mod->priority();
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
| **Vite** | Bundler — fast dev server, optimized production builds |
| **Vanilla JS** | No framework — plain JavaScript with standard Web APIs |
| **Web Components** | Native custom elements for reusable, encapsulated UI pieces |
| **CSS Modules** | Scoped styles, no global pollution |
| **Service Worker** | installable as an app via service-worker |

### Why Vanilla JS + Web Components Over Raw HTML

WLED's web UI is ~4000 lines of hand-crafted HTML/JS/CSS in a single `index.htm`. This makes:
- Adding features painful (no component reuse)
- Module UI integration impossible without source modification
- Responsive design ad-hoc
- State management manual

Vanilla JS with Web Components gives us:
- **Native component model** — standard custom elements for reusable, encapsulated UI pieces
- **No framework overhead** — zero dependency weight, runs directly in the browser
- **Module panels** — composed from build-selected module metadata
- **Tiny output** — no framework runtime to ship; only application code

WLED's active UI is also often hard to use in practice. Interactions between effects, palettes, segments, and per-effect settings can feel coupled in ways that are not obvious to users, which increases trial-and-error and makes quick edits frustrating on small screens.

PicoLED should treat this as a primary UX problem to solve, not just a cosmetic issue.

### Build Pipeline

```
web/src/**                          data/www/
  ├── main.js           ──Vite──►   ├── index.html  (~1KB)
  ├── app.js                        ├── assets/
  ├── components/                   │   ├── index-[hash].js   (~20KB gzipped)
  ├── pages/                        │   └── index-[hash].css  (~5KB gzipped)
  └── modules/                      └── manifest.json
```

The output goes to `data/www/` which is packed into the LittleFS image at build time.

### Vite Config

```javascript
// vite.config.js
import { defineConfig } from 'vite';

export default defineConfig({
    build: {
        outDir: '../data/www',
        emptyOutDir: true,
        rollupOptions: {
            output: {
                manualChunks: undefined, // single bundle for embedded
            },
        },
        // Target small output
        minify: 'terser',
        terserOptions: {
            compress: { passes: 2 },
        },
    },
    server: {
        proxy: {
            '/api': 'http://picoled.local',  // Dev proxy to real device
        },
    },
});
```

### Module UI Contribution

Modules declare UI panels via a manifest system. The web UI discovers and renders them:

```json
// manifest.json (generated at build time from module metadata)
{
    "modules": [
        {
            "name": "mqtt",
            "label": "MQTT",
            "configEndpoint": "/api/mqtt/config",
            "statusEndpoint": "/api/mqtt/status"
        },
        {
            "name": "buttons",
            "label": "Buttons",
            "configEndpoint": "/api/buttons/config",
            "infoEndpoint": "/api/buttons/info"
        }
    ]
}
```

The web UI auto-generates settings panels by fetching each module's config endpoint and rendering form fields from the response. The `GET /api/modules` endpoint enumerates the build-selected module set so the UI can compose panels without hardcoded knowledge of which modules are present. This replaces WLED's `settings_um.htm` approach with a data-driven UI and keeps the web control experience aligned with the same module system that hosts serial, DDP, and HTTP control surfaces.

### Effect Parameter UI

WLED's model of routing all effects through a shared, fixed control surface (speed/intensity + a small fixed set of generic sliders/toggles) is a major design problem. It forces unrelated effects into the same parameter shape, creates ambiguous labels, and limits UI expressiveness.

PicoLED must avoid this model.

Design rule:

- Every effect defines its own UI contract via metadata, and the UI renderer builds controls from that contract.
- There is no global hard cap based on a fixed shared slot model.

The effect UI contract should be richer than WLED and support (at minimum):

- Typed controls (`slider`, `toggle`, `select`, `color`, `range`, and effect-specific extensions).
- Display metadata (label, description, icon, units, precision, step, category/group).
- Conditional visibility/enabling (show/hide/disable based on other parameter values).
- Validation metadata (min/max, enums, required/default, soft vs hard limits).
- Layout hints (section/group ordering and compact/expanded presentation).

Current frontend contract note:

- `EffectParameterDescriptor.controlType` should map cleanly to standard HTML form primitives so the framework-free web UI can render controls without per-effect branching.
- The baseline supported forms are `input[type=range]`, `input[type=number]`, `input[type=color]`, radio groups built from `input[type=radio]`, and `select` with `option` elements.
- `controlType=auto` should remain legal so clients can fall back from `valueType` when explicit UI direction is not needed.

To reduce confusion from cross-cutting state (effect/palette/segment/settings), the UI should also follow these rules:

- Prefer explicit ownership in the UI (clearly indicate whether a change applies globally, per segment, or per effect instance).
- Keep dependency chains visible (show when one setting constrains or overrides another).
- Minimize hidden coupling (avoid implicit side effects when switching effects or palettes).
- Default to phone-first interaction patterns (single-column layouts, large touch targets, and short interaction paths).
- Prioritize fast “common edits” flows (power, brightness, segment select, effect select, palette select) with advanced controls progressively disclosed.

Because effects declare typed `EffectParameterDescriptor`s, the UI can auto-generate appropriate controls:

```javascript
// Auto-generated from effect metadata using standard HTML elements
function renderEffectParams(container, effect, segment, onChange) {
    container.innerHTML = '';
    const wrapper = document.createElement('div');
    wrapper.className = 'effect-params';

    for (const param of effect.parameters) {
        const label = document.createElement('label');
        label.textContent = param.name;

        switch (param.type) {
            case 'slider': {
                const input = document.createElement('input');
                input.type = 'range';
                input.min = param.min;
                input.max = param.max;
                input.value = segment.params[param.id];
                input.addEventListener('input', () => onChange(param.id, Number(input.value)));
                label.appendChild(input);
                break;
            }
            case 'toggle': {
                const input = document.createElement('input');
                input.type = 'checkbox';
                input.checked = segment.params[param.id];
                input.addEventListener('change', () => onChange(param.id, input.checked));
                label.appendChild(input);
                break;
            }
            case 'select': {
                const select = document.createElement('select');
                for (const opt of param.options) {
                    const option = document.createElement('option');
                    option.value = opt;
                    option.textContent = opt;
                    select.appendChild(option);
                }
                select.value = segment.params[param.id];
                select.addEventListener('change', () => onChange(param.id, select.value));
                label.appendChild(select);
                break;
            }
            case 'color': {
                const input = document.createElement('input');
                input.type = 'color';
                input.value = '#' + segment.params[param.id];
                input.addEventListener('input', () => onChange(param.id, input.value.slice(1)));
                label.appendChild(input);
                break;
            }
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

### PicoLED Approach
- Web files served from **LittleFS** via `adv-http`'s `StaticFiles` handler
- UI updates only require uploading new files to the filesystem
- No firmware rebuild needed for UI changes
- Development mode: Vite dev server proxies API calls to the device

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

## Comparison: WLED vs. PicoLED Web Architecture

| Aspect | WLED | PicoLED |
|--------|------|---------|
| **HTTP server** | ESPAsyncWebServer | HttpServerAdvanced (pipeline-based) |
| **Web framework** | None (raw HTML/JS) | Vanilla JS + Web Components + Vite |
| **Content serving** | PROGMEM gzip arrays + FS override | LittleFS via StaticFiles handler |
| **UI rebuild** | Full firmware rebuild (`npm run build` + `pio run`) | `npm run build` only (or upload files) |
| **Route registration** | Centralized in `wled_server.cpp` | Modules register via `configureRoutes()` |
| **JSON handling** | Raw string building + ArduinoJson | `JsonResponse::create()` + ArduinoJson 7 |
| **Settings pages** | 10+ separate HTML files with `GetV()` JS injection | Single SPA with data-driven forms |
| **Module UI** | `appendConfigData()` appending raw HTML strings | Manifest-based auto-generated panels |
| **Effect params UI** | Shared fixed control model (speed/intensity + limited generic slots) parsed from PROGMEM strings | Per-effect metadata-driven controls with rich parameter schemas |
| **Active UX clarity** | Confusing cross-dependencies between effects, palettes, segments, and settings | Explicit ownership + visible dependencies + phone-first simplified flows |
| **Dev experience** | Edit HTML → rebuild → flash → test | Vite HMR → proxy to device API |
| **Auth** | OTA lock + PIN | Built-in `BasicAuth` middleware |
| **CORS** | Manual headers in `initServer()` | Built-in `CrossOriginRequestSharing` filter |

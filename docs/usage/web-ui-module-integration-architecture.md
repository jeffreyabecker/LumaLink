# Web UI Build-Time Module Integration Architecture

## Purpose

Define how PicoLED's frontend is assembled at build time from the build-selected module set.

This document is intentionally narrow. It covers:

- module-owned frontend source layout,
- build-time metadata inputs,
- generation of aliases and other frontend manifests,
- shell ownership of navigation, route metadata, and theme baselines,
- static output into `data/www`.

It does not define a server-side frontend routing model. PicoLED's browser UI is a static shell built during the web build and served as static assets.

## Core Position

Frontend module integration is a build-time concern.

- Modules are organizational units selected into a build.
- Module-owned frontend code is compiled into the web bundle for that build.
- Navigation structure, route ownership, and theme baselines should be derived from build inputs, not discovered from the server at page load.
- The server should serve static assets, APIs, and websocket endpoints. It should not act as a frontend composition engine.

This matches the project's embedded targets. Changing the module set means producing a different build.

## Source Inputs

The frontend build is derived from a small set of authoritative inputs.

### Build Selection

- `modules.json` defines which modules participate in the current build.
- Each module provides `modules/<module-name>/module.json` metadata.
- Module inclusion is gated by build configuration and module metadata, not runtime discovery.

### Frontend Source Ownership

- Shared shell code lives under `web/src/`.
- Module-owned frontend code lives under `modules/<module-name>/web/`.
- `web/src/modules/` is reserved for generated integration artifacts, not as a module ownership location.

### Build Tooling

- `tools/gen_web_module_aliases.py` reads the build-selected module set and produces frontend alias metadata.
- Vite consumes generated metadata and compiles the shell plus module-owned frontend code into static output.

## High-Level Pipeline

```text
modules.json + modules/*/module.json
  -> frontend metadata generators
    -> generated aliases / manifests / route metadata
      -> Vite build
        -> static assets in data/www
          -> device serves static shell
```

The browser runtime composes UI from assets and manifests that were already selected and validated at build time.

## Ownership Boundaries

### Shell Owns

- application bootstrap,
- navigation tree structure,
- route registry and conflict policy,
- layout primitives and named slots,
- shared state containers,
- theme token graph,
- diagnostics for rejected or conflicting contributions.

### Module Frontend Owns

- module-local views and components,
- declarative contribution metadata,
- module-scoped CSS and theme tokens,
- code behind declared shell extension points.

### Server Owns

- static file delivery for the built shell,
- API endpoints,
- websocket endpoints,
- optional SPA fallback to `index.html` for frontend browser routes.

The server does not own frontend route composition, navigation generation, or page-template generation.

## Build-Time Integration Contracts

### Alias Generation

Generated aliases make build-selected module frontend code importable from the shell.

Example import style:

```js
import { resolveCompositeSpec } from '@modules/composite/resolver.js';
import { createRenderStreamClient } from '@modules/render_stream/renderStreamClient.js';
```

Rules:

- Only modules selected into the current build appear in generated alias output.
- Alias generation should fail clearly when metadata references missing frontend entry points.
- Generated alias files are build artifacts and should not be hand-edited.

### Navigation Metadata

Navigation should be generated at build time from shell defaults plus module contribution metadata.

Goals:

- no page-load discovery request just to know what navigation exists,
- deterministic ordering,
- deterministic conflict detection,
- one place to validate route ownership.

Suggested generated shape:

```json
{
  "contractVersion": 1,
  "entries": [
    {
      "id": "settings.http",
      "label": "HTTP",
      "route": "/settings/http",
      "parentId": "root.settings",
      "sourceModule": "http",
      "order": 20,
      "present": true
    }
  ]
}
```

### Route Metadata

Route ownership should also be a build-time artifact.

Generators should validate:

- duplicate routes,
- duplicate contribution identifiers,
- invalid parent relationships,
- unsupported target kinds,
- references to modules not selected into the build.

The browser runtime may still decide whether to show or hide route-linked UI based on live device state, but route registration itself is not a server responsibility.

### Theme Baselines

Theme baselines should be generated at build time from shell defaults plus module token contributions.

Use build-time generation for:

- token namespaces,
- default variants,
- stable semantic token names,
- module-scoped CSS imports,
- baseline theme manifests.

Keep runtime theme data narrow. If the client needs device-specific values such as display name or active theme name, fetch them as ordinary JSON/bootstrap data rather than as server-authored page templates.

## Contribution Model

The shell should accept declarative contribution metadata from modules and compile that into generated manifests.

Typical contribution areas:

- navigation entries,
- route-to-view bindings,
- slot/component registration metadata,
- theme token additions.

The important architectural point is that these are build inputs. They are not runtime-loadable plugins.

## Registry Model In The Browser

The browser shell may still use registries internally, but those registries should be hydrated from build-generated manifests.

Useful registries include:

- navigation registry,
- route registry,
- component registry,
- theme registry.

Those registries should provide:

- deterministic iteration order,
- immutable snapshots for rendering,
- explicit diagnostics for invalid generated input.

## Vite Integration

Vite is the bundling boundary for the frontend.

Responsibilities:

- consume generated alias/manifests,
- compile shell and module-owned frontend code,
- bundle CSS,
- emit static output to `data/www`.

Guidance:

- keep frontend integration deterministic and build-only,
- prefer generated JSON/manifests over ad hoc codegen hidden inside app startup,
- keep output suitable for embedded static serving,
- preserve framework-free browser code unless the project explicitly changes direction.

## Static Output Contract

The result of the web build is a static artifact set written to `data/www`.

That output should contain:

- the shell entry HTML,
- compiled JavaScript,
- compiled CSS,
- any generated manifest assets required by the shell at startup.

It should not depend on server-generated HTML or server-authored frontend route trees.

## Runtime Boundary

The browser runtime may fetch live data after startup, but that runtime boundary should stay narrow.

Appropriate runtime payloads:

- current device name,
- websocket paths,
- API base path,
- health/state summaries,
- feature availability derived from live device state.

Inappropriate runtime responsibilities:

- inventing the frontend route tree,
- discovering which modules exist in the build just to render navigation,
- receiving server-generated page templates,
- treating the server as an SSR or frontend composition engine.

## Non-Goals

- No runtime module loading or unloading.
- No server-side frontend routing design.
- No server-generated page-template system.
- No module-owned mutation of shell internals outside declared extension points.
- No duplicated ownership between shell manifests and server-issued frontend descriptors.

## Recommended Build Outputs

As the frontend grows, prefer explicit generated artifacts such as:

- `web/src/modules/module-aliases.generated.json`
- `web/src/modules/navigation.generated.json`
- `web/src/modules/routes.generated.json`
- `web/src/modules/theme.generated.json`

Exact filenames may evolve, but the architectural rule should stay the same: frontend composition metadata is generated before the bundle is built.

## Validation Expectations

Build-time generators should fail fast on:

- missing module web entries,
- malformed contribution metadata,
- duplicate route ownership,
- conflicting navigation identifiers,
- invalid theme token shapes,
- references to modules excluded from the current build.

This keeps integration errors in the build, where they are cheap and deterministic, instead of pushing them into browser startup behavior.

## Test Expectations

Minimum useful coverage:

- generated aliases match the build-selected module set,
- generated navigation manifest ordering is deterministic,
- route conflicts fail generation,
- excluded modules do not appear in generated frontend metadata,
- theme baseline generation is deterministic,
- Vite build succeeds with generated artifacts present.

## Related Documents

- [app-state-ownership.md](./app-state-ownership.md)
- [cqrs-contract-boundaries.md](./cqrs-contract-boundaries.md)
- [msgbus-transport-bindings.md](./msgbus-transport-bindings.md)
- [../vision-plan/07-web-and-http.md](../vision-plan/07-web-and-http.md)
- [../vision-plan/09-build-system.md](../vision-plan/09-build-system.md)

# Web UI Module Integration Architecture

## Purpose

Define a frontend extension model where runtime modules can contribute to:

- navigation,
- component/view registration,
- theming,

while keeping ownership and safety boundaries clear.

This design keeps the web app framework-free (Vite + vanilla JS) and aligned with msgbus/catalog-driven API discovery.

## Current Module-System Integration (Implemented)

The current frontend module system is build-time metadata driven.

- Module-owned web source files live under `modules/<module-name>/web/`.
- Each module declares web participation in `modules/<module-name>/module.json` via `web.entry`.
- `tools/gen_web_module_aliases.py` reads `modules.json` and per-module `module.json` metadata.
- The generator writes `web/src/modules/module-aliases.generated.json`.
- `web/vite.config.js` reads that generated file and creates Vite aliases in the form `@modules/<module-name>`.

Example import style used by the web app:

```js
import { resolveCompositeSpec } from '@modules/composite/resolver.js';
import { createRenderStreamClient } from '@modules/render_stream/renderStreamClient.js';
```

Notes:

- `web/src/modules/` is not a source ownership location for module code.
- `web/src/modules/module-aliases.generated.json` is generated build metadata and should not be hand-edited.
- Module inclusion in web alias output is controlled by module enablement and `web.entry` metadata.
- Modules are build-selected organizational units, not runtime-loadable plugins.
- Changing which modules are present in a system is entirely a build-time concern; embedded targets should not assume dynamic module load/unload.

Runtime descriptor/context resolution is server-side:

- The HTTP pipeline can apply `HttpServerAdvanced::ReplaceVariables` as a response filter on frontend-facing JSON/text responses.
- Frontend contracts may include placeholder values in authored templates (for example `${api.basePath}` or `${module.render_stream.wsPath}`), but clients should consume the already-resolved payload returned by the server.
- Variable substitution policy (strict vs lenient unresolved handling) is owned by backend route/filter configuration, not by ad-hoc frontend replacement logic.

Related documents:

- [app-state-ownership.md](./app-state-ownership.md)
- [cqrs-contract-boundaries.md](./cqrs-contract-boundaries.md)
- [msgbus-transport-bindings.md](./msgbus-transport-bindings.md)
- [../vision-plan/07-web-and-http.md](../vision-plan/07-web-and-http.md)

## Build and Styling Baseline

- Use Vite with PostCSS enabled through `web/postcss.config.cjs`.
- Keep `autoprefixer` enabled for browser-compatibility normalization.
- Prefer CSS custom properties for theme tokens so module theme contributions map directly to runtime variables.
- If additional PostCSS plugins are introduced, keep them deterministic and build-time only; avoid runtime CSS transforms.

## Goals

1. Modules can add and organize navigation entries without patching core pages.
2. Modules can register UI components against shell-defined slots and routes.
3. Modules can contribute theme tokens and optional theme variants.
4. Contributions are validated and deterministic under conflicts.
5. The shell stays in control of lifecycle, routing, and shared state ownership.

## Non-Goals

- No arbitrary module direct DOM mutation outside owned mount points.
- No module-owned global router replacement.
- No module bypass of CQRS/msgbus boundaries for control-plane operations.

## Terms

- Shell: Core web runtime that owns app lifecycle and composition.
- Module UI extension: Contribution bundle authored alongside a module and compiled into a build for navigation/components/theme.
- Registry: Shell-owned index that stores validated contributions.
- Slot: Named shell surface where modules may render content.

## Ownership Model

Shell owns:

- application lifecycle and composition of the build-selected module set,
- router and route conflict policy,
- global state containers and persistence boundaries,
- composition of navigation tree,
- final theme token graph and CSS variable emission,
- diagnostics and rejected-contribution reporting.

Module extension owns:

- declarative metadata for contributed nav items,
- component factory for declared slot/route targets,
- optional theme token additions/overrides according to policy.

State rule:

- Shared app state remains shell-owned per [app-state-ownership.md](./app-state-ownership.md).
- Modules may keep module-local UI state inside their mounted subtree.

## High-Level Architecture

```text
modules.json + modules/*/module.json
  -> tools/gen_web_module_aliases.py
    -> web/src/modules/module-aliases.generated.json
      -> web/vite.config.js alias resolution
        -> @modules/<module-name> imports
          -> HTTP JSON endpoints with ReplaceVariables response filter
            -> Shell composition/runtime DOM
```

The extension registry model below remains the target shape for richer runtime UI contributions.

That target shape does not imply runtime module loading. It describes how descriptors produced from the current build-selected module set may be resolved, filtered, and composed at runtime.

## Module Extension Contract

Each module may expose a UI extension descriptor.

```json
{
  "moduleId": "effects.core",
  "contractVersion": 1,
  "capabilities": {
    "navigation": true,
    "components": true,
    "theming": true
  },
  "contributors": {
    "navigation": "effects.core.navigation",
    "components": "effects.core.components",
    "theme": "effects.core.theme"
  },
  "priority": 0
}
```

Rules:

- `moduleId` is globally unique.
- `contractVersion` must match a shell-supported version.
- Capabilities are explicit; absent capabilities are ignored.
- Contributor handles identify lazily-loaded extension entry points.

## Navigation Contribution Model

Navigation contributions are declarative objects merged into a shell-owned navigation tree.

```json
{
  "id": "effects.library",
  "label": "Effects",
  "route": "/effects",
  "parentId": "root.settings",
  "order": 20,
  "icon": "sparkles",
  "visibility": {
    "featureFlag": "effects_enabled"
  },
  "badge": {
    "provider": "effects.core.unappliedCount"
  }
}
```

Rules:

- `id` must be unique after namespacing.
- Route collisions are rejected unless explicitly aliased by shell policy.
- `order` is stable-sorted with deterministic tie-breakers.
- Visibility predicates are pure and context-driven.

Suggested tie-breaker order:

1. explicit `order`
2. extension `priority`
3. `moduleId`
4. contribution `id`

## Component Registration Model

Components are registered by target and resolved by shell composition.

```json
{
  "id": "effects.editor.panel",
  "target": {
    "kind": "slot",
    "name": "route.effects.sidebar"
  },
  "factory": "effects.core.ui.createEditorPanel",
  "propsSchema": {
    "type": "object",
    "properties": {
      "segmentKey": { "type": "string" }
    },
    "required": ["segmentKey"]
  },
  "order": 10
}
```

Supported targets:

- route page ownership (`kind: route`),
- named slot insertion (`kind: slot`),
- panel/widget surfaces (`kind: panel`).

Factory contract:

- Input: shell-provided `context` and validated `props`.
- Output: mount result with `mount(root)` and optional `dispose()`.

Example shape:

```js
{
  mount(root) {},
  dispose() {}
}
```

Safety rules:

- Factory execution is wrapped by shell error boundaries.
- Component mount timeout may fail closed to fallback UI.
- Style scope must be module-rooted (`.mod-<moduleId> ...`) or shadow-root based.

## Theme Contribution Model

Theme contributions operate on semantic tokens, not hardcoded page-level CSS assumptions.

```json
{
  "strategy": "merge",
  "tokens": {
    "--app-accent": "#e36b2c",
    "--mod-effects-swatch-1": "#ff8a3d"
  },
  "variants": {
    "stage": {
      "--app-surface-1": "#131313"
    }
  }
}
```

Token merge order:

1. shell base tokens,
2. selected shell theme variant,
3. module contributions,
4. user overrides.

Conflict policy:

- `namespace` (default): module may only write `--mod-<moduleId>-*`.
- `merge`: module may propose semantic overrides; shell allowlist enforced.
- `override`: reserved for trusted/core modules.

## Registries

### Navigation Registry

Stores normalized nav items and produces final tree snapshots.

### Component Registry

Stores component descriptors by target and resolves ordered render plans.

### Theme Registry

Stores token sets and variant contributions; emits computed CSS variable maps.

Registry guarantees:

- deterministic iteration order,
- immutable snapshot reads for rendering,
- explicit diagnostics for rejected entries.

## Extension Loader Lifecycle

Current implemented lifecycle (build + startup path):

1. Read module metadata from `modules.json` and `modules/*/module.json`.
2. Generate web module aliases.
3. Resolve module imports through Vite alias config.
4. Fetch frontend runtime context/descriptors from HTTP endpoints.
5. Server applies `ReplaceVariables` response filter for those payloads.
6. Boot shell and compose runtime surfaces from resolved payloads.

Target runtime descriptor lifecycle (planned evolution):

1. Discover extension descriptors from the build-selected module metadata.
2. Validate descriptor and capability schemas.
3. Load contributor entry points lazily.
4. Validate contributed records.
5. Register into corresponding registries.
6. Recompose navigation/routes/theme snapshots.
7. Notify runtime surfaces of changes.

Failure policy:

- reject invalid contribution,
- continue loading remaining modules,
- expose diagnostics in shell status panel and logs.

## Runtime Composition

### Startup

1. Shell boots core services (router, state, API client).
2. Loader fetches extension descriptors/runtime context from HTTP endpoints.
3. Server returns payloads after `ReplaceVariables` filtering.
4. Registries build initial snapshots.
5. Shell renders from snapshots.

### Dynamic Change

When feature flags, device/runtime state, or theme selection changes:

1. invalidate affected registry snapshot,
2. recompute derived navigation/render/theme plans,
3. patch DOM surfaces with minimal rerender scope.

If the module set itself changes, that change happens by producing a different build and redeploying firmware/web assets rather than by runtime load/unload.

## Diagnostics and Observability

Shell should expose an extension diagnostics surface with:

- build-selected modules and contract versions,
- accepted/rejected nav/component/theme contributions,
- conflict reasons,
- active token graph source attribution.

Recommended log tags:

- `ui.ext.loader`
- `ui.ext.nav`
- `ui.ext.component`
- `ui.ext.theme`

## Security and Trust Boundaries

- Treat extension contributors as untrusted unless module is explicitly trusted.
- Validate all schema-bound data before registry write.
- Keep extension context narrow (no direct access to internals outside published APIs).
- Avoid runtime `eval` or string-executed code paths.

## Compatibility and Versioning

- Extension contract versioning is explicit (`contractVersion`).
- Shell supports one or more versions through adapters.
- Unknown version => contribution rejected with explicit reason.

Suggested versioned capability names:

- `navigation.v1`
- `components.v1`
- `theme.v1`

## Server-Side Delivery Plans

The remaining design question is not whether the browser can compose navigation and theme data, but how much of that composition should be authored and resolved on the server versus precomputed at build time.

The presence of `HttpServerAdvanced::ReplaceVariables` shifts the preferred design toward server-issued resolved payloads for runtime-specific values while still keeping static shell assets build-time optimized.

### UI Navigation

Server-owned navigation should stay declarative. The browser should render a shell-owned navigation tree from server-provided descriptors rather than hardcoding environment- or device-specific route metadata into frontend code.

Runtime option:

- Expose a frontend-facing endpoint such as `/api/ui/navigation` or fold navigation into `/api/ui/extensions`.
- The endpoint returns a normalized navigation manifest assembled from module metadata and extension descriptors.
- `ReplaceVariables` resolves placeholders in labels, hrefs, route prefixes, badges, icon URLs, and feature-bound help links before the response reaches the client.
- The server can remove entries that do not apply to the current runtime state, such as disabled feature flags, missing hardware capabilities, or configuration-gated surfaces.
- Navigation diagnostics can be emitted server-side when entries are rejected or rewritten.

Build-time option:

- Generate a static navigation manifest during the web build from `modules.json` and module-owned web metadata.
- Bundle that manifest into the web app so first paint does not require a navigation discovery request.
- Restrict build-time generation to stable entries that do not depend on live device capabilities or deployment-specific URLs.
- Keep generated output limited to shell defaults and known module families to avoid leaking runtime assumptions into the bundle.

Tradeoffs:

- Runtime navigation is better for hardware-specific visibility, per-device route prefixes, configuration-gated surfaces, and admin-only views.
- Build-time navigation is better for startup simplicity, offline shell rendering, and static analysis of route ownership.
- Runtime navigation is a better fit once `ui.extensions.*` descriptors become runtime-resolved or device-specific.
- Build-time navigation is a better fit for static shell primitives such as top-level tabs that are guaranteed across builds.

Recommended navigation plan:

1. Keep shell-critical navigation scaffolding build-time owned.
2. Add a runtime navigation manifest endpoint for module-contributed entries.
3. Run that endpoint through `ReplaceVariables` so placeholders such as `${api.basePath}`, `${module.<name>.baseRoute}`, and `${device.displayName}` are resolved server-side.
4. Merge runtime entries into the shell navigation registry after shell boot.
5. Keep rejection/conflict diagnostics server-authored and expose them through a diagnostics payload rather than rebuilding that reasoning in the client.

Suggested navigation placeholder scope:

- `${api.basePath}`
- `${ui.basePath}`
- `${device.displayName}`
- `${module.<module-name>.present}`
- `${module.<module-name>.baseRoute}`
- `${feature.<flag-name>}`

Suggested navigation response shape:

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
      "visibility": {
        "enabled": true
      }
    }
  ],
  "diagnostics": []
}
```

### Theming And Page Templates

Theming and page templates should not require the browser to invent deployment-specific CSS variables, brand strings, or URL substitutions. The browser should consume a stable shell plus server-resolved theme/template metadata.

Runtime option:

- Expose endpoints such as `/api/ui/theme`, `/api/ui/page-template`, or a combined `/api/ui/runtime-context` payload.
- Author theme manifests and template fragments with placeholders for device name, build-selected module set, API/WebSocket paths, asset roots, and shell variants.
- Apply `ReplaceVariables` before sending JSON, CSS text, or template fragments to the browser.
- Allow the server to choose variant sets based on runtime conditions such as board profile, build-selected capabilities, or branding configuration.
- Use runtime delivery for values that are inherently deployment- or device-specific.

Build-time option:

- Keep the primary HTML shell, base CSS, and common page-frame structure in the web build output.
- Generate static CSS token maps or theme baseline manifests from module-owned source files during the web build.
- Precompute shell templates for stable routes and layout primitives that do not depend on live runtime values.
- Use this path for invariant assets such as typography scales, spacing systems, and default semantic token names.

Tradeoffs:

- Runtime theming is stronger for branding, module-conditioned tokens, per-device titles, and transport-specific URLs embedded in template data.
- Build-time theming is stronger for bundle size predictability, CSS optimization, and simple first render behavior.
- Runtime template resolution can adapt to device state and server features within the current build without rebuilding the bundle.
- Build-time template generation keeps HTML/CSS ownership easy to reason about and avoids turning the server into a frontend compiler.

Recommended theming/template plan:

1. Keep base HTML shell and baseline CSS build-time owned in `web/` and module web sources.
2. Add a runtime theme/context endpoint that returns resolved token overrides, page metadata, and small template fragments where needed.
3. Reserve `ReplaceVariables` for runtime-specific substitutions such as `${device.displayName}`, `${ws.renderState}`, `${asset.basePath}`, and `${theme.active}`.
4. Avoid sending large HTML page bodies through the response filter; prefer JSON theme/context payloads and small shell fragment strings.
5. Treat full page templates as a last resort. Prefer server-issued layout metadata plus a static client shell.

Suggested theme/template placeholder scope:

- `${device.displayName}`
- `${asset.basePath}`
- `${api.basePath}`
- `${ws.renderState}`
- `${theme.active}`
- `${theme.variant}`
- `${module.<module-name>.displayName}`

Suggested runtime theme/context shape:

```json
{
  "contractVersion": 1,
  "theme": {
    "active": "default",
    "tokens": {
      "--app-title": "PicoLED - Desk Controller",
      "--app-accent": "#e36b2c"
    }
  },
  "page": {
    "title": "PicoLED - Desk Controller",
    "meta": {
      "deviceName": "Desk Controller"
    }
  },
  "transports": {
    "apiBasePath": "/api",
    "renderStreamPath": "/api/ws/render-state"
  }
}
```

### Hybrid Strategy Summary

The most defensible design is hybrid:

- Build-time owns module source wiring, shell assets, baseline CSS, and invariant route/layout scaffolding.
- Runtime owns resolved navigation manifests, theme/context payloads, and small template fragments that depend on device state and build-selected capabilities.
- `ReplaceVariables` is the bridge between authored declarative templates and runtime-safe client payloads.
- The browser should remain a renderer/composer of resolved contracts, not the place where placeholder substitution logic is reimplemented.

## Implementation Plan (Suggested)

1. Add `ui.extensions.*` descriptor schema + validator.
2. Define frontend runtime endpoints for navigation and theme/context payloads.
3. Define placeholder vocabulary and `ReplaceVariables` filter policy for those endpoints.
4. Implement shell registries with immutable snapshot API.
5. Wire navigation composition from registry output.
6. Add theme registry and token emission service.
7. Add slot renderer and component factory lifecycle.
8. Keep PostCSS pipeline (`autoprefixer`) as the default style-processing baseline for shell and module CSS.
9. Add diagnostics panel and structured logs.
10. Add module-level integration tests for conflict, filter resolution, and fallback behavior.

## Test Matrix (Minimum)

- valid nav contribution appears in expected order,
- nav visibility changes when feature predicate toggles,
- navigation placeholders resolve correctly through `ReplaceVariables`,
- route conflict is rejected deterministically,
- component mount/dispose lifecycle runs once per activation,
- invalid props schema blocks component registration,
- theme token merge obeys strategy and allowlist,
- theme/context payload placeholders resolve to runtime values,
- module load failure does not break shell startup.

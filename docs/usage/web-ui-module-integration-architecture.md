# Web UI Module Integration Architecture

## Purpose

Define a frontend extension model where runtime modules can contribute to:

- navigation,
- component/view registration,
- theming,

while keeping ownership and safety boundaries clear.

This design keeps the web app framework-free (Vite + vanilla JS) and aligned with msgbus/catalog-driven API discovery.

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
- Module UI extension: Contribution bundle from a module to navigation/components/theme.
- Registry: Shell-owned index that stores validated contributions.
- Slot: Named shell surface where modules may render content.

## Ownership Model

Shell owns:

- application lifecycle and extension loading,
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
Module Metadata Sources
  -> Extension Loader
      -> Schema Validation + Compatibility Checks
          -> Registries
              - Navigation Registry
              - Component Registry
              - Theme Registry
                  -> Composition Engine
                      -> Router/Nav Model
                      -> Slot Render Plan
                      -> Active Theme Variables
                          -> Runtime DOM
```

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

1. Discover extension descriptors from module metadata.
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
2. Loader imports module extension descriptors.
3. Registries build initial snapshots.
4. Shell renders from snapshots.

### Dynamic Change

When module enablement, feature flags, or theme selection changes:

1. invalidate affected registry snapshot,
2. recompute derived navigation/render/theme plans,
3. patch DOM surfaces with minimal rerender scope.

## Diagnostics and Observability

Shell should expose an extension diagnostics surface with:

- loaded modules and contract versions,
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

## Implementation Plan (Suggested)

1. Add `ui.extensions.*` descriptor schema + validator.
2. Implement shell registries with immutable snapshot API.
3. Wire navigation composition from registry output.
4. Add slot renderer and component factory lifecycle.
5. Add theme registry and token emission service.
6. Keep PostCSS pipeline (`autoprefixer`) as the default style-processing baseline for shell and module CSS.
7. Add diagnostics panel and structured logs.
8. Add module-level integration tests for conflict and fallback behavior.

## Test Matrix (Minimum)

- valid nav contribution appears in expected order,
- nav visibility changes when feature predicate toggles,
- route conflict is rejected deterministically,
- component mount/dispose lifecycle runs once per activation,
- invalid props schema blocks component registration,
- theme token merge obeys strategy and allowlist,
- module load failure does not break shell startup.

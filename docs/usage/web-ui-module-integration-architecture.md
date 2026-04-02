# Web UI Build-Time Module Integration Architecture

## Purpose

Define how PicoLED's frontend is assembled at build time from the build-selected module set.

This document is intentionally narrow. It covers:

- module-owned frontend source layout,
- build-time metadata inputs,
- generation of aliases and navigation manifests,
- shell ownership of navigation hierarchy, routes, and theme baselines,
- static output into `data/www`.

It does not define a server-side frontend routing model. PicoLED's browser UI is a static shell built during the web build and served as static assets.

## Core Position

Frontend module integration is a build-time concern.

- Modules are organizational units selected into a build.
- Module-owned frontend code is compiled into the web bundle for that build.
- Navigation structure should be derived from build inputs, not discovered from the server at page load.
- Route ownership and theme baselines remain shell-owned concerns unless a later design proves they need a broader contract.
- The server should serve static assets, APIs, and websocket endpoints. It should not act as a frontend composition engine.

This matches the project's embedded targets. Changing the module set means producing a different build.

## Source Inputs

The frontend build is derived from a small set of authoritative inputs.

### Build Selection

- `modules.json` defines which modules participate in the current build.
- Each module provides `modules/<module-name>/module.json` metadata.
- Module inclusion is gated by build configuration and module metadata, not runtime discovery.
- The entire browser-frontend build is gated by the `web_frontend` module.
- If `web_frontend` is not selected in `modules.json`, the web UI build should be skipped and no browser frontend assets should be emitted for that build.

### Frontend Source Ownership

- Shared shell code lives under `web/src/`.
- Module-owned frontend code lives under `modules/<module-name>/web/`.
- `web/generated/` is reserved for generated integration artifacts, not as a module ownership location.
- Module-owned runtime code should import shell-owned shared code through the stable `@shell/...` alias and module-owned code through `@modules/<module-name>/...` aliases instead of walking relative paths across ownership boundaries.

### Build Tooling

- `web_frontend` is the build gate for the browser UI. Other modules may contribute frontend code or module-owned shell pages only when that module is enabled.
- `tools/gen_web_module_aliases.py` reads the build-selected module set and produces frontend alias metadata.
- Frontend generators should emit page inputs from discovered HTML files and navigation metadata from that page inventory plus shell-owned root policy.
- Vite consumes generated metadata and compiles the shell plus module-owned frontend code into static output only for builds where `web_frontend` is enabled.

## High-Level Pipeline

```text
modules.json + modules/*/module.json
  -> check whether web_frontend is enabled
    -> if disabled: skip browser frontend build
    -> if enabled:
      -> frontend metadata generators
        -> generated aliases / navigation manifests
          -> Vite build
            -> static assets in data/www
              -> device serves static shell
```

The browser runtime enhances and hydrates UI from assets and manifests that were already selected and validated at build time.

## HTML Transformation Phases

This section explains where navigation-related HTML is actually composed.

The important distinction is:

- build time produces the shell HTML entry point, generated manifests, and static navigation HTML,
- browser runtime code binds behavior and live state onto that pre-rendered shell,
- the server only serves the resulting static files.

The current target model is not server-side HTML composition and not module-owned page templating, but it does now support module-owned HTML page entries that are transformed by the shell during normal Vite flows.

### Phase 0 - Metadata Preparation

Before Vite processes the generated HTML entry set, project tooling prepares the build inputs:

- selected modules from `modules.json`,
- per-module `module.json`,
- generated alias metadata,
- generated navigation metadata,
- generated page-input metadata,
- generated diagnostics when validation fails.

Before any of that work runs, the build should first check whether the `web_frontend` module is enabled. If it is not enabled, the browser frontend build should terminate early as an intentional no-op.

If metadata is invalid, the build should fail here rather than trying to continue into HTML or bundle transforms.

### Phase 1 - Shell HTML Entry Processing

Vite treats the generated page-input set as build entry points.

Each generated Vite input normally mirrors a module-owned HTML page entry from `modules/<module-name>/web/`, including the landing page owned by `modules/web_frontend/web/index.html`.

The `/settings/` landing page is the exception. It is synthesized by shell-owned build tooling so the settings overview remains shell-owned even when concrete settings pages are contributed by modules.

At this phase, the HTML file should remain intentionally small:

- document head metadata,
- one root app mount or shell page slot such as `<main id="app"></main>`,
- the page-owned module script imports needed for that page.

This phase is appropriate for:

- title or meta tag updates,
- adding script or link tags,
- resolving a shell template identifier for the current HTML page,
- stamping page context such as nav root and current page,
- injecting static build-time tags into the HTML entry.

This phase may compose shell-owned layout chrome into the page and stamp the shell page context, but final static navigation markup should be produced during the build, not invented later by the server.

### Phase 2 - Module Graph Resolution And Bundling

After HTML entry processing, Vite resolves the shell's JavaScript module graph:

- `src/main.js` and shell-owned modules,
- generated JSON artifacts such as navigation metadata,
- module-owned code reached through generated aliases such as `@modules/web_frontend`.

This is where coarse module entry points become bundle inputs. It is not a page-template expansion phase.

### Phase 3 - Static Asset Emission

Vite emits the processed HTML pages, JavaScript, CSS, and other static assets into `data/www`.

At the end of this phase, the filesystem contains:

- one or more processed shell HTML entries derived from module-owned page sources,
- one or more JS bundles,
- CSS assets,
- generated JSON artifacts needed by the shell at startup.

The emitted HTML should still be shell-owned chrome plus page context and mount points, including shell-rendered navigation markup derived from validated manifests rather than from module templates.

### Phase 4 - Browser Runtime Enhancement

Navigation HTML should already exist in the emitted page before the browser runs application code.

The shell should:

- read the baked page context,
- bind event handlers onto pre-rendered shell navigation,
- attach active-state classes or other page-local markers if needed,
- expose a shell-owned settings entry point in the shared chrome when a settings landing route exists,
- stamp shell area state such as `primary` or `settings` onto the document and shell root,
- keep desktop in the left-rail layout while using one shared utility-first mobile action dock for compact breakpoints,
- project breakpoint-aware shell status density so phone chrome stays compact while larger breakpoints keep richer summaries inside the shared control strip rather than splitting status, notifications, and controls across separate chrome surfaces,
- hydrate shell-owned interactive regions,
- bind nav selection to shell-owned route and view policy.

Current implementation notes:

- Browser runtime enhancement now owns which compact dock panel is active and closes dock panels when the shell leaves a compact breakpoint, when the backdrop is pressed, or when `Escape` is used.
- Shell runtime binds the dock controls to the same global-light and diagnostics reads used by the shared header or control strip instead of inventing panel-only data sources.
- Compact notifications and status pills are mirrored into the dock `Status` panel so exception-state visibility is preserved on phone and tablet layouts.
- Desktop header mirroring is currently satisfied by the shared shell header and control strip surfaces rather than a separate desktop-only dock abstraction.

Under this model, modules contribute navigation metadata and coarse feature code, but they do not contribute HTML templates that directly rewrite shell structure.

The settings area entry point should remain shell-owned even when future settings pages are module-backed. Modules may contribute pages under the `root.settings` navigation branch, but the shell owns where and how the settings-area affordance appears in shared chrome and also owns the generated `/settings/` landing page that links to those contributed settings pages.

The output-management page follows that split directly:

- shell owns the `root.settings` branch and the generated `/settings/` landing page,
- `web_frontend` owns the concrete page entry at `modules/web_frontend/web/settings/outputs/index.html`,
- the page consumes backend-owned output and hardware read models instead of inventing browser-owned availability state.

## Static Page Generation Model

This section defines how shell-owned static HTML pages should be produced.

### Shell Template Ownership

Shell templates should be exposed only by shell-owned code.

The shell should define a small template registry with stable template ids such as:

- `app-shell`,
- `settings-shell`,
- `bare-shell`.

At the architecture level, a shell template is a named layout transform that defines:

- the outer page chrome,
- the fixed shell containers,
- the static navigation container and navigation markup rules,
- the shell slot where page content mounts,
- optional shell containers for navigation, header, footer, or diagnostics.

Templates should remain shell-owned and shell-versioned. Modules should not register or mutate templates in this first architecture.

### Compact-Breakpoint Dock And Desktop Header Contract

The shell template contract should treat the compact-breakpoint bottom edge and the desktop header as two presentations of the same shell-owned utility set.

Rules:

- `app-shell` owns one compact-breakpoint utility dock containing `Power`, `Brightness`, `Status`, and `Menu`.
- Phone and tablet use the same dock model; tablet may widen labels or panel width, but should not introduce a different bottom-edge pattern.
- Desktop should not render the dock itself, but must mirror the same power, brightness, status, and menu-entry information in the shared header.
- The dock's `Menu` panel should consume the same shell-generated destination metadata used by the rail and other shell navigation surfaces.
- Pages do not own dock composition. A page may select from shell-defined dock modes such as `utility-first`, `contextual`, or `minimized`, but may not invent a custom bottom-edge control model.
- Dock triggers, panel containers, and desktop header mirrors should be emitted by shell templates rather than added ad hoc by page-local markup.

Current implementation notes:

- `app-shell` now emits one compact dock with shell-owned triggers for `Power`, `Brightness`, `Status`, and `Menu`.
- The shell template also emits one shared compact panel surface containing dedicated `brightness`, `status`, and `menu` panel regions rather than separate per-page bottom-edge containers.
- The build-time transform no longer depends on a separate `phone-bottom-navigation` template slot; compact route launching is emitted inside the shell-owned `Menu` panel.
- Route-placement metadata such as `data-shell-phone-bottom-destinations` and `data-shell-phone-more-destinations` still exists as shell policy output even though the primary compact interaction is now the dock plus panel surface.

Required shell-owned metadata for emitted pages should therefore be able to express:

- the selected shell template,
- the active navigation root and page id,
- the shell-selected compact-breakpoint dock mode,
- whether desktop header mirroring is enabled.

Current implementation note:

- The current emitted shell already stamps the active navigation root and page id, compact phone-nav placement metadata, destination-group metadata, and shared shell state attributes that the browser runtime uses to manage dock panels, responsive status density, and compact navigation behavior.

### Flatter Page Framing Contract

The shell template contract should also preserve one clear visual hierarchy boundary between shell chrome and page content.

Rules:

- `app-shell` already provides the primary page frame through the shared page container, so module pages should default to open flow content inside that slot rather than re-creating another shell-like frame around the entire page.
- Shell templates may expose stable layout regions, spacing hooks, and section containers, but they should not force every page feature into a bordered card.
- Module pages may introduce local cards only for content that has its own interaction boundary, alert treatment, collapse state, or materially different surface tone.
- Shell-owned chrome regions such as header, control strip, navigation, dock panels, and overlays may keep distinct framing because they represent shell-level surfaces; page-local content should default to flatter grouping.
- Build-time template transforms and page metadata should support shell-owned layout policy without requiring module HTML entries to hardcode repeated wrapper stacks.

This keeps the shell authoritative for the outer frame while preventing module pages from drifting into page-inside-page chrome duplication.

### How The Shell Exposes Templates

The shell should expose templates through a shell-owned template registry used by build tooling.

Conceptually, the registry maps a template id to a layout transform.

Example conceptual shape:

```js
{
  'app-shell': {
    description: 'Default application chrome with navigation and content panes'
  },
  'settings-shell': {
    description: 'Settings-focused shell with the settings navigation branch active'
  }
}
```

The exact implementation can be:

- a small repo-owned Vite plugin using `transformIndexHtml`,
- a shell-owned JavaScript registry consumed by that plugin,
- or a shell-owned prebuild step that rewrites HTML entry files before Vite continues.

The important rule is that template ownership stays in shell code, not in module metadata.

### How An HTML File Specifies Which Template To Use

Each HTML page should declare its template explicitly using shell-owned metadata in the HTML source.

Use one canonical mechanism. The recommended mechanism is `<meta>` tags in the page `<head>` because they are easy to inspect and easy for a Vite HTML transform to read.

Recommended metadata:

```html
<meta name="picoled:shell-template" content="app-shell" />
<meta name="picoled:shell-title" content="Control Center" />
```

`picoled:shell-title` is optional. When present, it controls the shell header title slot without changing the page's browser `<title>`.
When it is omitted, the shell header falls back to the page `<title>`. When neither is present, the shell transform calculates a title from the module and page path and also emits a `<title>` element so the document still has a sensible browser title.

Example page entry:

```html
<!doctype html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <meta name="picoled:shell-template" content="app-shell" />
  <title>PicoLED UI</title>
</head>
<body>
  <main data-shell-slot="page"></main>
  <script type="module">
    import '@modules/web_frontend/settings/outputs/page.js';
  </script>
</body>
</html>
```

If the tag is missing, the build should either:

- fall back to one documented default such as `app-shell`, or
- fail with an explicit build error.

The stricter option is preferred once more than one shell template exists.

### How An HTML File Specifies Nav Root And Current Page

Each page should also declare the shell context needed for navigation rendering.

Recommended metadata:

```html
<meta name="picoled:nav-root" content="root.settings" />
<meta name="picoled:current-page" content="settings.outputs" />
```

Meaning:

- `picoled:nav-root` identifies which navigation branch should be treated as the active shell root for the page,
- `picoled:current-page` identifies the current page or nav entry id that should be highlighted as active.

The page HTML is also responsible for importing the module-owned runtime scripts that render that page's content. The shell should preserve those page-owned scripts during HTML transformation rather than inject a separate shell-owned page bootstrap.

This metadata is shell-owned page context. It is not module-owned route metadata.

### HTML Transformation Flow For Static Pages

For each HTML page entry, the build should perform the following steps:

1. Read the page source HTML.
2. Read `picoled:shell-template`, `picoled:nav-root`, and `picoled:current-page` from the page metadata.
3. Validate that the requested shell template exists.
4. Validate that the nav-root and current-page identifiers are structurally valid for the generated navigation manifest.
5. Build the relevant static navigation HTML from the validated navigation manifest plus the selected page context.
6. Apply the selected shell template to inject shell-owned chrome, navigation markup, and placeholders.
7. Stamp the resolved page context into the emitted HTML in a form the runtime can read.
7. Let Vite continue normal script, asset, and CSS processing.

This keeps page authorship declarative while leaving composition policy in shell-owned tooling.

### What The Emitted HTML Should Contain

After static generation, each emitted HTML page should contain:

- shell-owned outer layout,
- shell-rendered navigation HTML,
- shell placeholders such as content containers,
- baked page context for template id, nav root, and current page,
- the shell entry script.

The emitted HTML should not contain:

- server-generated navigation trees,
- module-authored page templates that rewrite shell chrome,
- ad hoc per-module routing policy.

### Runtime Use Of Baked Page Context

At browser startup, shell runtime code should read the baked page context from the emitted HTML.

That can be done through:

- retained `<meta>` tags,
- or shell-stamped `data-*` attributes on the root shell container,
- or a small inline JSON bootstrap blob owned by the shell.

The simplest first choice is to preserve the page `<meta>` tags and let the shell read them at startup.

The runtime should use those values to:

- confirm or refine the active navigation branch state,
- confirm or refine the current page highlight state,
- choose any shell-owned layout behavior tied to the selected template.

It should not need to ask the server which template or nav state belongs to the page.

### Phase 5 - Runtime Data Hydration

After the shell is mounted, ordinary runtime API/bootstrap calls may provide live device state such as:

- device name,
- health summaries,
- websocket endpoints,
- feature availability.

That runtime data can affect visibility or status indicators inside the already-composed shell, but it should not redefine navigation ownership or rebuild the route map from server-issued descriptors.

## Ownership Boundaries

### Shell Owns

- application bootstrap,
- navigation tree structure,
- route registry and route-to-view mapping,
- layout primitives,
- shared state containers,
- theme token graph,
- diagnostics for rejected or conflicting contributions.

### Module Frontend Owns

- module-local views and components,
- module-owned HTML page entries under `modules/<module-name>/web/`,
- page-local shell metadata on navigable pages,
- helper code, styles, and assets imported by those pages.

### Server Owns

- static file delivery for the built shell,
- API endpoints,
- websocket endpoints,
- optional SPA fallback to `index.html` for frontend browser routes.

The server does not own frontend route composition, navigation generation, or page-template generation.

## Lightweight Module Contract

WUI-01 should stay intentionally small.

Each module should be able to do only two frontend-facing things:

- contribute a `modules/<module-name>/web/` subtree to the build,
- add one or more real HTML pages that opt into shell navigation through page-local metadata.

The module contract should therefore stay close to this shape:

```html
<head>
  <meta name="picoled:shell-template" content="app-shell" />
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.outputs" />
  <meta name="picoled:nav-label" content="Outputs" />
  <meta name="picoled:nav-order" content="20" />
</head>
```

Design constraints:

- The module's `web/` folder is the coarse-grained build seam. If `modules/<module-name>/web/` exists for a selected module, that subtree becomes importable and can contribute pages, scripts, styles, and assets.
- Navigable pages keep route identity explicit through page-local shell metadata instead of repeating that metadata in `module.json`.
- Modules do not declare routes directly in this first contract. The shell maps page ids to routes and views using shell-owned policy.
- Modules do not contribute arbitrary slots, page templates, or theme mutation hooks in this first contract.
- Modules do not describe fine-grained file lists. If a selected module has a `web/` folder, its frontend code is treated as a normal build input under `modules/<module-name>/web/`.

This keeps module metadata small and keeps the shell in charge of composition policy.

## Build-Time Integration Contracts

### Alias Generation

Generated aliases make build-selected module frontend code importable from the shell.

Example import style:

```js
import '@modules/web_frontend/settings/outputs/page.js';
import { createRenderStreamClient } from '@modules/render_stream/renderStreamClient.js';
```

Rules:

- Only modules selected into the current build appear in generated alias output.
- Alias generation should fail clearly when metadata references missing frontend entry points.
- Generated alias files are build artifacts and should not be hand-edited.
- Alias generation should stay coarse-grained: one module entry seam is preferred over per-file metadata.

### Navigation Metadata

Navigation should be generated at build time from shell defaults plus discovered page inputs.

Goals:

- no page-load discovery request just to know what navigation exists,
- deterministic ordering,
- deterministic conflict detection,
- one place to validate page-local navigation metadata before shell route mapping happens.

Suggested generated shape:

```json
{
  "contractVersion": 1,
  "roots": [
    {
      "id": "root.home",
      "destinationId": "home",
      "label": "Home",
      "order": 10,
      "shellArea": "primary",
      "phoneNav": "bottom"
    },
    {
      "id": "root.effects",
      "destinationId": "effects",
      "label": "Effects",
      "order": 20,
      "shellArea": "primary",
      "phoneNav": "bottom"
    },
    {
      "id": "root.library",
      "destinationId": "library",
      "label": "Library",
      "order": 50,
      "shellArea": "primary",
      "phoneNav": "bottom"
    },
    {
      "id": "root.settings",
      "destinationId": "settings",
      "label": "Settings",
      "order": 60,
      "shellArea": "settings",
      "phoneNav": "more"
    },
    {
      "id": "root.tools",
      "destinationId": "tools",
      "label": "Tools",
      "order": 70,
      "shellArea": "primary",
      "phoneNav": "more"
    }
  ],
  "entries": [
    {
      "id": "settings.http",
      "label": "HTTP",
      "parentId": "root.settings",
      "sourceModule": "http",
      "order": 20
    }
  ]
}
```

Generator validation should focus on:

- duplicate page identifiers,
- invalid shell-root relationships,
- missing or malformed page-local labels and ordering metadata,
- ordering stability,
- conflicts between two discovered pages claiming the same navigation slot.

Any of those failures should abort the build with an explicit error.

Routes remain shell-owned. The shell can map navigation ids or module ids onto routes using one central policy instead of pushing route design into every module.

That page policy should also reserve a stable shell-owned settings landing route such as `/settings/` so future settings pages can join a dedicated shell area without each module inventing its own settings entry placement or top-level route family.

### Generated Artifact Shapes

The first manifest contract should stay minimal.

#### Alias Artifact

Suggested shape:

```json
{
  "contractVersion": 1,
  "generatedBy": "tools/gen_web_module_aliases.py",
  "aliases": {
    "web_frontend": "modules/web_frontend/web",
    "render_stream": "modules/render_stream/web"
  }
}
```

This artifact exists only to map build-selected module names onto coarse web import roots.

#### Navigation Artifact

Suggested shape:

```json
{
  "contractVersion": 1,
  "generatedBy": "tools/gen_web_navigation.py",
  "entries": [
    {
      "id": "settings.outputs",
      "label": "Outputs",
      "parentId": "root.settings",
      "order": 20,
      "sourceModule": "web_frontend"
    }
  ]
}
```

Keep navigation entries flat. The shell should build the displayed hierarchy from a validated flat list rather than consume a second nested representation.

The shell should also publish one stable top-level destination map in the same manifest. The current frozen shell roots are Home, Effects, Library, Settings, and Tools. Modules may contribute pages under those roots, but they do not define new top-level shell destinations.

For the current phone policy, Home, Effects, and Library are bottom-navigation destinations. Settings and Tools route through the shell-owned More surface. The generated root metadata should carry that policy so the shell runtime and shell HTML transform do not infer it ad hoc.

At render time, the shell uses that root metadata to emit the phone destination bar and More surface directly in the shell template. Browser runtime code only binds active-state and open-close behavior; it does not invent shell destinations or breakpoint policy after load.

#### Diagnostics Artifact

Suggested shape:

```json
{
  "contractVersion": 1,
  "generatedBy": "tools/gen_web_navigation.py",
  "errors": [
    {
      "code": "missing-navigation-label",
      "message": "Page modules/web_frontend/web/settings/outputs/index.html must declare picoled:nav-label to participate in shell navigation",
      "sourceModule": "web_frontend",
      "pagePath": "modules/web_frontend/web/settings/outputs/index.html",
      "field": "meta[name='picoled:nav-label']"
    }
  ]
}
```

This artifact is for diagnostics and testing. It does not make invalid metadata recoverable at runtime.

### Minimal Generator Inputs

The generator should consume only:

- selected modules from `modules.json`,
- the enabled or disabled state of the `web_frontend` module,
- resolved module paths,
- each selected module's `web/` directory,
- discovered HTML pages under those `web/` directories,
- page-local shell metadata such as `picoled:nav-root`, `picoled:current-page`, `picoled:nav-label`, and `picoled:nav-order`,
- one shell-owned root destination map covering Home, Effects, Library, Settings, and Tools,
- strict validation rules.

It should not consume route definitions, theme tokens, or slot metadata in this first contract.

If `web_frontend` is disabled, generators that exist only to support the browser UI should skip work rather than emitting partial browser artifacts.

### Theme Baselines

Theme baselines should stay shell-owned in this first contract.

If the project later proves that module-scoped theme tokens are needed, they should be added as a separate follow-on contract rather than bundled into the minimal WUI-01 metadata shape.

## Contribution Model

The shell should accept module-owned HTML page entries and page-local shell metadata from modules and compile that into generated manifests.

Typical contribution areas:

- module-owned HTML page entries that opt into shell navigation,
- module-owned JavaScript and CSS assets that those pages import.

The important architectural point is that these are build inputs. They are not runtime-loadable plugins.

## Registry Model In The Browser

The browser shell may still use registries internally, but those registries should be hydrated from build-generated manifests.

Useful registries include:

- navigation registry,
- shell-owned route registry.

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
- keep the metadata contract coarse-grained and easy to audit,
- keep output suitable for embedded static serving,
- preserve framework-free browser code unless the project explicitly changes direction.

### Built-In Vite Capabilities To Prefer

The current architecture does not need a heavy templating or route-generation plugin.

Useful built-in Vite capabilities are:

- `index.html` as the native build entry,
- the `transformIndexHtml` hook for small build-time tag injection or HTML rewriting,
- JSON imports for generated manifest files,
- alias resolution for coarse module entry points,
- `import.meta.glob` if the shell ever needs controlled file discovery inside shell-owned code.

For this project, the most relevant built-in hook is `transformIndexHtml`.

It can help with:

- injecting build metadata tags,
- injecting a bootstrap script tag,
- stamping static shell placeholders,
- resolving per-page shell template metadata,
- applying shell-owned layout transforms to HTML entry files,
- injecting shell-rendered navigation markup into page templates,
- small HTML rewrites that should happen before the bundle is emitted.

It should not be treated as the main navigation composition mechanism. Navigation HTML should still be rendered by shell JavaScript from `navigation.generated.json`.
It should be treated as the shell-entry transformation mechanism. Navigation structure should be rendered into the emitted HTML at build time from validated manifests, while runtime JavaScript handles interactivity and live state.

### Recommendation On Plugins

There does not appear to be an out-of-the-box Vite plugin that cleanly matches this repo's lightweight contract better than Vite's built-in features.

Why:

- route-generation plugins are usually file-system-router oriented, which conflicts with shell-owned route policy,
- HTML templating plugins are usually aimed at variable substitution or page-template expansion, which is broader than this project's needs,
- this project already has explicit build-time metadata generation outside Vite, so a small inline Vite plugin or plain config hook is a better fit than a generic plugin framework.

Recommendation:

- keep metadata generation in repo-owned Python tooling,
- keep HTML entry transforms minimal,
- use Vite's built-in `transformIndexHtml` hook only for small shell-entry transforms,
- use a small repo-owned Vite plugin for shell-template application if static pages need shell chrome expansion,
- keep navigation markup generation in build-time shell transforms rather than in server logic,
- keep runtime code focused on interactivity, activation state, and live-data hydration.

## Static Output Contract

The result of the web build is a static artifact set written to `data/www`.

That build should only run when `web_frontend` is enabled in the selected module set.

That output should contain:

- one or more shell-owned HTML entry files,
- one generated page-input manifest that records the discovered module-owned HTML entry set,
- compiled JavaScript,
- compiled CSS,
- any generated manifest assets required by the shell at startup.

Each emitted HTML page should carry enough shell-owned metadata to identify:

- which shell template was used,
- which navigation root is active,
- which current page id is active,
- which compact-breakpoint dock mode applies,
- whether desktop header mirroring is enabled.

Each emitted HTML page should also already contain the shell-rendered navigation markup for that page context.

When a settings landing page exists, emitted pages may also include a shell-owned settings entry affordance in the shared header chrome that links into the settings route family.

It should not depend on server-generated HTML or server-authored frontend route trees.

If `web_frontend` is disabled, the browser frontend output should be treated as absent by design rather than as a build failure.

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
- No module-owned mutation of shell internals outside the minimal shell-owned integration seam.
- No duplicated ownership between shell manifests and server-issued frontend descriptors.
- No first-pass module contract for routes, slots, or theme mutation.
- No module-owned template registry.

## Recommended Build Outputs

As the frontend grows, prefer explicit generated artifacts such as:

- `web/generated/module-aliases.generated.json`
- `web/generated/navigation.generated.json`
- `web/generated/page-inputs.generated.json`
- transformed HTML entry pages such as `index.html` and future module-owned page outputs

Exact filenames may evolve, but the architectural rule should stay the same: frontend composition metadata is generated before the bundle is built.

## Validation Expectations

Build-time generators should fail fast on:

- missing module web entries,
- malformed contribution metadata,
- conflicting navigation identifiers,
- unknown shell template ids in page HTML,
- missing required page context metadata when strict page templates are enabled,
- references to modules excluded from the current build.

This keeps integration errors in the build, where they are cheap and deterministic, instead of pushing them into browser startup behavior.

## Test Expectations

Minimum useful coverage:

- generated aliases match the build-selected module set,
- generated navigation manifest ordering is deterministic,
- excluded modules do not appear in generated frontend metadata,
- shell template application produces deterministic HTML output,
- static navigation HTML is generated deterministically from the manifest plus page context,
- page metadata for template, nav root, and current page is preserved or stamped correctly,
- Vite build succeeds with generated artifacts present.

## Related Documents

- [app-state-ownership.md](./app-state-ownership.md)
- [cqrs-contract-boundaries.md](./cqrs-contract-boundaries.md)
- [msgbus-transport-bindings.md](./msgbus-transport-bindings.md)
- [../vision-plan/07-web-and-http.md](../vision-plan/07-web-and-http.md)
- [../vision-plan/09-build-system.md](../vision-plan/09-build-system.md)

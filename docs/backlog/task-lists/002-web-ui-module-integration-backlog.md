# PicoLED Web UI Static Generation Backlog

Purpose: implement the current build-time web architecture from `docs/usage/web-ui-module-integration-architecture.md`, where the shell owns templates and page composition, modules contribute only coarse frontend inputs, navigation HTML is rendered at build time, and browser runtime code only enhances the emitted shell.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

The repo now has the contract foundation plus the completed build-time implementation through module-owned page entry discovery and landing-page ownership.

- `tools/gen_web_module_aliases.py` already reads `modules.json` plus `modules/*/module.json` and emits `web/generated/module-aliases.generated.json`.
- `web/package.json` already runs the alias generator in `predev` and `prebuild`.
- `web/vite.config.js` already consumes the generated alias file and resolves `@modules/<name>` imports at build time.
- `tools/gen_web_page_inputs.py` now discovers module-owned HTML page entries, mirrors them into generated Vite inputs, and emits `web/generated/page-inputs.generated.json`.
- `docs/schemas/module.schema.json` now supports shell-facing `web.navigation[]` metadata while selected module `web/` folders act as the coarse build seam.
- The architecture doc now defines shell-owned templates, page metadata tags, build-time static navigation HTML generation, and browser-side enhancement rather than browser-side composition.
- The intended architecture now explicitly treats the entire browser frontend build as gated by the `web_frontend` module, and the current build tooling now enforces that gate for alias generation, navigation manifest generation, diagnostics emission, and Vite entry flows.
- The shell now exposes a build-time template registry, validates page metadata during Vite HTML transforms, and renders static shell navigation HTML into emitted pages before runtime enhancement.
- The browser landing page now lives under `modules/web_frontend/web/index.html`, and normal Vite flows consume generated explicit page inputs rather than relying on a repo-owned `web/index.html` fallback.
- The `/settings/` landing page is now synthesized by shell-owned build tooling and populated from the registered settings routes instead of being sourced from the `web_frontend` module.

This backlog replaces the earlier runtime-registry framing with the current static-generation model.

## Scope

This backlog owns:

- module frontend metadata inputs,
- navigation manifest and diagnostics generation,
- shell-owned template registry and page metadata validation,
- build-time rendering of static navigation HTML,
- Vite integration for shell HTML transforms,
- runtime enhancement of pre-rendered shell pages,
- `web_frontend` module implementation of the core shell-owned frontend pages for device, output, segment, palette, and effect workflows,
- tests and build checks for the static output contract.

This backlog does not own:

- runtime module loading or unload semantics,
- server-side per-request HTML composition or SSR,
- module-owned template registries or shell layout mutation,
- effect or palette business logic outside their frontend integration needs,
- transport/runtime API work that belongs in `998-network-http-web-backlog.md`.

## Implementation Rules

- Treat module frontend integration as a build concern, not a server-discovery concern.
- Treat static navigation HTML as a build output, not a browser-runtime composition step.
- Keep the shell authoritative for template ownership, page composition, route policy, and page-context rules.
- Keep the first module contract deliberately small: selected module `web/` folders contribute frontend source, HTML page entries, and page-local JavaScript/CSS assets, while modules use `web.navigation[]` only for shell-facing navigation metadata.
- Treat `web_frontend` as the browser-frontend build gate. If it is disabled, browser frontend generation and Vite build steps should be skipped intentionally.
- Require each HTML page to declare shell-owned page context such as template id, nav root, and current page.
- Fail the build clearly when module metadata, page metadata, or generated navigation state is invalid.
- Keep runtime bootstrap narrow and limited to behavior binding, active-state refinement, and live device-state hydration.
- Keep ownership aligned with `docs/usage/app-state-ownership.md`: generated manifests and emitted HTML are immutable build outputs, while live runtime data stays in ordinary API/bootstrap queries.

## Phase A - Contracts And Policy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-01 | done | Define the minimal module metadata contract for frontend contributions | none | `module.json` supports the shell-facing frontend declarations needed by the lightweight model: selected module `web/` folders form the coarse build seam and optional navigation items provide `id`, `label`, `parentId`, and `order` |
| WUI-02 | done | Add schema coverage and examples for the minimal frontend metadata contract | WUI-01 | `docs/schemas/module.schema.json`, `docs/schemas/module.template.json`, and module examples validate the small `web.navigation[]` shape while leaving web-folder inclusion to filesystem convention |
| WUI-03 | done | Define deterministic ordering and conflict policy for generated navigation | WUI-01 | The architecture and backlog rules define a deterministic sort order, and duplicate ids, invalid parents, and ordering conflicts abort the build with explicit errors |
| WUI-04 | done | Define generated artifact contracts for aliases, navigation, and diagnostics | WUI-01, WUI-03 | The docs define the minimal generated artifact shapes and the small input set required by Phase B |
| WUI-05 | done | Define the shell template and page-context contract for static pages | WUI-04 | The architecture doc defines shell-owned templates, page metadata tags for `picoled:shell-template`, `picoled:nav-root`, and `picoled:current-page`, and the rule that navigation HTML is rendered at build time |
| WUI-05A | done | Define the `web_frontend` module as the browser frontend build gate | WUI-01 | The docs and implementation plan explicitly state that browser frontend generation runs only when `web_frontend` is enabled, and skips intentionally when it is absent |

## Phase B - Build-Time Generation And HTML Transforms

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-06 | done | Implement `web_frontend` gating for browser frontend generators and Vite flows | WUI-05A | Build tooling checks the selected module set first, skips browser frontend generation and Vite work when `web_frontend` is disabled, and runs the normal browser pipeline only when it is enabled |
| WUI-07 | done | Generate a validated navigation manifest from module metadata | WUI-02, WUI-03, WUI-04, WUI-06 | Build tooling reads the selected modules and emits `web/generated/navigation.generated.json` with a validated flat `entries[]` list that includes `id`, `label`, `parentId`, `order`, and `sourceModule` |
| WUI-08 | done | Generate diagnostics artifacts and fail-fast build errors for invalid inputs | WUI-03, WUI-04, WUI-07 | Build tooling emits `web/generated/navigation-diagnostics.generated.json` with actionable error records and aborts the build on invalid navigation metadata, missing entry files, invalid page metadata, or unknown shell templates |
| WUI-09 | done | Implement a shell-owned template registry for build tooling | WUI-05 | The shell exposes a small registry of stable template ids and layout transforms that build tooling can use to apply page templates without involving module metadata |
| WUI-10 | done | Implement page metadata parsing and validation for HTML entries | WUI-05, WUI-09 | Build tooling reads each HTML entry's `picoled:shell-template`, `picoled:nav-root`, and `picoled:current-page` metadata, validates it against shell policy and generated navigation state, and aborts on invalid declarations |
| WUI-11 | done | Render static navigation HTML into emitted pages at build time | WUI-07, WUI-09, WUI-10 | The build renders shell-owned navigation markup from `web/generated/navigation.generated.json` plus page context and injects it into emitted HTML pages before the final bundle is written |
| WUI-12 | done | Integrate manifest generation and HTML transforms into normal Vite flows | WUI-06, WUI-08, WUI-09, WUI-10, WUI-11 | `dev`, `build`, and related flows refresh artifacts, apply shell templates, and emit deterministic HTML without requiring handwritten per-page post-processing |

## Phase C - Module-Owned Page Entries And Landing-Page Ownership

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-12A | done | Discover module-owned page entries and generate explicit Vite inputs for HTML, JavaScript, and CSS | WUI-10, WUI-11, WUI-12 | Build tooling discovers shell-compatible HTML pages under selected module `web/` folders, validates them, resolves their page-local JavaScript and CSS dependencies through normal Vite bundling, and hands Vite an explicit multi-page input set instead of relying on the repo-owned default `web/index.html` fallback |
| WUI-12B | done | Move landing-page ownership into the `web_frontend` module and remove the repo-owned `web/index.html` assumption | WUI-12A | The landing page lives under `modules/web_frontend/web/`, its module-owned JavaScript and CSS assets bundle and emit correctly in normal dev/build flows, and the build no longer depends on a shell-owned root `web/index.html` placeholder to produce the primary browser entry |

## Phase D - Runtime Enhancement And Shell Policy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-13 | done | Refactor shell bootstrap to read baked page context and enhance pre-rendered shell pages | WUI-11, WUI-12 | Runtime startup reads baked template and page-context metadata instead of inventing shell structure or navigation markup from scratch |
| WUI-14 | done | Bind interactivity and active-state enhancement onto static navigation HTML | WUI-11, WUI-13 | Shell runtime attaches event handlers, active markers, and other shell-owned behaviors to build-generated navigation markup without rebuilding the navigation DOM |
| WUI-15 | done | Keep route mapping shell-owned and driven by shell page policy | WUI-13, WUI-14 | The shell uses one central route or page policy derived from shell-owned page context; modules still do not declare route definitions |
| WUI-16 | done | Keep runtime bootstrap narrow and separate from build-generated shell structure | WUI-13 | Live API/bootstrap payloads remain limited to device/runtime state and do not redefine templates, navigation trees, or page ownership |
| WUI-16A | done | Implement a shell-owned top navigation frame for static pages | WUI-13, WUI-14, WUI-15 | The runtime enhancement layer treats the top navigation as shell-owned chrome, binds only the required shell behaviors onto build-generated markup, and keeps modules out of top-level shell layout decisions |
| WUI-16B | done | Implement shell hamburger menu behavior for constrained layouts | WUI-14, WUI-16A | The shell provides one hamburger menu interaction model for narrow layouts, including open-close state, focus handling, and non-destructive enhancement of the pre-rendered navigation DOM |
| WUI-16C | done | Define and implement responsive shell layout policy for desktop, tablet, and phone breakpoints | WUI-13, WUI-16A, WUI-16B | The shell defines explicit desktop, tablet, and phone breakpoint behavior for navigation, page framing, and content layout, and emitted pages plus runtime enhancement stay consistent across those breakpoint classes |
| WUI-16D | done | Add a shell-owned settings area entry point and page-policy seam | WUI-15, WUI-16A, WUI-16C | The shell exposes a dedicated settings area entry point, navigation placement, a generated `/settings/` landing page, and a page-policy seam for future settings pages without handing route ownership or shell composition control to modules |

## Phase E - Core Frontend Pages And Editing Flows

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-17 | todo | Implement the `web_frontend` module device info page as a shell-owned frontend route | WUI-12B, WUI-13, WUI-15, WUI-16 | The `web_frontend` module exposes a shell-owned device page that hydrates live device identity and status data without redefining shell structure or routing ownership |
| WUI-18 | todo | Implement `web_frontend` module output configuration pages and editing flows | WUI-13, WUI-15, WUI-16 | The `web_frontend` module exposes shell-owned output pages that can list, inspect, create, edit, and persist output configuration through the intended runtime API surfaces |
| WUI-19 | todo | Implement `web_frontend` module segment configuration pages and editing flows | WUI-13, WUI-15, WUI-16, WUI-18 | The `web_frontend` module exposes shell-owned segment pages that can list, inspect, create, edit, reorder, and persist segment configuration while staying aligned with the app-state ownership model |
| WUI-20 | todo | Implement `web_frontend` module palette authoring pages for stop-based palettes via the presets service | WUI-13, WUI-15, WUI-16 | The `web_frontend` module exposes shell-owned palette pages that can browse presets-service palette records and create, edit, save, and delete stop-based palettes using the established palette spelling and contracts -- this should use HTML5 <input type="color" /> inputs for color selection |
| WUI-21 | todo | Implement `web_frontend` module current palette and effect selection flows | WUI-13, WUI-15, WUI-16, WUI-20 | The `web_frontend` module exposes shell-owned controls for viewing and changing the active palette and effect using the intended runtime control surfaces, with live state hydration and clear ownership boundaries |
| WUI-22 | todo | Define `web_frontend` module page entry conventions and document the new core page set | WUI-05, WUI-09, WUI-10, WUI-12A, WUI-12B, WUI-17, WUI-18, WUI-19, WUI-20, WUI-21 | The repo has one documented convention for `web_frontend` module page entries, including HTML file placement, JavaScript and CSS asset ownership, template selection, page metadata tags, shell slots, landing-page ownership, and the initial core page inventory for device, outputs, segments, palettes, and effect/palette selection |

## Phase F - Render Stream Frontend

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-23 | todo | Implement `render_stream` module front-end page that subscribes to the current render stream | WUI-12A, WUI-13, WUI-14, WUI-16C | `render_stream` exposes a module-owned page under its `web/` folder that the shell emits; the page subscribes to the current render stream feed (via the planned runtime API/bootstrap) and renders live frame or stream metadata without redefining shell routing or templates |
| WUI-24 | todo | Integrate `render_stream` front-end page into generated navigation and runtime enhancement | WUI-07, WUI-11, WUI-23 | The navigation manifest includes the `render_stream` page entry, the static nav HTML contains the entry, and the shell runtime binds the subscription lifecycle (start/stop) and active-state markers without moving route ownership to the module |

## Phase G - Validation And Delivery Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-25 | todo | Add deterministic tests for manifests, templates, page metadata, static nav HTML, core page flows, and `web_frontend` gating | WUI-06, WUI-08, WUI-09, WUI-10, WUI-11, WUI-17, WUI-18, WUI-19, WUI-20, WUI-21 | Tests cover stable nav ordering, duplicate rejection, invalid parents, invalid page metadata, template application, deterministic static navigation HTML output, intentional skip behavior when `web_frontend` is disabled, and the initial device/output/segment/palette/effect page workflows |
| WUI-26 | todo | Add build or CI checks for stale generated files and static output contract drift | WUI-12, WUI-25 | Automated checks fail when generated artifacts are stale, required page metadata is missing, emitted HTML no longer carries the required shell-owned page context, or browser frontend output appears in builds that omit `web_frontend` |
| WUI-27 | todo | Verify emitted `data/www` output and update docs after first rollout lands | WUI-11, WUI-12, WUI-22, WUI-24, WUI-26 | The emitted static output is verified to contain the expected HTML pages, manifests, and assets only for builds with `web_frontend` enabled, and the docs are updated to describe the implemented build pipeline rather than the planned one |

## Suggested Execution Order

1. Land the `web_frontend` build gate first so browser frontend tooling does no work for builds that intentionally omit browser UI support.
2. Finish the build-time generation pipeline before changing runtime behavior. The shell should not be refactored until navigation manifests, page metadata validation, and static navigation HTML rendering exist.
3. Land the shell template registry and page metadata validation before trying to emit multiple static pages.
4. Refactor runtime code only after emitted HTML already contains shell-owned navigation markup and baked page context.
5. Land the first `web_frontend` module core pages next so device info, outputs, segments, palettes, and active palette/effect control all use the same page-policy and hydration model.
6. Convert existing modules and remove manual shell wiring after the shell-owned core page set exists, then finish with hardening and output verification.

## Example Module Page Mapping

The following example is theoretical and exists to make the intended page-entry seam concrete.

Example module-owned source layout:

```text
modules/
	web_frontend/
		web/
			index.html
			device/
				index.html
				devicePage.js
				devicePage.css
			outputs/
				index.html
				outputsPage.js
				outputsPage.css
```

Example page entry content model:

- `modules/web_frontend/web/index.html` declares shell metadata for the landing page and imports the landing page's module-owned JavaScript.
- `modules/web_frontend/web/device/index.html` declares shell metadata for the device page and imports `./devicePage.js`.
- `modules/web_frontend/web/device/devicePage.js` imports `./devicePage.css` and binds page-local behavior onto the shell-owned page slot.
- `modules/web_frontend/web/device/devicePage.css` contains page-local styling for that route.

Conceptual source example:

```html
<!doctype html>
<html lang="en">
<head>
	<meta name="picoled:shell-template" content="app-shell" />
	<meta name="picoled:nav-root" content="root.settings" />
	<meta name="picoled:current-page" content="settings.device" />
	<title>Device</title>
</head>
<body>
	<main id="app" data-shell-slot="page"></main>
	<script type="module" src="./devicePage.js"></script>
</body>
</html>
```

```js
import './devicePage.css';

const root = document.querySelector('[data-shell-slot="page"]');

if (root)
{
	root.innerHTML = '<section><h1>Device</h1><p>Theoretical page content.</p></section>';
}
```

Expected build-time interpretation:

- build tooling discovers `modules/web_frontend/web/index.html` and `modules/web_frontend/web/device/index.html` as explicit HTML page inputs,
- the shell HTML transform validates their page metadata and injects shell-owned navigation/chrome,
- Vite follows each page's JavaScript imports,
- Vite bundles referenced CSS into emitted assets,
- output paths preserve page identity while emitted JS/CSS filenames may be content-hashed.

Theoretical emitted output shape:

```text
data/
	www/
		index.html
		device/
			index.html
		outputs/
			index.html
		assets/
			devicePage-A1B2C3.js
			devicePage-D4E5F6.css
			outputsPage-G7H8I9.js
			outputsPage-J1K2L3.css
			shared-M4N5O6.js
```

Conceptual source-to-output mapping:

| Module source | Emitted output |
|---|---|
| `modules/web_frontend/web/index.html` | `data/www/index.html` |
| `modules/web_frontend/web/device/index.html` | `data/www/device/index.html` |
| `modules/web_frontend/web/device/devicePage.js` | `data/www/assets/devicePage-<hash>.js` |
| `modules/web_frontend/web/device/devicePage.css` | `data/www/assets/devicePage-<hash>.css` |
| `modules/web_frontend/web/outputs/index.html` | `data/www/outputs/index.html` |
| `modules/web_frontend/web/outputs/outputsPage.js` | `data/www/assets/outputsPage-<hash>.js` |
| `modules/web_frontend/web/outputs/outputsPage.css` | `data/www/assets/outputsPage-<hash>.css` |

Under this model, the module owns the page entry files and page-local assets inside its `web/` folder, while the shell still owns template selection rules, shell HTML transforms, navigation rendering, and emitted page-context policy.

## Backlog Cross-References

- Architecture source: `docs/usage/web-ui-module-integration-architecture.md`
- Ownership constraints: `docs/usage/app-state-ownership.md`
- HTTP and runtime follow-on work: `docs/backlog/task-lists/998-network-http-web-backlog.md`
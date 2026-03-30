# PicoLED Web UI Static Generation Backlog

Purpose: implement the current build-time web architecture from `docs/usage/web-ui-module-integration-architecture.md`, where the shell owns templates and page composition, modules contribute only coarse frontend inputs, navigation HTML is rendered at build time, and browser runtime code only enhances the emitted shell.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Current Audit Summary

The repo now has the contract and architecture foundation for the static-generation model, but not the implementation.

- `tools/gen_web_module_aliases.py` already reads `modules.json` plus `modules/*/module.json` and emits `web/src/modules/module-aliases.generated.json`.
- `web/package.json` already runs the alias generator in `predev` and `prebuild`.
- `web/vite.config.js` already consumes the generated alias file and resolves `@modules/<name>` imports at build time.
- `docs/schemas/module.schema.json` now supports the minimal `web.entry` plus `web.navigation[]` contract.
- The architecture doc now defines shell-owned templates, page metadata tags, build-time static navigation HTML generation, and browser-side enhancement rather than browser-side composition.
- The intended architecture now also requires the entire browser frontend build to be gated by the `web_frontend` module, but that gate is not yet documented in the implementation plan or enforced in tooling.
- Implementation is still behind the architecture: there is no generated `navigation.generated.json`, no generated diagnostics artifact, no shell template registry consumed by build tooling, no HTML transform that applies templates, no build-time rendering of navigation HTML into emitted pages, and no enforced skip path for builds that omit `web_frontend`.
- `web/index.html` is still a minimal shell entry and `web/src/app.js` still represents a hand-wired shell rather than a build-time rendered static page pipeline.

This backlog replaces the earlier runtime-registry framing with the current static-generation model.

## Scope

This backlog owns:

- module frontend metadata inputs,
- navigation manifest and diagnostics generation,
- shell-owned template registry and page metadata validation,
- build-time rendering of static navigation HTML,
- Vite integration for shell HTML transforms,
- runtime enhancement of pre-rendered shell pages,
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
- Keep the first module contract deliberately small: modules contribute `web.entry` and `web.navigation[]`, not routes, templates, slots, or theme hooks.
- Treat `web_frontend` as the browser-frontend build gate. If it is disabled, browser frontend generation and Vite build steps should be skipped intentionally.
- Require each HTML page to declare shell-owned page context such as template id, nav root, and current page.
- Fail the build clearly when module metadata, page metadata, or generated navigation state is invalid.
- Keep runtime bootstrap narrow and limited to behavior binding, active-state refinement, and live device-state hydration.
- Keep ownership aligned with `docs/usage/app-state-ownership.md`: generated manifests and emitted HTML are immutable build outputs, while live runtime data stays in ordinary API/bootstrap queries.

## Phase A - Contracts And Policy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-01 | done | Define the minimal module metadata contract for frontend contributions | none | `module.json` supports only the shell-facing frontend declarations needed by the lightweight model: a coarse `web.entry` build seam plus optional navigation items with `id`, `label`, `parentId`, and `order` |
| WUI-02 | done | Add schema coverage and examples for the minimal frontend metadata contract | WUI-01 | `docs/schemas/module.schema.json`, `docs/schemas/module.template.json`, and module examples validate the small `web.entry` plus `web.navigation[]` shape and reject malformed metadata |
| WUI-03 | done | Define deterministic ordering and conflict policy for generated navigation | WUI-01 | The architecture and backlog rules define a deterministic sort order, and duplicate ids, invalid parents, and ordering conflicts abort the build with explicit errors |
| WUI-04 | done | Define generated artifact contracts for aliases, navigation, and diagnostics | WUI-01, WUI-03 | The docs define the minimal generated artifact shapes and the small input set required by Phase B |
| WUI-05 | done | Define the shell template and page-context contract for static pages | WUI-04 | The architecture doc defines shell-owned templates, page metadata tags for `picoled:shell-template`, `picoled:nav-root`, and `picoled:current-page`, and the rule that navigation HTML is rendered at build time |
| WUI-05A | todo | Define the `web_frontend` module as the browser frontend build gate | WUI-01 | The docs and implementation plan explicitly state that browser frontend generation runs only when `web_frontend` is enabled, and skips intentionally when it is absent |

## Phase B - Build-Time Generation And HTML Transforms

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-06 | todo | Implement `web_frontend` gating for browser frontend generators and Vite flows | WUI-05A | Build tooling checks the selected module set first, skips browser frontend generation and Vite work when `web_frontend` is disabled, and runs the normal browser pipeline only when it is enabled |
| WUI-07 | todo | Generate a validated navigation manifest from module metadata | WUI-02, WUI-03, WUI-04, WUI-06 | Build tooling reads the selected modules and emits `web/src/modules/navigation.generated.json` with a validated flat `entries[]` list that includes `id`, `label`, `parentId`, `order`, and `sourceModule` |
| WUI-08 | todo | Generate diagnostics artifacts and fail-fast build errors for invalid inputs | WUI-03, WUI-04, WUI-07 | Build tooling emits `web/src/modules/navigation-diagnostics.generated.json` with actionable error records and aborts the build on invalid navigation metadata, missing entry files, invalid page metadata, or unknown shell templates |
| WUI-09 | todo | Implement a shell-owned template registry for build tooling | WUI-05 | The shell exposes a small registry of stable template ids and layout transforms that build tooling can use to apply page templates without involving module metadata |
| WUI-10 | todo | Implement page metadata parsing and validation for HTML entries | WUI-05, WUI-09 | Build tooling reads each HTML entry's `picoled:shell-template`, `picoled:nav-root`, and `picoled:current-page` metadata, validates it against shell policy and generated navigation state, and aborts on invalid declarations |
| WUI-11 | todo | Render static navigation HTML into emitted pages at build time | WUI-07, WUI-09, WUI-10 | The build renders shell-owned navigation markup from `navigation.generated.json` plus page context and injects it into emitted HTML pages before the final bundle is written |
| WUI-12 | todo | Integrate manifest generation and HTML transforms into normal Vite flows | WUI-06, WUI-08, WUI-09, WUI-10, WUI-11 | `dev`, `build`, and related flows refresh artifacts, apply shell templates, and emit deterministic HTML without requiring handwritten per-page post-processing |

## Phase C - Runtime Enhancement And Shell Policy

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-13 | todo | Refactor shell bootstrap to read baked page context and enhance pre-rendered shell pages | WUI-11, WUI-12 | Runtime startup reads baked template and page-context metadata instead of inventing shell structure or navigation markup from scratch |
| WUI-14 | todo | Bind interactivity and active-state enhancement onto static navigation HTML | WUI-11, WUI-13 | Shell runtime attaches event handlers, active markers, and other shell-owned behaviors to build-generated navigation markup without rebuilding the navigation DOM |
| WUI-15 | todo | Keep route mapping shell-owned and driven by shell page policy | WUI-13, WUI-14 | The shell uses one central route or page policy derived from shell-owned page context; modules still do not declare route definitions |
| WUI-16 | todo | Keep runtime bootstrap narrow and separate from build-generated shell structure | WUI-13 | Live API/bootstrap payloads remain limited to device/runtime state and do not redefine templates, navigation trees, or page ownership |

## Phase D - Rollout And Migration

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-17 | todo | Convert existing web-capable modules to declarative frontend metadata | WUI-02, WUI-07, WUI-12 | Current modules with web code, starting with `composite` and `render_stream`, publish nav items and a coarse web entry through metadata instead of relying on shell-local knowledge |
| WUI-18 | todo | Define shell-owned page entry conventions and document them | WUI-05, WUI-09, WUI-10 | The repo has one documented convention for shell HTML entry pages, template selection, page metadata tags, shell slots, and page-local expectations |
| WUI-19 | todo | Remove obsolete runtime nav construction and manual shell wiring | WUI-11, WUI-13, WUI-14, WUI-17 | Manual shell code that builds navigation structure or hard-wires module integration is deleted once build-time rendering and runtime enhancement cover the same behavior |

## Phase E - Validation And Delivery Hardening

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-20 | todo | Add deterministic tests for manifests, templates, page metadata, static nav HTML, and `web_frontend` gating | WUI-06, WUI-08, WUI-09, WUI-10, WUI-11 | Tests cover stable nav ordering, duplicate rejection, invalid parents, invalid page metadata, template application, deterministic static navigation HTML output, and intentional skip behavior when `web_frontend` is disabled |
| WUI-21 | todo | Add build or CI checks for stale generated files and static output contract drift | WUI-12, WUI-20 | Automated checks fail when generated artifacts are stale, required page metadata is missing, emitted HTML no longer carries the required shell-owned page context, or browser frontend output appears in builds that omit `web_frontend` |
| WUI-22 | todo | Verify emitted `data/www` output and update docs after first rollout lands | WUI-11, WUI-12, WUI-19, WUI-21 | The emitted static output is verified to contain the expected HTML pages, manifests, and assets only for builds with `web_frontend` enabled, and the docs are updated to describe the implemented build pipeline rather than the planned one |

## Suggested Execution Order

1. Land the `web_frontend` build gate first so browser frontend tooling does no work for builds that intentionally omit browser UI support.
2. Finish the build-time generation pipeline before changing runtime behavior. The shell should not be refactored until navigation manifests, page metadata validation, and static navigation HTML rendering exist.
3. Land the shell template registry and page metadata validation before trying to emit multiple static pages.
4. Refactor runtime code only after emitted HTML already contains shell-owned navigation markup and baked page context.
5. Convert existing modules and remove manual shell wiring last, once the static generation path is proven by tests.

## Backlog Cross-References

- Architecture source: `docs/usage/web-ui-module-integration-architecture.md`
- Ownership constraints: `docs/usage/app-state-ownership.md`
- HTTP and runtime follow-on work: `docs/backlog/task-lists/998-network-http-web-backlog.md`
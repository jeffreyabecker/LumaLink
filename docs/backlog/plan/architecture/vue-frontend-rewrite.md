# PicoLED Vue Frontend Rewrite — Architecture & Specification

## Status

Draft — April 2026

## Scope

This is a **full from-scratch rewrite** of the PicoLED browser frontend.

Every existing frontend source file, build plugin, HTML template, web component, shell script, page script, generated-page pipeline artifact, and posthtml transformation will be **deleted** before new work begins. The new frontend is built from whole cloth using Vue 3 and a redesigned build pipeline. Nothing from the old frontend is carried forward by copy, adaptation, or incremental migration.

The backend firmware, REST API, OpenAPI spec, msgpack WebSocket protocol, and all state ownership contracts are **unchanged**. This rewrite owns the browser layer exclusively.

---

## Problem Statement

The current vanilla JavaScript + Web Components frontend is fundamentally broken and unmaintainable:

- **Fragile manual DOM wiring.** Every page re-implements the same `store.subscribe()` → `setState()` → imperative render loop. There are no framework-level reactivity guarantees; missed state transitions silently produce stale UI.
- **No component model with teeth.** Light-DOM custom elements provide naming and lifecycle hooks but lack reactive props, scoped slots, conditional rendering, list diffing, or any mechanism to guarantee render consistency.
- **Duplicated plumbing.** Each settings page (outputs, segments, palettes, scenes) hand-rolls identical load → store → render → event patterns with slight domain variations. Bugs fixed in one page recur in another.
- **Brittle template cloning.** `<template>` + `cloneNode` + manual `querySelector` binding produces hard-to-debug rendering failures when state transitions are rapid, partial, or when DOM nodes are unexpectedly absent.
- **Heavyweight build-time HTML injection.** The posthtml-based shell injection pipeline (`shellHtml.ts`, `app-shell.html`) generates the entire shell chrome at build time as server-rendered-style HTML, then the browser-side JavaScript binds behavior onto 50+ data-attribute targets. This split makes the shell difficult to reason about, impossible to hot-reload, and tightly coupled to exact HTML structures.
- **No devtools story.** There is no component inspector, state debugger, or working hot-module-replacement.
- **Shallow test coverage.** The vanilla approach makes isolated component testing impractical without a full DOM environment.
- **No type safety in templates.** Imperative DOM manipulation is entirely runtime-checked; template binding errors surface only at run time.

The rewrite replaces the entire frontend with **Vue 3** (Composition API + `<script setup>` SFCs) and replaces the build-time HTML injection pipeline with Vue's runtime component rendering.

---

## Goals

1. **Correct, maintainable UI.** Vue's reactivity system eliminates manual subscribe-render-bind loops. Template compilation catches binding errors at build time.
2. **Preserve embedded constraints.** Total frontend payload (gzipped) stays under ~200 KB per page. Vue 3's tree-shaking and the existing Vite bundler make this achievable.
3. **Preserve backend contracts.** The REST API, OpenAPI spec, msgpack WebSocket stream, and all backend state ownership rules defined in `app-state-ownership.md` and `web-ux-backend-contracts.md` are unchanged.
4. **Preserve multi-page architecture.** PicoLED serves static HTML pages from LittleFS. Each page is a separate Vite entry point that mounts its own Vue app. There is no client-side router.
5. **Redesign the build pipeline.** Replace the posthtml shell-injection system and the multi-stage HTML transformation pipeline with straightforward Vite + Vue SFC compilation. Keep metadata generation (navigation, page inputs, module aliases, OpenAPI client) as pre-build steps.
6. **Preserve module contribution model.** Modules still own page source under `modules/<name>/web/`. Page discovery, alias generation, and navigation manifest generation still run as pre-build steps.
7. **Improve developer experience.** Vue devtools, SFC hot-module-replacement, component-level Vitest tests, and `vue-tsc` for type checking.

## Non-Goals

- Client-side routing (`vue-router`). Each page is a separate static HTML entry.
- Server-side rendering. The device serves static files only.
- Pinia or Vuex for cross-page global state. Each page mounts its own Vue app; page state does not survive navigation.
- TypeScript strict mode (initially). Enable incrementally; start with `strict: false` and tighten over time.
- Changing the backend REST API surface, msgbus contracts, or firmware state ownership.
- Preserving any existing frontend source file, component, or build artifact.

---

## What Gets Deleted

Everything under these paths is deleted before new work starts:

| Path | What it contains today |
|---|---|
| `web/src/shell/` | Shell app bootstrap, state machine, view renderer, chrome fetcher, actions, all shell custom elements (`compactDock.ts`, `globalLightControls.ts`, `navigationController.ts`, `notifications.ts`) |
| `web/src/store.ts` | Generic `createStore()` subscription primitive |
| `web/src/styles.css` | Global shell styling (dark theme, responsive layout, status pills, control strip) |
| `web/src/components/` | Empty directory (never populated) |
| `web/src/management/` | Empty directory |
| `web/build/shellHtml.ts` | Posthtml-based shell HTML injection plugin |
| `web/build/pageInputs.ts` | Page discovery, dev server plugin, asset rewriting plugin |
| `web/build/shell/roots.ts` | Shell root definitions and phone placement helpers |
| `web/include/app-shell.html` | Master shell HTML template (200+ lines of chrome markup) |
| `web/build-generated/pages/` | Intermediate HTML pages produced by gen_web_page_inputs.py |
| `web/build-generated/shell-pages/` | Build-time generated settings overview page |
| `modules/web_frontend/web/**/*.ts` | All page scripts, component classes, and page CSS for home, outputs, palettes, scenes, segments |
| `modules/web_frontend/web/**/*.css` | All page-specific stylesheets |
| `modules/web_frontend/web/**/*.html` | All page HTML entries (will be recreated with new structure) |
| `modules/render_stream/web/**/*.ts` | Render stream page, client, and composables |
| `modules/render_stream/web/**/*.html` | Render stream HTML entry |
| `web/test/` | All existing tests (store, page inputs, page logic, UI convention tests) |
| `web/postcss.config.cjs` | PostCSS autoprefixer config |
| `data/www/` | All built output (rebuilt from scratch) |

### What Gets Kept (Unchanged)

| Path | Why |
|---|---|
| `web/src/api/generated-client.ts` | Generated OpenAPI client — regenerated by existing tooling, framework-agnostic |
| `web/src/api/index.ts` | API barrel export |
| `tools/gen_web_http_api.py` | OpenAPI client generator |
| `tools/gen_web_module_aliases.py` | Module alias metadata generator |
| `tools/gen_web_navigation.py` | Navigation manifest generator |
| `tools/gen_web_page_inputs.py` | Page input discovery (may need minor adaptation for new HTML entry format) |
| `tools/run_web_vite.py` | Vite orchestrator (may need minor adaptation) |
| `tools/build_web_ui.py` | PlatformIO pre-build hook |
| `web/build-generated/http-openapi.json` | Fetched OpenAPI spec |
| `web/build-generated/module-aliases.generated.json` | Generated aliases |
| `web/build-generated/navigation.generated.json` | Generated navigation manifest |
| `web/build-generated/page-inputs.generated.json` | Generated page metadata |

### What Gets Rewritten

| Path | Change |
|---|---|
| `web/vite.config.ts` | Replace posthtml/shell-html plugins with `@vitejs/plugin-vue`. Keep alias resolution and page input map generation |
| `web/package.json` | Replace dependencies: drop posthtml, add Vue. Replace scripts for new build |
| `web/tsconfig.json` | Add Vue SFC support, update paths |

---

## Existing Frontend Functional Requirements

This section catalogs every functional behavior the current frontend implements. The Vue rewrite must reproduce all of these.

### R1. Shell Chrome

The shell chrome is the persistent application frame visible on every page.

#### R1.1 Header

- Page title displayed in header, derived from page metadata.
- Settings link navigates to `/settings/`.
- Hamburger menu toggle opens/closes navigation frame on tablet and phone.
- Compact summary text shows condensed status on phone breakpoint (hidden on desktop).

#### R1.2 Control Strip (Desktop / Tablet)

- **Connection status pill:** Shows "Connected" or "Connecting" with tone coloring (`success` / `loading`).
- **Runtime health pill:** Shows "Runtime ready", "Runtime degraded", "Runtime fault", or "Syncing runtime" with tone coloring (`success` / `warning` / `danger` / `loading`).
- **Control authority pill:** Shows "Local control active" or override/conflict summary with tone coloring.
- **Power toggle button:** Sends `PUT /api/system/global-light/power` with `{ state: 'on' }` or `{ state: 'off' }`. Reflects current power state visually. Disabled when power state is unknown.
- **Brightness slider:** Range input 0–255. Sends `PUT /api/system/global-light/brightness` on release (commit). Shows live percentage during drag (preview). Disabled when power is off or unknown.
- **Brightness percentage display:** Shows `Math.round(brightness / max * 100)%`.
- **Notifications area:** Toast-style list of recent notifications (success/warning/error). Max 4 retained (FIFO eviction). Hidden when empty. Uses `aria-live="polite"`.

#### R1.3 Navigation Rail (Desktop)

- Left sidebar navigation.
- Section header shows the root label ("Home", "Settings", "Tools").
- Navigation links list all pages under the current root, ordered by `navOrder`.
- Current page link has `is-current` class and `aria-current="page"`.
- Pending navigation link (during load) has `is-pending` class.
- Navigation entries loaded from build-time `navigation.generated.json`.

#### R1.4 Compact Dock (Phone / Tablet)

Bottom dock bar with four action buttons:

- **Power toggle:** Same behavior as control strip power toggle.
- **Brightness button:** Opens brightness panel in the "more surface" modal. Shows current brightness percentage.
- **Status button:** Opens status panel. Shows condensed status. Alert indicator visible when status level is warning or critical.
- **Menu button:** Opens navigation panel in the "more surface" modal.

"More surface" modal:

- Backdrop for dismissal (click/tap).
- Close button in panel header.
- Brightness panel: slider + percentage + power state echo.
- Status panel: connection, runtime, authority pills + summary text + notifications mirror.
- Menu panel: navigation links matching the current root.
- Only one panel open at a time.
- Escape key dismisses open panel.

#### R1.5 Responsive Breakpoints

| Breakpoint | Condition | Layout |
|---|---|---|
| `phone` | viewport ≤ 720px | Compact dock visible. Nav rail hidden. Control strip hidden. Status density `compact`. |
| `tablet` | 721–1024px | Compact dock visible. Nav rail hidden. Control strip visible. Status density `full`. |
| `desktop` | > 1024px | Nav rail visible. Compact dock hidden. Control strip visible. Status density `full`. |

Responsive state is tracked by `matchMedia` listeners. Breakpoint changes auto-close open navigation frames.

#### R1.6 Shell State Machine

Shell state fields:

| Field | Type | Purpose |
|---|---|---|
| `connectionLabel` | string | Connection pill text |
| `connectionTone` | `success \| warning \| danger \| loading` | Connection pill color |
| `runtimeLabel` | string | Runtime pill text |
| `runtimeTone` | tone | Runtime pill color |
| `runtimeLifecycleState` | string | Raw lifecycle enum from API |
| `power` | `on \| off \| unknown` | Global power state |
| `brightness` | number (0–255) | Global brightness value |
| `brightnessMin` / `brightnessMax` | number | Brightness range bounds |
| `brightnessEnabled` | boolean | Whether brightness control is interactive |
| `statusLevel` | `loading \| healthy \| warning \| critical` | Computed aggregate status |
| `statusSummary` | string | Human-readable status description |
| `overrideVisible` | boolean | Whether override banner is shown |
| `overrideTone` | tone | Override banner color |
| `overrideSummary` | string | Override explanation |
| `frameMode` | `closed \| nav \| brightness \| status` | Which modal/panel is open |
| `breakpoint` | `desktop \| tablet \| phone` | Current viewport size class |
| `shellArea` | `primary \| settings \| unknown` | Derived from current page ID prefix |
| `phoneNavPlacement` | `bottom \| more \| none` | Where phone nav link lands |
| `statusDensity` | `full \| compact` | Status pill verbosity |
| `notifications` | `ShellNotification[]` | Toast queue |
| `freshnessLevel` | `fresh \| stale` | Whether last chrome fetch succeeded |
| `freshnessSummary` | string | Staleness explanation |
| `navPendingPageId` | `string \| null` | Page being navigated to (for loading indicator) |

#### R1.7 Chrome Data Lifecycle

- **Hydration:** On shell init, fetch `GET /api/system/runtime` and `GET /api/system/global-light` in parallel. Populate shell state from responses.
- **Caching:** Global light snapshot cached in `sessionStorage` with 30s TTL. Cache key: `picoled:shell:global-light:v1`. Cached value used as fallback when live fetch fails.
- **Polling:** Auto-refresh every 15 seconds (configurable). If no response within 30 seconds, mark freshness as `stale` with warning notification.
- **Post-mutation refresh:** After power toggle or brightness commit, immediately re-fetch chrome state.
- **Status resolution:** `critical` if any pill is `danger`. `warning` if any pill is `warning`. `loading` if any pill is `loading`. Otherwise `healthy`.
- **Diagnostics:** Combine runtime degraded reasons with global light fetch failures into override summary.
- **Notification lifecycle:** Max 4 notifications. New notifications push to front, oldest evicted. Examples: "Global power set on.", "Brightness set to 50%.", "Global power update failed.", "Shell state may be stale."

#### R1.8 Navigation Behavior

- Page navigation is full-page (no client-side routing).
- Navigation links are standard `<a>` tags.
- On click: set `navPendingPageId` in state (triggers pending visual), close any open frame, browser navigates.
- Each page reads `<meta name="picoled:current-page">` to determine active nav entry.
- Shell area (`primary` / `settings`) derived from page ID prefix.
- Phone nav placement determined by root definition (`bottom` for Home, `more` for Settings/Tools).

### R2. Home Page

- URL: `/` (root)
- Hero section: title "Overview", descriptive text, three primary action links (Scenes, Palettes, Segments).
- Launch card grid: four cards linking to Scenes, Palettes, Segments, Outputs. Each card has title and description.
- Direction section: checklist of design philosophy points.
- Quick links: Settings index, Render Stream tool.
- Module script import for page-specific styling.

### R3. Settings Overview Page

- URL: `/settings/`
- Shell-generated landing page linking to all settings sub-pages.
- Owned by the shell build (not a module page).

### R4. Outputs Settings Page

- URL: `/settings/outputs/`
- Primary/detail layout.

#### R4.1 Outputs — Data Loading

- Parallel fetch: `getRenderingOutputs()`, `getRenderingOutputCapabilities()`, `getSystemHardware()`.
- Items: `OutputDefinition[]` — each with `key`, `title`, `type`, `length`, plus type-specific fields.
- Capabilities: `OutputCapability[]` — each defines a type key, label, description, and dynamic field schema.
- Hardware: resource availability snapshot.
- Status: `loading` → `ready` / `error`.

#### R4.2 Outputs — List (Primary Region)

- Card per output showing: title, type + length (e.g., "WS2812 · 300 px"), summary line, availability chip.
- Availability classification: "Supported" / "Limited" / "Ready" / "Unknown" — derived from capability + hardware at render time.
- Selected card highlighted.
- "Add Output" button at collection level.
- Click card → select for editing.

#### R4.3 Outputs — Editor (Detail Region)

- Title text input.
- Key field (readonly in edit mode, editable in create mode).
- Type dropdown populated from capabilities list.
- Length number input.
- **Dynamic schema fields:** When type changes, the editor regenerates form fields from the selected capability's JSON Schema field definitions. Field types: text, number, select, checkbox, textarea. Fields rendered via schema projection.
- State badge: "New draft" / "Saved".
- Availability chip reflecting current selection.
- Actions: Save, Reset, Delete (delete only in edit mode).
- Validation: required fields filled, length > 0.
- Type change resets dynamic fields to capability defaults.

#### R4.4 Outputs — Mutations

- Save: `addRenderingOutput({ output: payload })`. Reload list after success.
- Delete: `removeRenderingOutput({ outputKey })`. Reload list, clear selection.
- Reset: revert draft to baseline (last-saved state).

### R5. Segments Settings Page

- URL: `/settings/segments/`
- Primary/detail layout.

#### R5.1 Segments — Data Loading

- Parallel fetch: `getRenderingSegmentsOverview()`, `getRenderingOutputs()`.
- Segments: overview items with `segmentKey`, `title`, output bindings, pixel range, active state, enabled flag, render mode.
- Outputs: available output definitions for run binding.

#### R5.2 Segments — List (Primary Region)

- Card per segment showing: title, key, output binding summary, pixel coverage, active state.
- Active summary: "Active · effect" or "Library only".
- Selected card highlighted.
- "Add Segment" button.
- Click card → select for editing.

#### R5.3 Segments — Editor (Detail Region)

- Title and key inputs.
- **Runs editor:** List of output runs. Each run has: output select dropdown (from available outputs), pixel start number input, pixel length number input. Add run / remove run buttons.
- Active checkbox (creates/removes segment active state).
- Enabled checkbox (only when active; toggles `setRenderingSegmentEnabled`).
- Render mode select: `off` / `effect` / `external`.
- Palette source text input (stops string format: `"index,HEX|index,HEX|..."`).
- Effect ID text input.
- Summary: "X run(s) · Y px" or "No output runs yet".
- Actions: Save, Reset, Delete.
- Validation: key + title required, at least one valid run.

#### R5.4 Segments — Mutations

- Save definition: `addRenderingSegmentDefinition({ segment })`. If active, also `upsertRenderingSegmentState()`.
- Delete: `removeRenderingSegmentDefinition({ segmentKey })`.
- Toggle enabled: `setRenderingSegmentEnabled({ segmentKey, enabled })`.
- Set render mode: `setRenderingSegmentRenderMode({ segmentKey, renderMode })`.
- Set palette: `setRenderingSegmentPalette({ segmentKey, paletteSource, paletteParameters })`.
- Replace effects: `replaceRenderingSegmentEffectStages({ segmentKey, effectStages })`.
- Reload list after every mutation.

### R6. Palettes Settings Page

- URL: `/settings/palettes/`
- Primary/detail layout with **tabbed primary region**.

#### R6.1 Palettes — Data Loading

- Fetch: `getPaletteCatalog()` for built-in animated palettes, `listAppliedPaletteRecords(prefix)` for saved stopped palettes, curation data.
- Saved palettes: `{ id, displayName, stops }` where stops is `"index,HEX|index,HEX|..."` format.
- Built-in palettes: catalog entries with parameters, labels, preview data.
- Curation: list of curated palette IDs.

#### R6.2 Palettes — List (Primary Region, Tabbed)

Two tabs: **Saved** and **Animated** (built-in).

Saved tab:
- Card per palette: kind chip "Saved", curated badge (if curated), title, key, stop count, CSS gradient preview.
- Click → select for editing in detail.

Animated tab:
- Card per built-in palette: kind chip "Animated", curated badge, title, key, parameter count, preview gradient.
- Click → select for readonly detail view.

"Add Palette" button (creates new saved palette).

#### R6.3 Palettes — Editor (Detail Region, Saved)

- Display name text input.
- Available checkbox (toggle curation inclusion).
- **Stop list editor:** Each stop has: index number input (0–255), color picker + hex text input. Add stop / remove stop buttons.
- Live CSS gradient preview regenerated on stop changes.
- Auto-sort stops by index.
- Actions: Save, Duplicate, Delete.
- Validation: display name required, at least one stop, valid indices (0–255), valid 6-digit hex colors.

#### R6.4 Palettes — Readonly Viewer (Detail Region, Built-in)

- Name, key, preview gradient, summary.
- Available checkbox (toggle curation).
- Parameter list with types (readonly display).
- Duplicate button: creates a new saved palette seeded from the built-in.

#### R6.5 Palettes — Mutations

- Save: `applyPaletteRecord(key, record)`. Reload list.
- Delete: `removeAppliedPaletteRecord(key)`. Reload list.
- Auto-generate ID from display name via slug. Auto-suffix on conflict (`palette-2`, `palette-3`).
- Curation toggle updates curation record.

### R7. Scenes Settings Page

- URL: `/settings/scenes/`
- Primary/detail layout.

#### R7.1 Scenes — Data Loading

- Fetch: `getEffectCatalog()`, `getPaletteCatalog()`, `listAppliedSceneRecords(prefix)`.
- Effects catalog: available effect definitions with parameter schemas.
- Palette catalog: for palette parameter choices.
- Scenes: stored scene records with spec version, abstract parameters, stages.
- Legacy support: also loads from `composite_effects/` preset prefix.

#### R7.2 Scenes — Data Model

Scene spec format:

```json
{
  "version": 1,
  "displayName": "...",
  "description": "...",
  "tags": ["..."],
  "abstractParameters": [
    {
      "key": "speed",
      "type": "Slider",
      "label": "Speed",
      "min": 0, "max": 255, "default": 128
    }
  ],
  "stages": [
    {
      "effectId": "fire",
      "parameters": {
        "speed": { "source": "abstract", "key": "speed" },
        "intensity": { "source": "literal", "value": 200 }
      }
    }
  ]
}
```

Parameter types: `Slider` (min/max/default), `Toggle` (boolean), `Lookup` (keyed reference), `Select` (choices list).
Parameter sources: `literal` (fixed value), `abstract` (bound to scene-level parameter).

#### R7.3 Scenes — List (Primary Region)

- Card per scene: title, description, tag chips, stage count.
- Curated badge if in curation list.
- Click → select for editing.
- "Add Scene" button.

#### R7.4 Scenes — Editor (Detail Region)

- Display name text input.
- Description textarea.
- Tags editor (comma-separated input → canonical set).
- **Abstract parameters editor:** Add/remove parameters. Each parameter: key, label, type select, type-specific constraint fields (min/max/default for Slider, choices for Select, etc.).
- **Stages editor:** Add/remove stages. Each stage: effect select dropdown (from effect catalog), parameter bindings (map each effect parameter to literal value or abstract parameter reference).
- Validation diagnostics with resolution notes.
- Actions: Save, Duplicate, Delete.
- ID generation from display name slug with auto-suffix on conflict.
- Curation toggle.

#### R7.5 Scenes — Mutations

- Save: `applySceneRecord(key, record)`. Reload list.
- Delete: `removeAppliedSceneRecord(key)`. Reload list.

### R8. Render Stream Tool

- URL: `/tools/render-stream/`

#### R8.1 Render Stream — WebSocket Client

- Connects to `ws://<host>/api/ws/render-state`.
- Parses msgpack binary frames.
- Frame format: `{ type: 'render.snapshot', sequence: number, segments: [{ segmentKey, nextEligibleFrameIndex, pixels: Uint8Array (RGB bytes) }] }`.
- Auto-reconnect with 1-second delay on disconnect.
- Callbacks: onOpen, onClose, onError, onSnapshot.

#### R8.2 Render Stream — UI

- Connection state display (connected/disconnected).
- Frame sequence number.
- Segment count.
- Segment list: each item shows segment key, "next frame index", and pixel byte count.
- List items rendered from template per segment.
- Client disconnects on page unload (`beforeunload`).

### R9. Styling Requirements

#### R9.1 Dark Theme Tokens

All CSS custom properties must be preserved:

| Token | Value | Purpose |
|---|---|---|
| `--bg` | `#111113` | Page background |
| `--paper` | `rgba(255 255 255 / 0.06)` | Card/surface fill |
| `--paper-strong` | `rgba(255 255 255 / 0.10)` | Elevated surface fill |
| `--ink` | `#e8e6e3` | Primary text |
| `--muted` | `rgba(255 255 255 / 0.5)` | Secondary text |
| `--accent` | `#6ec1e4` | Primary accent (links, active states) |
| `--warm` | `#f5a623` | Warning accent |
| `--danger` | `#e74c3c` | Error/danger accent |
| `--success` | `#2ecc71` | Success accent |
| `--line` | `rgba(255 255 255 / 0.08)` | Border/divider |
| `--shadow` | `12px` | Shadow blur radius |
| `--radius` | `24px` | Border radius |
| `--shell-gap` | `20px` | Shell layout gap |
| `--shell-pad` | `24px` | Shell layout padding |

#### R9.2 Layout

- Max-width 1440px, centered.
- Grid-based layout with 18px gap.
- Backdrop filter blur on surfaces.
- Responsive padding and gap scaling.

#### R9.3 Tone-Driven Styling

Status pills and indicators use `data-tone` or equivalent prop to drive color:

- `success`: green background, dark text
- `warning`: warm/gold background, dark text
- `danger`: red background, white text
- `loading`: muted/gray background

### R10. Build Pipeline Requirements

#### R10.1 Pre-Build Metadata Generation

These steps run before Vite, in order:

1. **Fetch OpenAPI spec** from running device or local override → `http-openapi.json`.
2. **Generate HTTP API client** from spec → `generated-client.ts`.
3. **Generate module aliases** from `modules.json` + `module.json` → `module-aliases.generated.json`.
4. **Generate page inputs** by discovering `index.html` in module web directories, parsing `<meta>` tags → `page-inputs.generated.json`. Copies pages to `build-generated/pages/`.
5. **Generate navigation manifest** by validating page inputs against shell roots → `navigation.generated.json`.

#### R10.2 Page Metadata Contract

Each page `index.html` declares identity via `<meta>` tags:

```html
<meta name="picoled:shell-template" content="app-shell" />
<meta name="picoled:nav-root" content="root.settings" />
<meta name="picoled:current-page" content="settings.outputs" />
<meta name="picoled:nav-label" content="Outputs" />
<meta name="picoled:nav-order" content="20" />
```

Rules:
- No duplicate `currentPage` IDs across all pages.
- No duplicate `navOrder` within the same `navRoot`.
- Landing page (`index.html` at root) must come from `web_frontend`.

#### R10.3 Navigation Roots

| ID | Label | Order | Shell Area | Phone Nav |
|---|---|---|---|---|
| `root.home` | Home | 10 | `primary` | `bottom` |
| `root.settings` | Settings | 20 | `settings` | `more` |
| `root.tools` | Tools | 30 | `primary` | `more` |

#### R10.4 Module Alias Contract

Modules contributing web content get a Vite alias: `@modules/<name>` → `modules/<name>/web/`. The shell gets `@shell` → `web/src/shell/` and `@src` → `web/src/`.

#### R10.5 Build Output

Vite emits static assets to `data/www/`. Post-build syncs to `.app_runtime_data/www/` for native app runtime.

### R11. Accessibility Requirements

- Power toggle: `aria-label` reflecting current state ("Turn on" / "Turn off").
- Brightness slider: proper `<label>` association with `<input type="range">`.
- Navigation: `aria-current="page"` on active link.
- Navigation panel: `aria-expanded` on toggle buttons.
- Notifications: `aria-live="polite"` region.
- Screen-reader-only utility class for icon-only buttons on phone.
- Keyboard: Escape dismisses open navigation/dock panels.
- Status group: Meaningful `aria-label` on status section.

---

## Technology Choices

| Concern | Choice | Rationale |
|---|---|---|
| Framework | Vue 3.5+ | Small runtime (~16 KB gzipped), excellent tree-shaking, Composition API for logic reuse, first-class Vite support |
| Component style | `<script setup>` SFCs | Least boilerplate, compiler optimizations, single-file colocation of template + logic + styles |
| State (per-page) | `ref()` / `reactive()` composables | Vue's built-in reactivity replaces `createStore()`. No external state library needed for page-scoped state |
| State (shell) | Composables with `ref()` | Shell state (connection, brightness, notifications) shared via composable imports within the shell app instance |
| Styling | Scoped `<style scoped>` + shared CSS custom properties | Scoped styles replace the light-DOM styling concern. CSS custom properties preserve the existing dark theme tokens |
| API client | Generated OpenAPI client (existing) | Keep `web/src/api/generated-client.ts` and its generation pipeline unchanged |
| Real-time | Existing msgpack WebSocket client | Keep `renderStreamClient.ts` pattern; wrap in a Vue composable |
| Testing | Vitest + @vue/test-utils | Native Vite test runner, component mounting, snapshot testing |
| Linting | eslint + eslint-plugin-vue | Enforces Vue best practices and catches template errors at lint time |
| Build | Vite (existing) with `@vitejs/plugin-vue` | Drop posthtml shell injection; Vue SFC compilation replaces it |

---

## Architecture Overview

### Multi-Page App Model

PicoLED's frontend is a **multi-page application (MPA)**. Each URL is a separate HTML document served as a static file from LittleFS. There is no client-side router. Page transitions are full browser navigations.

Each page document:

1. Mounts a **Vue app instance** that renders the shell chrome (header, navigation, control strip / compact dock, notifications).
2. Renders a **page-specific component** in the content slot of the shell layout.
3. Loads only the JavaScript and CSS needed for that page (tree-shaken by Vite).

The shell is a Vue component, not a build-time HTML injection. This eliminates the posthtml pipeline and the 50+ `data-shell-*` attribute bindings that the old system required.

### App Mounting Strategy

One Vue app per page. The shell `App.vue` is the root component. The page-specific component is passed as a prop and rendered via `<component :is>`:

```
index.html → entry.ts → createApp(App, { page: HomePage }) → mount('#app')
```

Shell composables (global light, breakpoint, notifications, shell state) use **module-scope reactive refs**. Because each page mounts a fresh app, these refs re-initialize on every page load — which is the correct behavior for a multi-page app served from an embedded device.

```
┌─────────────────────────────────────────────────────────┐
│                    Device (Pico 2W)                      │
│  ┌──────────┐  ┌────────────┐  ┌────────────────────┐  │
│  │ LittleFS │  │  REST API  │  │  WebSocket (msgpack)│  │
│  │ data/www/ │  │  /api/*    │  │  /ws/render-stream  │  │
│  └──────────┘  └────────────┘  └────────────────────┘  │
└─────────────────────────────────────────────────────────┘
         │                │                  │
         │ static files   │ JSON             │ binary frames
         ▼                ▼                  ▼
┌─────────────────────────────────────────────────────────┐
│                    Browser Runtime                       │
│                                                         │
│  ┌─────────────────────────────────────────────────┐    │
│  │          Vue App (per page, from entry.ts)       │    │
│  │                                                  │    │
│  │  ┌──────────────────────────────────────────┐   │    │
│  │  │         App.vue (Shell Layout)           │   │    │
│  │  │  ┌────────────┐  ┌─────────────────────┐│   │    │
│  │  │  │ AppHeader  │  │    ControlStrip     ││   │    │
│  │  │  └────────────┘  └─────────────────────┘│   │    │
│  │  │  ┌────────────┐  ┌─────────────────────┐│   │    │
│  │  │  │  NavRail   │  │  <component :is>    ││   │    │
│  │  │  │ (desktop)  │  │  (page component)   ││   │    │
│  │  │  └────────────┘  └─────────────────────┘│   │    │
│  │  │  ┌──────────────────────────────────────┐│   │    │
│  │  │  │        MobileDock (phone/tablet)     ││   │    │
│  │  │  └──────────────────────────────────────┘│   │    │
│  │  └──────────────────────────────────────────┘   │    │
│  └─────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────┘
```

---

## Directory Structure

```
web/
├── src/
│   ├── api/
│   │   ├── generated-client.ts       # (keep — generated OpenAPI client)
│   │   └── index.ts                  # (keep — API barrel)
│   │
│   ├── shell/                         # Shell layer (Vue)
│   │   ├── App.vue                    # Root shell layout
│   │   ├── composables/
│   │   │   ├── useShellState.ts       # Connection, runtime, freshness
│   │   │   ├── useGlobalLight.ts      # Power, brightness, polling
│   │   │   ├── useNotifications.ts    # Toast queue
│   │   │   └── useBreakpoint.ts       # Responsive breakpoint tracking
│   │   ├── components/
│   │   │   ├── AppHeader.vue          # Title, settings link, nav toggle
│   │   │   ├── ControlStrip.vue       # Status pills, power, brightness
│   │   │   ├── NavRail.vue            # Desktop sidebar navigation
│   │   │   ├── MobileDock.vue         # Phone/tablet compact dock
│   │   │   ├── NotificationToast.vue  # Single notification
│   │   │   └── StatusPill.vue         # Colored status indicator
│   │   └── navigation.ts             # Load and resolve navigation manifest
│   │
│   ├── composables/                   # Shared cross-page composables
│   │   ├── useApiClient.ts           # Typed API client accessor
│   │   ├── usePageData.ts            # Generic load-with-status pattern
│   │   └── useRenderStream.ts        # WebSocket msgpack stream composable
│   │
│   ├── components/                    # Shared components (earned by reuse)
│   │   ├── PrimaryDetailLayout.vue   # Two-panel responsive layout
│   │   ├── RecordList.vue            # Generic selectable record list
│   │   ├── ActionGroup.vue           # Responsive action button cluster
│   │   ├── EmptyState.vue            # Empty/loading/error state display
│   │   └── DraftBadge.vue            # New/Saved/Editing state indicator
│   │
│   ├── styles/
│   │   ├── tokens.css                # CSS custom properties (dark theme)
│   │   ├── base.css                  # Reset, typography, utility classes
│   │   └── layout.css                # Shell grid, responsive breakpoints
│   │
│   ├── types/                         # Shared TypeScript types
│   │   ├── api.ts                    # API response types (from OpenAPI)
│   │   └── shell.ts                  # Shell state types
│   │
│   └── main.ts                       # Per-page entry bootstrap (see below)
│
├── build/                             # Build system (adapt existing)
│   ├── pageInputs.ts                 # (adapt — page discovery)
│   └── roots.ts                      # (keep — shell root definitions)
│
├── build-generated/                   # (keep — generated metadata)
│   ├── http-openapi.json
│   ├── module-aliases.generated.json
│   ├── navigation.generated.json
│   └── page-inputs.generated.json
│
├── vite.config.ts                    # (adapt — add @vitejs/plugin-vue)
├── tsconfig.json                     # (adapt — add Vue SFC support)
└── package.json                      # (adapt — add Vue dependencies)

modules/<module>/web/                  # Module-owned pages (Vue SFCs)
├── settings/
│   ├── outputs/
│   │   ├── index.html                # Page HTML entry
│   │   ├── entry.ts                  # Page entry (mounts Vue app)
│   │   ├── OutputsPage.vue           # Page root component
│   │   ├── OutputList.vue            # Primary list
│   │   ├── OutputEditor.vue          # Detail editor
│   │   └── composables/
│   │       └── useOutputs.ts         # Page state + mutations
│   ├── segments/
│   │   ├── index.html
│   │   ├── entry.ts
│   │   ├── SegmentsPage.vue
│   │   ├── SegmentList.vue
│   │   ├── SegmentEditor.vue
│   │   └── composables/
│   │       └── useSegments.ts
│   ├── palettes/
│   │   ├── ...                       # Same pattern
│   └── scenes/
│       ├── ...                       # Same pattern
├── index.html                        # Home page entry
├── entry.ts
├── HomePage.vue
└── tools/
    └── render-stream/
        ├── index.html
        ├── entry.ts
        ├── RenderStreamPage.vue
        └── composables/
            └── useRenderStream.ts
```

---

## Page Entry & Bootstrap

Each page has its own `entry.ts` that creates and mounts a Vue app:

```ts
// modules/web_frontend/web/settings/outputs/entry.ts
import { createApp } from 'vue';
import App from '@shell/App.vue';
import OutputsPage from './OutputsPage.vue';

const app = createApp(App, { page: OutputsPage });
app.mount('#app');
```

The shell `App.vue` accepts a `page` prop (a component) and renders it in the content area:

```vue
<!-- web/src/shell/App.vue -->
<script setup lang="ts">
import { type Component } from 'vue';
import AppHeader from './components/AppHeader.vue';
import ControlStrip from './components/ControlStrip.vue';
import NavRail from './components/NavRail.vue';
import MobileDock from './components/MobileDock.vue';
import { useShellState } from './composables/useShellState';
import { useBreakpoint } from './composables/useBreakpoint';

const props = defineProps<{ page: Component }>();

const shell = useShellState();
const breakpoint = useBreakpoint();
</script>

<template>
  <div class="shell" :data-breakpoint="breakpoint.current">
    <AppHeader />
    <ControlStrip />
    <div class="shell-body">
      <NavRail v-if="breakpoint.isDesktop" />
      <main id="page-content">
        <component :is="page" />
      </main>
    </div>
    <MobileDock v-if="!breakpoint.isDesktop" />
  </div>
</template>
```

### HTML Entry Template

Each page's `index.html` is minimal:

```html
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>PicoLED — Outputs</title>
  <meta name="picoled:nav-root" content="root.settings" />
  <meta name="picoled:current-page" content="settings.outputs" />
</head>
<body>
  <div id="app"></div>
  <script type="module" src="./entry.ts"></script>
</body>
</html>
```

The posthtml shell injection plugin is **removed**. The shell chrome is now rendered by Vue.

---

## State Management

### Shell State (Composables)

Shell-global reactive state lives in composables that use module-scope `ref()`:

```ts
// web/src/shell/composables/useGlobalLight.ts
import { ref, readonly } from 'vue';
import { api } from '@src/api';

const power = ref<'on' | 'off' | 'unknown'>('unknown');
const brightness = ref(128);
const brightnessRange = ref({ min: 0, max: 255 });
const loading = ref(false);

export function useGlobalLight() {
  async function refresh() {
    loading.value = true;
    try {
      const data = await api.getSystemGlobalLight();
      power.value = data.power;
      brightness.value = data.brightness;
      brightnessRange.value = data.brightnessRange;
    } finally {
      loading.value = false;
    }
  }

  async function setPower(value: 'on' | 'off') {
    await api.setSystemGlobalLightPower({ power: value });
    await refresh();
  }

  async function setBrightness(value: number) {
    await api.setSystemGlobalBrightness({ brightness: value });
    await refresh();
  }

  return {
    power: readonly(power),
    brightness: readonly(brightness),
    brightnessRange: readonly(brightnessRange),
    loading: readonly(loading),
    refresh,
    setPower,
    setBrightness,
  };
}
```

### Page State (Per-Page Composables)

Each settings page owns its state in a composable. This replaces the `createStore()` + `subscribe()` pattern:

```ts
// modules/web_frontend/web/settings/outputs/composables/useOutputs.ts
import { ref, computed } from 'vue';
import { api } from '@src/api';

export function useOutputs() {
  const outputs = ref([]);
  const capabilities = ref([]);
  const hardware = ref(null);
  const status = ref<'loading' | 'ready' | 'error'>('loading');
  const error = ref<string | null>(null);
  const selectedKey = ref<string | null>(null);
  const draft = ref<Record<string, any> | null>(null);
  const draftMode = ref<'create' | 'edit' | null>(null);

  const selectedOutput = computed(() =>
    outputs.value.find(o => o.key === selectedKey.value) ?? null
  );

  async function load() {
    status.value = 'loading';
    try {
      const [outputsData, capsData, hwData] = await Promise.all([
        api.getRenderingOutputs(),
        api.getRenderingOutputCapabilities(),
        api.getSystemHardware(),
      ]);
      outputs.value = outputsData.items;
      capabilities.value = capsData.capabilities;
      hardware.value = hwData;
      status.value = 'ready';
    } catch (e) {
      status.value = 'error';
      error.value = e instanceof Error ? e.message : String(e);
    }
  }

  async function save() {
    if (!draft.value) return;
    await api.addRenderingOutput(draft.value);
    await load();
    draft.value = null;
    draftMode.value = null;
  }

  async function remove(key: string) {
    await api.removeRenderingOutput(key);
    await load();
    if (selectedKey.value === key) {
      selectedKey.value = null;
      draft.value = null;
      draftMode.value = null;
    }
  }

  function select(key: string) {
    selectedKey.value = key;
    const output = outputs.value.find(o => o.key === key);
    draft.value = output ? { ...output } : null;
    draftMode.value = output ? 'edit' : null;
  }

  function startCreate() {
    selectedKey.value = null;
    draft.value = { /* default fields */ };
    draftMode.value = 'create';
  }

  function discard() {
    draft.value = null;
    draftMode.value = null;
  }

  function patchDraft(patch: Record<string, any>) {
    if (draft.value) {
      draft.value = { ...draft.value, ...patch };
    }
  }

  return {
    outputs, capabilities, hardware,
    status, error,
    selectedKey, selectedOutput,
    draft, draftMode,
    load, save, remove,
    select, startCreate, discard, patchDraft,
  };
}
```

### Why Not Pinia?

Pinia is excellent for SPAs where stores persist across route changes. PicoLED pages are separate HTML documents — each page load creates a fresh Vue app instance, so there is no cross-page store to manage. Composable-scoped `ref()` is sufficient and avoids an unnecessary dependency.

If a future requirement demands cross-page shared state (e.g., a persistent WebSocket connection), Pinia can be added later as an incremental upgrade without architectural changes.

---

## Component Design

### Settings Page Pattern

All settings pages follow the primary/detail pattern from `settings-page-architecture.md`, now expressed as Vue components:

```vue
<!-- OutputsPage.vue (sketch) -->
<script setup lang="ts">
import { onMounted } from 'vue';
import PrimaryDetailLayout from '@src/components/PrimaryDetailLayout.vue';
import EmptyState from '@src/components/EmptyState.vue';
import OutputList from './OutputList.vue';
import OutputEditor from './OutputEditor.vue';
import { useOutputs } from './composables/useOutputs';

const {
  outputs, capabilities, hardware,
  status, error,
  selectedKey, selectedOutput,
  draft, draftMode,
  load, save, remove,
  select, startCreate, discard, patchDraft,
} = useOutputs();

onMounted(() => load());
</script>

<template>
  <PrimaryDetailLayout>
    <template #primary>
      <OutputList
        :outputs="outputs"
        :selected-key="selectedKey"
        @select="select"
        @create="startCreate"
      />
    </template>
    <template #detail>
      <OutputEditor
        v-if="draft"
        :draft="draft"
        :mode="draftMode"
        :capabilities="capabilities"
        :hardware="hardware"
        @patch="patchDraft"
        @save="save"
        @delete="remove(selectedKey!)"
        @discard="discard"
      />
      <EmptyState v-else message="Select an output to edit" />
    </template>
  </PrimaryDetailLayout>
</template>
```

### Component Rules

These carry forward from the existing authoring guidance, adapted for Vue:

1. **Props down, events up.** Components receive data via props and emit semantic events. No internal API calls.
2. **Scoped styles by default.** Use `<style scoped>` to prevent style leakage. Share design tokens via CSS custom properties in `tokens.css`.
3. **No Shadow DOM.** Vue SFCs with scoped styles achieve style isolation without Shadow DOM.
4. **Computed over materialized.** Use `computed()` for derived values. Do not store derived data in refs.
5. **Flat prop interfaces.** Pass the specific data a component needs, not entire state objects.
6. **Short event handler names.** `@select`, `@save`, `@delete`, `@patch`, `@discard` — not `@on-item-selected`.

### Shared Components (Extract When Earned)

Start with page-local components. Extract to `web/src/components/` only when two or more pages need the same component. Anticipated shared components:

| Component | Purpose | Expected consumers |
|---|---|---|
| `PrimaryDetailLayout.vue` | Two-panel responsive layout with primary/detail slots | All settings pages |
| `RecordList.vue` | Selectable scrollable record list with slot per item | Outputs, Segments, Palettes, Scenes |
| `ActionGroup.vue` | Responsive flex-wrap button cluster | All settings pages, shell |
| `EmptyState.vue` | Loading / error / empty placeholder | All pages |
| `DraftBadge.vue` | New / Saved / Editing indicator | All settings detail editors |

---

## API Integration

### Generated Client

The existing OpenAPI generation pipeline (`tools/gen_web_http_api.py` → `http-openapi.json` → `generated-client.ts`) is unchanged. The generated client exports typed functions that return `Promise<T>`.

### Composable Wrapper

A thin composable provides the API client to any component or composable:

```ts
// web/src/composables/useApiClient.ts
import { createApi } from '@src/api';

const apiInstance = createApi();

export function useApiClient() {
  return apiInstance;
}
```

### Error Handling

API errors surface through the page composable's `status` and `error` refs. The shell notification composable can also be used for transient error toasts:

```ts
import { useNotifications } from '@shell/composables/useNotifications';

const { notify } = useNotifications();

async function save() {
  try {
    await api.addRenderingOutput(draft.value);
    await load();
    notify({ tone: 'success', message: 'Output saved' });
  } catch (e) {
    notify({ tone: 'danger', message: `Save failed: ${e.message}` });
  }
}
```

---

## Responsive Design

### Breakpoint System

The existing breakpoint thresholds are preserved:

| Breakpoint | Width | Behavior |
|---|---|---|
| `phone` | ≤ 720px | Mobile dock, compact controls, icon-only actions |
| `tablet` | 721–1024px | Mobile dock, medium density |
| `desktop` | > 1024px | Left nav rail, full control strip, side-by-side primary/detail |

The `useBreakpoint()` composable uses `matchMedia` listeners (not resize polling) and exposes reactive `current`, `isPhone`, `isTablet`, `isDesktop` refs.

### Layout

- **Desktop:** Shell renders `NavRail` (left sidebar) + content area. Settings pages show primary/detail side-by-side.
- **Tablet:** Shell renders `MobileDock` (bottom). Settings pages show primary/detail stacked or with collapsed primary.
- **Phone:** Shell renders `MobileDock` (bottom). Settings pages show single-panel with back navigation between list and detail.

---

## Build Pipeline — Complete Redesign

The old build pipeline had five stages: Python metadata generation → page HTML copy → posthtml shell injection → Vite bundling → asset emission. The posthtml stage is the most complex and the most brittle — it parses shell HTML templates, merges page heads, injects chrome markup, and stamps navigation into 200+ lines of server-rendered-style HTML.

The new pipeline has three stages: Python metadata generation → Vite + Vue SFC compilation → asset emission.

### What Is Removed

| Old Component | What It Did | Why It's Gone |
|---|---|---|
| `web/build/shellHtml.ts` | Posthtml plugin: parsed `app-shell.html`, merged page `<head>`, injected chrome markup into every page | Vue renders the shell at runtime. No build-time HTML injection needed |
| `web/include/app-shell.html` | 200+ line master HTML template with 50+ data-attribute targets | Replaced by `App.vue` and Vue components |
| `web/build/pageInputs.ts` | Page discovery, dev server middleware, production asset rewriting, multi-route resolution | Replaced by simplified page-input loader that produces Vite entry map from `page-inputs.generated.json` |
| `web/build/shell/roots.ts` | Shell root definitions, phone placement helpers | Moved into Vue shell composable or navigation module |
| `web/build-generated/pages/` | Intermediate copy of HTML pages for posthtml processing | Not needed; Vite resolves module HTML entries directly |
| `web/build-generated/shell-pages/` | Build-time synthesized settings overview | Generated as a minimal HTML entry with a Vue mount point |
| PostHTML dependency | Build-time HTML transformation engine | No longer needed |
| PostCSS + Autoprefixer | CSS post-processing | Vue `<style scoped>` with Vite handles this; autoprefixer can be optionally retained if needed |

### New Vite Config

```ts
// vite.config.ts (key changes)
import vue from '@vitejs/plugin-vue';

export default defineConfig({
  plugins: [
    vue(),
    // Keep existing module alias plugin
    // Keep existing page input discovery plugin
    // Remove posthtml shell-html plugin (shell is now Vue-rendered)
  ],
  resolve: {
    alias: {
      '@src': resolve(__dirname, 'src'),
      '@shell': resolve(__dirname, 'src/shell'),
      // Module aliases from generated metadata (existing)
    },
  },
  build: {
    rollupOptions: {
      input: {
        // Generated from page-inputs.generated.json (existing pattern)
      },
    },
    outDir: '../data/www',
    // Target modern browsers that support ES modules
    target: 'es2022',
  },
  server: {
    proxy: {
      '/api': { target: 'http://picoled.local', changeOrigin: true },
      '/ws': { target: 'ws://picoled.local', ws: true },
    },
  },
});
```

### Package.json Changes

New dependencies:

```json
{
  "dependencies": {
    "vue": "^3.5.0",
    "@msgpack/msgpack": "^3.1.2"
  },
  "devDependencies": {
    "@vitejs/plugin-vue": "^5.0.0",
    "vitest": "^3.0.0",
    "@vue/test-utils": "^2.4.0",
    "eslint-plugin-vue": "^9.0.0",
    "typescript": "^5.9.0",
    "vue-tsc": "^2.0.0"
  }
}
```

### TypeScript Config

```json
{
  "compilerOptions": {
    "target": "ES2022",
    "module": "ESNext",
    "moduleResolution": "bundler",
    "jsx": "preserve",
    "types": ["vite/client"],
    "paths": {
      "@src/*": ["./src/*"],
      "@shell/*": ["./src/shell/*"]
    }
  },
  "include": ["src/**/*.ts", "src/**/*.vue", "modules/*/web/**/*.ts", "modules/*/web/**/*.vue"]
}
```

### Build-Time Generation Pipeline

These tools are **unchanged**:

- `tools/gen_web_http_api.py` → OpenAPI client generation
- `tools/gen_web_module_aliases.py` → module alias metadata
- `tools/gen_web_navigation.py` → navigation manifest
- `tools/gen_web_page_inputs.py` → page input discovery

The only build change is:

- **Remove** the posthtml-based `shellHtml.ts` plugin and `app-shell.html` template. Vue renders the shell.
- **Adapt** the page input plugin to resolve `entry.ts` alongside `index.html` for Vite entry points.

---

## Navigation

The generated `navigation.generated.json` manifest is loaded at shell startup and drives `NavRail` / `MobileDock`:

```ts
// web/src/shell/navigation.ts
import navData from '@build-generated/navigation.generated.json';

export interface NavEntry { id: string; label: string; parentId: string; order: number; }
export interface NavRoot { id: string; label: string; order: number; shellArea: string; }

export const roots: NavRoot[] = navData.roots;
export const entries: NavEntry[] = navData.entries;

export function getEntriesForRoot(rootId: string): NavEntry[] {
  return entries.filter(e => e.parentId === rootId).sort((a, b) => a.order - b.order);
}
```

Page identity is read from `<meta>` tags in the HTML head (same as today). The shell reads `picoled:current-page` to highlight the active nav entry.

---

## Styling Migration

### Token Preservation

All existing CSS custom properties are preserved in `web/src/styles/tokens.css`:

```css
:root {
  --bg: #111113;
  --paper: rgba(255 255 255 / 0.06);
  --paper-strong: rgba(255 255 255 / 0.10);
  --ink: #e8e6e3;
  --muted: rgba(255 255 255 / 0.5);
  --accent: #6ec1e4;
  --warm: #f5a623;
  --danger: #e74c3c;
  --success: #2ecc71;
  --line: rgba(255 255 255 / 0.08);
  --shadow: 12px;
  --radius: 24px;
  --shell-gap: 20px;
  --shell-pad: 24px;
}
```

### Scoped Styles

Each `.vue` SFC uses `<style scoped>` for component-specific styles. Global layout and utility classes remain in the shared CSS files imported by the shell entry.

---

## Testing Strategy

### Unit Tests (Vitest)

- **Composables:** Test with `@vue/test-utils` helper or direct invocation. Mock API client.
- **Components:** Mount with `@vue/test-utils`, assert rendered output, simulate events, verify emitted events.
- **Shared utilities:** Plain function tests, no Vue dependency.

```ts
// Example: useOutputs composable test
import { describe, it, expect, vi } from 'vitest';
import { useOutputs } from './composables/useOutputs';
import { nextTick } from 'vue';

describe('useOutputs', () => {
  it('loads outputs and sets ready status', async () => {
    vi.mock('@src/api', () => ({
      createApi: () => ({
        getRenderingOutputs: vi.fn().mockResolvedValue({ items: [{ key: 'main' }] }),
        getRenderingOutputCapabilities: vi.fn().mockResolvedValue({ capabilities: [] }),
        getSystemHardware: vi.fn().mockResolvedValue({}),
      }),
    }));

    const { load, outputs, status } = useOutputs();
    await load();
    expect(status.value).toBe('ready');
    expect(outputs.value).toHaveLength(1);
  });
});
```

### Integration Tests

- **Page-level tests:** Mount the full page component with mocked API, verify load → render → interact → save flows.
- **Shell tests:** Mount `App.vue` with a stub page component, verify responsive layout behavior.

### Existing Tests

The existing `web/test/` tests for page input generation, store behavior, and UI conventions will need to be updated or replaced as the patterns they test are superseded.

---

## Implementation Plan

This is a from-scratch build, not an incremental migration. The old frontend is deleted first.

### Phase 0 — Delete and Scaffold

| Task | Description |
|---|---|
| Delete all old frontend source | Remove every file listed in "What Gets Deleted" above |
| Add Vue dependencies | `vue`, `@vitejs/plugin-vue`, `vue-tsc`, `vitest`, `@vue/test-utils`, `eslint-plugin-vue` |
| Remove old dependencies | Drop `posthtml`, `posthtml-*`, any unused dev dependencies |
| Rewrite `vite.config.ts` | Vue plugin, alias resolution from generated metadata, page input map, dev proxy |
| Rewrite `tsconfig.json` | Vue SFC support, path aliases |
| Rewrite `package.json` scripts | `dev`, `build`, `test`, `check:types` |
| Create `tokens.css`, `base.css`, `layout.css` | Extract design tokens and shell layout from old `styles.css` (reference only — write from scratch) |
| Adapt `tools/gen_web_page_inputs.py` | Handle new HTML entry format (minimal mount-point pages instead of full-content pages) |
| Verify empty build works | Vite builds with Vue plugin, produces valid empty shell |

### Phase 1 — Shell

| Task | Description |
|---|---|
| `App.vue` | Root shell layout: header, control strip, nav rail (desktop), page content slot, mobile dock |
| `useShellState.ts` | Composable: connection, runtime, freshness, status level, status summary, frame mode, breakpoint, shell area |
| `useGlobalLight.ts` | Composable: power, brightness, polling, caching, mutations |
| `useNotifications.ts` | Composable: toast queue, FIFO eviction, add/dismiss |
| `useBreakpoint.ts` | Composable: `matchMedia` listeners, reactive breakpoint/isPhone/isTablet/isDesktop |
| `AppHeader.vue` | Title, settings link, menu toggle, compact summary |
| `ControlStrip.vue` | Status pills (connection, runtime, authority), power toggle, brightness slider, notifications |
| `NavRail.vue` | Desktop sidebar navigation from `navigation.generated.json` |
| `MobileDock.vue` | Phone/tablet bottom dock: power, brightness, status, menu buttons |
| `DockPanel.vue` | "More surface" modal: brightness panel, status panel, menu panel |
| `StatusPill.vue` | Tone-colored status indicator |
| `NotificationToast.vue` | Single notification item |
| `navigation.ts` | Load and resolve navigation manifest, compute entries for current root |
| Shell tests | Composable unit tests, component render tests |
| Verify shell on all breakpoints | Desktop, tablet, phone — all controls functional |

### Phase 2 — Shared Components

Build only what is needed by two or more pages:

| Component | Description |
|---|---|
| `PrimaryDetailLayout.vue` | Two-panel responsive layout with primary/detail named slots |
| `EmptyState.vue` | Loading spinner, error message, or empty placeholder |
| `ActionGroup.vue` | Responsive flex-wrap button cluster |
| `DraftBadge.vue` | "New draft" / "Saved" / "Editing" state indicator |

### Phase 3 — Settings Pages (One At A Time)

Order: **Outputs → Segments → Palettes → Scenes** (increasing domain complexity).

For each domain:

| Task | Description |
|---|---|
| Page composable | `use<Domain>()` with reactive refs: items, capabilities/outputs/hardware, status, error, selectedKey, draft, draftMode. Plain async load/save/delete/select/create/discard/patchDraft functions |
| Page root component | `<Domain>Page.vue` with `PrimaryDetailLayout`, `onMounted(() => load())` |
| List component | `<Domain>List.vue` — props: items, selectedKey. Emits: select, create |
| Editor component | `<Domain>Editor.vue` — props: draft, mode, domain-specific data. Emits: patch, save, delete, discard |
| Domain-specific sub-components | Dynamic schema fields (Outputs), stop editor (Palettes), abstract parameter + stage editors (Scenes), runs editor (Segments) |
| Page entry | `entry.ts` + `index.html` with meta tags |
| Tests | Composable tests, component render tests |

### Phase 4 — Home Page and Tools

| Task | Description |
|---|---|
| `HomePage.vue` | Hero, launch card grid, direction section, quick links |
| `RenderStreamPage.vue` | WebSocket msgpack client, connection display, segment list |
| `useRenderStream.ts` | Composable wrapping WebSocket client with reactive connection state |
| Settings overview | Generated or static `/settings/index.html` linking to sub-pages |

### Phase 5 — Verification and Cleanup

| Task | Description |
|---|---|
| Full smoke test | Every page loads, renders, and functions on all breakpoints |
| API integration test | All CRUD flows work against running device/native app |
| Payload audit | Verify gzipped size per page stays under 200 KB budget |
| Update documentation | Revise `web-ui-authoring-guidance.md`, `settings-page-architecture.md`, `web-ui-module-integration-architecture.md` to reflect Vue patterns |
| Update Python tools | Ensure all generators work with new page entry format |
| Delete orphaned generated files | Clean `build-generated/pages/`, `build-generated/shell-pages/` |

---

## API Surface Reference

The following REST endpoints are consumed by the frontend (from the generated OpenAPI spec):

### System

| Method | Path | Operation | Used By |
|---|---|---|---|
| GET | `/api/system/runtime` | `getSystemRuntimeStatus` | Shell |
| GET | `/api/system/hardware` | `getSystemHardware` | Shell, Outputs, Segments |
| GET | `/api/system/global-light` | `getSystemGlobalLight` | Shell (global light) |
| PUT | `/api/system/global-light/brightness` | `setSystemGlobalBrightness` | Shell |
| PUT | `/api/system/global-light/power` | `setSystemGlobalLightPower` | Shell |
| POST | `/api/system/reboot` | `requestSystemReboot` | Settings |
| POST | `/api/system/runtime/shutdown` | `requestSystemRuntimeShutdown` | Settings |

### Rendering — Outputs

| Method | Path | Operation | Used By |
|---|---|---|---|
| GET | `/api/rendering/outputs` | `getRenderingOutputs` | Outputs page |
| POST | `/api/rendering/outputs` | `addRenderingOutput` | Outputs page |
| GET | `/api/rendering/outputs/:id` | `getRenderingOutput` | Outputs page |
| DELETE | `/api/rendering/outputs/:id` | `removeRenderingOutput` | Outputs page |
| GET | `/api/rendering/outputs/capabilities` | `getRenderingOutputCapabilities` | Outputs page |

### Rendering — Segments

| Method | Path | Operation | Used By |
|---|---|---|---|
| GET | `/api/rendering/segments/overview` | `getRenderingSegmentsOverview` | Home, Shell |
| GET | `/api/rendering/segments/states` | `getRenderingSegmentStates` | Segments page |
| GET | `/api/rendering/segments/:id/state` | `getRenderingSegmentState` | Segments page |
| PUT | `/api/rendering/segments/:id/state` | `upsertRenderingSegmentState` | Segments page |
| DELETE | `/api/rendering/segments/:id/state` | `removeRenderingSegmentState` | Segments page |
| GET | `/api/rendering/segments/:id/definition` | `getRenderingSegmentDefinition` | Segments page |
| POST | `/api/rendering/segments/definitions` | `addRenderingSegmentDefinition` | Segments page |
| DELETE | `/api/rendering/segments/:id/definition` | `removeRenderingSegmentDefinition` | Segments page |
| PUT | `/api/rendering/segments/:id/enabled` | `setRenderingSegmentEnabled` | Segments page |
| PUT | `/api/rendering/segments/:id/display` | `setRenderingSegmentDisplay` | Segments page |
| PUT | `/api/rendering/segments/:id/render-mode` | `setRenderingSegmentRenderMode` | Segments page |
| PUT | `/api/rendering/segments/:id/palette` | `setRenderingSegmentPalette` | Segments page |
| PUT | `/api/rendering/segments/:id/effect-stages` | `setRenderingSegmentEffectStage` | Segments page |
| PUT | `/api/rendering/segments/:id/effect-stages/replace` | `replaceRenderingSegmentEffectStages` | Segments page |
| DELETE | `/api/rendering/segments/:id/effect-stages/:stageId` | `removeRenderingSegmentEffectStage` | Segments page |

### Rendering — Draft

| Method | Path | Operation | Used By |
|---|---|---|---|
| POST | `/api/rendering/draft/apply` | `applyRenderingDraft` | Settings pages |
| POST | `/api/rendering/draft/discard` | `discardRenderingDraft` | Settings pages |

### Catalogs

| Method | Path | Operation | Used By |
|---|---|---|---|
| GET | `/api/rendering/effects/catalog` | `getEffectCatalog` | Segments, Scenes |
| GET | `/api/rendering/palettes/catalog` | `getPaletteCatalog` | Palettes, Segments |

### Presets

| Method | Path | Operation | Used By |
|---|---|---|---|
| GET | `/api/presets/keys` | `getPresetKeys` | Scenes, Palettes |
| GET | `/api/presets/:key` | `getPresetValue` | Scenes, Palettes |
| PUT | `/api/presets/:key` | `setPresetValue` | Scenes, Palettes |
| DELETE | `/api/presets/:key` | `removePresetValue` | Scenes, Palettes |

### WebSocket

| Protocol | Path | Used By |
|---|---|---|
| WebSocket (msgpack) | `/ws/render-stream` | Render Stream tool |

---

## Payload Budget

Target: total gzipped JS + CSS under **200 KB** per page load.

Estimated breakdown:

| Asset | Gzip size |
|---|---|
| Vue 3 runtime | ~16 KB |
| Shell JS (header, nav, controls, composables) | ~8 KB |
| Page JS (composable + components) | ~5–10 KB per page |
| CSS (tokens + base + layout + scoped) | ~4 KB |
| API client | ~3 KB |
| **Total per page** | **~36–41 KB** |

This is well within the 200 KB budget and substantially smaller than frameworks like React. The multi-page architecture means each page only loads its own code, not the entire application.

---

## Risks & Mitigations

| Risk | Mitigation |
|---|---|
| Vue runtime adds weight to embedded LittleFS | Vue 3 is ~16 KB gzip. Current vanilla JS shell + all page code is already ~15 KB+. Net increase is negligible after tree-shaking |
| Delete-first approach means no working UI during build-out | Shell (Phase 1) is the first deliverable. Once the shell mounts and renders, individual pages can be added incrementally. Each phase produces a testable artifact |
| Multi-page model means no shared Vue state across navigations | Intentional. Matches the embedded constraint. Shell composables re-hydrate on each page load, same as the old system |
| Module contributors must learn Vue SFC syntax | Vue SFCs are simpler than the old manual DOM + template-cloning + custom-element lifecycle + data-attribute binding pattern |
| Some old functionality may be missed during from-scratch rebuild | The functional requirements catalog (R1–R11) in this document is the acceptance checklist. Each requirement must be verified before the phase is complete |
| Python generation tools may need adaptation | Adaptation is scoped: `gen_web_page_inputs.py` needs to handle minimal Vue entry HTMLs. Other generators are unaffected |

---

## Decision Log

| Decision | Rationale |
|---|---|
| **Delete-first, from-scratch** | The old code's manual DOM wiring is the root cause of bugs. Incremental migration would preserve the broken patterns. Clean break is faster and produces better results |
| **Vue 3, not React/Preact/Svelte** | Smallest runtime for a full-featured framework (~16 KB gzip). Native Vite support. Composition API maps cleanly onto the page-state composable pattern. `<script setup>` SFCs provide the best authoring ergonomics with no boilerplate |
| **Multi-page, not SPA** | Static file serving from LittleFS. No client-side router. Each page is independently cacheable. Matches the embedded device model |
| **Composables, not Pinia** | Page state does not survive navigation. Module-scope refs in composables are sufficient. Pinia can be added later if a concrete cross-page state need appears |
| **Scoped styles, not CSS modules** | Simpler authoring in SFCs. CSS custom properties bridge shared tokens. No extra build config needed beyond the Vue plugin |
| **Drop posthtml, render shell in Vue** | The old posthtml pipeline generated 200+ lines of chrome HTML at build time, then JavaScript bound behavior onto it via data attributes. Vue components render the same chrome at runtime with reactive data binding, HMR, and type-checked templates. The build pipeline becomes simpler |
| **Keep OpenAPI generation pipeline** | Proven, working, framework-agnostic. The generated client is plain TypeScript functions returning promises. No changes needed |
| **Vitest, not Jest** | Native Vite integration, faster execution, compatible with Vue SFC imports |
| **Keep Python generation tools** | They produce JSON metadata consumed by the frontend build. The metadata format is stable. Only `gen_web_page_inputs.py` needs minor adaptation for the new HTML entry format |

---

## Relationship To Existing Documents

This document **supersedes**:

- `docs/usage/settings-page-architecture.md` — the page patterns (flat state, load/mutate/render, primary/detail layout, composable derivations) carry forward, but expressed as Vue composables + SFCs instead of `createStore()` + custom elements + `subscribe()`.
- `docs/usage/web-ui-authoring-guidance.md` — the UX rules (labels, action groups, primary/detail record editing, component model) carry forward. The component model section changes from "custom elements in light DOM" to "Vue SFCs with scoped styles."
- `docs/usage/web-ui-module-integration-architecture.md` — the build-time module contribution model is preserved, but the posthtml shell injection pipeline is replaced. Module pages are still discovered from `modules/<name>/web/` and compiled into the build. Shell rendering is now Vue-owned, not HTML-template-owned.
- `docs/backlog/task-lists/002-outputs-frontend-rewrite-backlog.md` — Outputs will be rewritten as part of this Vue rewrite.
- `docs/backlog/task-lists/005-palettes-frontend-rewrite-backlog.md` — Palettes will be rewritten as part of this Vue rewrite.
- `docs/backlog/task-lists/008-segments-frontend-rewrite-backlog.md` — Segments will be rewritten as part of this Vue rewrite.
- `docs/backlog/task-lists/009-scenes-frontend-rewrite-backlog.md` — Scenes will be rewritten as part of this Vue rewrite.
- `docs/backlog/task-lists/010-web-shell-simplification-backlog.md` — The "delete legacy shell" work is subsumed by Phase 0 of this rewrite.

This document **does not change**:

- `docs/usage/app-state-ownership.md` — backend state ownership is unchanged.
- `docs/usage/web-ux-backend-contracts.md` — all backend read/mutation contracts are unchanged.
- `docs/usage/cqrs-contract-boundaries.md` — CQRS boundaries are unchanged.
- `docs/vision-plan/07-web-and-http.md` — HTTP and serving architecture is unchanged (the server serves static files and REST APIs).
- `docs/vision-plan/08-control-interfaces.md` — control interface contracts are unchanged.

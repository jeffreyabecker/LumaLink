# Vue Frontend Rewrite Backlog

Purpose: sequence the complete from-scratch rewrite of the PicoLED browser frontend from vanilla JavaScript + Web Components to Vue 3 + Composition API SFCs, as specified in `docs/backlog/plan/architecture/vue-frontend-rewrite.md`.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Implementation Status

Current status: Phase 0 complete. Phase 1A complete. Phase 1B complete. Phase 1C complete. Phase 2 complete. Phase 3A complete. Phase 3B implementation complete; manual smoke pending. Phase 4D implementation complete; manual smoke pending. Phase 4F implementation complete; manual smoke pending.

## Scope

This backlog covers:
- Deleting all existing frontend source, build plugins, HTML templates, and tests
- Scaffolding the Vue 3 + Vite project from scratch
- Rebuilding the shell chrome (header, navigation, control strip, compact dock, notifications)
- Rebuilding settings pages for Outputs and Segments
- Rebuilding tool editors for Palettes, Scenes, and Render Stream
- Rebuilding the Home page and Render Stream tool
- Verification, payload audit, and documentation updates

## Non-Goals

- Changing backend REST API, msgbus contracts, or firmware state ownership
- Pinia or Vuex state management
- Lazy-loaded route chunks (initially — all routes in one bundle)
- Shadow DOM usage
- Shipped presets or new features beyond functional parity with the old frontend

## Supersedes

This backlog supersedes the following task lists whose scope is now subsumed by this rewrite:
- `002-outputs-frontend-rewrite-backlog.md` (if it exists)
- `005-palettes-frontend-rewrite-backlog.md` (if it exists)
- `008-segments-frontend-rewrite-backlog.md` (if it exists)
- `009-scenes-frontend-rewrite-backlog.md` (if it exists)
- `010-web-shell-simplification-backlog.md` (if it exists)

---

## Phase 0 — Delete and Scaffold

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-001 | done | Delete `web/src/shell/` (shell app, state machine, view, chrome, actions, all shell custom elements) | none | Directory removed, no orphan imports remain |
| VUE-002 | done | Delete `web/src/store.ts` | none | File removed |
| VUE-003 | done | Delete `web/src/styles.css` | none | File removed |
| VUE-004 | done | Delete `web/src/components/` and `web/src/management/` | none | Directories removed |
| VUE-005 | done | Delete `web/build/shellHtml.ts` (posthtml shell injection plugin) | none | File removed |
| VUE-006 | done | Delete `web/build/pageInputs.ts` (old page discovery plugin) | none | File removed |
| VUE-007 | done | Delete `web/build/shell/roots.ts` (old shell root definitions) | none | File removed |
| VUE-008 | done | Delete `web/include/app-shell.html` (master shell HTML template) | none | File removed |
| VUE-009 | done | Delete `web/build-generated/pages/` and `web/build-generated/shell-pages/` | none | Directories removed |
| VUE-010 | done | Delete all module page scripts, components, CSS, and HTML under `modules/web_frontend/web/` | none | All `.ts`, `.css`, `.html` files under `modules/web_frontend/web/` removed |
| VUE-011 | done | Delete all render stream page files under `modules/render_stream/web/` | none | All `.ts`, `.css`, `.html` files under `modules/render_stream/web/` removed |
| VUE-012 | done | Delete `web/test/` (all existing frontend tests) | none | Directory removed |
| VUE-013 | done | Delete `web/postcss.config.cjs` | none | File removed |
| VUE-014 | done | Delete `data/www/` built output | none | Directory emptied or removed |
| VUE-015 | done | Update `web/package.json`: add `vue`, `vue-router`, `@vitejs/plugin-vue`, `vue-tsc`, `vitest`, `@vue/test-utils`, `eslint-plugin-vue`; remove `posthtml`, `posthtml-*`, and any unused dev dependencies | VUE-001 through VUE-014 | `npm install` succeeds with no old dependencies remaining |
| VUE-016 | done | Rewrite `web/vite.config.ts`: Vue plugin, alias resolution (`@src`, `@shell`, `@build-generated`, module aliases from generated metadata), single SPA entry (`web/index.html`), dev server proxy, remove posthtml/shell-html plugin references and page input map | VUE-015 | Vite config valid; `vite build` runs without errors (even if no pages exist yet) |
| VUE-017 | done | Rewrite `web/tsconfig.json`: target ES2022, module ESNext, moduleResolution bundler, jsx preserve, path aliases (`@src/*`, `@shell/*`), include `src/**/*.ts`, `src/**/*.vue`, `modules/*/web/**/*.ts`, `modules/*/web/**/*.vue` | VUE-015 | `vue-tsc --noEmit` runs without config errors |
| VUE-018 | done | Create `web/src/styles/tokens.css`: all CSS custom properties (`--bg`, `--paper`, `--ink`, `--accent`, etc.) from R9.1 | VUE-015 | Token file exists with all documented properties |
| VUE-019 | done | Create `web/src/styles/base.css`: reset, typography, utility classes (sr-only, tone-driven styling) | VUE-018 | Base styles applied when imported |
| VUE-020 | done | Create `web/src/styles/layout.css`: shell grid, responsive breakpoint media queries, max-width centering, gap/padding scaling | VUE-018 | Layout classes usable by shell components |
| VUE-021 | done | Create `tools/gen_web_routes.py`: discover module `routes.ts` files under `modules/*/web/`, merge contributions into `web/build-generated/routes.generated.ts`; remove `tools/gen_web_page_inputs.py` and `tools/gen_web_navigation.py` | VUE-016 | Generator discovers module route files and produces valid `routes.generated.ts`; old page-inputs and navigation generators deleted |
| VUE-022 | done | Create single SPA entry (`web/index.html` with `<div id="app">` + `<script type="module" src="./src/main.ts">`); create `web/src/main.ts` (createApp + router install + mount); create `web/src/router/index.ts` (createRouter with HTML5 history mode); create `web/src/types/routes.ts` (RouteContribution, ModuleRouteContribution interfaces); create stub `App.vue` to verify end-to-end build | VUE-016, VUE-017, VUE-018, VUE-021 | `vite build` produces valid SPA output in `data/www/`; browser-side SPA bootstrap works end to end |
| VUE-023 | done | Verify native app and PlatformIO build hooks work with new scaffold | VUE-022 | `tools/build_web_ui.py` completes; native-app debug builds update `.app_runtime_data/www/`; native HTTP runtime serves refreshed static assets |

## Phase 1 — Shell

### 1A — Shell Composables

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-030 | done | Implement `web/src/shell/composables/useBreakpoint.ts`: `matchMedia` listeners for phone (≤720), tablet (721–1024), desktop (>1024); reactive `current`, `isPhone`, `isTablet`, `isDesktop` refs; auto-close callback on breakpoint change | VUE-022 | Composable returns correct breakpoint on mount; updates reactively on resize |
| VUE-031 | done | Implement `web/src/shell/composables/useGlobalLight.ts`: `power` (on/off/unknown), `brightness` (0–255), `brightnessRange` (min/max), `brightnessEnabled`, `loading` refs; `refresh()` fetches `GET /api/system/global-light`; `setPower()` sends `PUT /api/system/global-light/power` then refreshes; `setBrightness()` sends `PUT /api/system/global-light/brightness` then refreshes; sessionStorage cache with 30s TTL (`picoled:shell:global-light:v1`) | VUE-022 | Composable hydrates on call; mutations round-trip; cache fallback works when fetch fails |
| VUE-032 | done | Implement `web/src/shell/composables/useNotifications.ts`: reactive `notifications` array (max 4 FIFO); `notify({ tone, message })` pushes to front and evicts oldest; `dismiss(id)` removes by id | VUE-022 | Notifications accumulate up to 4 and evict correctly |
| VUE-033 | done | Implement `web/src/shell/composables/useShellState.ts`: `connectionLabel`, `connectionTone`, `runtimeLabel`, `runtimeTone`, `runtimeLifecycleState` from `GET /api/system/runtime`; computed `statusLevel` (loading/healthy/warning/critical), `statusSummary`, `statusDensity`; `freshnessLevel`/`freshnessSummary` (stale after 30s no-response); override banner fields (`overrideVisible`, `overrideTone`, `overrideSummary`); `frameMode` (closed/nav/brightness/status); `shellArea` derived from `route.meta.pageId`; auto-polling every 15s; parallel hydration of runtime + global-light on init; post-mutation refresh | VUE-030, VUE-031, VUE-032 | Shell state hydrates on init; polls; computes correct statusLevel/statusSummary; marks stale after timeout; resolves diagnostics into override summary |
| VUE-034 | done | Implement `web/src/shell/navigation.ts`: resolve navigation entries from Vue Router route table metadata (`navRoot`, `navLabel`, `navOrder`); export `roots`, `entries`, `getEntriesForRoot(rootId)`; page identity derived from `route.meta.pageId` and `route.meta.navRoot` | VUE-022 | Navigation entries resolve correctly for each root; current page identification works via route metadata |
| VUE-035 | done | Unit tests for `useBreakpoint` | VUE-030 | Tests pass with mocked `matchMedia` |
| VUE-036 | done | Unit tests for `useGlobalLight` | VUE-031 | Tests pass with mocked API; cache behavior verified |
| VUE-037 | done | Unit tests for `useNotifications` | VUE-032 | Tests pass; FIFO eviction verified |
| VUE-038 | done | Unit tests for `useShellState` | VUE-033 | Tests pass; status resolution, staleness, override logic verified |

### 1B — Shell Components

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-040 | done | Implement `web/src/shell/components/StatusPill.vue`: props `label` (string), `tone` (success/warning/danger/loading); renders colored pill with text; `data-tone` driven background | VUE-018 | Component renders with correct tone styling |
| VUE-041 | done | Implement `web/src/shell/components/NotificationToast.vue`: props `notification` (tone, message, id); close button emitting `dismiss`; `aria-live="polite"` wrapper | VUE-040 | Toast renders, dismiss emits correctly |
| VUE-042 | done | Implement `web/src/shell/components/AppHeader.vue`: page title (from page metadata), settings link (`/settings/`), hamburger menu toggle emitting frame-mode change, compact summary text (visible on phone only) | VUE-033, VUE-034 | Header renders on all breakpoints; menu toggle toggles frame mode; compact summary shows on phone |
| VUE-043 | done | Implement `web/src/shell/components/ControlStrip.vue`: connection/runtime/authority `StatusPill` instances; power toggle button (sends setPower, aria-label reflects state, disabled when unknown); brightness slider (range 0–255, live percentage preview during drag, commit on release via setBrightness, disabled when power off/unknown); brightness percentage display; notifications area (list of `NotificationToast`, hidden when empty) | VUE-033, VUE-040, VUE-041 | Control strip fully functional on desktop/tablet; power toggle round-trips; brightness slider commits on release; notifications render and dismiss |
| VUE-044 | done | Implement `web/src/shell/components/NavRail.vue`: left sidebar; section header from current root label; navigation links from `getEntriesForRoot()` rendered as `<router-link>` elements; `router-link-active` class + `aria-current="page"` on active link; client-side navigation (no full-page reload) | VUE-034 | Nav rail renders correct links for current root; active link highlighted; navigation transitions without page reload |
| VUE-045 | done | Implement `web/src/shell/components/MobileDock.vue`: bottom dock bar with four action buttons: power toggle (same behavior as control strip), brightness button (opens brightness panel, shows percentage), status button (opens status panel, alert indicator on warning/critical), menu button (opens nav panel); only visible on phone/tablet | VUE-033, VUE-034 | Dock renders on phone/tablet; each button opens correct panel; power toggle works |
| VUE-046 | done | Implement dock panel surfaces (brightness panel, status panel, menu panel): backdrop dismissal, close button in header, escape key dismisses; brightness panel has slider + percentage + power echo; status panel has connection/runtime/authority pills + summary + notifications; menu panel has navigation links for current root; only one panel open at a time | VUE-045 | Each panel opens/closes correctly; only one at a time; escape dismisses; backdrop click dismisses |
| VUE-047 | done | Implement `web/src/shell/App.vue`: root shell layout; renders `AppHeader`, `ControlStrip` (all breakpoints), shell-body with `NavRail` (v-if desktop) + `<main>` with `<router-view>`, `MobileDock` (v-if not desktop); `data-breakpoint` attribute on root; imports shell composables | VUE-042, VUE-043, VUE-044, VUE-045, VUE-046 | Shell layout renders correctly on all three breakpoints; routed page component renders in `<router-view>` |
| VUE-048 | done | Component render tests for `StatusPill`, `NotificationToast`, `AppHeader`, `ControlStrip`, `NavRail`, `MobileDock`, dock panels, `App.vue` | VUE-047 | All component tests pass with mounted components; correct DOM output verified |
| VUE-049 | done | Finalize `web/src/main.ts` bootstrap: `createApp(App)`, install router (`app.use(router)`), mount to `#app`; single entry point for entire SPA | VUE-047 | App mounts with router; shell renders; navigation works across all routes |

### 1C — Shell Integration Verification

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-050 | done | Manual smoke test: shell renders on desktop (nav rail, control strip, header, page slot) | VUE-049 | Visual confirmation on desktop viewport |
| VUE-051 | done | Manual smoke test: shell renders on tablet (control strip, compact dock, no nav rail) | VUE-049 | Visual confirmation on tablet viewport |
| VUE-052 | done | Manual smoke test: shell renders on phone (compact dock, compact header summary, no control strip, no nav rail) | VUE-049 | Visual confirmation on phone viewport |
| VUE-053 | done | Verify shell chrome hydration: power state, brightness, connection status, runtime status load from live API | VUE-049 | Chrome data populates from running device or native app |
| VUE-054 | done | Verify polling: shell refreshes chrome state every 15s; staleness warning appears after timeout | VUE-053 | Polling observable in dev tools; stale notification appears when API is unreachable |
| VUE-055 | done | Verify post-mutation refresh: power toggle and brightness commit trigger immediate chrome re-fetch | VUE-053 | State updates immediately after mutation |

## Phase 2 — Shared Components

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-060 | done | Implement `web/src/components/PrimaryDetailLayout.vue`: two-panel responsive layout with `#primary` and `#detail` named slots; desktop = side-by-side; tablet = stacked or collapsed primary; phone = single-panel with back navigation between list and detail | VUE-020, VUE-030 | Layout renders correctly on all breakpoints; slot content displayed in correct regions |
| VUE-061 | done | Implement `web/src/components/EmptyState.vue`: props `status` (loading/error/empty), `message` (string), optional `error` (string); loading = spinner, error = message + retry slot, empty = message + optional action slot | VUE-018 | Component renders correct variant for each status |
| VUE-062 | done | Implement `web/src/components/ActionGroup.vue`: flex-wrap button cluster; accepts default slot for action buttons; responsive: collapses gracefully on narrow viewports | VUE-018 | Buttons wrap correctly on narrow viewports; matches existing action-group UX rules |
| VUE-063 | done | Implement `web/src/components/DraftBadge.vue`: props `mode` (create/edit/null); renders "New draft" / "Saved" / "Editing" indicator with appropriate tone | VUE-018 | Badge renders correct text and tone for each mode |
| VUE-064 | done | Implement `web/src/composables/useApiClient.ts`: thin wrapper providing singleton API client instance from `@src/api` | VUE-022 | Composable returns typed API client; importable from any component or composable |
| VUE-065 | done | Implement `web/src/composables/usePageData.ts`: generic load-with-status composable; manages `status` (loading/ready/error), `error`, and `load()` pattern reusable across page composables | VUE-022 | Composable manages lifecycle correctly; status transitions verified in tests |
| VUE-066 | done | Unit tests for `PrimaryDetailLayout`, `EmptyState`, `ActionGroup`, `DraftBadge` | VUE-060 through VUE-063 | Tests pass with correct rendered output |
| VUE-067 | done | Unit tests for `useApiClient`, `usePageData` | VUE-064, VUE-065 | Tests pass with mocked API |

## Phase 3 — Settings Pages

### 3A — Outputs Page

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-070 | done | Implement `modules/web_frontend/web/composables/useOutputs.ts`: reactive refs for `outputs`, `capabilities`, `hardware`, `status`, `error`, `selectedKey`, `draft`, `draftMode`; computed `selectedOutput`; async `load()` (parallel fetch `getRenderingOutputs`, `getRenderingOutputCapabilities`, `getSystemHardware`); `save()`, `remove(key)`, `select(key)`, `startCreate()`, `discard()`, `patchDraft(patch)` | VUE-064, VUE-065 | Composable loads data, manages selection/draft lifecycle, round-trips mutations |
| VUE-071 | done | Implement `modules/web_frontend/web/pages/OutputsPage/OutputList.vue`: props `outputs`, `selectedKey`; emits `select`, `create`; card per output showing title, type + length, summary, availability chip; selected card highlighted; icon-bearing "Add Output" button | VUE-060, VUE-061 | List renders output cards; selection emits; add button emits |
| VUE-072 | done | Implement `modules/web_frontend/web/pages/OutputsPage/OutputEditor.vue`: props `draft`, `mode`, `capabilities`, `hardware`; emits `patch`, `save`, `delete`, `discard`; title input, key field (readonly in edit), type dropdown from capabilities, length input; **dynamic schema fields** regenerated from selected capability's JSON Schema when type changes (text, number, select, checkbox, textarea); state badge (DraftBadge); availability chip; icon-bearing action group (Save, Reset, Delete); validation (required fields, length > 0); type change resets dynamic fields to defaults | VUE-062, VUE-063, VUE-070 | Editor renders all fields; dynamic fields regenerate on type change; validation prevents invalid save; actions emit correctly |
| VUE-073 | done | Implement `modules/web_frontend/web/pages/OutputsPage.vue`: `PrimaryDetailLayout` with `OutputList` in primary, `OutputEditor` or `EmptyState` in detail; wires `useOutputs` composable; `onMounted(() => load())` | VUE-070, VUE-071, VUE-072 | Page renders list + editor; full CRUD flow works |
| VUE-074 | done | Create `modules/web_frontend/web/routes.ts` route contribution for Outputs: path `/settings/outputs`, meta (`pageId: settings.outputs`, `navRoot: root.settings`, `navLabel: Outputs`, `navOrder: 20`, `title: PicoLED — Outputs`), lazy component import of `OutputsPage.vue` | VUE-073, VUE-022 | Route discoverable by `gen_web_routes.py`; navigating to `/settings/outputs` renders Outputs page inside shell |
| VUE-075 | done | Unit tests for `useOutputs` composable | VUE-070 | Tests pass with mocked API; load/save/delete/select/create/discard flows verified |
| VUE-076 | done | Component tests for `OutputList`, `OutputEditor`, `OutputsPage` | VUE-073 | Tests pass; rendered output correct; event flows verified |
| VUE-077 | done | Manual smoke test: Outputs page loads, lists outputs, CRUD operations work against running device/native app | VUE-074 | All R4 requirements verified |

### 3B — Segments Page

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-080 | done | Implement `modules/web_frontend/web/composables/useSegments.ts`: reactive refs for `segments`, `outputs` (for run binding), `status`, `error`, `selectedKey`, `draft`, `draftMode`; async `load()` (parallel `getRenderingSegmentsOverview`, `getRenderingOutputs`); definition-only `save()`, `remove(key)`, `select(key)`, `startCreate()`, `discard()`, `patchDraft(patch)` | VUE-064, VUE-065 | Composable manages segment-definition lifecycle without mutating runtime state |
| VUE-081 | done | Implement `modules/web_frontend/web/pages/SegmentsPage/SegmentList.vue`: props `segments`, `selectedKey`; emits `select`, `create`; card per segment showing title, key, output binding summary, pixel coverage; selected card highlighted; icon-bearing "Add Segment" button | VUE-060, VUE-061 | List renders definition summaries |
| VUE-082 | done | Implement `modules/web_frontend/web/pages/SegmentsPage/SegmentEditor.vue`: title + key inputs; **runs editor** (list of output runs: output select dropdown, pixel start, pixel length, add/remove run with compact remove affordance); one show-on-home checkbox backed by segment-state existence only; summary line ("X run(s) · Y px"); icon-bearing action group (Save, Reset, Delete); validation (key + title required, at least one valid run, no overlapping runs on the same output) | VUE-062, VUE-063, VUE-080 | Editor is definition-focused and does not expose runtime palette/effect controls |
| VUE-083 | done | Implement `modules/web_frontend/web/pages/SegmentsPage.vue`: `PrimaryDetailLayout` with `SegmentList` in primary, `SegmentEditor` or `EmptyState` in detail; wires `useSegments`; `onMounted(() => load())` | VUE-080, VUE-081, VUE-082 | Page renders definition editing flow only |
| VUE-084 | done | Add Segments route contribution to `modules/web_frontend/web/routes.ts`: path `/settings/segments`, meta (`pageId: settings.segments`, `navLabel: Segments`, `navOrder: 30`) | VUE-083, VUE-022 | Navigating to `/settings/segments` renders Segments page inside shell |
| VUE-085 | done | Unit tests for `useSegments` composable | VUE-080 | Tests pass; all mutation paths verified |
| VUE-086 | done | Component tests for `SegmentList`, `SegmentEditor`, `SegmentsPage` | VUE-083 | Tests pass |
| VUE-088 | done | Bind the Segments page show-on-home checkbox to segment-state record existence only: checked means the segment has a render-state record, unchecked means no render-state record; save uses `upsertRenderingSegmentState` / `removeRenderingSegmentState`; do not expose palette/effect/runtime state editors | VUE-080, VUE-082 | Checkbox reflects render-state record existence and save toggles only that existence |
| VUE-089 | done | Normalize Outputs and Segments action icons: consistent icon size, stroke weight, spacing, and compact remove-run affordance across list create buttons and editor action buttons | VUE-071, VUE-072, VUE-081, VUE-082 | Icons read consistently across Outputs and Segments actions |
| VUE-087 | todo | Manual smoke test: Segments page full CRUD against running device/native app | VUE-084 | All R5 requirements verified |

Note: on the Segments page, show-on-home is defined as the existence or non-existence of the segment render-state record for that segment. The page still does not expose any other runtime state fields.

## Phase 4 — Home Page and Tools

### 4A — Home Page

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-110 | todo | Implement `modules/web_frontend/web/pages/HomePage.vue`: hero section (title "Overview", descriptive text, three primary action links: Scenes, Palettes, Segments); launch card grid (four cards: Scenes, Palettes, Segments, Outputs — each with title + description); direction section (design philosophy checklist); quick links (Settings index, Tools index, Render Stream) | VUE-049 | Home page renders all sections with correct links |
| VUE-111 | todo | Add Home route contribution to `modules/web_frontend/web/routes.ts`: path `/`, meta (`pageId: home`, `navRoot: root.home`, `navLabel: Home`, `navOrder: 10`, `title: PicoLED — Home`) | VUE-110 | Home page is the root landing page at `/`; navigates via router |
| VUE-112 | todo | Manual smoke test: Home page renders on all breakpoints, all links navigate correctly | VUE-111 | All R2 requirements verified |

### 4B — Tools Overview (Shell-Owned)

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-113 | done | Implement `web/src/shell/pages/ToolsOverview.vue`: shell-owned landing page at `/tools`; dynamically lists all module-contributed `root.tools` routes from the combined shell navigation data sorted by `navOrder`; card grid layout with `<router-link>` per sub-page; empty state when no tool sub-pages exist | VUE-049 | Tools overview renders card grid linking to all tool sub-pages; updates automatically when modules add new tool routes |
| VUE-114 | done | Register `/tools` route in `web/src/router/index.ts` as a shell-owned route (not via module route contribution pipeline): `{ path: '/tools', component: ToolsOverview, meta: { pageId: 'tools', navRoot: 'root.tools', navLabel: 'Tools', navOrder: 10 } }` | VUE-113 | Tools landing page always present regardless of module selection; navigating to `/tools` renders the overview |

### 4C — Palettes Tool

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-090 | todo | Implement `modules/palette_management/web/composables/usePalettes.ts`: reactive refs for `savedPalettes`, `builtinPalettes`, `homepagePaletteIds`, `status`, `error`, `selectedKey`, `selectedTab` (saved/animated), `draft`, `draftMode`; `load()` fetches `GET /api/palettes`, `GET /api/palettes/library`, and `GET /api/palettes/curation/homepage`; `save()` via `PUT /api/palettes/library/item`; `remove(key)` via `DELETE /api/palettes/library/item`; `duplicate(source)` creates new saved palette from source; `toggleCuration(key)` via `PUT /api/palettes/curation/homepage`; auto-generate ID from display name slug with conflict suffix | VUE-064, VUE-065 | Composable manages the saved stopped-palette library, built-in palette catalog projection, and homepage curation through the first-class palette management API from the dedicated palette-management module |
| VUE-091 | todo | Implement `modules/palette_management/web/pages/PalettesPage/PaletteList.vue`: tabbed primary region (Saved / Animated tabs); saved tab: card per palette with kind chip "Saved", curated badge, title, key, stop count, CSS gradient preview; animated tab: card per palette with kind chip "Animated", curated badge, title, key, parameter count, preview gradient; "Add Palette" button (saved tab only) | VUE-060, VUE-061 | Tabbed list renders both tabs with correct card content and gradient previews |
| VUE-092 | todo | Implement `modules/palette_management/web/pages/PalettesPage/PaletteEditor.vue` (saved): display name input; available checkbox (curation toggle); **stop list editor** (each stop: index 0–255 number input, color picker + hex text input, add/remove stop); live CSS gradient preview; auto-sort stops by index; action group (Save, Duplicate, Delete); validation (display name required, ≥1 stop, valid indices 0–255, valid 6-digit hex) | VUE-062, VUE-063, VUE-090 | Editor renders with stop list; gradient preview updates live; validation works |
| VUE-093 | todo | Implement `modules/palette_management/web/pages/PalettesPage/PaletteViewer.vue` (built-in, readonly): name, key, preview gradient, summary; available checkbox (curation toggle); parameter list (readonly); duplicate button | VUE-090 | Viewer renders readonly built-in palette; duplicate creates new saved draft |
| VUE-094 | todo | Implement `modules/palette_management/web/pages/PalettesPage.vue`: `PrimaryDetailLayout` with `PaletteList` in primary; detail shows `PaletteEditor` (saved selection), `PaletteViewer` (animated selection), or `EmptyState`; wires `usePalettes`; `onMounted(() => load())` | VUE-090 through VUE-093 | Page renders tabbed list + appropriate detail as a tool workflow inside the dedicated palette-management module |
| VUE-095 | todo | Add Palettes route contribution to `modules/palette_management/web/routes.ts`: path `/tools/palettes`, meta (`pageId: tools.palettes`, `navRoot: root.tools`, `navLabel: Palettes`, `navOrder: 30`) | VUE-094, VUE-022 | Navigating to `/tools/palettes` renders the palette-management module page inside the shell |
| VUE-096 | todo | Unit tests for `usePalettes` composable | VUE-090 | Tests pass; slug generation, conflict suffix, curation toggle verified |
| VUE-097 | todo | Component tests for `PaletteList`, `PaletteEditor`, `PaletteViewer`, `PalettesPage` | VUE-094 | Tests pass |
| VUE-098 | todo | Manual smoke test: Palettes page full CRUD + curation + duplicate against running device/native app | VUE-095 | All R6 requirements verified |

### 4D — Scenes Tool

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-100 | done | Implement `modules/scene_management/web/composables/useScenes.ts`: reactive refs for `scenes`, `effectCatalog`, `paletteCatalog`, `homepageSceneIds`, `status`, `error`, `selectedKey`, `selectedVisibilityFilter` (`all` / `curated` / `hidden`), `draft`, `draftMode`; `load()` fetches effect catalog + palette catalog + `GET /api/scenes/library` + `GET /api/scenes/curation/homepage` + `GET /api/scenes/lookups`; `save()` via `PUT /api/scenes/library/item`; `remove(key)` via `DELETE /api/scenes/library/item`; `duplicate(source)` creates new scene from source; `toggleCuration(key)` via `PUT /api/scenes/curation/homepage`; `setVisibilityFilter(filter)` and `reorderHomepageScene(key, toIndex)` mirror the palette manager UX; selection clears when filtered out; ID generation from display name slug with conflict suffix | VUE-064, VUE-065 | Composable manages the Scene library, homepage curation, visibility filtering, and homepage ordering through the first-class Scene management API from the dedicated scene-management module |
| VUE-101 | done | Implement `modules/scene_management/web/pages/ScenesPage/SceneList.vue`: single primary list with no separate curated section; visibility filter controls (`Curated`, `Hidden`, `All`); card per scene showing title, description, tag chips, stage count, curated badge, homepage position badge for curated scenes, and edge drag handle for homepage reorder; list sort is homepage display order first for curated scenes, then title alphabetically for non-curated scenes; "Add Scene" button | VUE-060, VUE-061 | List renders one combined scene list with homepage-first ordering, alphabetical fallback for non-curated scenes, and drag-handle reorder for curated scenes |
| VUE-102 | done | Implement abstract parameters sub-editor: add/remove parameters; each parameter: key input, label input, type select (Slider/Toggle/Lookup/Select), type-specific constraint fields (min/max/default for Slider, choices for Select, etc.) | VUE-062 | Parameter editor renders dynamic constraint fields based on type selection |
| VUE-103 | done | Implement stages sub-editor: add/remove stages; each stage: effect select dropdown (from effect catalog), parameter bindings editor (map each effect parameter to literal value input or abstract parameter reference select) | VUE-062, VUE-102 | Stage editor renders effect selection and parameter binding with source type toggle (literal/abstract) |
| VUE-104 | done | Implement `modules/scene_management/web/pages/ScenesPage/SceneEditor.vue`: display name input, description textarea, tags editor (comma-separated → canonical set); abstract parameters sub-editor (VUE-102); stages sub-editor (VUE-103); validation diagnostics with resolution notes; action group (Save, Duplicate, Delete); curation toggle; homepage order affordance for curated scenes consistent with the palette manager detail workflow | VUE-063, VUE-100, VUE-102, VUE-103 | Full scene editor renders; validation catches missing bindings and invalid parameters; curated scenes can be managed consistently with homepage ordering UX |
| VUE-105 | done | Implement `modules/scene_management/web/pages/ScenesPage.vue`: `PrimaryDetailLayout` with `SceneList` primary, `SceneEditor` or `EmptyState` detail; wires `useScenes`; `onMounted(() => load())`; no separate curated scene section in the primary pane | VUE-100, VUE-101, VUE-104 | Page renders the single-list scene workflow with visibility filtering, homepage-first ordering, and appropriate detail state inside the dedicated scene-management module |
| VUE-106 | done | Add Scenes route contribution to `modules/scene_management/web/routes.ts`: path `/tools/scenes`, meta (`pageId: tools.scenes`, `navRoot: root.tools`, `navLabel: Scenes`, `navOrder: 20`) | VUE-105, VUE-022 | Navigating to `/tools/scenes` renders the scene-management module page inside the shell |
| VUE-107 | done | Unit tests for `useScenes` composable | VUE-100 | Tests pass; abstract parameter + stage lifecycle, visibility filtering, selection clearing, curation toggle, and explicit homepage reorder are verified |
| VUE-108 | done | Component tests for `SceneList`, `SceneEditor`, abstract parameter and stage sub-editors, `ScenesPage` | VUE-105 | Tests pass; one-list ordering, drag-handle reorder, and no separate curated section are verified |
| VUE-109 | todo | Manual smoke test: Scenes page full CRUD + abstract parameters + stages + duplicate against running device/native app, including curated/hidden/all filtering and homepage-order drag-drop | VUE-106 | All R7 requirements verified, including single-list homepage curation and ordering UX |

### 4E — Settings Overview (Shell-Owned)

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-115 | done | Implement `web/src/shell/pages/SettingsOverview.vue`: shell-owned landing page at `/settings`; dynamically lists all module-contributed `root.settings` routes from the router table sorted by `navOrder`; card grid layout with `<router-link>` per sub-page; empty state when no settings sub-pages exist | VUE-049 | Settings overview renders card grid linking to all settings sub-pages; updates automatically when modules add new settings routes |
| VUE-116 | done | Register `/settings` route in `web/src/router/index.ts` as a shell-owned route (not via module route contribution pipeline): `{ path: '/settings', component: SettingsOverview, meta: { pageId: 'settings', navRoot: 'root.settings', navLabel: 'Settings', navOrder: 10 } }` | VUE-115 | Settings landing page always present regardless of module selection; navigating to `/settings` renders the overview |

### 4F — Render Stream Tool

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-120 | done | Implement `modules/render_stream/web/composables/useRenderStream.ts`: WebSocket client connecting to `ws://<host>/api/ws/render-state`; msgpack binary frame parsing (`{ type, sequence, segments: [{ segmentKey, nextEligibleFrameIndex, pixels: Uint8Array }] }`); auto-reconnect with 1s delay; reactive `connected`, `sequence`, `segments` refs; disconnect on composable cleanup | VUE-064 | Composable connects, parses frames, reconnects on disconnect from the dedicated render-stream module |
| VUE-121 | done | Implement `modules/render_stream/web/pages/RenderStreamPage.vue`: connection state display (connected/disconnected), frame sequence number, segment count, segment list (each: segment key, next frame index, pixel byte count); disconnect on `beforeunload` | VUE-120 | Page renders live render stream data |
| VUE-122 | done | Create `modules/render_stream/web/routes.ts` route contribution: path `/tools/render-stream`, meta (`pageId: tools.render-stream`, `navRoot: root.tools`, `navLabel: Render Stream`, `navOrder: 10`, `title: PicoLED — Render Stream`) | VUE-121, VUE-022 | Render stream route discoverable; navigates via router |
| VUE-123 | done | Unit tests for `useRenderStream` composable | VUE-120 | Tests pass with mocked WebSocket |
| VUE-124 | todo | Manual smoke test: Render stream page connects to live device, shows frame data | VUE-122 | All R8 requirements verified |

## Phase 5 — Verification and Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| VUE-130 | todo | Full smoke test: every page loads, renders, and is functional on all three breakpoints (desktop, tablet, phone) | VUE-077, VUE-087, VUE-098, VUE-109, VUE-112, VUE-116, VUE-124 | All pages verified on all breakpoints |
| VUE-131 | todo | API integration test: all CRUD flows work against running device and/or native app for every settings page | VUE-130 | Every mutation round-trips correctly |
| VUE-132 | todo | Payload audit: verify gzipped SPA JS + CSS bundle is under 200 KB budget (target ~61-71 KB) | VUE-130 | `vite build` output analyzed; SPA bundle under 200 KB gzipped |
| VUE-133 | todo | Accessibility audit: verify aria labels on power toggle, brightness slider label association, `aria-current="page"` on nav, `aria-expanded` on dock toggles, `aria-live="polite"` on notifications, sr-only utility on icon-only buttons, escape key dismisses panels | VUE-130 | All R11 requirements verified |
| VUE-134 | todo | Update `docs/usage/web-ui-authoring-guidance.md` to reflect Vue SFC component model, scoped styles, composable patterns | VUE-130 | Document accurately describes Vue authoring patterns |
| VUE-135 | todo | Update `docs/usage/settings-page-architecture.md` to reflect Vue composable + SFC page pattern | VUE-130 | Document accurately describes Vue settings page architecture |
| VUE-136 | todo | Update `docs/usage/web-ui-module-integration-architecture.md` to reflect SPA model with Vue Router, module route contributions via `routes.ts`, removed posthtml pipeline, Vue-owned shell rendering, `gen_web_routes.py` replacing page-inputs and navigation generators | VUE-130 | Document accurately describes new module integration model |
| VUE-137 | todo | Verify all Python generation tools work with new SPA model (`gen_web_routes.py`, `gen_web_module_aliases.py`, `gen_web_http_api.py`); confirm `gen_web_page_inputs.py` and `gen_web_navigation.py` are deleted | VUE-130 | All generators produce valid output; no regressions; old generators removed |
| VUE-138 | todo | Clean up orphaned generated files: remove any leftover `build-generated/pages/`, `build-generated/shell-pages/`, `page-inputs.generated.json`, `navigation.generated.json` if not already deleted in Phase 0 | VUE-130 | No orphaned build artifacts remain |
| VUE-138a | todo | Verify firmware SPA catch-all: HTTP server serves `index.html` for any GET not matching `/api/*`, `/ws/*`, or static file extensions; Vue Router handles client-side routing from there | VUE-130 | Direct navigation to any route (e.g. `/settings/outputs`) works without 404; browser refresh on sub-routes works |
| VUE-139 | todo | Final `vue-tsc --noEmit` type check passes with zero errors | VUE-130 | Type check clean |
| VUE-140 | todo | Full `vitest run` passes with zero failures | VUE-130 | All tests green |

---

## Sequencing Notes

- Phase 0 must complete entirely before any Vue code is written. No partial deletions — the old frontend is removed as a unit.
- Phase 1 (Shell) is the foundation. No page work begins until the shell renders on all breakpoints.
- Phase 2 (Shared Components) is extracted from anticipated Phase 3 needs. If a shared component turns out to be unnecessary, skip it and build page-local instead.
- Phase 3 settings pages are ordered **Outputs → Segments**. Phase 4 tool editors are ordered **Scenes → Palettes → Render Stream** or any other dependency-safe sequence the team prefers.
- Phase 4 (Home + Tools) can proceed in parallel with late Phase 3 work if desired.
- Phase 5 is the integration gate. All functional requirements (R1–R11) must be verified before the rewrite is considered complete.
- At any point during implementation, if a shared composable or component is needed by two or more consumers, extract it immediately rather than duplicating.

## Source References

- [../plan/architecture/vue-frontend-rewrite.md](../plan/architecture/vue-frontend-rewrite.md) — architecture and specification document
- [../../usage/settings-page-architecture.md](../../usage/settings-page-architecture.md) — page pattern reference (superseded by Vue patterns)
- [../../usage/web-ui-authoring-guidance.md](../../usage/web-ui-authoring-guidance.md) — UX rules reference (superseded by Vue patterns)
- [../../usage/web-ux-backend-contracts.md](../../usage/web-ux-backend-contracts.md) — backend contracts (unchanged)
- [../../usage/app-state-ownership.md](../../usage/app-state-ownership.md) — state ownership (unchanged)

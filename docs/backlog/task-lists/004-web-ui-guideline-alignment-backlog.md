# PicoLED Web UI Guideline Alignment Backlog

Purpose: audit the existing shared browser shell and the `web_frontend` module pages against `docs/usage/web-ui-authoring-guidance.md`, then track the focused remediation work needed to bring the current frontend into line with the documented component, labeling, action-button, and responsive-layout rules.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/web-ui-authoring-guidance.md`
- `docs/usage/web-ui-module-integration-architecture.md`
- `docs/usage/web-landing-page-ux-recommendations.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/backlog/task-lists/006-web-frontend-core-app-backlog.md`

## Current Audit Summary

The current frontend already follows part of the new guidance, but it does so inconsistently.

- The current shell and `web_frontend` pages are already built in the light DOM. No `attachShadow()` usage was found in the shared frontend or the `web_frontend` module pages, so there is no Shadow DOM removal phase to do.
- The project does not yet have a clear shared light-DOM custom-element layer for repeated UI behavior. `web/src/components/` is still effectively empty, and most repeated UI structures remain page-local HTML and CSS patterns.
- The shared shell in `web/include/app-shell.html` and `web/src/styles.css` already uses compact icon-led actions in the phone dock, but the compact dock still forces a single equal-width row and does not consistently expose tooltip-backed compact labels for phone-mode actions.
- The shared shell still uses several parallel desktop and compact control patterns that should be normalized into one documented action-button language rather than separate one-off button treatments.
- The `web_frontend` landing page in `modules/web_frontend/web/index.html` is still a minimal placeholder and does not yet establish the intended reusable component or section authoring pattern for future Home work.
- The `web_frontend` Scenes screen is the furthest from the new guidance. It still uses long labels such as `Add Scene` and `Save Scene`, does not use icons for its action buttons, and its phone breakpoint in `modules/web_frontend/web/scenes/page.css` forces action groups into a single column.
- The `web_frontend` Outputs screen also diverges noticeably. It still uses long button labels such as `Add output`, `Create output`, and `Inspect or edit`, has no icon-bearing action language, and mixes long helper descriptors directly into the primary form flow.
- Several record-management screens still blur the primary/detail contract by exposing too much information in the primary record cards and by making the detail area feel form-first instead of state-first.
- The newer primary/detail guidance now requires an explicit empty detail state and forbids unbound editors when no record is selected or being created. Existing record pages should now be reviewed against that rule directly.
- The primary record displays on several pages still carry too much duplicate or low-value information for a browsing surface. They should be reduced to identity, compact metadata, and only the small amount of state that actually helps selection.
- Record-creation entry points also need to be normalized. The newer guidance now treats `Add` as a primary-region collection action, not a detail-region action.
- The `web_frontend` Palettes and Segments screens are closer to the new guidance because they already use shorter button labels and icons, but both still need responsive cleanup so action rows do not degrade into rigid full-width single-column patterns on narrow screens.
- Phone-mode descriptor collapse is inconsistent across pages. Some pages hide too much content globally, while others still keep long explanatory text visible in places where it should become optional supporting copy.

## Scope

This backlog owns:

- shared shell alignment work under `web/include/` and `web/src/`,
- shared frontend component patterns for light-DOM custom elements when reuse is justified,
- `modules/web_frontend/web/` page markup, page styles, and page-local behavior changes needed to align with the UI guidance,
- responsive labeling, action-button, and action-group cleanup for existing pages.

This backlog does not own:

- backend contracts or transport changes,
- shell navigation policy redesign beyond what is needed to align current UI affordances with the guidance,
- implementation of future Home runtime workflows already tracked in `006-web-frontend-core-app-backlog.md`,
- generated `data/www/` output.

## Implementation Rules

- Keep the current framework-free Vite plus vanilla JavaScript architecture.
- Prefer light-DOM custom elements only when they encode reusable behavior or lifecycle that is currently duplicated across the shell and `web_frontend` pages.
- Do not add Shadow DOM for normal frontend work.
- Keep primary labels short and move explanatory copy into optional descriptors that can collapse on phone layouts.
- Keep action buttons icon-led where practical, with accessible names preserved when visible text collapses on compact layouts.
- Do not solve compact layout pressure by forcing action groups into a permanent single column or a permanent single row.
- Prefer shared action-button and action-group conventions before inventing page-specific exceptions.
- Treat Settings-style record pages as primary/detail layouts by default.
- Treat `Add` or equivalent record-creation entry as a primary-region collection action.
- Do not render an unbound detail editor when no record is selected or no explicit draft is active.
- Keep primary record cards scan-focused and relatively clutter free; move long descriptions, previews, validation detail, and other low-selection-value content into the detail region.

## Phase A - Shared Frontend Architecture And Primitives

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-01 | done | Audit the shared shell and `web_frontend` pages against the UI guidance | none | The repo has one explicit backlog document summarizing where the current shell and `web_frontend` module do and do not align with `docs/usage/web-ui-authoring-guidance.md` |
| WUI-02 | done | Define the shared light-DOM component adoption rules for repeated shell and module UI behavior | WUI-01 | The backlog and supporting docs identify which repeated UI behaviors should remain template fragments and which should become light-DOM custom elements or shared helpers, without introducing Shadow DOM |
| WUI-03 | done | Design one shared action-button and action-group pattern for the shell and `web_frontend` module pages | WUI-01 | The frontend has one documented pattern for icon placement, short labels, compact-mode label collapse, tooltip behavior, and wrapping action-group layout that page CSS can reuse instead of re-implementing independently |
| WUI-04 | done | Define the shared primary/detail record-editing pattern for Settings-style pages | WUI-01 | The frontend has one documented primary/detail pattern covering empty-state behavior, draft versus editing versus read-only detail states, collection-versus-detail action placement, primary-region `Add` entry, and uncluttered primary record displays that page implementations can follow consistently |
| WUI-21 | done | Add frontend test coverage for compact action labeling, primary/detail states, and responsive action-group behavior | WUI-02, WUI-03, WUI-04 | The frontend test suite covers the shared expectations for accessible compact buttons, descriptor collapse hooks, explicit empty detail states, and non-rigid action-group layout behavior at compact breakpoints |

## Phase B - Shared Shell Alignment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-05 | done | Refactor the compact shell dock so phone actions follow the documented icon-plus-tooltip pattern | WUI-03 | The compact dock actions in `web/include/app-shell.html` and `web/src/styles.css` preserve accessible names, expose compact tooltip sources where appropriate, and follow one consistent icon-led compact-action pattern |
| WUI-06 | done | Remove rigid single-row assumptions from compact shell utilities and compact navigation action groups | WUI-03, WUI-05 | The compact dock and compact menu actions can rebalance and wrap without depending on one permanent equal-width row or one permanent stacked column |
| WUI-07 | done | Normalize desktop shell control actions and compact shell actions onto one action language | WUI-03 | The desktop power and brightness controls, compact dock controls, and related shell actions share one coherent labeling and action treatment instead of separate ad hoc button conventions |
| WUI-08 | done | Reduce redundant shell descriptors and compact-panel labels that restate nearby context | WUI-01, WUI-05 | The shell keeps only the primary labels that are needed for understanding the control strip and compact panels, while optional supporting descriptors collapse cleanly on compact layouts |
| WUI-34 | done | Collapse shared shell responsive open-state handling into one explicit frame-mode model | WUI-05, WUI-06, WUI-08 | `web/src/shellRuntime.js` replaces the current parallel nav-open, more-open, and dock-panel coordination with one explicit shell-frame state model so compact navigation and compact utility panels cannot drift out of sync |
| WUI-35 | done | Reduce shell chrome fan-out by rendering desktop and compact status from one canonical shell projection | WUI-07, WUI-08 | Shared shell state in `web/src/shellRuntime.js` is derived once and applied through a smaller rendering seam instead of manually re-synchronizing many duplicate desktop and compact nodes with partially overlapping logic |
| WUI-36 | done | Simplify shell hydration so overview freshness and control state come from one authoritative source at a time | WUI-34, WUI-35 | `web/src/shellOverview.js` and shell hydration stop combining live runtime reads with session-cached control state as if both were equally current, and the shell presents one clear freshness story when data is cached, partial, or stale |
| WUI-37 | done | Trim shell root metadata helpers to one static lookup and fail-fast development behavior | WUI-34 | `web/src/shellRoots.js` stops rebuilding root lookups on each helper call, keeps root resolution logic minimal, and surfaces unknown root metadata clearly enough that shell-placement bugs do not degrade into silent fallback behavior |
| WUI-38 | done | Replace abstract shell-root taxonomy with the current top-level destinations the app actually exposes | WUI-37 | The shell navigation model stops carrying unused or aspirational root buckets such as legacy home/effects or library groupings when they do not correspond to active top-level application surfaces, and shared shell policy is defined from the real destination set the app currently exposes |
| WUI-39 | done | Move phone-nav and shell-area policy onto the concrete top-level destination model instead of a separate root indirection | WUI-37, WUI-38 | The build-time and runtime shell policy no longer depend on a second abstract `root.*` classification layer to decide bottom-nav versus more placement or settings-versus-primary treatment, reducing the chance that stale root metadata creates wrong navigation behavior |
| WUI-40 | done | Fail shell page generation when a top-level navigation destination cannot resolve to a real landing route | WUI-38 | `web/build/shellHtml.js` stops emitting shell destinations that fall back to `#` or other placeholder routes for missing root branches, and navigation build validation fails clearly when a declared top-level destination has no usable landing page |
| WUI-41 | done | Extract shell notifications into a shared light-DOM component with a narrow data contract | WUI-02, WUI-35 | Shell notification rendering and list lifecycle currently owned by `web/src/shellRuntime.js` move behind one light-DOM custom element or equally narrow shared component seam that can render both desktop and compact notification presentations without duplicating list-building logic |
| WUI-42 | done | Extract global light controls into a shared shell component seam instead of duplicating desktop and compact bindings | WUI-02, WUI-35, WUI-36 | The shell power toggle and brightness controls are owned by one reusable light-DOM component or similarly narrow behavior seam that centralizes label updates, input synchronization, and backend action flow across the desktop strip and compact dock surfaces |
| WUI-43 | done | Refactor the compact shell dock and panel surface into a dedicated light-DOM component boundary | WUI-02, WUI-34, WUI-35 | The compact shell dock, phone-more surface, and panel-title wiring stop being managed as scattered node references in `web/src/shellRuntime.js`, and instead live behind one light-DOM component boundary that still preserves shared shell styling and frame-mode coordination |

## Phase C - Shell Store State Cleanup

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-44 | done | Define the shell-owned store boundary and action model | WUI-34, WUI-35, WUI-36, WUI-41, WUI-42, WUI-43 | The shared shell has one explicit state-store boundary covering shell chrome state, frame mode, hydration status, and notification flow, with a documented action vocabulary that replaces ad hoc direct orchestration paths |
| WUI-45 | done | Refactor shell chrome and frame flow onto the shared state manager | WUI-44 | `web/src/shellRuntime.js` and the split shell modules stop coordinating flow primarily through direct imperative calls, and instead dispatch typed store actions that drive projection updates and frame-mode changes through one shared shell state owner |
| WUI-46 | done | Keep shell async effects narrow and explicit outside the store mutation path | WUI-44, WUI-45 | Shell hydration, polling refresh, and power or brightness write operations stay in effect helpers that dispatch success or failure actions into the shell store rather than mutating rendered shell state directly from async service code |
| WUI-47 | done | Replace ad hoc shell change payloads with typed state change events for shell-local subscribers | WUI-44, WUI-45 | The shell store exposes one typed state change event contract for shell-local subscribers, and shell components or helpers no longer depend on unstructured event payloads or implicit cross-module state assumptions |
| WUI-48 | done | Limit pub-sub usage to shell invalidation and cross-surface refresh signals | WUI-44, WUI-45, WUI-46 | Any introduced pub-sub or event-bus behavior is limited to typed invalidation and refresh signals, with shell flow control remaining traceable through store actions rather than open-ended event choreography |

## Phase D - Shared Page Workflow Primitive

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-49 | todo | Define the shared management-page workflow primitive boundary and ownership rules | WUI-04 | The frontend has one explicit primitive boundary for management-page workflows covering snapshot load, selection, create mode, draft state, save or delete lifecycle, banner state, and browser-side cache touchpoints without replacing device-owned truth with browser-global truth |
| WUI-50 | todo | Extract a reusable controller helper for selection, draft, mutation lifecycle, and shared cache access | WUI-49 | Outputs, segments, scenes, and palettes can share one browser-side workflow helper for common page control flow instead of each page hand-rolling selection, draft initialization, reset, save completion, deletion reconciliation, and basic cache read or write plumbing |
| WUI-51 | todo | Keep page workflow primitives aligned with page-local state, service-owned persistence seams, and the shared cache API | WUI-49, WUI-50 | The shared workflow helper does not become a global application store; management pages still keep drafts page-local, load through service seams, and use the shared cache API only as an acceleration layer where already justified instead of bespoke per-page cache wrappers |
| WUI-52 | todo | Add typed invalidation hooks so management pages can refresh related snapshots without broad global event choreography | WUI-49, WUI-50, WUI-51 | Shared workflow helpers can react to narrow typed invalidation signals such as saved palette, scene, output, or segment changes, and can invalidate or refresh shared-cache-backed snapshots without requiring direct page-to-page coupling or a generic browser event bus |
| WUI-53 | todo | Add tests that lock down the shared workflow primitive and cache-integration contract before page migrations | WUI-49, WUI-50, WUI-51 | The web test suite covers the shared workflow primitive expectations for selection state, explicit empty detail states, create mode, draft reset, save reconciliation, delete reconciliation, invalidation-driven refresh, and use of the shared cache API rather than bespoke cache glue |

## Phase E - `web_frontend` Module Root And Outputs

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-09 | todo | Refactor the `web_frontend` landing page into the default guideline-compliant page shape for future Home work | WUI-02, WUI-03 | `modules/web_frontend/web/index.html` and its supporting assets establish the intended section, descriptor, and action patterns for future Home work instead of remaining a placeholder message only |
| WUI-10 | todo | Rework the Outputs page action language around short icon-bearing actions | WUI-03 | `modules/web_frontend/web/settings/outputs/index.html` and `page.css` replace verbose button copy such as `Add output`, `Create output`, and `Inspect or edit` with a shorter, icon-led action system that still preserves accessible names |
| WUI-11 | todo | Split primary Outputs labels from optional helper descriptors and collapse optional copy on phone layouts | WUI-01, WUI-10 | The Outputs page keeps field labels and editor headings short, moves explanatory text into optional supporting descriptors, and hides only the optional descriptors at compact breakpoints |
| WUI-12 | todo | Make Outputs page action groups and section headers responsive without falling into one rigid axis | WUI-03, WUI-10 | The Outputs page header and editor action areas wrap or rebalance responsively instead of relying on a single row at wide widths and a forced single-column stack at narrow widths |
| WUI-22 | todo | Refactor the Outputs page to use an explicit empty detail state and no unbound editor | WUI-04, WUI-10 | The Outputs detail region shows an explicit empty state until the user selects or creates a record, and the page does not render a normal editor form bound only to placeholder or implicit default values |
| WUI-23 | todo | Reduce Outputs list-card clutter so the primary region stays selection-focused | WUI-04 | The Outputs primary list keeps record cards to identity plus compact selection-relevant metadata and moves low-value explanatory or structural detail into the detail region |
| WUI-30 | todo | Move the Outputs create-entry CTA fully into the primary region | WUI-04, WUI-10 | The Outputs page exposes `Add` as a primary-region collection action and does not rely on the detail region to advertise record creation entry |

## Phase F - `web_frontend` Scenes Alignment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-13 | todo | Replace verbose Scenes action labels with short icon-bearing actions across library, editor, and stage controls | WUI-03 | `modules/web_frontend/web/settings/scenes/index.html` and `page.css` use short labels such as `Add`, `Save`, `Copy`, `Remove`, `Up`, and `Down` with icons and preserved accessible names instead of the current text-only long-form button labels |
| WUI-14 | todo | Break up long Scenes explanatory copy into primary headings plus optional descriptors | WUI-01, WUI-13 | The Scenes page hero, section headers, and inspector copy stop repeating context in every adjacent paragraph, and optional descriptors collapse on phone layouts without removing primary meaning |
| WUI-15 | todo | Refactor Scenes compact-breakpoint action groups so they wrap instead of forcing a single column | WUI-03, WUI-13 | The phone breakpoint in `modules/web_frontend/web/scenes/page.css` no longer forces every `.scenes-actions` cluster into one column, and stage-row actions can rebalance in wrapped clusters |
| WUI-16 | todo | Identify repeated Scenes UI behaviors that should become shared light-DOM components or helpers | WUI-02, WUI-13 | Repeated Scenes patterns such as stage-item actions, inspector header states, or validation callouts are either intentionally kept local or extracted into a documented shared light-DOM component/helper pattern |
| WUI-24 | todo | Refactor the Scenes detail region so it is explicitly state-driven rather than always form-dominant | WUI-04, WUI-13 | The Scenes page clearly distinguishes empty, draft, editing, and read-only or derived-detail states, and it does not present an unbound editor when no record is being created or edited |
| WUI-25 | todo | Reduce Scenes library-card clutter so the primary region emphasizes identity and selection | WUI-04, WUI-14 | The Scenes primary list avoids mini-dashboard cards, keeps only selection-relevant metadata in the collection items, and moves verbose summaries or structural detail into the detail region |
| WUI-31 | todo | Keep the Scenes create-entry CTA in the primary region rather than the detail action row | WUI-04, WUI-13 | The Scenes page enters record creation from the library header area, and the detail action row remains focused on the currently active draft or selected record lifecycle |

## Phase G - `web_frontend` Palettes And Segments Alignment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-17 | todo | Trim redundant descriptor copy on the Palettes page and keep only optional supporting text collapsible on phone | WUI-01, WUI-03 | `modules/web_frontend/web/settings/palettes/index.html` distinguishes primary labels from secondary descriptors and does not globally hide more copy than necessary on compact layouts |
| WUI-18 | todo | Refactor Palettes mobile action rows and stop-row actions to wrap cleanly without full-width forced stacking | WUI-03, WUI-17 | Palette inspector actions, card actions, and stop-row actions remain readable on narrow screens without defaulting to rigid one-column button stacks |
| WUI-19 | todo | Refactor Segments mobile action rows and run-row actions to follow the shared wrapping action-group pattern | WUI-03 | `modules/web_frontend/web/settings/segments/index.html` and `page.css` keep action clusters flexible on phone layouts instead of forcing footer and run-row actions to full-width single-column treatments |
| WUI-20 | todo | Reduce redundant Segments descriptor copy while preserving important topology and active-state context | WUI-01, WUI-19 | The Segments page preserves the necessary distinction between definition editing and active membership while collapsing optional supporting descriptors on phone layouts |
| WUI-26 | todo | Refactor the Palettes detail region to honor explicit empty, draft, editing, and read-only states | WUI-04, WUI-17 | The Palettes page shows an explicit empty detail state when nothing is selected, preserves a real draft state for creation, and keeps read-only built-in entries from looking like normal editable forms |
| WUI-27 | todo | Reduce Palettes primary-card clutter to identity, compact metadata, and selection-relevant status | WUI-04, WUI-17 | The Palettes primary list removes low-selection-value explanatory content and keeps collection items focused on title, kind, compact status, and lightweight actions |
| WUI-28 | todo | Refactor the Segments detail region so no unbound editor appears before selection or explicit create flow | WUI-04, WUI-20 | The Segments page uses an explicit empty detail state when nothing is selected and only renders a bound editor when the user has selected a definition or started a new one |
| WUI-29 | todo | Reduce Segments primary-card clutter while preserving the minimum active-state context needed for selection | WUI-04, WUI-20 | The Segments primary list keeps record cards scan-friendly and selection-focused, retaining only the compact metadata needed to choose a segment and moving longer structural or warning detail out of the collection card |
| WUI-32 | todo | Keep the Palettes create-entry CTA in the primary region and out of detail lifecycle actions | WUI-04, WUI-17 | The Palettes page keeps `Add` in the collection header area so creation entry is clearly owned by the primary region |
| WUI-33 | todo | Keep the Segments create-entry CTA in the primary region and out of detail lifecycle actions | WUI-04, WUI-20 | The Segments page keeps `Add` in the collection header area so the detail region remains focused on the selected or newly created definition |

## Suggested Execution Order

- Start with the shared action-button, action-group, and primary/detail patterns because the page-level cleanup depends on those rules being explicit first.
- Fix the shared shell next so compact interaction rules stop drifting before more page work lands.
- Land the shell store cleanup before broad management-page workflow refactors so the shared shell flow-control model stabilizes before more page-local controllers are introduced or simplified.
- Land the shared page workflow primitive before page-by-page outputs, scenes, palettes, and segments rewrites so the common draft, selection, and mutation lifecycle can be reused instead of reintroduced independently.
- Address Outputs and Scenes before Palettes and Segments because they currently have the biggest gap from the documented guidance, especially around explicit empty-detail states and cluttered primary-region content.
- Leave larger Home implementation work to `006-web-frontend-core-app-backlog.md`, but use this backlog to establish the UI authoring baseline that Home should inherit.
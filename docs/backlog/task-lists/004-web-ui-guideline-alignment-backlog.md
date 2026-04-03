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

## Phase A - Shared Frontend Architecture And Primitives

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-01 | done | Audit the shared shell and `web_frontend` pages against the UI guidance | none | The repo has one explicit backlog document summarizing where the current shell and `web_frontend` module do and do not align with `docs/usage/web-ui-authoring-guidance.md` |
| WUI-02 | todo | Define the shared light-DOM component adoption rules for repeated shell and module UI behavior | WUI-01 | The backlog and supporting docs identify which repeated UI behaviors should remain template fragments and which should become light-DOM custom elements or shared helpers, without introducing Shadow DOM |
| WUI-03 | todo | Design one shared action-button and action-group pattern for the shell and `web_frontend` module pages | WUI-01 | The frontend has one documented pattern for icon placement, short labels, compact-mode label collapse, tooltip behavior, and wrapping action-group layout that page CSS can reuse instead of re-implementing independently |
| WUI-04 | todo | Add frontend test coverage for compact action labeling and responsive action-group behavior | WUI-02, WUI-03 | The frontend test suite covers the shared expectations for accessible compact buttons, descriptor collapse hooks, and non-rigid action-group layout behavior at compact breakpoints |

## Phase B - Shared Shell Alignment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-05 | todo | Refactor the compact shell dock so phone actions follow the documented icon-plus-tooltip pattern | WUI-03 | The compact dock actions in `web/include/app-shell.html` and `web/src/styles.css` preserve accessible names, expose compact tooltip sources where appropriate, and follow one consistent icon-led compact-action pattern |
| WUI-06 | todo | Remove rigid single-row assumptions from compact shell utilities and compact navigation action groups | WUI-03, WUI-05 | The compact dock and compact menu actions can rebalance and wrap without depending on one permanent equal-width row or one permanent stacked column |
| WUI-07 | todo | Normalize desktop shell control actions and compact shell actions onto one action language | WUI-03 | The desktop power and brightness controls, compact dock controls, and related shell actions share one coherent labeling and action treatment instead of separate ad hoc button conventions |
| WUI-08 | todo | Reduce redundant shell descriptors and compact-panel labels that restate nearby context | WUI-01, WUI-05 | The shell keeps only the primary labels that are needed for understanding the control strip and compact panels, while optional supporting descriptors collapse cleanly on compact layouts |

## Phase C - `web_frontend` Module Root And Outputs

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-09 | todo | Refactor the `web_frontend` landing page into the default guideline-compliant page shape for future Home work | WUI-02, WUI-03 | `modules/web_frontend/web/index.html` and its supporting assets establish the intended section, descriptor, and action patterns for future Home work instead of remaining a placeholder message only |
| WUI-10 | todo | Rework the Outputs page action language around short icon-bearing actions | WUI-03 | `modules/web_frontend/web/settings/outputs/index.html` and `page.css` replace verbose button copy such as `Add output`, `Create output`, and `Inspect or edit` with a shorter, icon-led action system that still preserves accessible names |
| WUI-11 | todo | Split primary Outputs labels from optional helper descriptors and collapse optional copy on phone layouts | WUI-01, WUI-10 | The Outputs page keeps field labels and editor headings short, moves explanatory text into optional supporting descriptors, and hides only the optional descriptors at compact breakpoints |
| WUI-12 | todo | Make Outputs page action groups and section headers responsive without falling into one rigid axis | WUI-03, WUI-10 | The Outputs page header and editor action areas wrap or rebalance responsively instead of relying on a single row at wide widths and a forced single-column stack at narrow widths |

## Phase D - `web_frontend` Scenes Alignment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-13 | todo | Replace verbose Scenes action labels with short icon-bearing actions across library, editor, and stage controls | WUI-03 | `modules/web_frontend/web/settings/scenes/index.html` and `page.css` use short labels such as `Add`, `Save`, `Copy`, `Remove`, `Up`, and `Down` with icons and preserved accessible names instead of the current text-only long-form button labels |
| WUI-14 | todo | Break up long Scenes explanatory copy into primary headings plus optional descriptors | WUI-01, WUI-13 | The Scenes page hero, section headers, and inspector copy stop repeating context in every adjacent paragraph, and optional descriptors collapse on phone layouts without removing primary meaning |
| WUI-15 | todo | Refactor Scenes compact-breakpoint action groups so they wrap instead of forcing a single column | WUI-03, WUI-13 | The phone breakpoint in `modules/web_frontend/web/scenes/page.css` no longer forces every `.scenes-actions` cluster into one column, and stage-row actions can rebalance in wrapped clusters |
| WUI-16 | todo | Identify repeated Scenes UI behaviors that should become shared light-DOM components or helpers | WUI-02, WUI-13 | Repeated Scenes patterns such as stage-item actions, inspector header states, or validation callouts are either intentionally kept local or extracted into a documented shared light-DOM component/helper pattern |

## Phase E - `web_frontend` Palettes And Segments Alignment

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| WUI-17 | todo | Trim redundant descriptor copy on the Palettes page and keep only optional supporting text collapsible on phone | WUI-01, WUI-03 | `modules/web_frontend/web/settings/palettes/index.html` distinguishes primary labels from secondary descriptors and does not globally hide more copy than necessary on compact layouts |
| WUI-18 | todo | Refactor Palettes mobile action rows and stop-row actions to wrap cleanly without full-width forced stacking | WUI-03, WUI-17 | Palette inspector actions, card actions, and stop-row actions remain readable on narrow screens without defaulting to rigid one-column button stacks |
| WUI-19 | todo | Refactor Segments mobile action rows and run-row actions to follow the shared wrapping action-group pattern | WUI-03 | `modules/web_frontend/web/settings/segments/index.html` and `page.css` keep action clusters flexible on phone layouts instead of forcing footer and run-row actions to full-width single-column treatments |
| WUI-20 | todo | Reduce redundant Segments descriptor copy while preserving important topology and active-state context | WUI-01, WUI-19 | The Segments page preserves the necessary distinction between definition editing and active membership while collapsing optional supporting descriptors on phone layouts |

## Suggested Execution Order

- Start with the shared action-button and action-group pattern because the shell, Outputs, and Scenes pages all depend on it.
- Fix the shared shell next so compact interaction rules stop drifting before more page work lands.
- Address Outputs and Scenes before Palettes and Segments because they currently have the biggest gap from the documented guidance.
- Leave larger Home implementation work to `006-web-frontend-core-app-backlog.md`, but use this backlog to establish the UI authoring baseline that Home should inherit.
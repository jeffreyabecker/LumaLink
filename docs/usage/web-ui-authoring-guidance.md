# Web UI Authoring Guidance

## Purpose

This document captures frontend authoring rules for PicoLED UI work that are specific to component structure, responsive labeling, and action layout.

It complements:

- [app-state-ownership.md](./app-state-ownership.md)
- [web-ui-module-integration-architecture.md](./web-ui-module-integration-architecture.md)
- [web-landing-page-ux-recommendations.md](./web-landing-page-ux-recommendations.md)
- [07-web-and-http.md](../vision-plan/07-web-and-http.md)

## Core Position

- Prefer framework-free browser primitives.
- Prefer web components when a UI element has a clear reusable behavior or lifecycle.
- Do not use Shadow DOM for normal PicoLED UI components.
- Keep component DOM in the light DOM so shared shell and page CSS can style the full surface consistently.
- Prefer semantic HTML inside components rather than div-heavy wrappers.

For this project, "web component" usually means a custom element that owns behavior, state wiring, and template stamping without introducing style isolation.

## 1. Component Model

Prefer a custom element when the UI block has one or more of these properties:

- repeated across pages or modules,
- needs setup and teardown behavior,
- binds to a stable backend or shell contract,
- benefits from a narrow public attribute or property surface.

Do not create a custom element when a plain template fragment or a small page-local helper is enough.

### Light DOM Rule

- Render component markup into the element itself or into normal descendants.
- Do not attach a shadow root unless a specific requirement makes it unavoidable.
- Assume shared shell CSS, page CSS, and utility selectors must continue to work across component boundaries.
- Component styling should therefore be opt-in, class-based, and compatible with the surrounding document cascade.

This rule exists so shell-level layout, responsive visibility rules, and module-level styling continue to behave predictably without duplicated style systems.

## 2. Labels And Descriptors

- Avoid redundant labels.
- Do not repeat the same noun in a section heading, field label, helper text, and button text unless each occurrence adds new meaning.
- If a nearby heading or group title already establishes context, keep local labels short.
- Prefer one primary visible label plus only the minimum supporting descriptor needed to disambiguate the action or value.

Optional descriptors should collapse earlier than primary labels.

- On phone layouts, hide optional descriptors by default.
- Keep the primary label or value visible.
- Do not let descriptive subtext force multi-line controls when the same context is already clear from the surrounding section.

Examples:

- Prefer `Save` over `Save Settings` when the surrounding panel already establishes that the user is editing settings.
- Prefer `Segments` as the section title and avoid repeating `Segment` in every adjacent helper line unless the text adds meaning that is not already obvious.

## 3. Action Buttons

Action buttons should be compact and quickly scannable.

- Use short action names.
- Include an icon when the action is primary, repeated, or part of a compact action cluster.
- Keep the icon supportive, not cryptic. The text remains the canonical label on larger layouts.
- Prefer verb-first labels where possible, such as `Save`, `Apply`, `Add`, `Clone`, `Reset`, or `Remove`.

### Phone Mode

- On phone layouts, reduce action button text to tooltip-only presentation when space is tight.
- Keep the icon visible.
- Preserve an accessible name with `aria-label` and keep a tooltip source such as `title` when appropriate.
- Do not depend on hover alone for meaning. The icon and accessible label must still make the action understandable on touch devices.

The goal is visual compaction, not removing the action's identity.

## 4. Action Group Layout

Groups of action buttons must stay flexible.

- Do not force action groups into a permanent single row.
- Do not force action groups into a permanent single column.
- Use wrapping flex or responsive grid layouts so the group can rebalance based on available width.
- Let button groups expand into multiple columns on wider layouts and wrap naturally on narrower layouts.
- Avoid brittle width assumptions that make one long label break the whole group.

The intended behavior is:

- desktop: actions may sit in a row or multi-column cluster,
- tablet: actions may wrap into two lines or a compact grid,
- phone: actions may become icon-led wrapped chips or compact buttons without collapsing the entire group into one rigid stack unless the task truly demands it.

## 5. Authoring Checklist

When implementing or reviewing a PicoLED frontend surface, check these questions:

- Should this be a plain template fragment, or does it genuinely benefit from becoming a custom element?
- If it is a custom element, can it stay entirely in the light DOM?
- Are any labels repeated unnecessarily across heading, control, helper text, and action text?
- Are optional descriptors hidden at phone breakpoints?
- Do action buttons use short labels and meaningful icons?
- In phone mode, do button labels collapse without losing accessible names?
- Can action groups wrap both horizontally and vertically instead of being locked to one axis?

## Implementation Default

Unless a specific UI task says otherwise, new PicoLED frontend work should default to:

- semantic HTML,
- template cloning for repeated structure,
- custom elements for reusable behavior,
- light DOM rendering,
- short action labels with icons,
- phone-first descriptor reduction,
- responsive wrapping action layouts.
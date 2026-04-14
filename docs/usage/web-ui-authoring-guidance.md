# Web UI Authoring Guidance

## Purpose

This document captures frontend authoring rules for LumaLink UI work that are specific to component structure, responsive labeling, and action layout.

It complements:

- [app-state-ownership.md](./app-state-ownership.md)
- [web-ui-module-integration-architecture.md](./web-ui-module-integration-architecture.md)
- [web-landing-page-ux-recommendations.md](./web-landing-page-ux-recommendations.md)
- [07-web-and-http.md](../vision-plan/07-web-and-http.md)

## Core Position

- Prefer framework-free browser primitives.
- Prefer web components when a UI element has a clear reusable behavior or lifecycle.
- Do not use Shadow DOM for normal LumaLink UI components.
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

## 5. Primary Detail Record Editing

Many LumaLink management pages are record editors: the user browses a collection on one side and edits the selected record on the other.

The default pattern for that work should be a primary/detail layout.

- The primary region owns browsing, summary, and selection.
- The detail region owns inspection, editing, and record-specific actions.
- The layout should make it obvious which record is selected and whether the detail region is showing an empty state, a draft, a saved record, or a read-only record.
- Do not render an unbound editor in the detail region when no record is selected or being created.

This pattern already fits pages such as palettes, segments, scenes, and outputs, and should be treated as the baseline for future Settings-style record management screens.

### Primary Region Rules

The primary region is the list or library side.

- Show one clear collection title and one short supporting descriptor when needed.
- Keep collection actions near the collection title, usually as a short `Add` or `Refresh` cluster.
- The "add record" CTA belongs in the primary region, not the detail region.
- Each record row or card should emphasize identity first: title, key, kind, or state summary.
- Record rows should expose only the high-frequency secondary actions that are safe to perform from the collection view, such as `Inspect`, `Open`, or a simple availability toggle.
- Do not turn each record row into a dense toolbar. Most editing actions belong in the detail region.

Keep the primary record display relatively clutter free.

- Treat the primary region as a browsing and selection surface first, not as a compressed full-detail inspector.
- Do not repeat details in the primary card that are already obvious from the collection title, active filters, adjacent badges, or the selected detail pane.
- Prefer one title, one compact metadata line or chip cluster, and at most one short state or summary line.
- Move long descriptions, low-frequency diagnostics, derived previews, validation detail, and secondary explanatory copy out of the primary record card unless they are required for scan-time selection.
- If a piece of information does not help the user choose a record quickly, it probably belongs in the detail region instead.
- If the same fact appears in both a badge and a sentence, keep the clearer one and remove the duplicate.

Primary records should earn additional content.

- Show more than the minimal identity block only when the added content changes selection decisions.
- Prefer compact counts, chips, and short summaries over stacked paragraphs.
- Avoid rendering multiple paragraphs, repeated headings, or long helper text inside collection cards by default.

### Detail Region Rules

The detail region is the inspector or editor side.

- The detail header should show the current record identity and one compact state indicator such as `New draft`, `Saved`, `Read-only`, or `Needs attention`.
- Keep the header title short. The page context already explains what kind of record is being edited.
- Put explanatory text below the title only when the current record state actually needs clarification.
- The detail body should group fields by editing task, not by arbitrary card boundaries.
- Reserve heavier callouts or framed surfaces for validation, preview, or derived output, not for every ordinary field group.
- If no record is selected, show an explicit empty state instead of a live form bound to placeholder or implicit default values.

### Detail State Model

Primary/detail pages should usually support four explicit detail states:

- `empty`: no record is selected yet.
- `draft`: the user is creating a new record.
- `editing`: the user is editing a mutable existing record.
- `readonly`: the selected record can be inspected but not edited.

Those states should be visually obvious from the detail header and body structure.

- `empty` should use a concise empty-state message with one obvious next action.
- `empty` must not expose a normal editable form whose fields are not yet bound to a real record or explicit draft.
- `draft` should bias toward creation language such as `New` or `Create`, but action labels should still stay short, such as `Save` rather than `Save record`.
- `editing` should show the saved identity and the normal edit actions.
- `readonly` should remove or disable edit-only controls instead of leaving the user to infer immutability from a paragraph of text.

### Action Placement

Primary/detail editing works best when actions are grouped by scope.

- Collection-level actions belong in the primary region header.
- Entering a create flow is a collection-level action, so `Add` belongs with the primary-region controls rather than inside the detail-pane action row.
- Record-structure actions belong near the subsection they affect, such as `Add stop`, `Add run`, or `Add stage`.
- Record-lifecycle actions such as `Save`, `Reset`, `Copy`, and `Delete` belong in the detail region action group.
- Preview, validation, or runtime-derived actions should sit with the preview or derived section they affect, not in the main record-lifecycle row unless they are part of the normal save flow.

Keep the detail action group predictable.

- Primary action first.
- Neutral recovery actions such as `Reset` next.
- Duplication or cloning next.
- Destructive action last.

### Labels And Copy In Editors

Primary/detail editors often accumulate too much explanatory copy. Resist that.

- Let the page title explain the page.
- Let the detail header explain the selected record.
- Let field labels explain the fields.
- Use helper text only when the user needs information that is not already implied by the page, section, or field name.

Good primary/detail copy is layered:

- collection title: what set the user is browsing,
- detail title: which record is selected,
- section title: which part of the record is being edited,
- field label: what this input changes,
- optional helper text: the one extra detail the user cannot infer.

If two adjacent layers say the same thing, remove one.

### Record Rows And Cards

Collection items should be scan-friendly and selection-friendly.

- Use one stable title line.
- Use one compact metadata line or chip cluster for key facts.
- Keep selection affordances and lightweight toggles near the identity, not buried in the footer.
- Keep footer actions short and few.
- Avoid duplicating the same state in badge, helper text, and button label at once.
- Avoid turning each row or card into a mini dashboard.
- Keep long-form summaries, verbose warnings, and detailed structural breakdowns out of the collection item unless they are the main reason a user would choose one record over another.

### Compact Breakpoint Behavior

On narrower layouts, primary/detail should collapse without losing the distinction between browsing and editing.

- The primary region should remain the browsing entry point.
- The detail region should remain the editing surface.
- Do not merge both concerns into one visually ambiguous stack of cards.
- When the two regions stack vertically, keep the selected-record context visible at the top of the detail region.
- Hide optional descriptors earlier than labels, values, and state chips.
- Let action groups wrap before turning them into full-width single-column stacks.
- Even on phone layouts, the empty detail state should stay an empty state, not a detached unbound editor shown below the list by default.

On phone layouts, the user should still be able to understand three things immediately:

- what collection they are in,
- which record is selected,
- which actions affect the collection versus the selected record.

### Implementation Default For Settings-Style Editors

Unless a page has a strong reason to diverge, LumaLink record-management pages should default to:

- a collection pane or region for browsing and selection,
- an `Add` or equivalent create-entry CTA in the primary region,
- a detail pane or region for inspection and editing,
- an explicit empty state for no selection,
- no unbound editor rendered in the detail region unless the user has explicitly entered a create or edit flow,
- an explicit draft or read-only state when relevant,
- subsection-local add actions,
- one predictable record-lifecycle action row,
- compact-breakpoint wrapping instead of rigid stacked action columns.

## 6. Authoring Checklist

When implementing or reviewing a LumaLink frontend surface, check these questions:

- Should this be a plain template fragment, or does it genuinely benefit from becoming a custom element?
- If it is a custom element, can it stay entirely in the light DOM?
- If this page edits records, is it using a clear primary/detail split between browsing and editing?
- Does the detail region make its state obvious: empty, draft, editing, or read-only?
- Are collection actions separated from selected-record actions?
- Are any labels repeated unnecessarily across heading, control, helper text, and action text?
- Are optional descriptors hidden at phone breakpoints?
- Do action buttons use short labels and meaningful icons?
- In phone mode, do button labels collapse without losing accessible names?
- Can action groups wrap both horizontally and vertically instead of being locked to one axis?

## Implementation Default

Unless a specific UI task says otherwise, new LumaLink frontend work should default to:

- semantic HTML,
- template cloning for repeated structure,
- custom elements for reusable behavior,
- light DOM rendering,
- primary/detail layout for record-management pages,
- short action labels with icons,
- phone-first descriptor reduction,
- responsive wrapping action layouts.

# Web Landing Page UX Recommendations

## Purpose

This note reviews the observed WLED landing page at `http://wled-wall-art.home.arpa/` and proposes a clearer default landing-page direction for PicoLED.

The goal is not to copy WLED's main screen. The goal is to define:

- which functions belong in shared app chrome,
- whether PicoLED is a good fit for a more modern navigation model,
- which backend capabilities are still missing for a good shell and landing page,
- what the default landing page should and should not do,
- how composite effects should relate to the main frontend experience.

This note should be read alongside:

- [docs/usage/app-state-ownership.md](../usage/app-state-ownership.md)
- [docs/usage/web-ux-backend-contracts.md](../usage/web-ux-backend-contracts.md)
- [docs/usage/web-ui-module-integration-architecture.md](../usage/web-ui-module-integration-architecture.md)
- [docs/vision-plan/07-web-and-http.md](../vision-plan/07-web-and-http.md)
- [docs/vision-plan/08-control-interfaces.md](../vision-plan/08-control-interfaces.md)

## Short Answer

- The current WLED landing page is confusing because it mixes global state, segment editing, effect browsing, preset workflows, diagnostics, and multi-instance controls into one surface.
- PicoLED should treat the landing page as an overview and launch surface, not as the full control editor.
- PicoLED should keep a responsive shell, but compact breakpoints should default to a shell-owned utility-first mobile action dock, not a conventional persistent navigation bar, because Home is supposed to be a curated low-noise launch surface.
- A small set of elements should stay globally present: device identity, runtime status, override/conflict banner, primary navigation, power, and master brightness.
- The current shell now uses a short-lived cached bootstrap, targeted refresh after local writes, and lightweight polling so healthy-state collapse can stay frontend-owned without adding a dedicated shell-status projection.
- Composite effect browsing should feel first-class in the main frontend, while composite authoring should remain an advanced tool.

## Current Shell Concerns And Revised Direction

The first shell pass proved some useful things, but it also exposed a few incorrect assumptions.

### 1. Compact breakpoints should use an action dock, not a navigation bar

The current phone bottom navigation consumes persistent space even though PicoLED's mobile Home goal is a curated launch screen with very little actual navigation demand. Tablet should follow the same utility-first rule so the compact shell does not split into two unrelated interaction models.

The better rule is:

- keep navigation available,
- do not keep it visually dominant when the user is primarily controlling the device,
- treat the compact-breakpoint bottom edge as a shell-owned mobile action dock for the highest-frequency utilities.

That means compact-breakpoint route switching should become less structural and the bottom edge should focus on immediate utility.

- Home should prioritize status, power, brightness, active-now summary, and curated launch actions.
- Lower-frequency route switching should prefer a shell-owned Menu panel rather than a permanently reserved row of destinations.
- The resting dock should stay calm and legible, while secondary controls open compact upward mini-panels.

The default dock model should be:

- `Power`: direct toggle.
- `Brightness`: opens a compact vertical slider panel.
- `Status`: opens an exception-only status panel.
- `Menu`: opens destinations and secondary shell actions.

Breakpoint rules for that model should be:

- Phone: use the utility-first dock as the primary bottom-edge shell affordance.
- Tablet: use the same utility-first dock so compact layouts keep one interaction model.
- Desktop: do not render the dock, but always show the same power, brightness, status, and menu-entry information in the header.

The global shell policy for that dock should be:

- `utility-first`: the default compact-breakpoint mode. Show the full dock with `Power`, `Brightness`, `Status`, and `Menu`.
- `contextual`: keep the same four functions reachable, but allow the shell to tighten labels, reduce visual prominence, or bias the presented panel toward the current task when more content room is needed.
- `minimized`: allow the shell to reduce the resting dock footprint when space is extremely constrained, but do not remove access to power, brightness, status exceptions, or menu-owned navigation.
- Desktop mirroring is always on. Desktop layouts should not render the dock itself, but they should always expose the same power, brightness, status, and menu-entry information in the header chrome.

These are global shell modes, not page-owned widgets. Pages may request the shell's documented dock mode, but they should not invent their own bottom-edge interaction model.

Current implementation notes:

- The shared `app-shell` template now renders one compact dock with four resting actions: `Power`, `Brightness`, `Status`, and `Menu`.
- `Power` is a direct shell-owned toggle, while `Brightness`, `Status`, and `Menu` all open one shared upward panel surface rather than separate floating widgets.
- The `Brightness` panel reuses the same global-light contract as the desktop control strip, the `Status` panel mirrors the simplified shell diagnostics, and the `Menu` panel owns compact-breakpoint route launching.
- The older phone-only destination strip is no longer the primary compact navigation pattern. Route-destination placement remains shell metadata, but the compact runtime interaction model is the dock plus Menu panel.

### 2. The shell needs flatter visual hierarchy

The current shell has too many visible frames inside frames: shell chrome, control-strip grouping, page sections, and card-level headers can stack into a matryoshka-doll layout that spends more space explaining containers than showing content.

PicoLED should adopt a flatter surface model.

- Use one strong shell frame, not repeated ornamental framing at every level.
- Prefer spacing, alignment, and typography to communicate grouping before adding bordered or filled containers.
- Only add a card when the content needs independent interaction, collapse, alert treatment, or contrast from surrounding content.
- Avoid card-inside-card patterns unless the inner region introduces a genuinely different task or state.
- On phones, bias toward full-width sections and direct action rows instead of nested panels.

Anti-nesting rules for shell-owned and page-owned surfaces should be:

- The shell template already provides the primary frame through the shared page container, so a page should default to flow-layout sections inside that container rather than wrapping the whole page in another visual shell.
- A section earns a card only when it contains its own interaction boundary, expansion state, alert state, or materially different background treatment from adjacent content.
- Intro copy, launch lists, status summaries, and ordinary grouped controls should default to open sections with spacing and typographic hierarchy instead of bordered panels.
- A section header should not be followed immediately by another full-width framed wrapper unless the inner wrapper introduces a new task boundary such as an editor, alert block, or collapsible details region.
- On phone and tablet breakpoints, the default section shape is full-width content with direct rows, chips, or compact lists; multi-column card grids should be earned, not assumed.
- Repeated ornamental treatments should be collapsed. If adjacent regions share the same tone, border, and elevation, they should usually become one section with internal spacing.
- Shell-owned chrome should use distinct framing only for shell-level regions such as header, control strip, navigation, or modal surfaces. Page content should not mirror every shell chrome treatment by default.

Current shell and Home audit against those rules:

- The shared `app-shell` template currently gives the header, control strip, navigation rail, page container, and phone more surface the same bordered, blurred, elevated treatment. That establishes the shell frame clearly, but it also means page content already begins inside a strong framed surface.
- The current Home entry is still lightweight, but it already stacks page-container framing with a local `web-landing` section that adds eyebrow, title, and body hierarchy inside the shell card. That is acceptable for bootstrap content, but it should not become the pattern for future Home slices.
- The control strip still contains extra internal grouping wrappers for status and actions. Those wrappers are useful semantically, but visually they should stay subordinate to the strip itself and should not evolve into another layer of panel treatment.
- The compact shell currently keeps both a persistent bottom destination bar and a separate more surface. Phase A already re-baselined the bottom edge around a utility-first dock; Phase B should therefore avoid introducing another decorated container language for the dock panels.
- The biggest upcoming risk is Home implementation. If hero, active-summary, launch, and attention sections each arrive as separate card shells inside the already framed page container, the Home surface will immediately regress into stacked chrome.

The Phase B target should therefore be:

- one strong shell page frame,
- flatter full-width Home sections inside that frame,
- card treatment reserved for alerts, editors, or independently actionable modules,
- spacing-token and typography cleanup that reduces the need for repeated borders and shadows.

Current implementation notes:

- The shared shell chrome now presents one primary framed shell surface rather than stacked heavyweight shell wrappers.
- The control strip remains a distinct shell-owned region, but its internal status and action groups stay visually subordinate to the strip itself.
- Shell-owned overview content such as the bootstrap Home page and generated settings landing page now defaults to open-flow sections rather than re-creating full-page chrome inside the shared page frame.
- Compact dock panels reuse the shell's existing modal or overlay language instead of introducing another persistent card grammar at the bottom edge.

### 3. Healthy statuses should collapse instead of living as a static list

The current `picoled-shell__control-group picoled-shell__control-group--status` pattern is too noisy when everything is healthy. A permanent list of "connected", "healthy", and "local control" pills is only useful when one of those values changes or becomes exceptional.

The shell should move to a dynamic status policy.

- In healthy steady state, show one compact summary or no dedicated status row at all.
- When state is degraded, reconnecting, overridden, stale, or blocked, expand the status surface and make the exceptional state explicit.
- Authority and override messaging should remain first-class, but only occupy prominent space when they change the user's ability to act.
- The backend should support this with either a compact dynamic status projection or a clearly documented client-composed summary built from existing reads plus a freshness strategy.

Phase C status policy should be:

- In steady healthy state, the full control strip should collapse connection, runtime, and authority pills into one calm status summary rather than rendering three separate healthy pills.
- Compact phone summaries may continue to synthesize one inline sentence, but larger breakpoints should also collapse healthy-state noise instead of only hiding it on phone.
- Connection should expand into a dedicated pill when the shell is reconnecting, unavailable, or stale.
- Runtime health should expand into a dedicated pill when startup is incomplete, runtime is degraded, or runtime is faulted.
- Authority should expand into a dedicated pill only when local control is no longer fully healthy or the shell needs to call out stale state.
- Notifications remain separate from the status summary and should be used for transient command outcomes or refresh failures, not as a permanent healthy-state substitute.

Phase C freshness policy should be:

- The current shell may continue to compose status from `system.runtime.status.get` and `system.global-light.get`; a dedicated compact status projection is not required yet.
- Cached global-light state is acceptable only as a short-lived startup bridge and must expire quickly enough that the shell cannot silently present old healthy state as live truth.
- First-pass shell freshness should use targeted refresh after local power and brightness writes plus lightweight polling for runtime and global-light reads while the shell is active.
- When refresh fails, the shell should preserve the last known values but promote the status surface into an explicit stale state instead of continuing to render a healthy summary.

Current implementation notes:

- Healthy shell state now collapses into summary copy instead of keeping three always-visible healthy pills on screen.
- Reconnecting, degraded, override, and stale conditions expand the shell status surfaces back into explicit pill-level detail.
- The compact dock `Status` panel mirrors the same derived diagnostics and notification list used by the shared control strip so compact layouts do not lose exception visibility.
- Shell notifications remain transient command and refresh feedback; they are not used as a replacement for steady-state status.

### 4. Eyebrows should be rare and semantic

The current eyebrow usage is inconsistent. In some places it duplicates the visible header. In others, such as the PicoLED app title treatment, it downgrades information that should probably be the primary identity line.

Rules going forward:

- Use one visible title per region as the default.
- Only use an eyebrow when it adds a different semantic layer such as scope, source, or mode.
- Do not pair an eyebrow with a title when both communicate the same label.
- Treat device or app identity as primary header content, not decorative pre-title copy.

Phase D title and eyebrow policy should therefore be:

- The shared shell header should present the page or shell title directly as the primary line instead of preceding it with a decorative app eyebrow.
- Shell-owned overview pages such as the generated settings landing page should default to one strong section title plus supporting copy, not an eyebrow-plus-title stack that repeats the same concept.
- Bootstrap Home content should use one visible page title and body copy unless a later surface adds a genuinely distinct scope label.
- Secondary metadata such as module origin, route lineage, or mode may appear as labels when they introduce new information, but they should stay attached to the specific subsection they qualify rather than floating above the page title.
- If a shell-owned surface needs both identity and task context, the identity should remain readable as primary content or adjacent chrome, while the task label occupies the title slot.

Current implementation notes:

- The shared shell header no longer renders a decorative PicoLED eyebrow above the active page title.
- The bootstrap Home page and generated settings overview no longer duplicate their primary heading as eyebrow-plus-title pairs.
- Dock panel headings now use one shell-owned label and title slot that changes with the active panel instead of introducing per-panel decorative eyebrow treatments.

## Streamlined Shell Guidelines

These guidelines should govern future shell and page work.

1. Every persistent chrome element must justify its constant use of vertical space.
2. Mobile Home is a launcher and control surface first, a navigation hub second.
3. Healthy state collapses; exceptional state expands.
4. Use one level of visual emphasis at a time; avoid stacked framing.
5. Prefer direct launch actions over explanatory chrome.
6. Use typography and spacing before borders and boxes.
7. Use one title per region unless an eyebrow adds genuinely different context.
8. Keep power and brightness one tap away on mobile.

## What Is Confusing About The Current WLED Landing Page

The observed WLED page exposes many useful functions, but the information architecture is hard to parse.

It appears to mix all of the following on the first screen:

- global controls such as power and brightness,
- runtime utilities such as timer, sync, peek, info, and nodes,
- color and palette selection,
- effect selection,
- transition settings,
- preset selection,
- tabs or sections for Colors, Effects, Segments, and Presets,
- multi-instance controls,
- live-data override messaging.

That creates several UX problems.

- It is hard to tell what is global versus segment-scoped.
- It is hard to tell what is status versus an editor.
- It is hard to tell what is a frequent action versus an advanced tool.
- It is easy for the page to become a dumping ground for every feature that needs visibility.
- Important warnings such as live override compete with ordinary controls instead of owning a clear status region.
- New users are forced to understand the whole product model before they can do one simple thing.

The main lesson is not that WLED has too many features. The main lesson is that the landing page is doing too many jobs.

## UX Principles For PicoLED

PicoLED should use a stricter page-responsibility model.

1. The landing page should answer "what is happening now?" before it asks the user to edit anything.
2. Shared app chrome should hold global controls and global status so feature pages can stay focused.
3. Each major page should have one primary job.
4. Scope must be obvious at all times: device-wide, segment-specific, output-specific, or tool-specific.
5. Common actions should be immediately reachable, but deep editing should be progressively disclosed.
6. Conflict and override states should be treated as first-class status, not as incidental warning text.
7. The web UI should behave like a client of the control surface, not as the source of truth.

## What Should Be Global On Every Page

These functions belong in shared shell chrome or a shell-owned global status region rather than being reimplemented per page.

### Always visible in the shell

- Device identity: name or host label for the current device.
- Connection state: connected, reconnecting, unavailable, or stale.
- Runtime health: ready, degraded, or faulted.
- Primary navigation.
- Settings entry point.
- A global notifications region for command failures or completion feedback.

### Always visible on primary control pages

- Global power toggle.
- Master brightness control.
- Override or conflict banner when local control is not authoritative.
- Current target summary when the page is control-oriented, such as the selected segment or "all segments" scope.

### Not always on-screen, but always one tap away

- Search or quick jump.
- Curated effects and curated palettes.
- Restart, shutdown, and advanced diagnostics.
- Module-specific tools.

The key rule is that global chrome should expose status and quick control, not full editors.

## Is PicoLED A Good Candidate For Bottom Navigation

Only as a narrow optional part of a responsive shell, not as the default mobile frame for the whole app.

Bottom navigation is a good fit on phones when:

- the top-level destinations are few and stable,
- users need frequent switching between those destinations,
- the content is task-based rather than document-based.

PicoLED only partially matches that pattern.

PicoLED is not a good fit for persistent bottom navigation as the dominant mobile shell because:

- the module set is build-dependent,
- tool pages can grow over time,
- settings is a distinct branch rather than just another peer tab,
- desktop and tablet layouts can take advantage of a left rail much better than a bottom strip,
- the mobile Home goal is a curated launch and control surface rather than a route-switching workspace,
- a mobile action dock for power, brightness, status, and menu is a more valuable persistent affordance than a permanent row of destinations.

### Recommended navigation model

- Desktop: shell-owned left rail plus sticky header that always shows the same power, brightness, status, and menu-entry information carried by the compact-breakpoint dock.
- Tablet: collapsible rail plus the same utility-first dock used on phone layouts.
- Phone: shell-owned header entry plus the utility-first dock, with route changes exposed through the dock's Menu panel and only an optional minimal destination strip if later usage proves it is worth the height.

Current implementation note:

- The current shell implements the compact-breakpoint route launcher through the dock's `Menu` panel and keeps desktop on the existing rail-plus-header layout without rendering the dock itself.

### Recommended primary destinations

The shell should own a stable set of app destinations, even if not every destination occupies a mobile bottom-nav slot. A reasonable initial map is:

- Home
- Effects
- Palettes
- Segments
- Library
- Settings

"Library" can cover presets, saved composite entries, and other reusable saved items.

On phone and tablet breakpoints, the shell should assume that most route switching is lower frequency than direct control. The default bottom-edge model should therefore be the action dock. If a destination strip survives anywhere, it should stay extremely small, be limited to high-frequency browse contexts, and never displace the dock's fast control role.

Module-contributed tools such as Composite Studio or Render Stream should not automatically claim bottom-nav slots. They should live under Tools or More unless the shell deliberately promotes one of them.

This fits the current shell architecture well because navigation is already intended to be shell-owned and build-time generated.

## What The Landing Page Should Do

The landing page should be an overview, launcher, and "resume where I left off" surface.

It should do the following.

### 1. Explain current device state quickly

The top of the page should summarize:

- whether output is on,
- master brightness,
- runtime health,
- whether any segment is in external mode,
- whether local effect playback is currently overridden,
- whether there are warnings that need attention.

### 2. Offer the most common global actions

The landing page should include quick actions for:

- power on or off,
- brightness adjustment,
- jump to segment selection,
- jump to effect selection,
- jump to palette selection,
- jump to settings when the device is not fully configured.

These should be launch points, not dense editing panels.

### 3. Summarize what is active right now

The page should show an "Active Now" section, but the density should change by breakpoint.

Desktop and larger tablet layouts should answer:

- which segments exist,
- which segments are active,
- what effect or composite is applied,
- what palette is applied,
- whether the segment is in effect mode, off, or external mode.

Phone layouts should default to a coarser summary that keeps only the most decision-making information visible at once. A mobile-first Home view should usually emphasize:

- whether output is on,
- whether local control is active or overridden,
- a short "now playing" label for the current look,
- the number of active or external segments,
- a clear path into detailed segment inspection when needed.

Desktop can afford compact per-segment cards. Mobile should prefer a single rollup summary plus an optional expandable list. In both cases, this remains a summary surface rather than a full parameter editor.

### 4. Help the user start from something recognizable

The landing page should expose a lightweight launcher, with stronger emphasis on curated launch choices on phones.

That launcher may include:

- curated effect entries surfaced from the shared effects curation screen,
- curated palette entries surfaced from the shared palettes curation screen,
- saved composite entries,
- a first-class single-color action that opens a color picker and applies a one-color palette immediately.

This single-color action should be treated as a primary control path, not buried under advanced palette editing. For many users, "pick one color and play it now" is as fundamental as choosing an effect.

Desktop Home can show curated launch items and a richer active-state summary side by side. Mobile Home should bias more aggressively toward curated launches and fast apply actions, even if that means hiding most segment-level detail behind a drill-in.

Home should not invent its own separate favorites or quick-start taxonomy. The app should have one curation screen for effects and one curation screen for palettes, and Home should surface a small, shell-owned slice of those same curated sources.

The landing page does not need the full effect catalog grid if that would make the page noisy. A short launcher with a clear "Browse all effects" action is enough.

### 5. Surface attention items clearly

Warnings should be explicit and separate from ordinary controls. Examples:

- external live data is active,
- runtime is degraded,
- required modules are absent for a requested feature,
- a command failed,
- the current page is showing stale data.

### 6. Provide orientation, not full authoring

The landing page should help a user decide where to go next. It should not become the all-in-one editor.

## What The Landing Page Should Not Do

The landing page should not contain:

- full effect parameter editing,
- full palette editing,
- segment topology editing,
- full preset management,
- advanced composite authoring,
- multi-node management,
- raw diagnostics pages,
- large settings forms.

Those concerns deserve dedicated pages.

## Suggested Landing Page Structure

One reasonable default structure is:

1. Global status hero
2. Quick controls row
3. Active Now section
4. Start With section for curated effects, curated palettes, and saved composites
5. Attention section for warnings and degraded reasons
6. Optional secondary shortcuts to Palettes, Segments, Library, and Settings

In plain language, the landing page should help a user answer:

- Is the device healthy?
- Is it currently doing what I expect?
- Am I in local control or overridden by something else?
- What is the fastest next action?

## Backend Gaps That Matter For This UX

The current control surface already provides useful pieces for a future shell:

- runtime status,
- effect catalog metadata,
- palette catalog metadata,
- per-segment render state,
- client-visible preset storage used by composite specs.

That is enough to build prototypes, but not enough for a clean landing page without extra client stitching.

### 1. Missing overview snapshot

The landing page should not have to assemble itself from a large number of unrelated requests.

PicoLED needs a compact overview query that returns the minimum shell-facing snapshot for the home page. That snapshot should include:

- device identity,
- runtime status,
- global power state,
- master brightness,
- transition state if applicable,
- active segment summaries,
- override or conflict summary,
- high-level module and capability hints relevant to navigation.

### 2. Missing first-class global power and brightness read model

The architecture docs talk about reading current power, brightness, and transition state, but the current new-path system messages are still thinner than that target.

The shell needs a stable read model for:

- current global light state,
- master brightness,
- transition value if PicoLED keeps one at the global UX level.

The landing page should not need to infer these from unrelated domains.

### 3. Missing override and conflict diagnostics projection

This is a major UX requirement.

If a segment or the whole device is in external mode, or if live streaming is suppressing local effect playback, that state must be queryable in one explicit place with user-facing reasons.

Without that, the UI will reproduce one of WLED's most confusing behaviors: controls appear available while another control path is actually in charge.

### 4. Missing push or subscription story for live shell state

The landing page is status-heavy. Polling can work at first, but the shell ultimately needs a push or subscription mechanism for:

- runtime health changes,
- override changes,
- active segment summary changes,
- command-result feedback that changes visible page state.

### 5. Missing unified library model for playable items

The effect catalog already exists, and composite specs can already be stored through the preset value store, but the home page still needs a simple "things you can play" model.

That model may be implemented in either of two ways:

- a client-side merger of effect catalog, curated effect entries, curated palette entries, and saved composite entries,
- a dedicated read model that exposes a unified launch library.

The backend does not need to understand composite resolution in the render domain, but the frontend does need a coherent library concept.

### 6. Missing explicit palette-launch contract

Now that Palettes is a first-class destination, the backend contract should acknowledge palette launching as more than passive catalog browsing.

The shell and the Palettes page need a stable way to:

- browse curated palette entries,
- apply a palette directly to the current target,
- support the one-color palette fast path from the color picker,
- report the currently active palette in a summary-friendly way.

The existing palette catalog is a strong baseline, but a serious Palettes page should not have to infer all launch semantics from unrelated effect or segment writes.

### 7. Missing clean ownership boundary for composite runtime versus editor flows

Rolling the composite runtime into `web_frontend` changes what the shell should expect from backend and frontend contracts.

The main frontend needs runtime-facing composite support for:

- browsing saved composite entries,
- applying saved composite entries like ordinary playable items,
- surfacing active composite labels in Home, Effects, and Segments,
- exposing lightweight launch metadata in the same read models that already support effects and palettes.

The separate composite editor module can keep its advanced authoring, validation, and raw-edit responsibilities, but those editor concerns should not leak into the everyday shell contract.

## Recommendation For Composite Versus Web Frontend

Composite effects should feel first-class to users, but composite authoring should still be treated as advanced.

That suggests a split in presentation, not necessarily a split in capability.

### Recommended product behavior

- Browsing and applying saved composite entries should be part of the main effect and library experience.
- Editing raw composite JSON, validation details, and authoring workflows should remain in an advanced tool page.

### Recommended structural direction

If the product goal is that composite entries appear alongside ordinary effects in the default UX, then the composite runtime path should be owned by `web_frontend`.

That means the browse, apply, launch, and lightweight runtime-facing composite flows should move into `web_frontend` so the default user experience does not depend on a separate advanced module.

The composite effect editor should still remain a separate module. Raw composite JSON editing, validation details, and advanced authoring workflows are still better treated as an advanced tool surface rather than part of the everyday shell.

### Recommendation

Roll the composite runtime into `web_frontend`, but keep the composite effect editor as a separate module.

That split matches the product intent better than the earlier either-or framing. Everyday playback, browsing, and launch behavior should feel native to the main frontend. Advanced authoring should remain isolated behind a dedicated tool entry point.

## Proposed Default Landing Page Plan

### Phase 1: Define shell contract

- Freeze the shell-owned top-level destinations.
- Define which shell elements are always visible.
- Define a shell status banner contract for degraded and override states.

### Phase 2: Add the minimum backend read models

- Add a compact home or overview snapshot.
- Add stable reads for global power and brightness.
- Add explicit override or conflict diagnostics.
- Define how shell state is refreshed or subscribed to.

### Phase 3: Build the default landing page as an overview

- Show current device and runtime status.
- Show quick global controls.
- Show active segment summaries.
- Show a lightweight launcher for curated effects, curated palettes, and saved composites.
- Show attention items separately from ordinary controls.

### Phase 4: Move deep editing out of home

- Keep full effect editing on the Effects page.
- Keep segment topology and scope editing on the Segments page.
- Keep presets and saved items in Library.
- Keep composite authoring in Tools or Advanced.

## Recommended Decision Summary

- Treat the landing page as overview plus launcher, not as the main editor.
- Use hybrid navigation: rail on larger screens, bottom nav only on phones.
- Keep power, brightness, runtime health, and override status globally visible.
- Add a compact backend overview snapshot before building a serious home page.
- Treat composite entries as first-class playable items in the main UX, while keeping authoring advanced.

## Page-By-Page Information Architecture

This section turns the earlier recommendations into a tighter page map.

### Shell-Level Regions

The shell should own a small number of stable regions across the app.

| Region | Purpose | Always Visible | Notes |
|---|---|---|---|
| Header | Device identity, connection, runtime health, notifications, and on desktop the same power, brightness, status, and menu-entry information exposed by the compact-breakpoint dock | Yes | Should stay compact and status-oriented |
| Global control strip | Power, brightness, override status, current scope summary | Yes on primary control pages | On phone and tablet this should coordinate with the utility dock rather than duplicating bottom-edge controls |
| Primary navigation | Move between Home, Effects, Palettes, Segments, Library, Settings | Yes | Rail on larger screens; on phone and tablet, navigation is primarily exposed through the utility dock Menu panel |
| Page body | Page-specific content | Yes | Each page gets one primary job |
| Secondary tools entry | Composite Studio, Render Stream, future advanced tools | No | Should live behind Tools or More |

### Recommended Top-Level Destinations

| Destination | Primary Job | Secondary Job | Should Not Contain |
|---|---|---|---|
| Home | Overview and launch surface | Resume current control context | Full editors |
| Effects | Browse and apply curated effect looks | Light parameter adjustment entry | Palette curation |
| Palettes | Browse and apply curated palette looks, including single-color palettes | Fast color-driven launching | Effect parameter editing |
| Segments | Choose target scope and inspect active segment states | Segment-focused launches | Global diagnostics dump |
| Library | Presets, saved composite entries, and reusable saved items | Reuse and organization | Raw JSON authoring |
| Settings | Device and module configuration | Status pages linked from config | Everyday effect browsing |
| Tools | Advanced workflows such as Composite Studio and Render Stream | Expert diagnostics entry points | Core daily control path |

### Home

Home should answer three questions quickly:

- Is the device healthy and reachable?
- What is it doing right now?
- What is the fastest next action?

Home owns:

- runtime summary,
- global quick controls,
- active segment summary,
- curated launch slices,
- warnings and override states.

Home does not own:

- full effect editing,
- full palette editing,
- segment topology editing,
- full preset management,
- advanced tool workflows.

### Effects

Effects should be the place where users browse playable visual outcomes.

Effects owns:

- effect catalog browsing,
- effect curation,
- saved composite entry browsing,
- filtering by tags, source kind, or curated collections,
- preview or inspect state for a selected playable item,
- apply-to-target flow.

Effects should present ordinary effects and saved composite entries in one user-facing browsing model even if they come from different internal sources.

Effects does not need to expose advanced composite JSON authoring.

Effects curation should be centralized here rather than redefined on Home.

### Palettes

Palettes should be the place where users browse color-driven looks.

Palettes owns:

- palette catalog browsing,
- palette curation,
- one-color palette launching through the color picker fast path,
- preview or inspect state for a selected palette,
- apply-to-target flow for palette-driven looks.

Palettes should be the one canonical palette curation screen across the app. Home can surface a small curated slice from it, but should not create a parallel palette-launch model.

### Segments

Segments should make target scope obvious.

Segments owns:

- segment list,
- segment identity and title,
- render mode summary,
- active effect and palette summary per segment,
- entry into segment-specific editing flows.

Segments is where the user understands whether they are editing one segment, all segments, or a future grouped scope.

### Library

Library should contain reusable and user-curated items.

Library owns:

- saved presets,
- saved composite entries,
- organization and naming workflows.

If PicoLED wants a more opinionated consumer-style UX, Home can surface a small slice of Library, but Library remains the management page.

### Settings

Settings should remain its own branch and should not compete with everyday playback control.

Settings owns:

- device configuration,
- module configuration,
- network and transport configuration,
- output and hardware setup,
- advanced system actions such as reboot and shutdown.

### Tools

Tools is where advanced and specialized workflows live.

Examples:

- Composite Studio,
- Render Stream,
- advanced diagnostics viewers,
- future developer-oriented pages.

Tools should not become a second primary navigation system. It is an overflow area for high-complexity workflows.

### Current-To-Target Navigation Transition

The current generated navigation only exposes:

- `home.overview`,
- `settings.outputs`,
- `tools.render_stream`.

The target shell should promote additional first-class destinations over time rather than letting module pages define the app's main structure by accident.

Recommended transition order:

1. Keep `home.overview` as the current root entry.
2. Add shell-owned top-level destinations for Effects, Palettes, Segments, and Library.
3. Rebuild composite runtime-facing browsing and apply flows inside `web_frontend` rather than as a standalone module.
4. Keep the composite effect editor and Render Stream under Tools unless one is deliberately promoted.
5. Keep Settings as a separate shell-owned branch.

## Landing Page Wireframe And Content Model

This section describes a concrete default landing page without prescribing final styling.

### Desktop Wireframe

```text
+-----------------------------------------------------------------------------------+
| PicoLED      Device Name         Ready / Degraded        Notifications            |
| Power [on]   Brightness [====]   Scope: All Segments     Override: None/Active    |
+----------------------+------------------------------------------------------------+
| Nav Rail             | Home                                                     |
|                      | --------------------------------------------------------- |
| Home                 | Hero: Current State                                      |
| Effects              | - Power state                                            |
| Palettes             | - Quick color access                                     |
| Segments             | - Brightness                                             |
| Library              | - Runtime health                                         |
| Settings             | - External override status                               |
| Tools                | - Primary CTA row                                        |
|                      |                                                           |
|                      | Active Now                                               |
|                      | - Segment card list                                      |
|                      | - Effect / composite summary                             |
|                      | - Palette summary                                        |
|                      | - Render mode summary                                    |
|                      |                                                           |
|                      | Start With                                               |
|                      | - Curated effects                                        |
|                      | - Curated palettes                                       |
|                      | - Saved composite entries                                |
|                      |                                                           |
|                      | Attention                                                |
|                      | - Degraded reasons                                       |
|                      | - Override reasons                                       |
|                      | - Setup blockers                                         |
+----------------------+------------------------------------------------------------+
```

### Mobile Wireframe

```text
+--------------------------------------+
| PicoLED   Device Name   Ready        |
| Override: None / Active              |
| Power [on]  Brightness [====]        |
+--------------------------------------+
| Home                                 |
| Hero: current state                  |
| Quick actions                        |
| - Solid color                        |
| - Curated effects                    |
| - Curated palettes                   |
| Now Playing                          |
| - Current look                       |
| - Active/external segment count      |
| Start With                           |
| Attention                            |
+--------------------------------------+
| Dock: Power | Brightness | Status | Menu |
| Menu: Home, Effects, Segments, Library, Palettes, Settings, Tools |
+--------------------------------------+
```

Tablet should use the same dock model, with more horizontal room for labels or expanded panel widths but without changing the underlying action set.

### Home Content Model

The landing page should be driven by a small view model with explicit sections.

#### Section 1: Shell status bar

Fields:

- `deviceName`
- `connectionState`
- `runtime.lifecycleState`
- `runtime.ready`
- `runtime.degraded`
- `notificationCount`

#### Section 2: Global control strip

Fields:

- `globalPower.state`
- `globalBrightness.value`
- `scopeSummary.label`
- `overrideSummary.active`
- `overrideSummary.label`

Actions:

- toggle power,
- adjust brightness,
- jump to Effects,
- jump to Segments,
- jump to Settings when setup is incomplete.

#### Section 3: Hero summary

Fields:

- `headline`
- `subheadline`
- `healthTone`
- `activeSegmentCount`
- `externalSegmentCount`
- `warningCount`

Hero logic examples:

- "Ready. 3 segments active."
- "External control active on 1 segment."
- "Degraded. Network configured but runtime reports startup issues."

#### Section 4: Active Now

Active Now should adapt to the viewport.

Desktop should use a list of compact segment summary cards.

Mobile should default to a rollup card or short list that summarizes the current look and segment state without forcing a long scroll.

Desktop cards should carry:

- `segmentKey`
- `segmentTitle`
- `renderMode`
- `primaryLookLabel`
- `paletteLabel`
- `isExternal`
- `isOff`
- `lastSourceLabel` when available

Mobile rollup should carry at least:

- `currentLookLabel`
- `activeSegmentCount`
- `externalSegmentCount`
- `dominantPaletteLabel`
- `hasExpandableSegmentList`

This is intentionally summary-level. It should not expose the full parameter surface.

#### Section 5: Start With

This section should merge several user-facing launch sources into one compact area.

Buckets:

- curated effects,
- curated palettes,
- saved composite entries,
- a single-color quick action.

Each item should have:

- `itemType` such as `effect`, `composite`, or `preset`,
- `id`,
- `displayName`,
- `description`,
- `sourceLabel`,
- `tagList`,
- `applyTargetHint`.

Single-color launch items should additionally support:

- `supportsColorPicker`
- `defaultColor`
- `appliesOneColorPalette`

#### Section 6: Attention

This section is reserved for things that change user expectations.

Items may include:

- degraded runtime reasons,
- active override reasons,
- missing configuration prerequisites,
- stale data warnings,
- command failures requiring user awareness.

### Home Interaction Rules

The landing page should follow these interaction rules.

1. Quick actions must complete without forcing navigation away from Home.
2. Deep edits should navigate to the owning page.
3. Warnings should be actionable when possible.
4. Cards should favor "inspect and jump" over inline heavy editing.
5. Empty states should explain the next action instead of just showing absence.
6. Mobile Home should prefer coarse summaries and fast launch actions over dense state inspection.
7. Picking a single color should be available as a fast-path action without opening the full palette editor.

### Empty State Guidance

Suggested empty states:

- No segments configured: route the user to Settings or Segments setup.
- No saved items: show curated effect launches.
- No network connectivity: explain whether the page is stale or disconnected.
- Runtime degraded: show the first reason with a "View details" action.

## Backend Contract Checklist For The Proposed UX

This checklist is derived from the current generated client API and the earlier landing-page recommendations.

Status labels:

- `available`: visible in the current generated client API or existing frontend store flow
- `partial`: some pieces exist, but the UX would need extra stitching or would expose weak semantics
- `missing`: not visible in the current generated client API and should be added intentionally

| Capability | Needed For | Status | Current Surface | Gap Or Decision |
|---|---|---|---|---|
| Runtime status read | Shell header, home hero, degraded banner | available | `GET /api/system/runtime/status` | Good baseline, but not sufficient on its own |
| Effect catalog read | Effects page, launcher population | available | `GET /api/effects` | Good baseline |
| Palette catalog read | Effect summaries, future palette browsing | available | `GET /api/palettes` | Good baseline |
| Curated effect collection read | Home launcher, Effects curation | missing | none visible in current generated API | Add explicit curated collection read or a stable frontend-owned source |
| Curated palette collection read | Home launcher, Palettes curation | missing | none visible in current generated API | Add explicit curated collection read or a stable frontend-owned source |
| Composite entry storage read/write | Library, Start With, advanced authoring | available | `GET/PUT/DELETE /api/presets/*` through `composite_effects/` keys | Good enough for first pass |
| Global power set | Quick toggle on Home and shell | available | `POST /api/system/global-light-state` | Setter exists, but read semantics are incomplete |
| Global power read | Shell state hydration | missing | none visible in current generated API | Add a dedicated read or fold into overview snapshot |
| Global brightness read | Shell control strip, home hero | missing | none visible in current generated API | Add dedicated read or fold into overview snapshot |
| Global brightness write | Shell control strip | missing | none visible in current generated API | Add dedicated command with clear ownership |
| Palette apply command | Palettes page, Home launcher, segment workflow | missing | none visible in current generated API | Add explicit palette apply command with clear target ownership |
| One-color palette fast-path command | Color picker launch flow | missing | none visible in current generated API | Add a direct apply path for a single-color palette or a well-defined equivalent |
| Transition read | Home summary, advanced playback controls | missing | none visible in current generated API | Decide whether transition is global UX state in PicoLED |
| Segment definition list | Active Now section, Segments page | missing | only single-segment definition get is visible | Add list query or include in overview snapshot |
| Segment render-state list | Active Now section, Segments page | missing | only single-segment state get is visible | Add list query or include in overview snapshot |
| Segment render-mode summary | Active Now, override banner | partial | visible only through per-segment state if key is known | Needs aggregate read |
| Active palette summary projection | Home, Segments, Palettes | partial | implied through segment state and catalog stitching | Add summary-ready palette labels in aggregate reads |
| Composite runtime launch projection | Home, Effects, Library | partial | preset storage exists, but launch semantics are stitched client-side | Expose composite runtime items as first-class playable entries in runtime-facing reads |
| Composite editor capability separation | Tools routing, module discovery | missing | none visible in current generated API | Make editor availability discoverable without making it part of the core runtime contract |
| Override diagnostics projection | Override banner, Attention section | missing | none visible in current generated API | Add explicit diagnostics read model |
| Conflict source tagging | Explain why UI controls are ineffective | missing | none visible in current generated API | Add source and reason fields to diagnostics projection |
| Module list and capability hints | Nav shaping, settings landing, feature discovery | missing | docs envision `/api/modules`, but no current generated helper is visible | Add intentional module discovery read |
| Unified home overview snapshot | Home page hydration | missing | none | Strongly recommended |
| Unified playable library snapshot | Effects, Palettes, and Library browsing | partial | effect catalog plus preset keys can be merged client-side | Decide whether client merge is enough for first pass or whether curated sources should be explicit |
| Push or subscription transport | Live banners and status freshness | missing | none visible in current generated client API | Add websocket or equivalent subscription model |
| Notification/event feed | Shell notifications and post-command UI sync | missing | none visible in current generated API | Decide between event stream and optimistic refresh |

### Minimum Contract Bundle For A First Serious Home Page

If the goal is to build a credible landing page without overdesigning the API, the minimum useful contract bundle is:

1. `home.overview.get`
2. `system.global-brightness.set`
3. `system.global-light-state.get`
4. `diagnostics.control-override.get`
5. a palette apply path that supports both curated palettes and one-color palette launch
6. a simple freshness strategy such as polling or a later push transport

### Suggested `home.overview.get` Shape

The exact transport id can vary, but the payload should be compact and shell-oriented.

```json
{
	"schemaVersion": 1,
	"stateVersion": 42,
	"device": {
		"name": "PicoLED",
		"connectionState": "connected"
	},
	"runtime": {
		"lifecycleState": "Running",
		"ready": true,
		"degraded": false,
		"degradedReasons": [],
		"millisecondsPerTick": 33
	},
	"global": {
		"power": "on",
		"brightness": 192,
		"transitionMs": 0
	},
	"override": {
		"active": false,
		"scope": "none",
		"label": "No active override",
		"reasons": []
	},
	"segments": [
		{
			"segmentKey": "main",
			"title": "Main",
			"renderMode": "effect",
			"primaryLookLabel": "Fire",
			"paletteLabel": "Lava",
			"external": false,
			"off": false
		}
	],
	"launchLibrary": {
		"curatedEffects": [],
		"curatedPalettes": [],
		"savedComposites": []
	},
	"capabilities": {
		"paletteCuration": true,
		"compositeRuntimeInWebFrontend": true,
		"compositeEditorModule": true
	}
}
```

This is intentionally not a full device state dump. It is the minimum shell-facing read model for Home.

### Contract Sequencing Recommendation

Recommended order of backend work:

1. Add aggregate reads before adding more homepage UI.
2. Add override diagnostics before adding prominent quick controls.
3. Add palette apply semantics before making Palettes and single-color launch first-class shell actions.
4. Add brightness semantics before making master brightness a shell-level control.
5. Separate composite runtime-facing reads from composite editor availability so the shell can treat them differently.
6. Add push or subscription after the read models are stable.

This keeps the UX honest. The shell should not promise authoritative control until the backend can explain when that authority is limited.

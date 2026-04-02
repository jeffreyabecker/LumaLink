# PicoLED Disk-Derived Web Navigation And Module Metadata Simplification Backlog

Purpose: simplify the web navigation build pipeline so ordinary shell navigation is derived from on-disk HTML page entries and page-local metadata instead of being separately registered in `module.json`, while also cleaning out redundant or weakly justified metadata from the rest of the module manifest.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `docs/usage/web-ui-module-integration-architecture.md`
- `docs/usage/web-landing-page-ux-recommendations.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- `docs/backlog/task-lists/007-shell-ux-simplification-backlog.md`

## Current Audit Summary

The repo already derives emitted page inputs from on-disk HTML files, but navigation entries still require duplicate registration in `module.json`, and several other module fields now look more ceremonial than essential.

- `tools/gen_web_page_inputs.py` already walks `modules/*/web/**/*.html`, extracts shell metadata, and emits the page input set from real files on disk.
- `tools/gen_web_navigation.py` still expects modules to restate navigation ids, parents, labels, and ordering in `module.json`, creating a second source of truth for the same page entries.
- The current duplication has already produced drift: pages can exist on disk without appearing in generated navigation, and registered navigation entries can exist without a matching page entry.
- The shell roots remain a legitimate shell-owned policy surface and should stay explicit rather than being inferred from arbitrary module layout.
- The normal leaf-page navigation cases should be reduced to one source of truth attached to the page itself.
- Outside the `web` block, the current module manifest also repeats several fields whose value is limited or convention-derivable, such as `name` duplication against `modules.json`, always-present `displayName` and `description` text, and firmware metadata that may be partially inferable from established naming and layout conventions.

## Scope

This backlog owns:

- build-time inference of navigation entries from discovered HTML pages,
- page-local metadata needed to label and order inferred navigation entries,
- removal or deprecation of ordinary `web.navigation` registration from `module.json`,
- cleanup of now-redundant web metadata such as `web.entry`, empty `web` blocks, and other page-registration ceremony that no longer serves the simplified build contract,
- review and cleanup of other weakly justified `module.json` fields such as duplicated identity fields, always-required descriptive fields, and convention-derivable firmware metadata,
- validation rules for inferred navigation conflicts and malformed page metadata,
- documentation and test updates required to stabilize the inferred-navigation contract.

This backlog does not own:

- a redesign of shell root destinations such as `Home`, `Effects`, `Library`, `Settings`, or `Tools`,
- runtime server-side route discovery,
- a new browser-side routing framework,
- unrelated page UX or feature work,
- removal of module ordering or dependency semantics that still serve the firmware build,
- backend contract changes unrelated to build-time navigation metadata.

## Implementation Rules

- Keep shell roots as explicit shell-owned policy rather than inferring them from module layout.
- Treat ordinary navigable pages under `modules/*/web/**/*.html` as the canonical source for leaf navigation entries.
- Keep page identity explicit through page-local metadata such as `picoled:nav-root` and `picoled:current-page`; do not replace that with opaque path-derived magic when page metadata already exists.
- Prefer small page-local metadata additions for human-facing label and order over reintroducing parallel registration in `module.json`.
- Make inferred navigation validation fail fast when page ids collide, parents are invalid, or ordering conflicts exist.
- Keep shell-generated synthetic pages such as the settings landing page as shell-owned exceptions documented by the build pipeline rather than forcing every page through one rigid inference rule.
- Only preserve a separate override mechanism if a concrete case remains that cannot be represented as a real page with page-local metadata.
- Remove dead or now-redundant `module.json` web fields once the inferred-page path is landed rather than carrying compatibility ceremony indefinitely.
- Keep `rank` and `dependencies` explicit unless a concrete replacement preserves the same clarity for firmware ordering and dependency validation.
- Prefer convention-derived defaults over repeated manifest fields when module naming and layout already make the intended value obvious.
- Make descriptive fields optional when they are not required for active build-time generation.

## Phase A - Define The Inferred Navigation Contract

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DNV-01 | done | Define the one-source-of-truth model for shell roots, discovered pages, and inferred leaf navigation | none | The docs clearly state that shell roots remain explicit shell policy while ordinary leaf navigation entries come from discovered HTML pages rather than `module.json` registration |
| DNV-02 | done | Define the page-local metadata contract for label, ordering, and optional nav visibility | DNV-01 | The repo documents which page-local meta tags are required or optional for inferred navigation, including stable rules for label and order without relying on `module.json` duplication |
| DNV-03 | done | Decide the boundary for exceptions such as shell-generated landing pages or non-page tool entry points | DNV-01, DNV-02 | The repo documents which navigation entries are inferred from real pages, which remain shell-generated, and whether any explicit override seam is still justified |

### Phase A Design Notes

Core source-of-truth split:

- Shell roots remain code-owned in the shell build layer.
- Leaf pages come from actual HTML files discovered under module `web/` directories.
- Page-local shell metadata already identifies nav root and current page id.
- Label and ordering should move as close to the page as possible rather than living in module-wide registration.

Preferred metadata direction:

- Keep `picoled:nav-root`.
- Keep `picoled:current-page`.
- Add a small page-local label seam such as `picoled:nav-label`.
- Add a small page-local ordering seam such as `picoled:nav-order`.
- Only add a visibility or override tag if a live page actually needs to exist without participating in standard shell navigation.

Related module-metadata direction:

- Treat `rank` and `dependencies` as real build policy unless a replacement is clearly better.
- Revisit whether `name` must be repeated in `module.json` when the module is already named by `modules.json` and directory structure.
- Revisit whether `displayName` and `description` should remain required when they are not needed for core build generation.
- Revisit whether `firmware.header` and `firmware.namespace` should default from established conventions with explicit override only for exceptions.

## Phase B - Refactor Build-Time Navigation Generation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DNV-04 | done | Refactor navigation generation to build entries from discovered page inputs instead of `module.json` navigation arrays | DNV-01, DNV-02 | `tools/gen_web_navigation.py` consumes discovered page entries and page-local metadata to emit leaf navigation entries without requiring ordinary page registration in `module.json` |
| DNV-05 | done | Add validation for inferred navigation collisions, parent mismatches, missing labels, and ordering conflicts | DNV-04 | The build fails with precise diagnostics when inferred page navigation is malformed or when two pages collide on id, parent, output path, or order |
| DNV-06 | done | Preserve documented shell-owned exceptions while keeping inferred-page handling as the default path | DNV-03, DNV-04 | Shell-generated pages such as the settings landing page continue to work without forcing an always-on manual registration model back into module metadata |

### Phase B Generator Notes

Generator simplification goals:

- Reuse the same discovered page inventory already emitted by `tools/gen_web_page_inputs.py`.
- Avoid re-scanning unrelated metadata when the page input inventory already names source module, output path, nav root, and current page.
- Keep diagnostics targeted at page files and page-local metadata rather than vague module-level navigation errors.

## Phase C - Define The Broader Module Metadata Simplification Boundary

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DNV-07 | todo | Classify which remaining `module.json` fields are essential policy versus descriptive or convention-derivable metadata | DNV-01 | The repo documents which manifest fields remain required for build correctness, which become optional, and which should be removed entirely once compatibility work lands |
| DNV-08 | todo | Define the convention-first contract for firmware metadata and repeated module identity fields | DNV-07 | The docs state which firmware fields can be inferred by convention, whether `name` remains duplicated in `module.json`, and which explicit override seams remain necessary |

### Phase C Simplification Notes

- `rank` and `dependencies` appear to be active build inputs and should not be removed casually.
- `displayName` and `description` are valuable documentation, but that alone does not justify requiring them in every build-time manifest.
- Firmware metadata should be reduced only where the project already has a stable convention and a clean exception path.

## Phase D - Migrate Existing Pages And Metadata

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DNV-09 | done | Add page-local navigation label and ordering metadata to current navigable pages | DNV-02 | Current navigable HTML pages declare the small metadata set needed for inferred navigation without relying on parallel module-level registration |
| DNV-10 | done | Remove or deprecate ordinary `web.navigation` usage from module metadata and schema | DNV-04, DNV-09 | `docs/schemas/module.schema.json` and current module metadata no longer present ordinary leaf-page navigation registration as the normal source of truth |
| DNV-11 | done | Resolve current drift cases where pages exist without nav registration or nav registration exists without a page | DNV-04, DNV-09, DNV-10 | Current module pages and generated navigation agree on which routes exist, and stale registration-only entries or page-only omissions are eliminated |
| DNV-12 | done | Clean up dead web metadata and unnecessary empty `web` declarations after the inferred path lands | DNV-10, DNV-11 | Deprecated fields such as `web.entry`, null-only `web` blocks, and similar page-registration leftovers are removed or formally deprecated so `module.json` no longer carries obsolete web ceremony |
| DNV-13 | todo | Remove or relax other redundant or weakly justified module fields once convention-backed replacements exist | DNV-07, DNV-08, DNV-12 | Redundant identity fields, always-required descriptive fields, and convention-derivable firmware metadata are either removed, made optional, or replaced by documented defaults without weakening build correctness |

### Phase D Migration Notes

Known migration pressure points:

- `web_frontend` currently duplicates page navigation that already exists in page metadata and file layout.
- Existing tool pages that are represented by real HTML files should flow through the same inferred path rather than requiring special registration.
- Registration-only entries without a backing page should either become real pages or stop appearing in generated navigation.
- Several modules still carry `web.entry: null` or otherwise empty `web` declarations purely to satisfy the current schema, and that cleanup should be part of the migration rather than deferred indefinitely.
- Broader metadata cleanup should not silently erase real firmware ordering and dependency policy; the cleanup should be strongest against duplication, dead compatibility fields, and convention-only boilerplate.

## Phase E - Validation, Testing, And Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| DNV-14 | doing | Update build and shell tests to validate inferred-navigation behavior and simplified module metadata rules | DNV-05, DNV-11, DNV-12, DNV-13 | Tests cover page discovery, inferred navigation labels and ordering, shell-generated exceptions, failure diagnostics for malformed page metadata, and the accepted simplified `module.json` shapes |
| DNV-15 | done | Update architecture and build documentation to describe the inferred-navigation contract and reduced module metadata model | DNV-01, DNV-04, DNV-08, DNV-10, DNV-12, DNV-13, DNV-14 | The docs explain the implemented source-of-truth split and no longer describe ordinary `module.json` navigation registration or unnecessary manifest boilerplate as the default integration path |

## Progress Notes

- The inferred-navigation path now ships: `tools/gen_web_navigation.py` consumes `web/generated/page-inputs.generated.json`, ordinary page registration has been removed from `module.json`, and current shell pages declare `picoled:nav-label` plus `picoled:nav-order` next to `picoled:nav-root` and `picoled:current-page`.
- The shell-owned settings landing page remains a documented exception, but it now flows through the same generated page-input inventory as other navigable pages.
- The previous registration-only `render_stream` tool entry now has a real page at `modules/render_stream/web/tools/render-stream/index.html`, eliminating the drift case where generated navigation could name a route without a backing page.
- Remaining work is concentrated in Phase C and DNV-13 or DNV-14: classify broader non-web manifest fields, decide which firmware metadata can become convention-derived, and add dedicated automated coverage for malformed inferred-navigation metadata and accepted simplified manifest shapes.

## Suggested Execution Order

1. Define the target contract before changing generators so the new page-local metadata seam and broader metadata cleanup rules are deliberate rather than ad hoc.
2. Refactor the navigation generator to consume discovered pages before deleting schema support for the old registration path.
3. Classify which non-web manifest fields are real policy versus removable ceremony before broad cleanup begins.
4. Migrate existing pages and modules once the generator and convention rules support the simplified path.
5. Remove or relax redundant metadata only after the replacement conventions and validation rules are live.
6. Close with tests and docs so future module authors inherit the simplified contract instead of reintroducing duplicate registration and manifest boilerplate.

## Backlog Cross-References

- Existing shell build and chrome work: `docs/backlog/task-lists/005-web-shell-ux-implementation-backlog.md`
- Shell simplification follow-up: `docs/backlog/task-lists/007-shell-ux-simplification-backlog.md`
- Core page implementation work that depends on stable navigation seams: `docs/backlog/task-lists/006-web-frontend-core-app-backlog.md`
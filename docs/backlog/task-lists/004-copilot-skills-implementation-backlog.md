# Copilot Skills Implementation Backlog

Purpose: define, sequence, and track the implementation of a set of on-demand Copilot skills
that ensure consistent application of LumaLink requirements documents during code generation,
design decisions, and backlog authoring.

Status legend:
- `todo`: not started
- `doing`: active
- `done`: completed
- `blocked`: waiting on dependency
- `deferred`: intentionally postponed

## Source Documents

- `.github/copilot-instructions.md`
- `docs/vision-plan/00-overview.md`
- `docs/vision-plan/01-project-structure.md`
- `docs/vision-plan/02-coding-guidelines.md`
- `docs/vision-plan/03-module-system.md`
- `docs/vision-plan/04-configuration-system.md`
- `docs/vision-plan/06-rendering-and-effects.md`
- `docs/vision-plan/07-web-and-http.md`
- `docs/vision-plan/08-control-interfaces.md`
- `docs/vision-plan/09-build-system.md`
- `docs/vision-plan/10-roadmap.md`
- `docs/vision-plan/11-freertos-tasks.md`
- `docs/vision-plan/12-effects-implementation-reference.md`
- `docs/vision-plan/13-power-limiting-abl.md`
- `docs/vision-plan/14-palette-catalog-and-storage.md`
- `docs/vision-plan/15-scene-library-and-storage.md`
- `docs/vision-plan/16-effect-settings-spec-and-scene-resolution.md`
- `docs/usage/app-state-ownership.md`
- `docs/usage/cqrs-contract-boundaries.md`
- `docs/usage/effect-parameter-normalization.md`
- `docs/usage/frontend-http-api-baseline.md`
- `docs/usage/msgbus-implementation-task-rules.md` (historical; retained only for older backlog link resolution)
- `docs/usage/native-render-simulator-matrix.md`
- `docs/usage/render-loop-lifecycle.md`
- `docs/usage/render-runtime-rewrite-boundary.md`
- `docs/usage/selected-module-manifest-contract.md`
- `docs/usage/settings-page-architecture.md`
- `docs/usage/single-segment-render-timing-contract.md`
- `docs/usage/web-landing-page-ux-recommendations.md`
- `docs/usage/web-ui-authoring-guidance.md`
- `docs/usage/web-ui-module-integration-architecture.md`
- `docs/usage/web-ux-backend-contracts.md`
- `docs/schemas/module.schema.json`
- `docs/schemas/module.template.json`
- `docs/schemas/modules.schema.json`
- `docs/backlog/task-lists/003-rendering-manager-state-residency-refactor-backlog.md` (backlog format reference)

## Problem Statement

The `.github/copilot-instructions.md` is a ~200-line monolithic rules file loaded into every Copilot
interaction. The `docs/` tree contains 40+ detailed requirements documents across vision-plans,
usage guides, backlogs, and schemas — but the agent has no structured way to know which docs to
consult for which task.

The result is two problems:

1. **Context bloat.** Every interaction loads the full copilot-instructions, but domain-specific
   rules for rendering, web UI, module authoring, or build-system work are never loaded because
   the agent doesn't know they exist or doesn't know they apply.

2. **Inconsistent rule application.** Without on-demand domain skills, the agent misses
   subsystem-specific rules (effect vs. overlay naming, state ownership boundaries, web UI
   anti-patterns, manager class conventions, backlog formatting) when those rules live in
   documents that are not loaded by default.

Skills solve this: they are loaded on-demand when the agent detects a matching task description,
so context stays lean and the right rules are applied at the right time.

This task list is self-contained — the design and skill decomposition lives in Phase 0 below
rather than in a separate `docs/backlog/plan/` document. No external plan doc exists for this work.

## Skill Taxonomy

Twelve skills are proposed (four requirements-management sub-skills plus eight domain skills), organized by task domain:

| # | Skill Name | Trigger Domain | Depends On |
|---|-----------|---------------|------------|
| 1a | `backlog-task-authoring` | Creating task lists, adding tasks, updating status, phased work breakdowns | none |
| 1b | `design-plan-authoring` | Architecture plans, problem analysis, design decisions, recommended end states | none |
| 1c | `usage-doc-authoring` | Usage guides, contract docs, rule documents, pattern references | none |
| 1d | `document-cross-referencing` | Source document sections, complement references, cross-document link consistency | none |
| 2 | `cpp-authoring` | C++ headers, implementations, classes | base instructions |
| 3 | `state-architecture` | State ownership, data flow, architecture decisions | base instructions |
| 4 | `build-system` | CMake, presets, module metadata, build tooling | none |
| 5 | `configuration-authoring` | ConfigurationManager, persistence, config schemas, settings files | cpp, state |
| 6 | `module-authoring` | Module creation, Module.cmake, module.json, registration | cpp, build, state, config |
| 7 | `api-control-authoring` | HTTP endpoints, CQRS contracts, control interfaces | cpp, state |
| 8 | `rendering-effects-authoring` | Effects, overlays, palettes, render pipeline | cpp, state |
| 9 | `web-ui-authoring` | Frontend pages, components, settings UIs, Vite | api-control |

Each skill bundles the subset of vision-plan and usage docs relevant to its task domain,
summarizes the key enforceable rules, and cross-references dependent skills.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| CS-DEC-1 | done | Should skills live under `.github/skills/<name>/SKILL.md` or `.agents/skills/<name>/SKILL.md`? | Resolved: `.github/skills/`. Workspace-shared, team-visible, and consistent with the skill authoring reference. |
| CS-DEC-2 | done | Should `backlog-authoring` be the first skill implemented so it can author the plans for the remaining skills? | Resolved: yes. Zero dependencies, immediately useful. |
| CS-DEC-3 | done | Should each skill duplicate cross-cutting base rules (Allman braces, naming, compiler constants) or rely on `copilot-instructions.md` to provide them? | Resolved: rely on base instructions. Skills add only domain-specific rules. |
| CS-DEC-4 | done | Should the `cpp-authoring` skill cover string/parsing rules and serialization placement, or should those be separate focused skills? | Resolved: keep in `cpp-authoring`. Tightly coupled to C++ code generation; separate skills would fragment related rules. |
| CS-DEC-5 | done | Should deprecated/removed seams (`src/msgbus/`, message-bus-parallel-port, msgbus-transport-bindings) have a dedicated guard-rail skill, or should each affected skill include the relevant prohibition? | Resolved: each affected skill includes its own prohibition. A standalone guard-rail skill would rarely match a task description. |
| CS-DEC-6 | done | Should there be a `configuration-authoring` skill separate from `state-architecture` for ConfigurationManager work? | Resolved: yes. ConfigurationManager has its own persistence contract, document-model conventions, atomic-write policy, and serialization gateway rules that warrant a dedicated skill separate from state-architecture. |
| CS-DEC-7 | done | Should `backlog-authoring` be one monolithic skill or decomposed into focused sub-skills? | Resolved: decompose into `backlog-task-authoring`, `design-plan-authoring`, `usage-doc-authoring`, and `document-cross-referencing`. Each addresses a distinct document-management operation. |

## Phase 0 — Backlog Authoring Skill Decomposition

This phase breaks the monolithic `backlog-authoring` concept into focused sub-skills.
Each targets a distinct document-management operation in the LumaLink requirements workflow.

### Why Decompose

A single `backlog-authoring` skill would be triggered by too many unrelated prompts — creating
a task list, writing a design plan, documenting a usage pattern, and fixing cross-references
all produce different document shapes and reference different source materials. A monolithic
skill would either be too vague to be useful or too large to load efficiently.

### Sub-Skill Definitions

#### 1a. `backlog-task-authoring`

| Aspect | Detail |
|--------|--------|
| **Trigger phrases** | "create a backlog", "add a task", "write a task list", "new task", "update task status", "phase", "definition of done" |
| **Output shape** | A `docs/backlog/task-lists/NNN-name-backlog.md` file with: purpose line, status legend, source documents section, problem statement, open decisions table (`XXX-DEC-N`), phased task tables (`ID`/`Status`/`Task`/`Depends On`/`Definition of Done`) |
| **Key rules** | Numeric prefix convention (lowest available number), status values (`todo`/`doing`/`done`/`blocked`/`deferred`), task ID pattern (`PREFIX-NN`), dependency ordering (no forward references to uncreated tasks), each phase produces a working state |
| **Canonical example** | `docs/backlog/task-lists/003-rendering-manager-state-residency-refactor-backlog.md` |
| **Docs referenced** | `003-*.md` (format reference), `10-roadmap.md` (phase structure precedent) |

#### 1b. `design-plan-authoring`

| Aspect | Detail |
|--------|--------|
| **Trigger phrases** | "design plan", "architecture decision", "write a plan", "refactor plan", "end state", "problem analysis", "recommended design" |
| **Output shape** | A `docs/backlog/plan/<topic>.md` file with: problem statement, current vs. target state comparison, design goals, non-goals, recommended end state, open decisions with rationale |
| **Key rules** | Plans describe *what* and *why*, not implementation task sequences (those go in task lists). Plans are referenced by task lists via the source documents section. Open decisions in plans use the same `XXX-DEC-N` pattern as task lists. Plans should include concrete code references (file paths and symbol names) when describing current state. |
| **Canonical example** | `docs/backlog/plan/rendering-manager-state-residency-refactor.md` |
| **Docs referenced** | Existing `docs/backlog/plan/*.md` files, `00-overview.md` (architecture context) |

#### 1c. `usage-doc-authoring`

| Aspect | Detail |
|--------|--------|
| **Trigger phrases** | "usage doc", "contract document", "write a guide", "document a pattern", "authoring guidance", "rule document" |
| **Output shape** | A `docs/usage/<topic>.md` file with: purpose statement, "This document complements" cross-reference list, numbered rules or sections with concrete examples, anti-patterns where applicable |
| **Key rules** | Usage docs are intentionally non-backlog — they describe the current or target implemented state, not planned work. They complement vision-plan docs (which describe architecture) with concrete authoring rules. Every usage doc must include a cross-reference section listing which other docs it complements. Keep rules enforceable and concrete; avoid aspirational language. |
| **Canonical example** | `docs/usage/web-ui-authoring-guidance.md` |
| **Docs referenced** | Existing `docs/usage/*.md` files, relevant `docs/vision-plan/*.md` for architectural context |

#### 1d. `document-cross-referencing`

| Aspect | Detail |
|--------|--------|
| **Trigger phrases** | "update cross-references", "source documents", "complements", "fix links", "add reference", "document references" |
| **Output shape** | Updates to existing documents: adds/removes entries from "Source Documents" and "This document complements" sections, verifies referenced files exist, ensures bidirectional links where appropriate |
| **Key rules** | Every task list must list its plan document as a source document. Every usage doc must list the vision-plan docs it complements. Every plan must be referenced by at least one task list. Cross-reference lists should be sorted alphabetically within their category. Do not reference deprecated/removed docs (e.g., pre-reset msgbus docs) without noting their status. |
| **Docs referenced** | All of `docs/vision-plan/`, `docs/usage/`, `docs/backlog/plan/`, `docs/backlog/task-lists/` |

## Phase 1 - Backlog Authoring Skills Implementation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CS-01 | done | Resolve open decisions CS-DEC-1 through CS-DEC-7 | none | All seven decisions resolved with `done` status and rationale in the decision table |
| CS-02 | done | Implement `backlog-task-authoring` skill (`SKILL.md`) | CS-DEC-7 | Skill file at `.github/skills/backlog-task-authoring/SKILL.md` with correct frontmatter, description with trigger phrases, bundled template rules (purpose line, status legend, source documents section, problem statement, open decisions table with `XXX-DEC-N` pattern, phased task tables with ID/Status/Task/DependsOn/DefinitionOfDone columns), numeric prefix convention, and reference to `003-*.md` as canonical example |
| CS-03 | done | Implement `design-plan-authoring` skill (`SKILL.md`) | CS-DEC-7 | Skill file at `.github/skills/design-plan-authoring/SKILL.md` with correct frontmatter, description with trigger phrases, bundled template rules (problem statement, current vs. target state, design goals, non-goals, recommended end state, open decisions), concrete code-reference requirement, and references to existing `docs/backlog/plan/*.md` examples |
| CS-04 | done | Implement `usage-doc-authoring` skill (`SKILL.md`) | CS-DEC-7 | Skill file at `.github/skills/usage-doc-authoring/SKILL.md` with correct frontmatter, description with trigger phrases, bundled template rules (purpose statement, complement cross-reference section, numbered rules with concrete examples, anti-patterns), non-backlog intent rule, and references to `web-ui-authoring-guidance.md` and `settings-page-architecture.md` as canonical examples |
| CS-05 | done | Implement `document-cross-referencing` skill (`SKILL.md`) | CS-DEC-7 | Skill file at `.github/skills/document-cross-referencing/SKILL.md` with correct frontmatter, description with trigger phrases, bundled rules (every task list must reference its plan, every usage doc must complement vision-plan docs, every plan must be referenced by a task list, sorted references, no deprecated-doc references without status notation) |
| CS-06 | done | Validate all four backlog-authoring sub-skills by using them to author the remaining Phase 2–4 task entries and cross-references in this document | CS-02, CS-03, CS-04, CS-05 | All four sub-skills applied against this document. Three issues found and fixed: CS-06 status marked doing, deprecated msgbus doc annotated per rule 5, missing-plan note added to Problem Statement per rule 1. All 36 source document references verified to exist. Cross-references are consistent and bidirectional. |

## Phase 2 - Foundation Skills

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CS-10 | done | Implement `cpp-authoring` skill (`SKILL.md`) | CS-01, CS-DEC-3, CS-DEC-4 | Skill bundles rules from `02-coding-guidelines.md`: Allman braces, 4-space indent, `#pragma once`, naming conventions, include grouping, LumaWave include policy, platform adapter placement, `std::string` over `String`, `std::string_view` for parsing, STL parsing preference, serialization/spec placement, compiler constants pattern, integer math preference. Manager conventions from base instructions are referenced but not duplicated. |
| CS-11 | deferred | Implement `state-architecture` skill (`SKILL.md`) | CS-01 | Skill bundles rules from `app-state-ownership.md`, `cqrs-contract-boundaries.md`, `11-freertos-tasks.md`, `render-loop-lifecycle.md`, `render-runtime-rewrite-boundary.md`, and `00-overview.md` kernel services diagram. Covers single-writer rule, storage-medium independence, filesystem access policy, cross-core mutation paths, current root ownership graph, immutable data sharing, and CQRS contract placement guidance. |
| CS-12 | todo | Implement `build-system` skill (`SKILL.md`) | CS-01 | Skill bundles rules from `09-build-system.md`, `selected-module-manifest-contract.md`, `CMakePresets.json` conventions, `cmake/ModuleMetadata.cmake` patterns, `modules.json` catalog rules. Covers root CMake as primary entry, Pico2w exclusion, manifest generation flow, consumer contracts, web alias artifact management, and module-owned native test rules. |

## Phase 3 - Domain Skills

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CS-20 | todo | Implement `configuration-authoring` skill (`SKILL.md`) | CS-10, CS-11 | Skill bundles rules from `04-configuration-system.md`, the ConfigurationManager sections of `app-state-ownership.md`, and relevant portions of `02-coding-guidelines.md`. Covers `ConfigurationManager` as raw document persistence gateway, atomic-write policy, document-model conventions (`readDocumentModel`/`writeDocumentModel`), filesystem access serialization, owner-local serialization and defaults, and the rule that runtime code must go through `ConfigurationManager` rather than touching the filesystem directly. |
| CS-21 | todo | Implement `module-authoring` skill (`SKILL.md`) | CS-10, CS-11, CS-12, CS-20 | Skill bundles rules from `03-module-system.md`, `module.schema.json`, `module.template.json`, `modules.schema.json`, `selected-module-manifest-contract.md`. Covers `Module.cmake` declaration shape, `module.json` metadata, dependency ordering, `TARGETS` gating, `TEST_SOURCE_ROOTS`, `WEB_DIRECTORY`, native test ownership placement, and `ModuleRegistry.h` generation. Cross-references `cpp-authoring`, `build-system`, `configuration-authoring`, and `web-ui-authoring` for dependent concerns. |
| CS-22 | todo | Implement `api-control-authoring` skill (`SKILL.md`) | CS-10, CS-11 | Skill bundles rules from `07-web-and-http.md`, `08-control-interfaces.md`, `cqrs-contract-boundaries.md`, `frontend-http-api-baseline.md`, `web-ux-backend-contracts.md`. Covers transport-agnostic contract DTOs, no `src/msgbus/` code, free codec functions (no `JsonContractTraits<T>`), explicit HTTP contract ownership, `parserErrorResponse` vs `problemResponse` usage, OpenAPI generation from checked-in surface files, and `msgbus-implementation-task-rules.md` prohibitions. |
| CS-23 | todo | Implement `rendering-effects-authoring` skill (`SKILL.md`) | CS-10, CS-11 | Skill bundles rules from `06-rendering-and-effects.md`, `12-effects-implementation-reference.md`, `13-power-limiting-abl.md`, `14-palette-catalog-and-storage.md`, `15-scene-library-and-storage.md`, `16-effect-settings-spec-and-scene-resolution.md`, `render-loop-lifecycle.md`, `render-runtime-rewrite-boundary.md`, `single-segment-render-timing-contract.md`, `effect-parameter-normalization.md`, `native-render-simulator-matrix.md`. Covers Effect vs Overlay naming, no shipped presets, parameter normalization domains, tick clock model, Palette spelling, output readiness contract, render-command batch atomicity, and simulator test matrix. |
| CS-24 | todo | Implement `web-ui-authoring` skill (`SKILL.md`) | CS-22 | Skill bundles rules from `web-ui-authoring-guidance.md`, `settings-page-architecture.md`, `frontend-http-api-baseline.md`, `web-ui-module-integration-architecture.md`, `web-landing-page-ux-recommendations.md`, `web-ux-backend-contracts.md`, `07-web-and-http.md`. Covers Light DOM default, no Shadow DOM, framework-free, template cloning, reactive store primitive, primary/detail pattern, anti-patterns (state machines, snapshot pipelines, trivial helpers, action dispatch ceremony), responsive labeling, action button patterns, file structure, and settings page layout. |

## Phase 4 - Validation and Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CS-30 | todo | Add skill cross-reference table to `.github/copilot-instructions.md` | CS-02, CS-03, CS-04, CS-05, CS-10, CS-11, CS-12, CS-20, CS-21, CS-22, CS-23, CS-24 | Base instructions include a brief table listing each skill, its trigger domain, and its file path so the agent knows skills exist and when to invoke them |
| CS-31 | todo | Validate each skill by running a representative task in its domain and confirming the correct docs are loaded | CS-02 through CS-24 | For each skill, at least one task in its trigger domain produces output that follows the bundled rules and does not violate cross-cutting base rules |
| CS-32 | todo | Update this backlog with lessons learned during Phase 4 validation | CS-31 | Any missing rules, overlapping domains, or trigger-phrase gaps discovered during validation are captured as new decision rows or task entries |

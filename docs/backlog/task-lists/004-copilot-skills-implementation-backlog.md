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
- `docs/usage/msgbus-implementation-task-rules.md`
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

## Skill Taxonomy

Eight skills are proposed, organized by task domain rather than subsystem:

| # | Skill Name | Trigger Domain | Depends On |
|---|-----------|---------------|------------|
| 1 | `backlog-authoring` | Task lists, backlogs, status tracking | none |
| 2 | `cpp-authoring` | C++ headers, implementations, classes | base instructions |
| 3 | `state-architecture` | State ownership, data flow, architecture decisions | base instructions |
| 4 | `build-system` | CMake, presets, module metadata, build tooling | none |
| 5 | `module-authoring` | Module creation, Module.cmake, module.json, registration | cpp, build, state |
| 6 | `api-control-authoring` | HTTP endpoints, CQRS contracts, control interfaces | cpp, state |
| 7 | `rendering-effects-authoring` | Effects, overlays, palettes, render pipeline | cpp, state |
| 8 | `web-ui-authoring` | Frontend pages, components, settings UIs, Vite | api-control |

Each skill bundles the subset of vision-plan and usage docs relevant to its task domain,
summarizes the key enforceable rules, and cross-references dependent skills.

## Open Decisions

| ID | Status | Decision | Notes |
|---|---|---|---|
| CS-DEC-1 | todo | Should skills live under `.github/skills/<name>/SKILL.md` or `.agents/skills/<name>/SKILL.md`? | `.github/skills/` is recommended for workspace-shared, team-visible skills; `.agents/skills/` is also supported |
| CS-DEC-2 | todo | Should `backlog-authoring` be the first skill implemented so it can author the plans for the remaining skills? | Recommended: yes, it has zero dependencies and immediately pays for itself |
| CS-DEC-3 | todo | Should each skill duplicate cross-cutting base rules (Allman braces, naming, compiler constants) or rely on `copilot-instructions.md` to provide them? | Recommended: rely on base instructions; skills should only add domain-specific rules |
| CS-DEC-4 | todo | Should the `cpp-authoring` skill cover string/parsing rules and serialization placement, or should those be separate focused skills? | Recommended: keep in `cpp-authoring`; they are tightly coupled to C++ code generation |
| CS-DEC-5 | todo | Should deprecated/removed seams (`src/msgbus/`, message-bus-parallel-port, msgbus-transport-bindings) have a dedicated guard-rail skill, or should each affected skill include the relevant prohibition? | Recommended: each affected skill includes its own prohibition; a standalone guard-rail skill would rarely match a task description |
| CS-DEC-6 | todo | Should there be a `configuration-authoring` skill separate from `state-architecture` for ConfigurationManager work? | Recommended: defer. ConfigurationManager rules are currently simple enough to fold into `state-architecture` and `module-authoring`. Promote to its own skill if those docs grow unwieldy. |

## Phase 1 - Skill Skeleton and Backlog Authoring

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CS-01 | todo | Resolve open decisions CS-DEC-1 through CS-DEC-6 | none | Decision table updated with `done` status and rationale for each row |
| CS-02 | todo | Implement `backlog-authoring` skill (`SKILL.md`) | CS-01, CS-DEC-2 | Skill file exists at chosen path with correct frontmatter, description with trigger phrases, bundled rules from existing backlog templates (status legend, task table format, decision registry pattern, source documents section, problem statement shape), and a reference to `003-*.md` as the canonical example |
| CS-03 | todo | Validate `backlog-authoring` by using it to author the remaining Phase 2–4 task entries in this document | CS-02 | The agent, when prompted with backlog-authoring triggers, produces task entries that match existing backlog conventions |

## Phase 2 - Foundation Skills

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CS-10 | todo | Implement `cpp-authoring` skill (`SKILL.md`) | CS-01, CS-DEC-3, CS-DEC-4 | Skill bundles rules from `02-coding-guidelines.md`: Allman braces, 4-space indent, `#pragma once`, naming conventions, include grouping, LumaWave include policy, platform adapter placement, `std::string` over `String`, `std::string_view` for parsing, STL parsing preference, serialization/spec placement, compiler constants pattern, integer math preference. Manager conventions from base instructions are referenced but not duplicated. |
| CS-11 | todo | Implement `state-architecture` skill (`SKILL.md`) | CS-01 | Skill bundles rules from `app-state-ownership.md`, `cqrs-contract-boundaries.md`, `11-freertos-tasks.md`, `render-loop-lifecycle.md`, `render-runtime-rewrite-boundary.md`, and `00-overview.md` kernel services diagram. Covers single-writer rule, storage-medium independence, filesystem access policy, cross-core mutation paths, current root ownership graph, immutable data sharing, and CQRS contract placement guidance. |
| CS-12 | todo | Implement `build-system` skill (`SKILL.md`) | CS-01 | Skill bundles rules from `09-build-system.md`, `selected-module-manifest-contract.md`, `CMakePresets.json` conventions, `cmake/ModuleMetadata.cmake` patterns, `modules.json` catalog rules. Covers root CMake as primary entry, Pico2w exclusion, manifest generation flow, consumer contracts, web alias artifact management, and module-owned native test rules. |

## Phase 3 - Domain Skills

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CS-20 | todo | Implement `module-authoring` skill (`SKILL.md`) | CS-10, CS-11, CS-12 | Skill bundles rules from `03-module-system.md`, `module.schema.json`, `module.template.json`, `modules.schema.json`, `selected-module-manifest-contract.md`. Covers `Module.cmake` declaration shape, `module.json` metadata, dependency ordering, `TARGETS` gating, `TEST_SOURCE_ROOTS`, `WEB_DIRECTORY`, native test ownership placement, and `ModuleRegistry.h` generation. Cross-references `cpp-authoring`, `build-system`, and `web-ui-authoring` for dependent concerns. |
| CS-21 | todo | Implement `api-control-authoring` skill (`SKILL.md`) | CS-10, CS-11 | Skill bundles rules from `07-web-and-http.md`, `08-control-interfaces.md`, `cqrs-contract-boundaries.md`, `frontend-http-api-baseline.md`, `web-ux-backend-contracts.md`. Covers transport-agnostic contract DTOs, no `src/msgbus/` code, free codec functions (no `JsonContractTraits<T>`), explicit HTTP contract ownership, `parserErrorResponse` vs `problemResponse` usage, OpenAPI generation from checked-in surface files, and `msgbus-implementation-task-rules.md` prohibitions. |
| CS-22 | todo | Implement `rendering-effects-authoring` skill (`SKILL.md`) | CS-10, CS-11 | Skill bundles rules from `06-rendering-and-effects.md`, `12-effects-implementation-reference.md`, `13-power-limiting-abl.md`, `14-palette-catalog-and-storage.md`, `15-scene-library-and-storage.md`, `16-effect-settings-spec-and-scene-resolution.md`, `render-loop-lifecycle.md`, `render-runtime-rewrite-boundary.md`, `single-segment-render-timing-contract.md`, `effect-parameter-normalization.md`, `native-render-simulator-matrix.md`. Covers Effect vs Overlay naming, no shipped presets, parameter normalization domains, tick clock model, Palette spelling, output readiness contract, render-command batch atomicity, and simulator test matrix. |
| CS-23 | todo | Implement `web-ui-authoring` skill (`SKILL.md`) | CS-21 | Skill bundles rules from `web-ui-authoring-guidance.md`, `settings-page-architecture.md`, `frontend-http-api-baseline.md`, `web-ui-module-integration-architecture.md`, `web-landing-page-ux-recommendations.md`, `web-ux-backend-contracts.md`, `07-web-and-http.md`. Covers Light DOM default, no Shadow DOM, framework-free, template cloning, reactive store primitive, primary/detail pattern, anti-patterns (state machines, snapshot pipelines, trivial helpers, action dispatch ceremony), responsive labeling, action button patterns, file structure, and settings page layout. |

## Phase 4 - Validation and Documentation

| ID | Status | Task | Depends On | Definition of Done |
|---|---|---|---|---|
| CS-30 | todo | Add skill cross-reference table to `.github/copilot-instructions.md` | CS-02, CS-10, CS-11, CS-12, CS-20, CS-21, CS-22, CS-23 | Base instructions include a brief table listing each skill, its trigger domain, and its file path so the agent knows skills exist and when to invoke them |
| CS-31 | todo | Validate each skill by running a representative task in its domain and confirming the correct docs are loaded | CS-02 through CS-23 | For each skill, at least one task in its trigger domain produces output that follows the bundled rules and does not violate cross-cutting base rules |
| CS-32 | todo | Update this backlog with lessons learned during Phase 4 validation | CS-31 | Any missing rules, overlapping domains, or trigger-phrase gaps discovered during validation are captured as new decision rows or task entries |
